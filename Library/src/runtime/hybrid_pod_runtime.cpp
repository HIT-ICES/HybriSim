#include "runtime/hybrid_pod_runtime.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_set>
#include <utility>

#include "network/http_header_codec.hpp"
#include "runtime/global_thread_pool.hpp"
#include "runtime/packet_data_store.hpp"
#include "runtime/packet_payload.hpp"
#include "runtime/packet_record_store.hpp"
#include "runtime/request_trace.hpp"
#include "runtime/scenario_bridge.hpp"
#include "runtime/sim_runtime_config.hpp"
#include "tools/array_tool.hpp"
#include "tools/pod_group_lb.hpp"
#include "tools/random_distributions.hpp"
#include "tools/request_pool.hpp"
#include "utils/c_api_guard.hpp"
#include "utils/file.hpp"
#include "utils/instance_store.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"
#include "utils/uuid.hpp"

namespace {

constexpr std::size_t kMaxHybridPodRuntimes = 64;

using hybrisim::runtime::HybridPodRuntime;
using hybrisim::runtime::PendingDownstreamContext;
using hybrisim::runtime::ReadyPacketSlot;
using hybrisim::runtime::SubmitKind;
using hybrisim::util::LoggerFactory;

LoggerFactory logger("HybridPodRuntime");
hybrisim::PtrInstanceStore<HybridPodRuntime, kMaxHybridPodRuntimes> g_store;

HybridPodRuntime& get_runtime_or_panic(double cred) {
  return hybrisim::get_ptr_instance_or_panic(
      g_store, cred, "HybridPodRuntime: runtime cred not found or slot is empty");
}

struct EmittedPayload {
  double id = 0.0;
  double wire_size_bytes = 0.0;
};

constexpr std::uint64_t kServiceDemandPurpose = 0x504F445F44454D44ULL;
constexpr std::uint64_t kIntrinsicDelayPurpose = 0x504F445F494E5452ULL;
constexpr std::uint64_t kDownstreamPurpose = 0x504F445F444F574EULL;
constexpr std::uint64_t kPoolPurpose = 0x504F445F504F4F4CULL;
constexpr std::uint64_t kResponsePurpose = 0x504F445F52455350ULL;
constexpr std::uint64_t kTimeoutPurpose = 0x504F445F54494D45ULL;

std::uint64_t stage_purpose(std::uint64_t base, std::int32_t operation_index,
                            std::size_t stage_index) {
  return base ^ (static_cast<std::uint64_t>(operation_index + 2) << 32U) ^
         static_cast<std::uint64_t>(stage_index + 1);
}

EmittedPayload emit_pool_payload(const hybrisim::policy::ResponsePoolConfig& pool_cfg,
                                 const std::string& configured_method,
                                 const std::string& configured_path, std::uint64_t logical_key,
                                 std::uint64_t purpose, std::string_view scope) {
  const auto& entry = hybrisim::tools::RequestPoolStore::instance().entry_for_key(
      pool_cfg.handle, logical_key, purpose);
  // 零拷贝：模板 payload 在池加载时已预构造；仅在需要覆盖 method/path 时复制一次。
  std::shared_ptr<const hybrisim::runtime::PacketPayload> payload = entry.payload;
  if (!configured_method.empty() || !configured_path.empty()) {
    auto overridden = std::make_shared<hybrisim::runtime::PacketPayload>(*entry.payload);
    if (!configured_method.empty()) overridden->method = configured_method;
    if (!configured_path.empty()) overridden->path = configured_path;
    payload = std::move(overridden);
  }
  const double wire_size =
      static_cast<double>(entry.payload_wire_size_bytes +
                          static_cast<std::size_t>(
                              hybrisim::runtime::sim_runtime_config().packet_fixed_overhead_bytes));
  const double id = hybrisim::derive_packet_uuid(static_cast<double>(logical_key), scope, purpose);
  hybrisim::runtime::register_packet_payload_or_panic(id, std::move(payload));
  return EmittedPayload{id, wire_size};
}

EmittedPayload emit_forward_payload(hybrisim::runtime::PacketPayload payload,
                                    const hybrisim::policy::SimulatedConfig::Downstream& downstream,
                                    std::uint64_t logical_key, std::uint64_t purpose,
                                    std::string_view scope) {
  if (!downstream.method.empty()) payload.method = downstream.method;
  if (!downstream.path.empty()) payload.path = downstream.path;
  const double wire_size = static_cast<double>(payload.wire_size_bytes(static_cast<std::size_t>(
      hybrisim::runtime::sim_runtime_config().packet_fixed_overhead_bytes)));
  const double id = hybrisim::derive_packet_uuid(static_cast<double>(logical_key), scope, purpose);
  hybrisim::runtime::register_packet_payload_or_panic(
      id, std::make_shared<const hybrisim::runtime::PacketPayload>(std::move(payload)));
  return EmittedPayload{id, wire_size};
}

std::size_t select_downstream_index(hybrisim::policy::SimulatedDownstreamMode mode,
                                    std::size_t size, std::uint64_t logical_key,
                                    std::uint64_t purpose) {
  HYBRISIM_SAFE_CHECK_CONFIG(size > 0, "HybridPodRuntime: cannot select from empty downstreams");
  if (mode == hybrisim::policy::SimulatedDownstreamMode::RandomOne) {
    return hybrisim::tools::random_index_for_key(size, logical_key, purpose);
  }
  return 0;
}

std::int32_t next_downstream_index(hybrisim::policy::SimulatedDownstreamMode mode,
                                   std::size_t selected, std::size_t size) {
  if (mode == hybrisim::policy::SimulatedDownstreamMode::RandomOne) {
    return static_cast<std::int32_t>(size);
  }
  return static_cast<std::int32_t>(selected + 1);
}

hybrisim::runtime::SimulatedResourceSchedulerConfig make_resource_scheduler_config(
    const hybrisim::policy::SimulatedResourceConfig& resource) {
  hybrisim::runtime::SimulatedResourceSchedulerConfig result;
  result.capacity_cores = resource.capacity_cores;
  result.max_cores_per_request = resource.max_cores_per_request;
  return result;
}

std::vector<hybrisim::bridge::HttpHeader> bridge_headers_from_json(
    hybrisim::network::HttpHeaderDirection direction, const std::string& encoded) {
  const auto fields = hybrisim::network::decode_safe_http_headers(direction, encoded);
  std::vector<hybrisim::bridge::HttpHeader> result;
  result.reserve(fields.size());
  for (const auto& [name, value] : fields) result.push_back({name, value});
  return result;
}

std::string json_from_bridge_headers(hybrisim::network::HttpHeaderDirection direction,
                                     const std::vector<hybrisim::bridge::HttpHeader>& headers) {
  hybrisim::network::HttpHeaderFields fields;
  fields.reserve(headers.size());
  for (const auto& header : headers) fields.emplace_back(header.name, header.value);
  return hybrisim::network::encode_safe_http_headers(direction, fields);
}

std::vector<std::byte> bytes_from_string(const std::string& value) {
  const auto* begin = reinterpret_cast<const std::byte*>(value.data());
  return {begin, begin + value.size()};
}

std::string string_from_bytes(const std::vector<std::byte>& value) {
  return {reinterpret_cast<const char*>(value.data()), value.size()};
}

}  // namespace

namespace hybrisim::runtime {

struct HybridPodRuntime::RuntimeAsyncState {
  mutable std::mutex mutex;
  ReadyPacketQueue ready_queue = ReadyPacketQueue::init();
  RealReadyPacketQueue real_ready_queue;
  std::atomic<bool> stopping{false};
  std::atomic<std::int32_t> active_tasks{0};
  std::atomic<std::int32_t> running_tasks{0};
  std::mutex drain_mutex;
  std::condition_variable drain_cv;
  std::unordered_set<std::uint64_t> request_tokens;
};

struct HybridPodRuntime::RealRequestContext {
  hybrisim::NetPackageRecord packet{};
  double pod_ip = 0.0;
  std::size_t fixed_overhead_bytes = 0;
  std::string pod_name;
  std::string service;
  std::string path;
  std::string method;
  std::uint64_t token = 0;
  std::atomic<bool> completed{false};
};

ReadyPacketQueue ReadyPacketQueue::init() {
  ReadyPacketQueue q{};
  q.reset();
  return q;
}

HybridPodRuntime::HybridPodRuntime(std::string pod_name, hybrisim::policy::PodRuntimeConfig config)
    : pod_name_(std::move(pod_name)),
      config_(std::move(config)),
      async_state_(std::make_shared<RuntimeAsyncState>()) {
  validate_config();
  register_scenario_bridge_runtime(pod_name_, config_, this);
  if (config_.is_simulated()) {
    resource_scheduler_.configure(make_resource_scheduler_config(config_.simulated.resource));
  }
}

HybridPodRuntime::~HybridPodRuntime() {
  begin_shutdown();
  unregister_scenario_bridge_runtime(pod_name_, this);
  std::size_t pending_downstream_size = 0;
  {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    pending_downstream_size = pending_downstream_.size();
  }
  (void)pending_downstream_size;
  HYBRISIM_DEBUG_LOG(
      logger, "销毁HybridPodRuntime开始: pod={} active_tasks={} pending_downstream={}", pod_name_,
      async_state_->active_tasks.load(std::memory_order_relaxed), pending_downstream_size);
  wait_for_active_tasks_zero();
  {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    drop_all_owned_payloads_locked();
    async_state_->request_tokens.clear();
  }
  HYBRISIM_DEBUG_LOG(logger, "销毁HybridPodRuntime完成: pod={} active_tasks={}", pod_name_,
                     async_state_->active_tasks.load(std::memory_order_relaxed));
}

void HybridPodRuntime::begin_shutdown() {
  async_state_->stopping.store(true, std::memory_order_release);
  std::vector<std::uint64_t> tokens;
  {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    tokens.assign(async_state_->request_tokens.begin(), async_state_->request_tokens.end());
  }
  for (const auto token : tokens) {
    (void)cancel_scenario_bridge_execute(token, bridge::Cancel{1, "runtime shutting down"});
  }
}

void HybridPodRuntime::update_pods(std::int32_t pod_count, const double* pod_ips,
                                   std::int32_t array_size) {
  HYBRISIM_SAFE_CHECK_CONFIG(pod_count >= 0 && array_size >= 0,
                             "HybridPodRuntime: pod count and array size must be non-negative");
  HYBRISIM_SAFE_CHECK_CONFIG(pod_count <= array_size,
                             "HybridPodRuntime: pod count exceeds the supplied IP array");
  HYBRISIM_SAFE_CHECK_CONFIG(pod_count == 0 || pod_ips != nullptr,
                             "HybridPodRuntime: pod IP array is null");
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  if (config_.is_simulated()) {
    HYBRISIM_SAFE_CHECK_CONFIG(
        resource_scheduler_.job_count() == 0 && resource_job_outputs_.empty() &&
            pending_downstream_.empty(),
        "HybridPodRuntime: cannot replace simulated pods while requests are active");
    resource_scheduler_.reset(static_cast<std::size_t>(pod_count));
  }
  if (pod_count == 0) {
    pod_ips_.clear();
  } else {
    pod_ips_.assign(pod_ips, pod_ips + pod_count);
  }
}

bool HybridPodRuntime::enqueue_bridge_intercept(std::uint64_t correlation_id,
                                                bridge::InterceptRequest request) {
  if (config_.is_simulated() || correlation_id == 0 ||
      async_state_->stopping.load(std::memory_order_acquire)) {
    return false;
  }
  HYBRISIM_SAFE_CHECK_CONFIG(request.logical_replica > 0,
                             "HybridPodRuntime: bridge caller replica must be positive");

  PacketPayload payload;
  payload.body = string_from_bytes(request.body);
  payload.header =
      json_from_bridge_headers(hybrisim::network::HttpHeaderDirection::Request, request.headers);
  payload.method = std::move(request.method);
  payload.path = std::move(request.path);
  const double payload_id = hybrisim::runtime::register_packet_payload(payload);
  const double request_id = hybrisim::next_request_uuid();
  const double pod_ip = pod_ip_or_panic(static_cast<std::int32_t>(request.logical_replica));
  const auto received_at = request.preserve_arrival_spacing
                               ? (request.received_at == std::chrono::steady_clock::time_point{}
                                      ? std::chrono::steady_clock::now()
                                      : request.received_at)
                               : std::chrono::steady_clock::time_point{};
  const auto packet = hybrisim::NetPackageRecord::init(
      pod_ip, 0.0, 0, 0, 0,
      static_cast<double>(payload.wire_size_bytes(static_cast<std::size_t>(
          hybrisim::runtime::sim_runtime_config().packet_fixed_overhead_bytes))),
      0.0, request_id, payload_id);

  {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    if (async_state_->stopping.load(std::memory_order_acquire) ||
        bridge_intercept_requests_.contains(correlation_id)) {
      hybrisim::runtime::drop_packet_payload(packet);
      return false;
    }
    pending_bridge_intercepts_.emplace(request_id, correlation_id);
    bridge_intercept_requests_.emplace(correlation_id, request_id);
  }
  trace_request("intercept_received", pod_name_, request_id, &payload, 0, correlation_id);
  if (!async_state_->real_ready_queue.push(
          ReadyPacketSlot{packet, request.target_service, false, received_at})) {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    pending_bridge_intercepts_.erase(request_id);
    bridge_intercept_requests_.erase(correlation_id);
    hybrisim::runtime::drop_packet_payload(packet);
    return false;
  }
  return true;
}

void HybridPodRuntime::cancel_bridge_intercept(std::uint64_t correlation_id) noexcept {
  try {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    const auto found = bridge_intercept_requests_.find(correlation_id);
    if (found == bridge_intercept_requests_.end()) return;
    const double request_id = found->second;
    bridge_intercept_requests_.erase(found);
    pending_bridge_intercepts_.erase(request_id);
    cancelled_bridge_requests_.insert(request_id);
    cancelled_bridge_request_order_.push_back(request_id);
    while (cancelled_bridge_request_order_.size() > 65536) {
      cancelled_bridge_requests_.erase(cancelled_bridge_request_order_.front());
      cancelled_bridge_request_order_.pop_front();
    }
  } catch (...) {
  }
}

std::int32_t HybridPodRuntime::submit_incoming(const hybrisim::NetPackageRecord& packet,
                                               SubmitKind* kind_out, double current_time) {
  if (async_state_->stopping.load(std::memory_order_acquire)) {
    hybrisim::runtime::drop_packet_payload(packet);
    *kind_out = SubmitKind::None;
    return 0;
  }

  std::uint64_t bridge_correlation = 0;
  bool cancelled_bridge_response = false;
  {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    const auto pending = pending_bridge_intercepts_.find(packet.request_id);
    if (pending != pending_bridge_intercepts_.end()) {
      bridge_correlation = pending->second;
      bridge_intercept_requests_.erase(bridge_correlation);
      pending_bridge_intercepts_.erase(pending);
    } else if (cancelled_bridge_requests_.erase(packet.request_id) != 0) {
      cancelled_bridge_response = true;
    }
  }
  if (cancelled_bridge_response) {
    hybrisim::runtime::drop_packet_payload(packet);
    *kind_out = SubmitKind::None;
    return 0;
  }
  if (bridge_correlation != 0) {
    const auto payload = hybrisim::runtime::get_packet_payload_or_panic(packet.payload_id);
    trace_request("intercept_completed", pod_name_, packet.request_id, payload.get(), 0,
                  bridge_correlation, current_time);
    bridge::CompleteIntercept response;
    response.status_code = static_cast<std::uint32_t>(std::max(0, payload->status_code));
    response.headers =
        bridge_headers_from_json(hybrisim::network::HttpHeaderDirection::Response, payload->header);
    response.body = bytes_from_string(payload->body);
    hybrisim::runtime::drop_packet_payload(packet);
    (void)complete_scenario_bridge_intercept(bridge_correlation, std::move(response));
    *kind_out = SubmitKind::BridgeInterceptResponse;
    return 0;
  }

  PendingDownstreamContext pending_ctx{};
  SubmitKind kind;
  std::int32_t pod_index = 0;
  double pod_ip = 0.0;
  {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    expire_pending_downstream_locked(current_time);
    prune_expired_downstream_tombstones_locked(current_time);
    auto it = pending_downstream_.find(packet.request_id);
    if (it != pending_downstream_.end()) {
      pending_ctx = it->second;
      pending_downstream_.erase(it);
      kind = SubmitKind::DownstreamResponse;
    } else if (expired_downstream_tombstones_.contains(packet.request_id)) {
      trace_packet("late_response_discarded", pod_name_, packet.request_id,
                   packet.payload_id, 0, current_time);
      expired_downstream_tombstones_.erase(packet.request_id);
      kind = SubmitKind::None;
    } else {
      kind = SubmitKind::UpstreamRequest;
      trace_packet("upstream_received", pod_name_, packet.request_id,
                   packet.payload_id, 0, current_time);
      // 上游请求：一次性完成 pod 选择、IP 读取
      pod_index = hybrisim::tools::pod_group_select_pod_for_key(
          pod_name_.c_str(), static_cast<std::uint64_t>(packet.request_id));
      HYBRISIM_SAFE_CHECK_CONFIG(
          pod_index > 0 && static_cast<std::size_t>(pod_index) <= pod_ips_.size(),
          "HybridPodRuntime: pod selection returned an unavailable replica");
      pod_ip = pod_ips_[static_cast<std::size_t>(pod_index - 1)];
    }
    if (kind != SubmitKind::None) {
      async_state_->active_tasks.fetch_add(1, std::memory_order_relaxed);
    }
  }

  if (kind == SubmitKind::None) {
    hybrisim::runtime::drop_packet_payload(packet);
    *kind_out = SubmitKind::None;
    return 0;
  }

  if (config_.is_simulated()) {
    std::int32_t operation_index = pending_ctx.operation_index;
    if (kind == SubmitKind::UpstreamRequest && !config_.simulated.operations.empty()) {
      const auto input_payload = hybrisim::runtime::get_packet_payload_or_panic(packet.payload_id);
      operation_index = static_cast<std::int32_t>(
          config_.simulated.select_operation_index(input_payload->method, input_payload->path));
      HYBRISIM_DEBUG_LOG(
          logger, "模拟Pod operation匹配: pod={} operation={} method={} path={} request_id={}",
          pod_name_, config_.simulated.operations[static_cast<std::size_t>(operation_index)].name,
          input_payload->method, input_payload->path, packet.request_id);
    }
    const auto* operation =
        operation_index >= 0
            ? &config_.simulated.operations[static_cast<std::size_t>(operation_index)]
            : nullptr;
    const hybrisim::policy::SimulatedPerformanceConfig& performance =
        operation != nullptr && operation->performance.has_value() ? *operation->performance
                                                                   : config_.simulated.performance;
    const auto logical_key = static_cast<std::uint64_t>(packet.request_id);
    const std::size_t stage_index =
        kind == SubmitKind::DownstreamResponse
            ? static_cast<std::size_t>(std::max(0, pending_ctx.next_downstream_index))
            : 0;
    const double service_demand_core_s =
        kind == SubmitKind::DownstreamResponse
            ? 0.0
            : performance.service_demand.sample_for_key(
                  logical_key, stage_purpose(kServiceDemandPurpose, operation_index, stage_index));
    const double intrinsic_delay_s =
        kind == SubmitKind::DownstreamResponse
            ? 0.0
            : performance.intrinsic_delay.sample_for_key(
                  logical_key, stage_purpose(kIntrinsicDelayPurpose, operation_index, stage_index));
    const std::size_t resource_pod_index = static_cast<std::size_t>(
        kind == SubmitKind::UpstreamRequest ? pod_index : pending_ctx.pod_index);
    std::uint64_t resource_job_id = 0;
    {
      std::lock_guard<std::mutex> resource_lock(async_state_->mutex);
      resource_job_id = submit_resource_job_locked(resource_pod_index, service_demand_core_s,
                                                   intrinsic_delay_s, current_time);
    }

    *kind_out = kind;
    auto& pool = GlobalThreadPool::runtime_instance();
    if (!pool.enqueue([this, packet, pending_ctx, kind, pod_index, pod_ip, operation_index,
                       resource_job_id]() mutable {
          mark_task_started();
          struct TaskGuard {
            HybridPodRuntime* runtime;
            ~TaskGuard() { runtime->complete_running_task(); }
          } guard{this};
          try {
            if (kind == SubmitKind::DownstreamResponse) {
              handle_downstream_response_simulated(packet, std::move(pending_ctx), resource_job_id);
            } else {
              handle_upstream_request_simulated(packet, pod_index, pod_ip, operation_index,
                                                resource_job_id);
            }
          } catch (const std::exception& ex) {
            logger.critical("处理模拟Pod异常: pod={} pkg_id={} error={}", pod_name_, packet.pkg_id,
                            ex.what());
            panic("HybridPodRuntime: simulated processing failed");
          }
        })) {
      cancel_queued_task();
      if (resource_job_id != 0) cancel_resource_job(resource_job_id, current_time);
      hybrisim::runtime::remove_packet_json(packet.payload_id);
      if (kind == SubmitKind::DownstreamResponse) {
        hybrisim::runtime::remove_packet_json(pending_ctx.upstream_payload_id);
      }
      *kind_out = SubmitKind::None;
      return 0;
    }
    return kind == SubmitKind::UpstreamRequest ? pod_index : 0;
  }

  HYBRISIM_SAFE_CHECK_INVARIANT(
      kind == SubmitKind::UpstreamRequest,
      "HybridPodRuntime: real mode cannot own simulated downstream context");
  *kind_out = kind;
  submit_real_upstream_async(packet, pod_index, pod_ip);
  return pod_index;
}

bool HybridPodRuntime::pop_ready(ReadyPacketSlot* out) {
  if (!config_.is_simulated()) {
    for (;;) {
      std::optional<ReadyPacketSlot> slot;
      {
        std::lock_guard<std::mutex> lock(async_state_->mutex);
        if (!delayed_bridge_ingress_.empty()) {
          auto first = delayed_bridge_ingress_.begin();
          slot = std::move(first->second);
          delayed_bridge_ingress_.erase(first);
        } else if (!pending_bridge_ingress_.empty()) {
          auto first = pending_bridge_ingress_.begin();
          slot = std::move(first->second);
          pending_bridge_ingress_.erase(first);
        }
      }
      if (!slot.has_value()) slot = async_state_->real_ready_queue.popFront();
      if (!slot.has_value()) return false;
      bool cancelled = false;
      {
        std::lock_guard<std::mutex> lock(async_state_->mutex);
        cancelled = cancelled_bridge_requests_.erase(slot->record.request_id) != 0;
      }
      if (cancelled) {
        hybrisim::runtime::drop_packet_payload(slot->record);
        continue;
      }
      *out = std::move(*slot);
      return true;
    }
  }
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  auto slot_opt = async_state_->ready_queue.popFront();
  if (!slot_opt.has_value()) return false;
  *out = std::move(*slot_opt);
  return true;
}

std::size_t HybridPodRuntime::begin_pop_ready_batch(std::size_t max_count, double current_time) {
  if (!config_.is_simulated()) {
    for (std::size_t index = ready_batch_next_; index < ready_batch_.size(); ++index) {
      hybrisim::runtime::drop_packet_payload(ready_batch_[index].record);
    }
    ready_batch_.clear();
    ready_batch_next_ = 0;
    if (max_count == 0) return 0;
    // This runs at the 10 kHz Modelica tick rate for every real PodGroup. Keep
    // the overwhelmingly common empty path atomic-only so Bridge completion
    // producers do not contend on the runtime state mutex.
    if (pending_bridge_ingress_.empty() && delayed_bridge_ingress_.empty() &&
        async_state_->real_ready_queue.size() == 0) {
      return 0;
    }

    std::lock_guard<std::mutex> lock(async_state_->mutex);
    constexpr double kReleaseEpsilon = 1e-12;
    const auto append_if_active = [this](ReadyPacketSlot slot) {
      if (cancelled_bridge_requests_.erase(slot.record.request_id) != 0) {
        hybrisim::runtime::drop_packet_payload(slot.record);
        return;
      }
      ready_batch_.push_back(std::move(slot));
    };

    while (ready_batch_.size() < max_count && !delayed_bridge_ingress_.empty() &&
           delayed_bridge_ingress_.begin()->first.first <= current_time + kReleaseEpsilon) {
      auto first = delayed_bridge_ingress_.begin();
      auto slot = std::move(first->second);
      delayed_bridge_ingress_.erase(first);
      append_if_active(std::move(slot));
    }

    std::size_t scanned = 0;
    while (ready_batch_.size() < max_count && scanned < max_count) {
      auto slot = async_state_->real_ready_queue.popFront();
      if (!slot.has_value()) break;
      ++scanned;
      if (cancelled_bridge_requests_.erase(slot->record.request_id) != 0) {
        hybrisim::runtime::drop_packet_payload(slot->record);
        continue;
      }

      if (slot->bridge_received_at == std::chrono::steady_clock::time_point{}) {
        ready_batch_.push_back(std::move(*slot));
        continue;
      }
      pending_bridge_ingress_.emplace(
          std::make_pair(slot->bridge_received_at, bridge_ingress_sequence_++),
          std::move(*slot));
    }

    // Pace one bounded arrival cohort at a time. A cohort is anchored at the
    // model time at which MWorks observes it; only relative receive intervals
    // inside that cohort are preserved. Keeping one wall/model anchor for an
    // entire busy period is incorrect: even a small realtime-solver lag then
    // becomes artificial queueing that grows for as long as traffic remains
    // continuous. Requests received while a cohort is active stay in the
    // ordered pending map and form the next independently anchored cohort.
    if (delayed_bridge_ingress_.empty() && !pending_bridge_ingress_.empty()) {
      const auto cohort_wall_anchor = pending_bridge_ingress_.begin()->first.first;
      std::size_t scheduled = 0;
      while (scheduled < max_count && !pending_bridge_ingress_.empty()) {
        auto first = pending_bridge_ingress_.begin();
        auto slot = std::move(first->second);
        const auto received_at = first->first.first;
        pending_bridge_ingress_.erase(first);
        ++scheduled;

        const double arrival_offset_s = std::max(
            0.0,
            std::chrono::duration<double>(received_at - cohort_wall_anchor).count());
        const double release_at = current_time + arrival_offset_s;
        if (release_at <= current_time + kReleaseEpsilon &&
            ready_batch_.size() < max_count) {
          append_if_active(std::move(slot));
        } else {
          delayed_bridge_ingress_.emplace(
              std::make_pair(release_at, bridge_ingress_sequence_++), std::move(slot));
        }
      }
    }
    return ready_batch_.size();
  }
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  if (config_.is_simulated()) {
    resource_scheduler_.advance(current_time);
    drain_resource_completions_locked();
  }
  expire_pending_downstream_locked(current_time);
  prune_expired_downstream_tombstones_locked(current_time);
  release_due_ready_locked(current_time);
  for (std::size_t index = ready_batch_next_; index < ready_batch_.size(); ++index) {
    if (ready_batch_[index].owns_simulated_downstream_context) {
      const auto pending = pending_downstream_.find(ready_batch_[index].record.request_id);
      HYBRISIM_SAFE_CHECK_INVARIANT(
          pending != pending_downstream_.end(),
          "HybridPodRuntime: abandoned simulated downstream output has no pending context");
      hybrisim::runtime::remove_packet_json(pending->second.upstream_payload_id);
      pending_downstream_.erase(pending);
    }
    hybrisim::runtime::drop_packet_payload(ready_batch_[index].record);
  }
  ready_batch_.clear();
  ready_batch_next_ = 0;
  if (max_count == 0) return 0;
  return async_state_->ready_queue.pop_batch(&ready_batch_, max_count);
}

bool HybridPodRuntime::take_ready_batch_item(std::size_t zero_based_index, ReadyPacketSlot* out,
                                             double current_time) {
  if (out == nullptr) return false;
  if (!config_.is_simulated()) {
    if (zero_based_index != ready_batch_next_ || zero_based_index >= ready_batch_.size()) {
      return false;
    }
    *out = std::move(ready_batch_[zero_based_index]);
    ++ready_batch_next_;
    if (ready_batch_next_ == ready_batch_.size()) {
      ready_batch_.clear();
      ready_batch_next_ = 0;
    }
    return true;
  }
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  if (zero_based_index != ready_batch_next_ || zero_based_index >= ready_batch_.size()) {
    return false;
  }
  *out = std::move(ready_batch_[zero_based_index]);
  if (out->owns_simulated_downstream_context) {
    HYBRISIM_SAFE_CHECK_INVARIANT(
        !out->to_service_name.empty(),
        "HybridPodRuntime: simulated downstream output has no target service");
    start_downstream_timeout_locked(out->record.request_id, current_time);
  }
  ++ready_batch_next_;
  if (ready_batch_next_ == ready_batch_.size()) {
    ready_batch_.clear();
    ready_batch_next_ = 0;
  }
  return true;
}

std::int32_t HybridPodRuntime::ready_queue_size() const {
  if (!config_.is_simulated()) {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    return static_cast<std::int32_t>(async_state_->real_ready_queue.size() +
                                     pending_bridge_ingress_.size() +
                                     delayed_bridge_ingress_.size());
  }
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  return static_cast<std::int32_t>(async_state_->ready_queue.size() + delayed_ready_.size());
}

std::int32_t HybridPodRuntime::ready_queue_drop_count() const {
  if (!config_.is_simulated()) {
    return async_state_->real_ready_queue.dropCount();
  }
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  return async_state_->ready_queue.dropCount();
}

std::int32_t HybridPodRuntime::inflight_count() const { return get_diagnostics().inflight_count; }

void HybridPodRuntime::validate_config() const {
  HYBRISIM_SAFE_CHECK_CONFIG(!pod_name_.empty() && !config_.service_name.empty(),
                             "HybridPodRuntime: PodGroup and service names must not be empty");
  HYBRISIM_SAFE_CHECK_CONFIG(config_.initial_count > 0,
                             "HybridPodRuntime: initial_count must be positive");
  if (config_.is_simulated()) {
    // ── 模拟模式校验 ──
    HYBRISIM_SAFE_CHECK_CONFIG(config_.simulated.response_pool.handle >= 0,
                               "HybridPodRuntime: simulated response_pool handle invalid");

    // 若有下游，验证每个下游的 pool
    if (config_.has_downstream()) {
      for (const auto& ds : config_.simulated.downstreams) {
        if (!ds.forward_input) {
          HYBRISIM_SAFE_CHECK_CONFIG(
              ds.pool.handle >= 0, "HybridPodRuntime: simulated downstreams[].pool handle invalid");
        }
      }
    }

    HYBRISIM_SAFE_CHECK_CONFIG(config_.simulated.resource.capacity_cores > 0.0,
                               "HybridPodRuntime: simulated resource capacity must be positive");
    HYBRISIM_SAFE_CHECK_CONFIG(
        config_.simulated.resource.max_cores_per_request > 0.0,
        "HybridPodRuntime: simulated per-request core limit must be positive");
    for (const auto& operation : config_.simulated.operations) {
      if (!operation.passthrough_response) {
        HYBRISIM_SAFE_CHECK_CONFIG(operation.response_pool.handle >= 0,
                                   "HybridPodRuntime: operation response_pool handle invalid");
      }
      for (const auto& downstream : operation.downstreams) {
        if (!downstream.forward_input) {
          HYBRISIM_SAFE_CHECK_CONFIG(downstream.pool.handle >= 0,
                                     "HybridPodRuntime: operation downstream pool handle invalid");
        }
      }
      if (operation.performance.has_value()) {
        HYBRISIM_SAFE_CHECK_CONFIG(
            operation.performance->service_demand.min >= 0.0,
            "HybridPodRuntime: operation service demand must be non-negative");
        HYBRISIM_SAFE_CHECK_CONFIG(
            operation.performance->intrinsic_delay.min >= 0.0,
            "HybridPodRuntime: operation intrinsic delay must be non-negative");
      }
    }
  } else {
    HYBRISIM_SAFE_CHECK_CONFIG(!config_.real.port_name.empty(),
                               "HybridPodRuntime: bridge port name must not be empty");
    HYBRISIM_SAFE_CHECK_CONFIG(config_.real.request_timeout_s > 0.0,
                               "HybridPodRuntime: request_timeout_s must be positive");
  }
}

double HybridPodRuntime::pod_ip_or_panic(std::int32_t pod_index) const {
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  HYBRISIM_SAFE_CHECK_CONFIG(
      pod_index > 0 && static_cast<std::size_t>(pod_index) <= pod_ips_.size(),
      "HybridPodRuntime: requested pod index is unavailable");
  return pod_ips_[static_cast<std::size_t>(pod_index - 1)];
}

void HybridPodRuntime::start_downstream_timeout_locked(double request_id, double current_time) {
  HYBRISIM_SAFE_CHECK_CONFIG(std::isfinite(current_time),
                             "HybridPodRuntime: downstream emission time must be finite");
  const auto pending = pending_downstream_.find(request_id);
  HYBRISIM_SAFE_CHECK_INVARIANT(pending != pending_downstream_.end(),
                                "HybridPodRuntime: downstream output has no pending context");
  pending->second.expiry_time = current_time + config_.simulated.downstream_timeout_s;
  trace_request("downstream_emitted", pod_name_, request_id, nullptr,
                pending->second.upstream_request.request_id, 0, current_time);
  pending_downstream_expiry_.push(PendingDownstreamExpiry{pending->second.expiry_time, request_id});
}

bool HybridPodRuntime::enqueue_ready_or_drop(const hybrisim::NetPackageRecord& packet,
                                             const std::string& to_service_name) {
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  const bool pushed = async_state_->ready_queue.push(ReadyPacketSlot{packet, to_service_name});
  if (!pushed) {
    hybrisim::runtime::drop_packet_payload(packet);
    const auto drop_count = static_cast<std::uint64_t>(async_state_->ready_queue.dropCount());
    if (hybrisim::util::should_log_sample(drop_count)) {
      HYBRISIM_WARN_LOG(logger, "ready队列已满，丢弃包: count={} pod={} pkg_id={} to_service={}",
                        drop_count, pod_name_, packet.pkg_id, to_service_name);
    }
  }
  return pushed;
}

void HybridPodRuntime::enqueue_ready_at(const hybrisim::NetPackageRecord& packet,
                                        const std::string& to_service_name, double ready_at) {
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  enqueue_ready_at_locked(ReadyPacketSlot{packet, to_service_name}, ready_at);
}

void HybridPodRuntime::enqueue_ready_at_locked(ReadyPacketSlot slot, double ready_at) {
  if (!slot.to_service_name.empty() &&
      expired_downstream_tombstones_.contains(slot.record.request_id)) {
    hybrisim::runtime::drop_packet_payload(slot.record);
    return;
  }
  delayed_ready_.emplace(std::make_pair(ready_at, delayed_sequence_++), std::move(slot));
}

std::uint64_t HybridPodRuntime::submit_resource_job_locked(std::size_t one_based_pod_index,
                                                           double service_demand_core_s,
                                                           double intrinsic_delay_s,
                                                           double current_time) {
  const std::uint64_t job_id = next_resource_job_id_++;
  const auto [it, inserted] = resource_job_outputs_.emplace(
      job_id, ResourceJobOutputState{std::nullopt, false, 0.0, one_based_pod_index});
  HYBRISIM_SAFE_CHECK_INVARIANT(inserted, "HybridPodRuntime: duplicate simulated resource job id");
  (void)it;
  resource_scheduler_.submit(job_id, one_based_pod_index, service_demand_core_s, intrinsic_delay_s,
                             current_time);
  drain_resource_completions_locked();
  return job_id;
}

void HybridPodRuntime::drain_resource_completions_locked() {
  for (const SimulatedResourceCompletion& completion : resource_scheduler_.completions()) {
    const auto it = resource_job_outputs_.find(completion.job_id);
    HYBRISIM_SAFE_CHECK_INVARIANT(it != resource_job_outputs_.end(),
                                  "HybridPodRuntime: completed resource job has no output state");
    ResourceJobOutputState& state = it->second;
    state.resource_completed = true;
    state.resource_completed_at = completion.completed_at;
    if (state.output.has_value()) {
      enqueue_ready_at_locked(std::move(*state.output), state.resource_completed_at);
      resource_job_outputs_.erase(it);
    }
  }
  resource_scheduler_.clear_completions();
}

void HybridPodRuntime::publish_simulated_output(std::uint64_t resource_job_id,
                                                ReadyPacketSlot output) {
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  const auto it = resource_job_outputs_.find(resource_job_id);
  HYBRISIM_SAFE_CHECK_INVARIANT(it != resource_job_outputs_.end(),
                                "HybridPodRuntime: simulated resource job output state missing");
  const auto expired = expired_downstream_tombstones_.find(output.record.request_id);
  if (!output.to_service_name.empty() && expired != expired_downstream_tombstones_.end()) {
    hybrisim::runtime::drop_packet_payload(output.record);
    resource_scheduler_.cancel(resource_job_id, it->second.one_based_pod_index);
    resource_job_outputs_.erase(it);
    return;
  }
  ResourceJobOutputState& state = it->second;
  HYBRISIM_SAFE_CHECK_INVARIANT(!state.output.has_value(),
                                "HybridPodRuntime: simulated resource job output published twice");
  if (state.resource_completed) {
    enqueue_ready_at_locked(std::move(output), state.resource_completed_at);
    resource_job_outputs_.erase(it);
  } else {
    state.output = std::move(output);
  }
}

void HybridPodRuntime::cancel_resource_job(std::uint64_t resource_job_id, double current_time) {
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  const auto it = resource_job_outputs_.find(resource_job_id);
  if (it == resource_job_outputs_.end()) return;
  resource_scheduler_.cancel(resource_job_id, it->second.one_based_pod_index, current_time);
  drain_resource_completions_locked();
  resource_job_outputs_.erase(resource_job_id);
}

void HybridPodRuntime::release_due_ready_locked(double current_time) {
  while (!delayed_ready_.empty() && delayed_ready_.begin()->first.first <= current_time) {
    auto node = delayed_ready_.extract(delayed_ready_.begin());
    ReadyPacketSlot slot = std::move(node.mapped());
    const auto dropped_record = slot.record;
    const bool dropped_downstream = !slot.to_service_name.empty();
    if (!async_state_->ready_queue.push(std::move(slot))) {
      hybrisim::runtime::drop_packet_payload(dropped_record);
      if (dropped_downstream) {
        const auto pending = pending_downstream_.find(dropped_record.request_id);
        if (pending != pending_downstream_.end()) {
          hybrisim::runtime::remove_packet_json(pending->second.upstream_payload_id);
          pending_downstream_.erase(pending);
        }
      }
      const auto drop_count = static_cast<std::uint64_t>(async_state_->ready_queue.dropCount());
      if (hybrisim::util::should_log_sample(drop_count)) {
        HYBRISIM_WARN_LOG(logger, "ready队列已满，丢弃到期模拟包: count={} pod={} current_time={}",
                          drop_count, pod_name_, current_time);
      }
    }
  }
}

void HybridPodRuntime::expire_pending_downstream_locked(double current_time) {
  while (!pending_downstream_expiry_.empty() &&
         pending_downstream_expiry_.top().expiry_time <= current_time) {
    const PendingDownstreamExpiry expiry = pending_downstream_expiry_.top();
    pending_downstream_expiry_.pop();

    const auto it = pending_downstream_.find(expiry.request_id);
    if (it == pending_downstream_.end() || it->second.expiry_time != expiry.expiry_time) {
      continue;
    }

    PendingDownstreamContext context = std::move(it->second);
    pending_downstream_.erase(it);
    const double tombstone_ttl = std::max(60.0, config_.simulated.downstream_timeout_s * 4.0);
    expired_downstream_tombstones_[expiry.request_id] =
        ExpiredDownstreamTombstone{current_time, current_time + tombstone_ttl};

    // If the child request is still owned by this runtime, cancel and release
    // it. Once it has left the runtime, the network/downstream is its owner and
    // the tombstone below consumes the eventual late response.
    (void)cancel_owned_output_locked(expiry.request_id, current_time);
    trace_packet("downstream_timeout", pod_name_, context.upstream_request.request_id,
                 context.upstream_payload_id, expiry.request_id, current_time);
    hybrisim::runtime::remove_packet_json(context.upstream_payload_id);

    PacketPayload timeout_payload;
    timeout_payload.status_code = 504;
    timeout_payload.body = R"({"error":"simulated downstream timeout"})";
    const auto& upstream = context.upstream_request;
    const double timeout_payload_id =
        hybrisim::derive_packet_uuid(upstream.request_id, pod_name_, kTimeoutPurpose);
    hybrisim::runtime::register_packet_payload_or_panic(
        timeout_payload_id, std::make_shared<const PacketPayload>(timeout_payload));
    const double wire_size =
        static_cast<double>(timeout_payload.wire_size_bytes(static_cast<std::size_t>(
            hybrisim::runtime::sim_runtime_config().packet_fixed_overhead_bytes)));
    const auto response = hybrisim::NetPackageRecord::init(
        context.pod_ip, upstream.ip_from, upstream.port_to, upstream.port_from, upstream.pkg_id,
        wire_size, upstream.timestamp, upstream.request_id, timeout_payload_id);
    if (!async_state_->ready_queue.push(ReadyPacketSlot{response, ""})) {
      hybrisim::runtime::drop_packet_payload(response);
    }

    HYBRISIM_WARN_LOG(
        logger,
        "模拟下游请求超时: pod={} downstream_request_id={} upstream_request_id={} model_time={}",
        pod_name_, expiry.request_id, upstream.request_id, current_time);
  }
}

bool HybridPodRuntime::cancel_owned_output_locked(double request_id, double current_time) {
  auto ready = async_state_->ready_queue.removeFirstIf(
      [request_id](const ReadyPacketSlot& slot) { return slot.record.request_id == request_id; });
  if (ready.has_value()) {
    hybrisim::runtime::drop_packet_payload(ready->record);
    return true;
  }

  for (auto it = delayed_ready_.begin(); it != delayed_ready_.end(); ++it) {
    if (it->second.record.request_id != request_id) continue;
    hybrisim::runtime::drop_packet_payload(it->second.record);
    delayed_ready_.erase(it);
    return true;
  }

  for (auto it = resource_job_outputs_.begin(); it != resource_job_outputs_.end(); ++it) {
    if (!it->second.output.has_value() || it->second.output->record.request_id != request_id) {
      continue;
    }
    hybrisim::runtime::drop_packet_payload(it->second.output->record);
    resource_scheduler_.cancel(it->first, it->second.one_based_pod_index, current_time);
    resource_job_outputs_.erase(it);
    return true;
  }
  return false;
}

void HybridPodRuntime::prune_expired_downstream_tombstones_locked(double current_time) {
  for (auto it = expired_downstream_tombstones_.begin();
       it != expired_downstream_tombstones_.end();) {
    if (it->second.expires_at <= current_time) {
      it = expired_downstream_tombstones_.erase(it);
    } else {
      ++it;
    }
  }
}

void HybridPodRuntime::drop_all_owned_payloads_locked() {
  while (auto slot = async_state_->ready_queue.popFront()) {
    hybrisim::runtime::drop_packet_payload(slot->record);
  }
  while (auto slot = async_state_->real_ready_queue.popFront()) {
    hybrisim::runtime::drop_packet_payload(slot->record);
  }
  for (auto& [key, slot] : pending_bridge_ingress_) {
    (void)key;
    hybrisim::runtime::drop_packet_payload(slot.record);
  }
  pending_bridge_ingress_.clear();
  for (auto& [key, slot] : delayed_bridge_ingress_) {
    (void)key;
    hybrisim::runtime::drop_packet_payload(slot.record);
  }
  delayed_bridge_ingress_.clear();
  bridge_ingress_sequence_ = 0;
  for (auto& [key, slot] : delayed_ready_) {
    (void)key;
    hybrisim::runtime::drop_packet_payload(slot.record);
  }
  delayed_ready_.clear();
  for (std::size_t i = ready_batch_next_; i < ready_batch_.size(); ++i) {
    hybrisim::runtime::drop_packet_payload(ready_batch_[i].record);
  }
  ready_batch_.clear();
  ready_batch_next_ = 0;
  for (auto& [job_id, state] : resource_job_outputs_) {
    (void)job_id;
    if (state.output.has_value()) {
      hybrisim::runtime::drop_packet_payload(state.output->record);
    }
  }
  resource_job_outputs_.clear();
  for (const auto& [request_id, context] : pending_downstream_) {
    (void)request_id;
    hybrisim::runtime::remove_packet_json(context.upstream_payload_id);
  }
  pending_downstream_.clear();
  pending_downstream_expiry_ = {};
  expired_downstream_tombstones_.clear();
  pending_bridge_intercepts_.clear();
  bridge_intercept_requests_.clear();
  cancelled_bridge_requests_.clear();
  cancelled_bridge_request_order_.clear();
}

bool HybridPodRuntime::cancel_ready_request(double request_id) {
  std::lock_guard<std::mutex> lock(async_state_->mutex);
  auto removed = async_state_->ready_queue.removeFirstIf(
      [request_id](const ReadyPacketSlot& slot) { return slot.record.request_id == request_id; });
  if (!removed.has_value()) return false;
  hybrisim::runtime::drop_packet_payload(removed->record);
  return true;
}

void HybridPodRuntime::mark_task_started() {
  async_state_->running_tasks.fetch_add(1, std::memory_order_relaxed);
}

void HybridPodRuntime::complete_running_task() {
  async_state_->running_tasks.fetch_sub(1, std::memory_order_relaxed);
  if (async_state_->active_tasks.fetch_sub(1, std::memory_order_acq_rel) == 1) {
    std::lock_guard<std::mutex> lock(async_state_->drain_mutex);
    async_state_->drain_cv.notify_all();
  }
}

void HybridPodRuntime::cancel_queued_task() {
  if (async_state_->active_tasks.fetch_sub(1, std::memory_order_acq_rel) == 1) {
    std::lock_guard<std::mutex> lock(async_state_->drain_mutex);
    async_state_->drain_cv.notify_all();
  }
}

void HybridPodRuntime::wait_for_active_tasks_zero() {
  std::unique_lock<std::mutex> lock(async_state_->drain_mutex);
  async_state_->drain_cv.wait(lock, [state = async_state_]() {
    return state->active_tasks.load(std::memory_order_acquire) == 0;
  });
}

void HybridPodRuntime::submit_real_upstream_async(hybrisim::NetPackageRecord packet,
                                                  std::int32_t pod_index, double pod_ip) {
  const double in_payload_id = packet.payload_id;
  const auto input_payload = hybrisim::runtime::get_packet_payload_or_panic(in_payload_id);

  trace_request("execute_submitted", pod_name_, packet.request_id, input_payload.get());

  bridge::ExecuteRequest request;
  request.simulation_request = static_cast<std::uint64_t>(packet.request_id);
  request.method =
      input_payload->method.empty() ? config_.real.default_method : input_payload->method;
  request.path = input_payload->path;
  request.headers = bridge_headers_from_json(hybrisim::network::HttpHeaderDirection::Request,
                                             input_payload->header);
  request.body = bytes_from_string(input_payload->body);
  request.timeout = std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::duration<double>(config_.real.request_timeout_s));

  auto context = std::make_shared<RealRequestContext>();
  context->packet = packet;
  context->pod_ip = pod_ip;
  context->fixed_overhead_bytes =
      static_cast<std::size_t>(hybrisim::runtime::sim_runtime_config().packet_fixed_overhead_bytes);
  context->pod_name = pod_name_;
  context->service = config_.service_name;
  context->path = request.path;
  context->method = request.method;

  hybrisim::runtime::remove_packet_json(in_payload_id);

  std::uint64_t correlation_id = 0;
  bool submitted = false;
  try {
    submitted = submit_scenario_bridge_execute(
        pod_name_, static_cast<std::uint32_t>(pod_index), std::move(request),
        [state = async_state_, context](bridge::ExecuteResult result) mutable {
          HybridPodRuntime::finish_real_upstream_once(state, context, std::move(result));
        },
        &correlation_id);
  } catch (const std::exception& ex) {
    bridge::ExecuteResult result;
    result.error_code = bridge::ErrorCode::Internal;
    result.error_message = ex.what();
    finish_real_upstream_once(async_state_, context, std::move(result));
    return;
  }
  if (submitted) {
    bool cancel_after_registration = false;
    {
      std::lock_guard<std::mutex> lock(async_state_->mutex);
      if (!context->completed.load(std::memory_order_acquire)) {
        context->token = correlation_id;
        async_state_->request_tokens.insert(correlation_id);
        cancel_after_registration = async_state_->stopping.load(std::memory_order_acquire);
      }
    }
    if (cancel_after_registration) {
      (void)cancel_scenario_bridge_execute(correlation_id,
                                           bridge::Cancel{1, "runtime shutting down"});
    }
    return;
  }

  bridge::ExecuteResult result;
  result.error_code = bridge::ErrorCode::Rejected;
  result.error_message = "bridge request was rejected";
  finish_real_upstream_once(async_state_, context, std::move(result));
}

void HybridPodRuntime::finish_real_upstream_once(const std::shared_ptr<RuntimeAsyncState>& state,
                                                 const std::shared_ptr<RealRequestContext>& context,
                                                 bridge::ExecuteResult result) noexcept {
  if (context->completed.exchange(true, std::memory_order_acq_rel)) return;

  struct ActiveTaskGuard {
    std::shared_ptr<RuntimeAsyncState> state;
    ~ActiveTaskGuard() {
      if (state->active_tasks.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        std::lock_guard<std::mutex> lock(state->drain_mutex);
        state->drain_cv.notify_all();
      }
    }
  } active_guard{state};

  {
    std::lock_guard<std::mutex> lock(state->mutex);
    if (context->token != 0) {
      state->request_tokens.erase(context->token);
    }
    if (state->stopping.load(std::memory_order_acquire)) return;
  }

  try {
    hybrisim::runtime::PacketPayload output_payload;
    if (result.error_code == bridge::ErrorCode::None) {
      output_payload.body = string_from_bytes(result.body);
      output_payload.header = json_from_bridge_headers(
          hybrisim::network::HttpHeaderDirection::Response, result.headers);
      output_payload.status_code = static_cast<int>(result.status_code);
    } else {
      const bool timed_out = result.error_code == bridge::ErrorCode::Timeout;
      const bool rejected = result.error_code == bridge::ErrorCode::Rejected ||
                            result.error_code == bridge::ErrorCode::Cancelled;
      output_payload.status_code = timed_out ? 504 : (rejected ? 503 : 502);
      const char* error = timed_out
                              ? "upstream http timeout"
                              : (rejected ? "upstream http rejected" : "upstream http failure");
      output_payload.body =
          nlohmann::json{{"error", error}, {"detail", result.error_message}}.dump();
      HYBRISIM_WARN_LOG(
          logger,
          "Bridge执行失败: pod={} pkg_id={} service={} path={} method={} status={} error={}",
          context->pod_name, context->packet.pkg_id, context->service, context->path,
          context->method, output_payload.status_code, result.error_message);
    }

    const double output_payload_id = hybrisim::runtime::register_packet_payload(output_payload);
    trace_request("execute_completed", context->pod_name, context->packet.request_id,
                  &output_payload);
    const auto output = hybrisim::NetPackageRecord::init(
        context->pod_ip, context->packet.ip_from, context->packet.port_to,
        context->packet.port_from, context->packet.pkg_id,
        static_cast<double>(output_payload.wire_size_bytes(context->fixed_overhead_bytes)),
        context->packet.timestamp, context->packet.request_id, output_payload_id);

    if (state->stopping.load(std::memory_order_acquire) ||
        !state->real_ready_queue.push(ReadyPacketSlot{output, ""})) {
      hybrisim::runtime::drop_packet_payload(output);
      return;
    }
    HYBRISIM_DEBUG_LOG(logger,
                       "Bridge执行完成: pod={} pkg_id={} status={} queue_wait_ms={} transfer_ms={}",
                       context->pod_name, context->packet.pkg_id, output_payload.status_code,
                       std::chrono::duration<double, std::milli>(result.queue_duration).count(),
                       std::chrono::duration<double, std::milli>(result.transfer_duration).count());
  } catch (const std::exception& ex) {
    HYBRISIM_WARN_LOG(logger, "Bridge执行完成处理异常: pod={} pkg_id={} error={}",
                      context->pod_name, context->packet.pkg_id, ex.what());
  } catch (...) {
    HYBRISIM_WARN_LOG(logger, "Bridge执行完成处理发生未知异常: pod={} pkg_id={}", context->pod_name,
                      context->packet.pkg_id);
  }
}

void HybridPodRuntime::handle_upstream_request_simulated(hybrisim::NetPackageRecord packet,
                                                         std::int32_t pod_index, double pod_ip,
                                                         std::int32_t operation_index,
                                                         std::uint64_t resource_job_id) {
  const double in_payload_id = packet.payload_id;
  hybrisim::runtime::mark_packet_json_used(in_payload_id);

  std::shared_ptr<const hybrisim::runtime::PacketPayload> input_payload;
  const hybrisim::policy::SimulatedConfig::Operation* operation = nullptr;
  if (operation_index >= 0) {
    operation = &config_.simulated.operations[static_cast<std::size_t>(operation_index)];
  }

  const auto& downstreams = operation ? operation->downstreams : config_.simulated.downstreams;
  const auto downstream_mode =
      operation ? operation->downstream_mode : config_.simulated.downstream_mode;
  const auto& response_pool =
      operation ? operation->response_pool : config_.simulated.response_pool;

  if (!downstreams.empty()) {
    const auto logical_key = static_cast<std::uint64_t>(packet.request_id);
    const std::size_t selected_downstream_index =
        select_downstream_index(downstream_mode, downstreams.size(), logical_key,
                                stage_purpose(kDownstreamPurpose, operation_index, 0));
    const auto& first_ds = downstreams[selected_downstream_index];
    const double down_request_id = hybrisim::derive_child_request_uuid(
        packet.request_id, pod_name_,
        stage_purpose(kDownstreamPurpose, operation_index, selected_downstream_index));
    if (first_ds.forward_input && !input_payload) {
      input_payload = hybrisim::runtime::get_packet_payload_or_panic(in_payload_id);
    }
    const auto payload_purpose =
        stage_purpose(kPoolPurpose, operation_index, selected_downstream_index);
    const EmittedPayload emitted =
        first_ds.forward_input ? emit_forward_payload(*input_payload, first_ds, logical_key,
                                                      payload_purpose, pod_name_)
                               : emit_pool_payload(first_ds.pool, first_ds.method, first_ds.path,
                                                   logical_key, payload_purpose, pod_name_);
    const double out_payload_id = emitted.id;

    {
      std::lock_guard<std::mutex> lock(async_state_->mutex);
      const auto [it, inserted] = pending_downstream_.emplace(
          down_request_id,
          PendingDownstreamContext{
              packet, in_payload_id, pod_index, pod_ip, operation_index,
              next_downstream_index(downstream_mode, selected_downstream_index, downstreams.size()),
              std::numeric_limits<double>::infinity()});
      HYBRISIM_SAFE_CHECK_INVARIANT(inserted, "HybridPodRuntime: duplicate downstream request_id");
      (void)it;
    }

    trace_packet("downstream_created", pod_name_, down_request_id, out_payload_id,
                 packet.request_id);

    HYBRISIM_DEBUG_LOG(
        logger, "模拟上游请求(有下游): pod={} in_payload={} down_req={} out_payload={} target={}",
        pod_name_, in_payload_id, down_request_id, out_payload_id, first_ds.service_name);

    const auto out =
        hybrisim::NetPackageRecord::init(pod_ip, 0.0, 0, 0, packet.pkg_id, emitted.wire_size_bytes,
                                         packet.timestamp, down_request_id, out_payload_id);
    publish_simulated_output(resource_job_id, ReadyPacketSlot{out, first_ds.service_name, true});
  } else {
    const auto logical_key = static_cast<std::uint64_t>(packet.request_id);
    const EmittedPayload emitted =
        emit_pool_payload(response_pool, "", "", logical_key,
                          stage_purpose(kResponsePurpose, operation_index, 0), pod_name_);
    const double out_payload_id = emitted.id;
    hybrisim::runtime::remove_packet_json(in_payload_id);
    HYBRISIM_DEBUG_LOG(logger, "模拟上游请求(无下游): pod={} in_payload={} out_payload={}",
                       pod_name_, in_payload_id, out_payload_id);

    const auto out = hybrisim::NetPackageRecord::init(
        pod_ip, packet.ip_from, packet.port_to, packet.port_from, packet.pkg_id,
        emitted.wire_size_bytes, packet.timestamp, packet.request_id, out_payload_id);
    publish_simulated_output(resource_job_id, ReadyPacketSlot{out, ""});
  }
}

void HybridPodRuntime::handle_downstream_response_simulated(hybrisim::NetPackageRecord packet,
                                                            PendingDownstreamContext pending_ctx,
                                                            std::uint64_t resource_job_id) {
  const double in_payload_id = packet.payload_id;
  const double up_request_id = pending_ctx.upstream_request.request_id;
  const double up_payload_id = pending_ctx.upstream_payload_id;

  trace_packet("downstream_response", pod_name_, packet.request_id,
               in_payload_id, up_request_id);

  hybrisim::runtime::mark_packet_json_used(in_payload_id);

  const hybrisim::policy::SimulatedConfig::Operation* operation = nullptr;
  if (pending_ctx.operation_index >= 0) {
    operation =
        &config_.simulated.operations[static_cast<std::size_t>(pending_ctx.operation_index)];
  }
  const auto& downstreams = operation ? operation->downstreams : config_.simulated.downstreams;
  const auto downstream_mode =
      operation ? operation->downstream_mode : config_.simulated.downstream_mode;
  const auto& response_pool =
      operation ? operation->response_pool : config_.simulated.response_pool;
  const bool passthrough_response = operation != nullptr && operation->passthrough_response;

  if (pending_ctx.next_downstream_index < static_cast<std::int32_t>(downstreams.size())) {
    hybrisim::runtime::remove_packet_json(in_payload_id);
    const auto next_idx = pending_ctx.next_downstream_index;
    const auto& next_ds = downstreams[static_cast<std::size_t>(next_idx)];
    const auto logical_key = static_cast<std::uint64_t>(pending_ctx.upstream_request.request_id);
    const double down_request_id = hybrisim::derive_child_request_uuid(
        pending_ctx.upstream_request.request_id, pod_name_,
        stage_purpose(kDownstreamPurpose, pending_ctx.operation_index,
                      static_cast<std::size_t>(next_idx)));
    const auto payload_purpose = stage_purpose(kPoolPurpose, pending_ctx.operation_index,
                                               static_cast<std::size_t>(next_idx));
    const EmittedPayload emitted =
        next_ds.forward_input
            ? emit_forward_payload(hybrisim::runtime::PacketPayload::from_store(up_payload_id),
                                   next_ds, logical_key, payload_purpose, pod_name_)
            : emit_pool_payload(next_ds.pool, next_ds.method, next_ds.path, logical_key,
                                payload_purpose, pod_name_);
    const double out_payload_id = emitted.id;

    // 更新 context 并重新插入
    pending_ctx.next_downstream_index = next_downstream_index(
        downstream_mode, static_cast<std::size_t>(next_idx), downstreams.size());
    pending_ctx.expiry_time = std::numeric_limits<double>::infinity();
    {
      std::lock_guard<std::mutex> lock(async_state_->mutex);
      const auto [it, inserted] = pending_downstream_.emplace(down_request_id, pending_ctx);
      HYBRISIM_SAFE_CHECK_INVARIANT(inserted,
                                    "HybridPodRuntime: duplicate downstream request_id in chain");
      (void)it;
    }

    HYBRISIM_DEBUG_LOG(
        logger, "模拟下游链式调用: pod={} in_payload={} down_req={} next_target={} next_index={}",
        pod_name_, in_payload_id, down_request_id, next_ds.service_name,
        pending_ctx.next_downstream_index);

    const auto out = hybrisim::NetPackageRecord::init(
        pending_ctx.pod_ip, 0.0, 0, 0, pending_ctx.upstream_request.pkg_id, emitted.wire_size_bytes,
        pending_ctx.upstream_request.timestamp, down_request_id, out_payload_id);
    publish_simulated_output(resource_job_id, ReadyPacketSlot{out, next_ds.service_name, true});
  } else {
    const auto logical_key = static_cast<std::uint64_t>(pending_ctx.upstream_request.request_id);
    const EmittedPayload emitted =
        passthrough_response
            ? EmittedPayload{in_payload_id, packet.payload_size}
            : emit_pool_payload(response_pool, "", "", logical_key,
                                stage_purpose(kResponsePurpose, pending_ctx.operation_index, 0),
                                pod_name_);
    const double out_payload_id = emitted.id;
    if (!passthrough_response) {
      hybrisim::runtime::remove_packet_json(in_payload_id);
    }
    hybrisim::runtime::remove_packet_json(up_payload_id);
    HYBRISIM_DEBUG_LOG(logger, "模拟下游响应(最终): pod={} in_payload={} up_req={} out_payload={}",
                       pod_name_, in_payload_id, up_request_id, out_payload_id);

    const auto out = hybrisim::NetPackageRecord::init(
        pending_ctx.pod_ip, pending_ctx.upstream_request.ip_from,
        pending_ctx.upstream_request.port_to, pending_ctx.upstream_request.port_from,
        pending_ctx.upstream_request.pkg_id, emitted.wire_size_bytes,
        pending_ctx.upstream_request.timestamp, up_request_id, out_payload_id);
    publish_simulated_output(resource_job_id, ReadyPacketSlot{out, ""});
  }
}

RuntimeDiagnostics HybridPodRuntime::get_diagnostics() const {
  RuntimeDiagnostics d{};
  const std::int32_t active = async_state_->active_tasks.load(std::memory_order_relaxed);
  const std::int32_t running = async_state_->running_tasks.load(std::memory_order_relaxed);
  d.running_task_count = running;
  d.pending_task_count = std::max<std::int32_t>(0, active - running);
  d.inflight_count = active;
  {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    d.ready_queue_size =
        config_.is_simulated()
            ? static_cast<std::int32_t>(async_state_->ready_queue.size() + delayed_ready_.size())
            : static_cast<std::int32_t>(async_state_->real_ready_queue.size() +
                                        pending_bridge_ingress_.size() +
                                        delayed_bridge_ingress_.size());
    d.ready_queue_drop_count = config_.is_simulated() ? async_state_->ready_queue.dropCount()
                                                      : async_state_->real_ready_queue.dropCount();
    d.inflight_count += static_cast<std::int32_t>(pending_downstream_.size());
    d.inflight_count += static_cast<std::int32_t>(pending_bridge_intercepts_.size());
    d.inflight_count += static_cast<std::int32_t>(
        std::count_if(delayed_ready_.begin(), delayed_ready_.end(),
                      [](const auto& entry) { return entry.second.to_service_name.empty(); }));
    if (config_.is_simulated()) {
      const SimulatedResourceDiagnostics resource = resource_scheduler_.diagnostics();
      d.resource_running_request_count = static_cast<std::int32_t>(resource.running_requests);
      d.resource_contended_request_count = static_cast<std::int32_t>(resource.queued_requests);
      d.resource_used_cores = resource.used_cores;
      d.resource_capacity_cores = resource.capacity_cores;
      d.resource_utilization = resource.utilization;
      d.resource_average_queue_wait_s = resource.average_queue_wait_s;
      d.resource_max_queue_wait_s = resource.max_queue_wait_s;
      d.resource_completed_demand_core_s = resource.completed_service_demand_core_s;
    }
    d.bridge_intercept_pending = static_cast<std::int32_t>(pending_bridge_intercepts_.size());
  }
  if (!config_.is_simulated()) {
    const auto bridge = scenario_bridge_diagnostics();
    d.bridge_execute_active = static_cast<std::int32_t>(bridge.execute_active);
    d.bridge_completion_pending = static_cast<std::int32_t>(bridge.completion_pending);
    d.bridge_execute_submitted = static_cast<double>(bridge.execute_submitted);
    d.bridge_execute_completed = static_cast<double>(bridge.execute_completed);
    d.bridge_intercept_received = static_cast<double>(bridge.intercept_received);
    d.bridge_protocol_failures = static_cast<double>(bridge.protocol_failures);
    d.bridge_frames_sent = static_cast<double>(bridge.transport.frames_sent);
    d.bridge_frames_received = static_cast<double>(bridge.transport.frames_received);
    d.bridge_iocp_wakeups = static_cast<double>(bridge.transport.iocp_wakeups);
    d.bridge_send_queue_rejections = static_cast<double>(bridge.transport.send_queue_rejections);
  }
  return d;
}

RuntimeDiagnostics HybridPodRuntime::get_diagnostics_at(double current_time) {
  std::optional<SimulatedResourceDiagnostics> current_resource;
  {
    std::lock_guard<std::mutex> lock(async_state_->mutex);
    if (config_.is_simulated()) {
      current_resource = resource_scheduler_.diagnostics_at(current_time);
      drain_resource_completions_locked();
    }
  }
  RuntimeDiagnostics d = get_diagnostics();
  if (current_resource.has_value()) {
    d.resource_running_request_count =
        static_cast<std::int32_t>(current_resource->running_requests);
    d.resource_contended_request_count =
        static_cast<std::int32_t>(current_resource->queued_requests);
    d.resource_used_cores = current_resource->used_cores;
    d.resource_capacity_cores = current_resource->capacity_cores;
    d.resource_utilization = current_resource->utilization;
    d.resource_average_queue_wait_s = current_resource->average_queue_wait_s;
    d.resource_max_queue_wait_s = current_resource->max_queue_wait_s;
    d.resource_completed_demand_core_s = current_resource->completed_service_demand_core_s;
  }
  return d;
}

void begin_all_hybrid_pod_runtime_shutdown() {
  for (std::size_t slot = 0; slot < kMaxHybridPodRuntimes; ++slot) {
    if (auto* runtime = g_store.get(slot); runtime != nullptr) {
      runtime->begin_shutdown();
    }
  }
}

void reset_all_hybrid_pod_runtimes() {
  for (std::size_t slot = 0; slot < kMaxHybridPodRuntimes; ++slot) {
    g_store.free(slot);
  }
}

}  // namespace hybrisim::runtime

extern "C" {

MWORKS_EXPORT double hybrid_pod_runtime_create(const char* pod_name_ptr) {
  return hybrisim::util::guard_c_api("hybrid_pod_runtime_create failed", [&] {
    HYBRISIM_SAFE_CHECK_API(pod_name_ptr != nullptr, "HybridPodRuntime: pod_name must not be null");

    const std::size_t slot = g_store.alloc();
    HYBRISIM_SAFE_CHECK_API(slot != hybrisim::kInvalidSlot,
                            "HybridPodRuntime: no free runtime slot");

    const std::string pod_name(pod_name_ptr);
    try {
      const auto config = hybrisim::policy::load_pod_runtime_config(pod_name);
      if (config.is_simulated()) {
        hybrisim::runtime::ensure_global_thread_pools();
      }
      g_store.set(slot, std::make_unique<hybrisim::runtime::HybridPodRuntime>(pod_name, config));
    } catch (...) {
      g_store.free(slot);
      throw;
    }
    HYBRISIM_INFO_LOG(logger, "创建HybridPodRuntime完成: pod={} slot={}", pod_name, slot);
    return g_store.credential(slot);
  });
}

MWORKS_EXPORT void hybrid_pod_runtime_update_pods(double cred, std::int32_t pod_count,
                                                  double pod_ips_cred) {
  const double* data = nullptr;
  std::int32_t array_size = 0;
  const bool ok = real_array_get_data(pod_ips_cred, &data, &array_size);
  HYBRISIM_SAFE_CHECK_CONFIG(ok && (pod_count == 0 || data != nullptr),
                             "HybridPodRuntime: failed to resolve pod_ips_cred to array data");
  if (!ok) return;
  get_runtime_or_panic(cred).update_pods(pod_count, data, array_size);
}

MWORKS_EXPORT int hybrid_pod_runtime_submit_incoming(double cred, double pkg_cred,
                                                     double current_time, std::int32_t* submit_kind,
                                                     std::int32_t* assigned_pod_index) {
  HYBRISIM_SAFE_CHECK_API(submit_kind != nullptr, "HybridPodRuntime: submit_kind must not be null");
  HYBRISIM_SAFE_CHECK_API(assigned_pod_index != nullptr,
                          "HybridPodRuntime: assigned_pod_index must not be null");

  hybrisim::NetPackageRecord packet;
  if (!hybrisim::runtime::take_packet_record(pkg_cred, &packet)) {
    *submit_kind = static_cast<std::int32_t>(SubmitKind::None);
    *assigned_pod_index = 0;
    return 0;
  }
  SubmitKind kind = SubmitKind::None;
  const std::int32_t pod_index =
      get_runtime_or_panic(cred).submit_incoming(packet, &kind, current_time);
  *submit_kind = static_cast<std::int32_t>(kind);
  *assigned_pod_index = pod_index;
  return 1;
}

MWORKS_EXPORT std::int32_t hybrid_pod_runtime_begin_pop_ready_batch(double cred,
                                                                    std::int32_t max_count,
                                                                    double current_time) {
  if (max_count <= 0) return 0;
  return static_cast<std::int32_t>(get_runtime_or_panic(cred).begin_pop_ready_batch(
      static_cast<std::size_t>(max_count), current_time));
}

MWORKS_EXPORT int hybrid_pod_runtime_take_ready_batch_item(double cred,
                                                           std::int32_t one_based_index,
                                                           double current_time, double* pkg_cred,
                                                           const char** to_service_name) {
  HYBRISIM_SAFE_CHECK_API(pkg_cred != nullptr && to_service_name != nullptr,
                          "HybridPodRuntime: batch item output pointer is null");
  if (one_based_index <= 0) {
    *pkg_cred = hybrisim::runtime::kInvalidPacketRecordCred;
    return 0;
  }
  ReadyPacketSlot slot;
  if (!get_runtime_or_panic(cred).take_ready_batch_item(
          static_cast<std::size_t>(one_based_index - 1), &slot, current_time)) {
    *pkg_cred = hybrisim::runtime::kInvalidPacketRecordCred;
    return 0;
  }
  if (!hybrisim::runtime::register_packet_record_or_drop(slot.record, pkg_cred)) {
    return 0;
  }
  static thread_local std::string service_name_buffer;
  service_name_buffer = std::move(slot.to_service_name);
  *to_service_name = service_name_buffer.c_str();
  return 1;
}

MWORKS_EXPORT std::int32_t hybrid_pod_runtime_ready_queue_size(double cred) {
  return get_runtime_or_panic(cred).ready_queue_size();
}

MWORKS_EXPORT std::int32_t hybrid_pod_runtime_ready_queue_drop_count(double cred) {
  return get_runtime_or_panic(cred).ready_queue_drop_count();
}

MWORKS_EXPORT std::int32_t hybrid_pod_runtime_inflight_count(double cred) {
  return get_runtime_or_panic(cred).inflight_count();
}

MWORKS_EXPORT void hybrid_pod_runtime_get_diagnostics(
    double cred, double current_time, std::int32_t* inflight, std::int32_t* running_tasks,
    std::int32_t* pending_tasks, std::int32_t* queue_size, std::int32_t* queue_drops,
    std::int32_t* resource_running_requests, std::int32_t* resource_contended_requests,
    double* resource_used_cores, double* resource_capacity_cores, double* resource_utilization,
    double* resource_average_queue_wait_s, double* resource_max_queue_wait_s,
    double* resource_completed_demand_core_s, std::int32_t* bridge_execute_active,
    std::int32_t* bridge_completion_pending, std::int32_t* bridge_intercept_pending,
    double* bridge_execute_submitted, double* bridge_execute_completed,
    double* bridge_intercept_received, double* bridge_protocol_failures, double* bridge_frames_sent,
    double* bridge_frames_received, double* bridge_iocp_wakeups,
    double* bridge_send_queue_rejections) {
  HYBRISIM_SAFE_CHECK_API(
      inflight != nullptr && running_tasks != nullptr && pending_tasks != nullptr &&
          queue_size != nullptr && queue_drops != nullptr && resource_running_requests != nullptr &&
          resource_contended_requests != nullptr && resource_used_cores != nullptr &&
          resource_capacity_cores != nullptr && resource_utilization != nullptr &&
          resource_average_queue_wait_s != nullptr && resource_max_queue_wait_s != nullptr &&
          resource_completed_demand_core_s != nullptr && bridge_execute_active != nullptr &&
          bridge_completion_pending != nullptr && bridge_intercept_pending != nullptr &&
          bridge_execute_submitted != nullptr && bridge_execute_completed != nullptr &&
          bridge_intercept_received != nullptr && bridge_protocol_failures != nullptr &&
          bridge_frames_sent != nullptr && bridge_frames_received != nullptr &&
          bridge_iocp_wakeups != nullptr && bridge_send_queue_rejections != nullptr,
      "HybridPodRuntime: get_diagnostics output pointers must not be null");
  const auto d = get_runtime_or_panic(cred).get_diagnostics_at(current_time);
  *inflight = d.inflight_count;
  *running_tasks = d.running_task_count;
  *pending_tasks = d.pending_task_count;
  *queue_size = d.ready_queue_size;
  *queue_drops = d.ready_queue_drop_count;
  *resource_running_requests = d.resource_running_request_count;
  *resource_contended_requests = d.resource_contended_request_count;
  *resource_used_cores = d.resource_used_cores;
  *resource_capacity_cores = d.resource_capacity_cores;
  *resource_utilization = d.resource_utilization;
  *resource_average_queue_wait_s = d.resource_average_queue_wait_s;
  *resource_max_queue_wait_s = d.resource_max_queue_wait_s;
  *resource_completed_demand_core_s = d.resource_completed_demand_core_s;
  *bridge_execute_active = d.bridge_execute_active;
  *bridge_completion_pending = d.bridge_completion_pending;
  *bridge_intercept_pending = d.bridge_intercept_pending;
  *bridge_execute_submitted = d.bridge_execute_submitted;
  *bridge_execute_completed = d.bridge_execute_completed;
  *bridge_intercept_received = d.bridge_intercept_received;
  *bridge_protocol_failures = d.bridge_protocol_failures;
  *bridge_frames_sent = d.bridge_frames_sent;
  *bridge_frames_received = d.bridge_frames_received;
  *bridge_iocp_wakeups = d.bridge_iocp_wakeups;
  *bridge_send_queue_rejections = d.bridge_send_queue_rejections;
}

MWORKS_EXPORT void hybrid_pod_runtime_destroy(double cred) {
  if (!g_store.free_credential(cred)) {
    HYBRISIM_DEBUG_LOG(logger, "销毁HybridPodRuntime: cred={} 未找到、已销毁或已过期", cred);
    return;
  }
  HYBRISIM_INFO_LOG(logger, "销毁HybridPodRuntime完成: cred={}", cred);
}

}  // extern "C"
