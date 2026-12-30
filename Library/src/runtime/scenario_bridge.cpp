#include "runtime/scenario_bridge.hpp"

#include <condition_variable>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

#include "policy/bridge_policy.hpp"
#include "runtime/hybrid_pod_runtime.hpp"
#include "utils/file.hpp"
#include "utils/logger.hpp"

namespace hybrisim::runtime {
namespace {

hybrisim::util::LoggerFactory logger("ScenarioBridge");

struct RuntimeEntry {
  std::mutex mutex;
  std::condition_variable idle;
  std::string pod_group;
  std::string service;
  std::string port_name;
  std::uint32_t replicas = 0;
  std::uint32_t target_id = 0;
  std::uint32_t replica_offset = 0;
  bool real = false;
  HybridPodRuntime* runtime = nullptr;
  std::size_t active_dispatches = 0;
  bool stopping = false;
};

class RuntimeDispatch {
 public:
  explicit RuntimeDispatch(std::shared_ptr<RuntimeEntry> entry) : entry_(std::move(entry)) {
    if (!entry_) return;
    std::lock_guard lock(entry_->mutex);
    if (entry_->stopping || entry_->runtime == nullptr) {
      entry_.reset();
      return;
    }
    runtime_ = entry_->runtime;
    ++entry_->active_dispatches;
  }

  ~RuntimeDispatch() {
    if (!entry_) return;
    std::lock_guard lock(entry_->mutex);
    if (--entry_->active_dispatches == 0) entry_->idle.notify_all();
  }

  [[nodiscard]] HybridPodRuntime* get() const noexcept { return runtime_; }

 private:
  std::shared_ptr<RuntimeEntry> entry_;
  HybridPodRuntime* runtime_ = nullptr;
};

class ScenarioBridge {
 public:
  void register_runtime(const std::string& pod_group, const policy::PodRuntimeConfig& config,
                        HybridPodRuntime* runtime) {
    if (pod_group.empty() || config.service_name.empty() || runtime == nullptr) {
      throw std::invalid_argument("bridge runtime registration is invalid");
    }
    std::lock_guard lock(mutex_);
    const auto [it, inserted] = runtimes_.emplace(pod_group, std::make_shared<RuntimeEntry>());
    if (!inserted) {
      throw std::runtime_error("bridge PodGroup runtime registered more than once: " + pod_group);
    }
    auto& entry = *it->second;
    entry.pod_group = pod_group;
    entry.service = config.service_name;
    entry.real = !config.is_simulated();
    entry.port_name = entry.real ? config.real.port_name : std::string{};
    entry.replicas = static_cast<std::uint32_t>(config.initial_count);
    entry.runtime = runtime;
    if (!entry.real) ++simulated_service_counts_[entry.service];
  }

  void unregister_runtime(const std::string& pod_group, HybridPodRuntime* runtime) noexcept {
    std::shared_ptr<RuntimeEntry> entry;
    std::vector<std::uint64_t> correlations;
    {
      std::lock_guard lock(mutex_);
      const auto found = runtimes_.find(pod_group);
      if (found == runtimes_.end() || found->second->runtime != runtime) return;
      entry = found->second;
      if (!entry->real) {
        const auto simulated = simulated_service_counts_.find(entry->service);
        if (simulated != simulated_service_counts_.end() && --simulated->second == 0) {
          simulated_service_counts_.erase(simulated);
        }
      }
      runtimes_.erase(found);
      for (auto it = intercept_routes_.begin(); it != intercept_routes_.end();) {
        if (it->second == entry) {
          correlations.push_back(it->first);
          it = intercept_routes_.erase(it);
        } else {
          ++it;
        }
      }
    }
    {
      std::unique_lock lock(entry->mutex);
      entry->stopping = true;
      entry->idle.wait(lock, [&entry] { return entry->active_dispatches == 0; });
      entry->runtime = nullptr;
    }
    std::shared_ptr<bridge::BridgeClient> client;
    {
      std::lock_guard lock(mutex_);
      client = client_;
    }
    if (!client) return;
    for (const auto id : correlations) {
      bridge::CompleteIntercept failure;
      failure.status_code = 503;
      failure.error_code = bridge::ErrorCode::Cancelled;
      (void)client->complete_intercept(id, std::move(failure));
    }
  }

  bool submit(const std::string& pod_group, std::uint32_t local_replica,
              bridge::ExecuteRequest request, bridge::BridgeClient::ExecuteCompletion completion,
              std::uint64_t* correlation_id) {
    auto current = client();
    {
      std::lock_guard lock(mutex_);
      const auto found = runtimes_.find(pod_group);
      if (found == runtimes_.end() || !found->second->real || found->second->target_id == 0 ||
          local_replica == 0 || local_replica > found->second->replicas) {
        return false;
      }
      request.target_id = found->second->target_id;
      request.logical_replica = found->second->replica_offset + local_replica;
    }
    return current->submit(std::move(request), std::move(completion), correlation_id);
  }

  bool cancel_execute(std::uint64_t correlation_id, bridge::Cancel reason) noexcept {
    try {
      std::shared_ptr<bridge::BridgeClient> current;
      {
        std::lock_guard lock(mutex_);
        current = client_;
      }
      return current && current->cancel_execute(correlation_id, std::move(reason));
    } catch (...) {
      return false;
    }
  }

  bool complete_intercept(std::uint64_t correlation_id, bridge::CompleteIntercept result) noexcept {
    try {
      std::shared_ptr<bridge::BridgeClient> current;
      {
        std::lock_guard lock(mutex_);
        intercept_routes_.erase(correlation_id);
        current = client_;
      }
      return current && current->complete_intercept(correlation_id, std::move(result));
    } catch (...) {
      return false;
    }
  }

  bridge::ClientDiagnostics diagnostics() noexcept {
    try {
      std::shared_ptr<bridge::BridgeClient> current;
      {
        std::lock_guard lock(mutex_);
        current = client_;
      }
      return current ? current->diagnostics() : bridge::ClientDiagnostics{};
    } catch (...) {
      return {};
    }
  }

  void reset() noexcept {
    std::shared_ptr<bridge::BridgeClient> old;
    {
      std::lock_guard lock(mutex_);
      resetting_ = true;
      old = client_;
    }
    if (old) old->shutdown();
    {
      std::lock_guard lock(mutex_);
      if (client_ == old) client_.reset();
      intercept_routes_.clear();
      for (auto& [ignored, entry] : runtimes_) {
        (void)ignored;
        entry->target_id = 0;
        entry->replica_offset = 0;
      }
      generation_ = 0;
      resetting_ = false;
    }
  }

 private:
  std::shared_ptr<bridge::BridgeClient> client() {
    std::lock_guard lock(mutex_);
    if (resetting_) throw std::runtime_error("bridge client is resetting");
    const auto generation = hybrisim::util::FileHelper::GetScenarioGeneration();
    if (client_ && generation_ == generation) return client_;
    if (client_)
      throw std::runtime_error("bridge client generation changed without scenario reset");

    auto connection_policy = hybrisim::policy::load_bridge_policy();
    std::vector<policy::RuntimeBridgeDefinition> definitions;
    definitions.reserve(runtimes_.size());
    for (const auto& [pod_group, entry] : runtimes_) {
      definitions.push_back(policy::RuntimeBridgeDefinition{
          pod_group, entry->service, entry->port_name, entry->replicas, entry->real});
    }
    auto runtime_manifest = policy::build_runtime_bridge_manifest(
        connection_policy.name_space, connection_policy.scenario_name, std::move(definitions));
    for (const auto& [pod_group, binding] : runtime_manifest.bindings) {
      const auto found = runtimes_.find(pod_group);
      if (found == runtimes_.end()) {
        throw std::runtime_error("bridge runtime disappeared during manifest build");
      }
      found->second->target_id = binding.target_id;
      found->second->replica_offset = binding.replica_offset;
    }
    auto candidate = std::make_shared<bridge::BridgeClient>();
    generation_ = generation;
    client_ = candidate;
    try {
      candidate->start(
          std::move(connection_policy.client), std::move(runtime_manifest.manifest), generation,
          [this](std::uint64_t id, bridge::InterceptRequest request) {
            on_intercept(id, std::move(request));
          },
          [this](std::uint64_t id, bridge::Cancel reason) {
            on_intercept_cancelled(id, std::move(reason));
          });
    } catch (...) {
      client_.reset();
      generation_ = 0;
      for (auto& [ignored, entry] : runtimes_) {
        (void)ignored;
        entry->target_id = 0;
        entry->replica_offset = 0;
      }
      throw;
    }
    return client_;
  }

  void on_intercept(std::uint64_t correlation_id, bridge::InterceptRequest request) noexcept {
    std::shared_ptr<RuntimeEntry> entry;
    std::shared_ptr<bridge::BridgeClient> current;
    {
      std::lock_guard lock(mutex_);
      request.preserve_arrival_spacing = simulated_service_counts_.contains(request.target_service);
      for (const auto& [ignored, candidate] : runtimes_) {
        (void)ignored;
        if (!candidate->real || candidate->service != request.caller_service ||
            request.logical_replica <= candidate->replica_offset ||
            request.logical_replica > candidate->replica_offset + candidate->replicas) {
          continue;
        }
        entry = candidate;
        request.logical_replica -= candidate->replica_offset;
        intercept_routes_[correlation_id] = entry;
        break;
      }
      current = client_;
    }

    RuntimeDispatch dispatch(entry);
    bool accepted = false;
    if (dispatch.get() != nullptr) {
      try {
        accepted = dispatch.get()->enqueue_bridge_intercept(correlation_id, std::move(request));
      } catch (const std::exception& error) {
        HYBRISIM_WARN_LOG(logger, "bridge intercept enqueue failed: {}", error.what());
      } catch (...) {
      }
    }
    if (accepted) return;

    {
      std::lock_guard lock(mutex_);
      intercept_routes_.erase(correlation_id);
    }
    if (current) {
      bridge::CompleteIntercept failure;
      failure.status_code = 503;
      failure.error_code = bridge::ErrorCode::Rejected;
      (void)current->complete_intercept(correlation_id, std::move(failure));
    }
  }

  void on_intercept_cancelled(std::uint64_t correlation_id, bridge::Cancel) noexcept {
    std::shared_ptr<RuntimeEntry> entry;
    {
      std::lock_guard lock(mutex_);
      const auto found = intercept_routes_.find(correlation_id);
      if (found == intercept_routes_.end()) return;
      entry = found->second;
      intercept_routes_.erase(found);
    }
    RuntimeDispatch dispatch(std::move(entry));
    if (dispatch.get() != nullptr) dispatch.get()->cancel_bridge_intercept(correlation_id);
  }

  std::mutex mutex_;
  std::shared_ptr<bridge::BridgeClient> client_;
  std::uint64_t generation_ = 0;
  std::unordered_map<std::string, std::size_t> simulated_service_counts_;
  bool resetting_ = false;
  std::unordered_map<std::string, std::shared_ptr<RuntimeEntry>> runtimes_;
  std::unordered_map<std::uint64_t, std::shared_ptr<RuntimeEntry>> intercept_routes_;
};

ScenarioBridge& scenario_bridge() {
  static ScenarioBridge instance;
  return instance;
}

}  // namespace

void register_scenario_bridge_runtime(const std::string& pod_group_name,
                                      const policy::PodRuntimeConfig& config,
                                      HybridPodRuntime* runtime) {
  scenario_bridge().register_runtime(pod_group_name, config, runtime);
}

void unregister_scenario_bridge_runtime(const std::string& pod_group_name,
                                        HybridPodRuntime* runtime) noexcept {
  scenario_bridge().unregister_runtime(pod_group_name, runtime);
}

bool submit_scenario_bridge_execute(const std::string& pod_group_name, std::uint32_t local_replica,
                                    bridge::ExecuteRequest request,
                                    bridge::BridgeClient::ExecuteCompletion completion,
                                    std::uint64_t* correlation_id) {
  return scenario_bridge().submit(pod_group_name, local_replica, std::move(request),
                                  std::move(completion), correlation_id);
}

bool cancel_scenario_bridge_execute(std::uint64_t correlation_id, bridge::Cancel reason) noexcept {
  return scenario_bridge().cancel_execute(correlation_id, std::move(reason));
}

bool complete_scenario_bridge_intercept(std::uint64_t correlation_id,
                                        bridge::CompleteIntercept result) noexcept {
  return scenario_bridge().complete_intercept(correlation_id, std::move(result));
}

bridge::ClientDiagnostics scenario_bridge_diagnostics() noexcept {
  return scenario_bridge().diagnostics();
}

void reset_scenario_bridge() noexcept { scenario_bridge().reset(); }

}  // namespace hybrisim::runtime

extern "C" {

MWORKS_EXPORT void scenario_bridge_get_diagnostics(
    std::int32_t* state, double* session_id, std::int32_t* execute_active,
    double* execute_submitted, double* execute_completed, double* intercept_received,
    double* intercept_completed, double* protocol_failures, std::int32_t* completion_pending,
    double* execute_rtt_ms_total, double* execute_rtt_ms_max, double* agent_queue_ms_total,
    double* agent_queue_ms_max, double* agent_connect_ms_total, double* agent_connect_ms_max,
    double* agent_transfer_ms_total, double* agent_transfer_ms_max,
    double* intercept_turnaround_ms_total, double* intercept_turnaround_ms_max, double* bytes_sent,
    double* bytes_received, double* frames_sent, double* frames_received, double* iocp_wakeups,
    double* send_queue_rejections) {
  const auto diagnostics = hybrisim::runtime::scenario_bridge_diagnostics();
  if (state) *state = static_cast<std::int32_t>(diagnostics.state);
  if (session_id) *session_id = static_cast<double>(diagnostics.session_id);
  if (execute_active) *execute_active = static_cast<std::int32_t>(diagnostics.execute_active);
  if (execute_submitted) *execute_submitted = static_cast<double>(diagnostics.execute_submitted);
  if (execute_completed) *execute_completed = static_cast<double>(diagnostics.execute_completed);
  if (intercept_received) *intercept_received = static_cast<double>(diagnostics.intercept_received);
  if (intercept_completed) {
    *intercept_completed = static_cast<double>(diagnostics.intercept_completed);
  }
  if (protocol_failures) *protocol_failures = static_cast<double>(diagnostics.protocol_failures);
  if (completion_pending)
    *completion_pending = static_cast<std::int32_t>(diagnostics.completion_pending);
  if (execute_rtt_ms_total) *execute_rtt_ms_total = diagnostics.execute_rtt_ms_total;
  if (execute_rtt_ms_max) *execute_rtt_ms_max = diagnostics.execute_rtt_ms_max;
  if (agent_queue_ms_total) *agent_queue_ms_total = diagnostics.agent_queue_ms_total;
  if (agent_queue_ms_max) *agent_queue_ms_max = diagnostics.agent_queue_ms_max;
  if (agent_connect_ms_total) *agent_connect_ms_total = diagnostics.agent_connect_ms_total;
  if (agent_connect_ms_max) *agent_connect_ms_max = diagnostics.agent_connect_ms_max;
  if (agent_transfer_ms_total) *agent_transfer_ms_total = diagnostics.agent_transfer_ms_total;
  if (agent_transfer_ms_max) *agent_transfer_ms_max = diagnostics.agent_transfer_ms_max;
  if (intercept_turnaround_ms_total) {
    *intercept_turnaround_ms_total = diagnostics.intercept_turnaround_ms_total;
  }
  if (intercept_turnaround_ms_max) {
    *intercept_turnaround_ms_max = diagnostics.intercept_turnaround_ms_max;
  }
  if (bytes_sent) *bytes_sent = static_cast<double>(diagnostics.transport.bytes_sent);
  if (bytes_received) *bytes_received = static_cast<double>(diagnostics.transport.bytes_received);
  if (frames_sent) *frames_sent = static_cast<double>(diagnostics.transport.frames_sent);
  if (frames_received)
    *frames_received = static_cast<double>(diagnostics.transport.frames_received);
  if (iocp_wakeups) *iocp_wakeups = static_cast<double>(diagnostics.transport.iocp_wakeups);
  if (send_queue_rejections) {
    *send_queue_rejections = static_cast<double>(diagnostics.transport.send_queue_rejections);
  }
}
}
