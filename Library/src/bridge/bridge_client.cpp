#include "bridge/bridge_client.hpp"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "bridge/bridge_auth.hpp"

namespace hybrisim::bridge {
namespace {

class CompletionPool {
 public:
  CompletionPool(std::size_t thread_count, std::size_t capacity) : capacity_(capacity) {
    if (thread_count == 0 || capacity == 0)
      throw std::invalid_argument("bridge completion pool: invalid size");
    workers_.reserve(thread_count);
    for (std::size_t index = 0; index < thread_count; ++index) {
      workers_.emplace_back([this] { run(); });
    }
  }
  ~CompletionPool() { stop(); }
  void dispatch(std::function<void()> work) noexcept {
    bool queued = false;
    {
      std::lock_guard lock(mutex_);
      if (!stopping_ && queue_.size() < capacity_) {
        queue_.push_back(std::move(work));
        queued = true;
      }
    }
    if (queued) {
      ready_.notify_one();
      return;
    }
    try {
      work();
    } catch (...) {
    }
  }
  std::size_t pending() const {
    std::lock_guard lock(mutex_);
    return queue_.size();
  }
  void stop() noexcept {
    {
      std::lock_guard lock(mutex_);
      stopping_ = true;
    }
    ready_.notify_all();
    for (auto& worker : workers_) {
      if (worker.joinable() && worker.get_id() != std::this_thread::get_id()) worker.join();
    }
    workers_.clear();
  }

 private:
  void run() noexcept {
    for (;;) {
      std::function<void()> work;
      {
        std::unique_lock lock(mutex_);
        ready_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
        if (queue_.empty()) {
          if (stopping_) return;
          continue;
        }
        work = std::move(queue_.front());
        queue_.pop_front();
      }
      try {
        work();
      } catch (...) {
      }
    }
  }

  const std::size_t capacity_;
  mutable std::mutex mutex_;
  std::condition_variable ready_;
  std::deque<std::function<void()>> queue_;
  std::vector<std::thread> workers_;
  bool stopping_ = false;
};

ExecuteResult failed_result(ErrorCode code, std::string reason) {
  ExecuteResult result;
  result.error_code = code;
  result.error_message = std::move(reason);
  return result;
}

template <typename T>
void update_max(T& target, T candidate) {
  if (candidate > target) target = candidate;
}

std::uint64_t nanoseconds_since(std::chrono::steady_clock::time_point start) {
  return static_cast<std::uint64_t>(std::max<std::int64_t>(
      0,
      std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start)
          .count()));
}

}  // namespace

class BridgeClient::Impl {
 public:
  explicit Impl(std::function<std::unique_ptr<BridgeTransport>()> transport_factory)
      : transport_factory_(std::move(transport_factory)) {}

  void start(ClientConfig config, RegisterManifest manifest, std::uint64_t scenario_generation,
             InterceptHandler intercept_handler, InterceptCancelHandler intercept_cancel_handler) {
    validate(config, manifest);
    {
      std::lock_guard lock(mutex_);
      if (state_ != ClientState::Closed) throw std::logic_error("bridge client: already started");
      config_ = std::move(config);
      manifest_ = std::move(manifest);
      scenario_generation_ = scenario_generation;
      intercept_handler_ = std::move(intercept_handler);
      intercept_cancel_handler_ = std::move(intercept_cancel_handler);
      client_nonce_ = secure_random_nonce();
      state_ = ClientState::Connecting;
      failure_reason_.clear();
      session_id_ = 0;
      hello_lanes_.clear();
      agent_instance_.clear();
      agent_nonce_.fill(std::byte{0});
      snapshots_.clear();
      operations_.clear();
      intercept_started_.clear();
      execute_submitted_ = 0;
      execute_completed_ = 0;
      intercept_received_ = 0;
      intercept_completed_ = 0;
      protocol_failures_ = 0;
      execute_rtt_ns_total_ = 0;
      execute_rtt_ns_max_ = 0;
      agent_queue_ns_total_ = 0;
      agent_queue_ns_max_ = 0;
      agent_connect_ns_total_ = 0;
      agent_connect_ns_max_ = 0;
      agent_transfer_ns_total_ = 0;
      agent_transfer_ns_max_ = 0;
      intercept_turnaround_ns_total_ = 0;
      intercept_turnaround_ns_max_ = 0;
      expected_targets_.clear();
      for (const auto& target : manifest_.targets) expected_targets_.insert(target.id);
      completion_pool_ = std::make_unique<CompletionPool>(config_.completion_threads,
                                                          config_.completion_queue_capacity);
      transport_ = transport_factory_();
      if (!transport_) throw std::runtime_error("bridge client: transport factory returned null");
    }
    try {
      transport_->start(
          config_.transport,
          [this](std::uint32_t lane, Frame frame) { on_frame(lane, std::move(frame)); },
          [this](std::string reason) { fail(std::move(reason)); });
      send_hello(0, 0);
      std::unique_lock lock(mutex_);
      if (!state_changed_.wait_for(lock, config_.handshake_timeout, [this] {
            return state_ == ClientState::Active || state_ == ClientState::Failed;
          })) {
        lock.unlock();
        fail("bridge client: session handshake timed out");
        throw std::runtime_error("bridge client: session handshake timed out");
      }
      if (state_ != ClientState::Active) throw std::runtime_error(failure_reason_);
    } catch (...) {
      shutdown();
      throw;
    }
  }

  bool submit(ExecuteRequest request, ExecuteCompletion completion, std::uint64_t* correlation_id) {
    if (!completion) return false;
    std::uint64_t id = 0;
    std::uint32_t lane = 0;
    Frame frame;
    {
      std::lock_guard lock(mutex_);
      if (state_ != ClientState::Active) return false;
      const auto snapshot = snapshots_.find(request.target_id);
      if (snapshot == snapshots_.end() || request.logical_replica == 0 ||
          request.logical_replica > snapshot->second.endpoints.size())
        return false;
      request.binding_generation = snapshot->second.binding_generation;
      id = next_correlation_.fetch_add(1, std::memory_order_relaxed);
      if (id == 0) id = next_correlation_.fetch_add(1, std::memory_order_relaxed);
      operations_.emplace(
          id, PendingOperation{std::move(completion), std::chrono::steady_clock::now()});
      lane = static_cast<std::uint32_t>(id % config_.transport.lane_count);
      frame = encode_message(request, session_id_, next_message(), id);
      ++execute_submitted_;
    }
    if (!transport_->send(lane, std::move(frame))) {
      ExecuteCompletion rejected;
      {
        std::lock_guard lock(mutex_);
        const auto found = operations_.find(id);
        if (found != operations_.end()) {
          rejected = std::move(found->second.completion);
          operations_.erase(found);
        }
      }
      if (rejected)
        rejected(failed_result(ErrorCode::Rejected, "bridge send queue rejected request"));
      return false;
    }
    if (correlation_id != nullptr) *correlation_id = id;
    return true;
  }

  bool cancel_execute(std::uint64_t correlation_id, Cancel reason) {
    std::uint64_t session = 0;
    std::uint32_t lane = 0;
    {
      std::lock_guard lock(mutex_);
      if (state_ != ClientState::Active || operations_.find(correlation_id) == operations_.end())
        return false;
      session = session_id_;
      lane = static_cast<std::uint32_t>(correlation_id % config_.transport.lane_count);
    }
    return transport_->send(lane, encode_cancel(MessageType::CancelExecute, reason, session,
                                                next_message(), correlation_id));
  }

  bool complete_intercept(std::uint64_t correlation_id, CompleteIntercept result) {
    std::uint64_t session = 0;
    std::uint32_t lane = 0;
    {
      std::lock_guard lock(mutex_);
      if (state_ != ClientState::Active) return false;
      session = session_id_;
      lane = static_cast<std::uint32_t>(correlation_id % config_.transport.lane_count);
      const auto started = intercept_started_.find(correlation_id);
      if (started != intercept_started_.end()) {
        const std::uint64_t elapsed = nanoseconds_since(started->second);
        intercept_started_.erase(started);
        ++intercept_completed_;
        intercept_turnaround_ns_total_ += elapsed;
        update_max(intercept_turnaround_ns_max_, elapsed);
      }
    }
    return transport_->send(lane, encode_message(result, session, next_message(), correlation_id));
  }

  void shutdown() noexcept {
    BridgeTransport* transport = nullptr;
    Frame drain_frame;
    bool send_drain = false;
    {
      std::lock_guard lock(mutex_);
      if (state_ == ClientState::Closed && transport_ == nullptr) return;
      if (state_ == ClientState::Active && transport_ != nullptr) {
        state_ = ClientState::Draining;
        drain_frame = empty_frame(MessageType::CancelSession, session_id_, next_message());
        send_drain = true;
      }
      transport = transport_.get();
    }
    if (transport != nullptr) {
      if (send_drain) (void)transport->send(0, std::move(drain_frame));
      std::unique_lock lock(mutex_);
      (void)state_changed_.wait_for(lock, config_.drain_timeout, [this] {
        return state_ == ClientState::Closed || state_ == ClientState::Failed;
      });
      lock.unlock();
      transport->shutdown();
    }
    std::unordered_map<std::uint64_t, PendingOperation> remaining;
    std::unique_ptr<CompletionPool> pool;
    {
      std::lock_guard lock(mutex_);
      remaining.swap(operations_);
      transport_.reset();
      state_ = ClientState::Closed;
      session_id_ = 0;
      snapshots_.clear();
      intercept_started_.clear();
      pool = std::move(completion_pool_);
    }
    for (auto& [id, pending] : remaining) {
      (void)id;
      auto& completion = pending.completion;
      if (completion) completion(failed_result(ErrorCode::Cancelled, "bridge session stopped"));
    }
    if (pool) pool->stop();
  }

  ClientDiagnostics diagnostics() const {
    std::lock_guard lock(mutex_);
    ClientDiagnostics result;
    result.state = state_;
    result.session_id = session_id_;
    result.execute_active = operations_.size();
    result.execute_submitted = execute_submitted_;
    result.execute_completed = execute_completed_;
    result.intercept_received = intercept_received_;
    result.intercept_completed = intercept_completed_;
    result.protocol_failures = protocol_failures_;
    result.completion_pending = completion_pool_ ? completion_pool_->pending() : 0;
    constexpr double kNsPerMs = 1e6;
    result.execute_rtt_ms_total = static_cast<double>(execute_rtt_ns_total_) / kNsPerMs;
    result.execute_rtt_ms_max = static_cast<double>(execute_rtt_ns_max_) / kNsPerMs;
    result.agent_queue_ms_total = static_cast<double>(agent_queue_ns_total_) / kNsPerMs;
    result.agent_queue_ms_max = static_cast<double>(agent_queue_ns_max_) / kNsPerMs;
    result.agent_connect_ms_total = static_cast<double>(agent_connect_ns_total_) / kNsPerMs;
    result.agent_connect_ms_max = static_cast<double>(agent_connect_ns_max_) / kNsPerMs;
    result.agent_transfer_ms_total = static_cast<double>(agent_transfer_ns_total_) / kNsPerMs;
    result.agent_transfer_ms_max = static_cast<double>(agent_transfer_ns_max_) / kNsPerMs;
    result.intercept_turnaround_ms_total =
        static_cast<double>(intercept_turnaround_ns_total_) / kNsPerMs;
    result.intercept_turnaround_ms_max =
        static_cast<double>(intercept_turnaround_ns_max_) / kNsPerMs;
    result.failure_reason = failure_reason_;
    if (transport_) result.transport = transport_->diagnostics();
    return result;
  }

  TargetSnapshot target_snapshot(std::uint32_t target_id) const {
    std::lock_guard lock(mutex_);
    const auto found = snapshots_.find(target_id);
    if (found == snapshots_.end()) throw std::out_of_range("bridge client: unknown target");
    return found->second;
  }

 private:
  static void validate(const ClientConfig& config, const RegisterManifest& manifest) {
    if (config.client_instance.empty() || config.token.size() < 32 ||
        config.handshake_timeout.count() <= 0 || config.drain_timeout.count() < 0 ||
        config.max_body_bytes == 0 || config.completion_threads == 0 ||
        config.completion_queue_capacity == 0 || manifest.scenario_name.empty() ||
        manifest.targets.empty()) {
      throw std::invalid_argument("bridge client: invalid configuration or manifest");
    }
    std::unordered_set<std::uint32_t> targets;
    for (const auto& target : manifest.targets) {
      if (target.id == 0 || target.name_space.empty() || target.service.empty() ||
          target.port_name.empty() || target.expected_replicas == 0 ||
          !targets.insert(target.id).second) {
        throw std::invalid_argument("bridge client: invalid target manifest");
      }
    }
  }

  std::uint64_t next_message() { return next_message_.fetch_add(1, std::memory_order_relaxed); }

  void send_hello(std::uint32_t lane, std::uint64_t session) {
    ClientHello hello;
    hello.client_instance = config_.client_instance;
    hello.scenario_generation = scenario_generation_;
    hello.lane_index = lane;
    hello.lane_count = config_.transport.lane_count;
    hello.client_nonce = client_nonce_;
    hello.auth_tag = client_auth_tag(config_.token, hello);
    if (!transport_->send(lane, encode_message(hello, session, next_message()))) {
      throw std::runtime_error("bridge client: failed to send client hello");
    }
  }

  void on_frame(std::uint32_t lane, Frame frame) noexcept {
    try {
      if (frame.header.type != MessageType::AgentHello) {
        std::lock_guard lock(mutex_);
        if (session_id_ == 0 || frame.header.session_id != session_id_) {
          throw std::runtime_error("bridge client: frame session id mismatch");
        }
      }
      switch (frame.header.type) {
        case MessageType::AgentHello:
          on_agent_hello(lane, frame);
          break;
        case MessageType::TargetSnapshot:
          on_target_snapshot(frame);
          break;
        case MessageType::SessionReady:
          on_session_ready(frame);
          break;
        case MessageType::ExecuteResult:
          on_execute_result(frame);
          break;
        case MessageType::InterceptRequest:
          on_intercept(frame);
          break;
        case MessageType::ExecuteCancelled:
          on_execute_cancelled(frame);
          break;
        case MessageType::InterceptCancelled:
          on_intercept_cancelled(frame);
          break;
        case MessageType::Heartbeat:
          (void)transport_->send(lane, empty_frame(MessageType::HeartbeatAck, session_id_,
                                                   next_message(), frame.header.correlation_id));
          break;
        case MessageType::SessionDrained: {
          std::lock_guard lock(mutex_);
          state_ = ClientState::Closed;
          state_changed_.notify_all();
        } break;
        case MessageType::ProtocolError: {
          const auto error = decode_protocol_error(frame);
          fail("bridge agent protocol error " + std::to_string(error.code) + ": " + error.message);
          break;
        }
        case MessageType::TopologyInvalidated:
          fail("bridge target topology changed during active session");
          break;
        default:
          fail("bridge client: unexpected frame from agent");
          break;
      }
    } catch (const std::exception& error) {
      fail(error.what());
    }
  }

  void on_agent_hello(std::uint32_t lane, const Frame& frame) {
    const auto hello = decode_agent_hello(frame);
    std::vector<std::uint32_t> lanes_to_start;
    bool send_manifest = false;
    {
      std::lock_guard lock(mutex_);
      if (state_ != ClientState::Connecting || lane >= config_.transport.lane_count) {
        throw std::runtime_error("bridge client: agent hello in invalid state");
      }
      if (lane == 0) {
        if (session_id_ != 0 || frame.header.session_id == 0) {
          throw std::runtime_error("bridge client: invalid assigned session id");
        }
        session_id_ = frame.header.session_id;
      } else if (frame.header.session_id != session_id_) {
        throw std::runtime_error("bridge client: lane session id mismatch");
      }
      const auto expected = agent_auth_tag(config_.token, client_nonce_, hello.agent_nonce,
                                           frame.header.session_id, hello.agent_instance);
      if (!constant_time_equal(expected, hello.auth_tag)) {
        throw std::runtime_error("bridge client: agent authentication failed");
      }
      if (lane == 0) {
        agent_instance_ = hello.agent_instance;
        agent_nonce_ = hello.agent_nonce;
      } else if (hello.agent_instance != agent_instance_ || hello.agent_nonce != agent_nonce_) {
        throw std::runtime_error("bridge client: agent identity differs across lanes");
      }
      if (!hello_lanes_.insert(lane).second)
        throw std::runtime_error("bridge client: duplicate agent hello");
      if (lane == 0) {
        for (std::uint32_t index = 1; index < config_.transport.lane_count; ++index) {
          lanes_to_start.push_back(index);
        }
      }
      if (hello_lanes_.size() == config_.transport.lane_count) {
        state_ = ClientState::Registering;
        send_manifest = true;
      }
    }
    for (const auto index : lanes_to_start) send_hello(index, frame.header.session_id);
    if (send_manifest &&
        !transport_->send(0, encode_message(manifest_, frame.header.session_id, next_message()))) {
      throw std::runtime_error("bridge client: manifest send rejected");
    }
  }

  void on_target_snapshot(const Frame& frame) {
    auto snapshot = decode_target_snapshot(frame);
    bool activate = false;
    {
      std::lock_guard lock(mutex_);
      if (state_ != ClientState::Registering || !expected_targets_.contains(snapshot.target_id) ||
          snapshots_.contains(snapshot.target_id)) {
        throw std::runtime_error("bridge client: invalid target snapshot");
      }
      const auto target = std::find_if(
          manifest_.targets.begin(), manifest_.targets.end(),
          [&snapshot](const TargetDefinition& value) { return value.id == snapshot.target_id; });
      if (target == manifest_.targets.end() ||
          snapshot.endpoints.size() != target->expected_replicas) {
        throw std::runtime_error("bridge client: target replica count mismatch");
      }
      snapshots_.emplace(snapshot.target_id, std::move(snapshot));
      activate = snapshots_.size() == expected_targets_.size();
    }
    if (activate && !transport_->send(0, empty_frame(MessageType::ActivateSession, session_id_,
                                                     next_message()))) {
      throw std::runtime_error("bridge client: activation send rejected");
    }
  }

  void on_session_ready(const Frame& frame) {
    const auto ready = decode_session_ready(frame);
    if (ready.binding_digest.empty())
      throw std::runtime_error("bridge client: empty binding digest");
    std::lock_guard lock(mutex_);
    if (state_ != ClientState::Registering || snapshots_.size() != expected_targets_.size()) {
      throw std::runtime_error("bridge client: ready before complete registration");
    }
    state_ = ClientState::Active;
    state_changed_.notify_all();
  }

  void on_execute_result(const Frame& frame) {
    auto result = decode_execute_result(frame, config_.max_body_bytes);
    ExecuteCompletion completion;
    {
      std::lock_guard lock(mutex_);
      const auto found = operations_.find(frame.header.correlation_id);
      if (found == operations_.end()) return;
      completion = std::move(found->second.completion);
      const std::uint64_t rtt = nanoseconds_since(found->second.submitted_at);
      operations_.erase(found);
      ++execute_completed_;
      execute_rtt_ns_total_ += rtt;
      update_max(execute_rtt_ns_max_, rtt);
      const auto queue =
          static_cast<std::uint64_t>(std::max<std::int64_t>(0, result.queue_duration.count()));
      const auto connect =
          static_cast<std::uint64_t>(std::max<std::int64_t>(0, result.connect_duration.count()));
      const auto transfer =
          static_cast<std::uint64_t>(std::max<std::int64_t>(0, result.transfer_duration.count()));
      agent_queue_ns_total_ += queue;
      agent_connect_ns_total_ += connect;
      agent_transfer_ns_total_ += transfer;
      update_max(agent_queue_ns_max_, queue);
      update_max(agent_connect_ns_max_, connect);
      update_max(agent_transfer_ns_max_, transfer);
    }
    completion_pool_->dispatch(
        [completion = std::move(completion), result = std::move(result)]() mutable {
          completion(std::move(result));
        });
  }

  void on_execute_cancelled(const Frame& frame) {
    const auto reason = decode_cancel(frame);
    ExecuteCompletion completion;
    {
      std::lock_guard lock(mutex_);
      const auto found = operations_.find(frame.header.correlation_id);
      if (found == operations_.end()) return;
      completion = std::move(found->second.completion);
      const std::uint64_t rtt = nanoseconds_since(found->second.submitted_at);
      operations_.erase(found);
      ++execute_completed_;
      execute_rtt_ns_total_ += rtt;
      update_max(execute_rtt_ns_max_, rtt);
    }
    completion_pool_->dispatch([completion = std::move(completion), reason]() mutable {
      completion(failed_result(ErrorCode::Cancelled, reason.reason));
    });
  }

  void on_intercept(const Frame& frame) {
    const auto received_at = std::chrono::steady_clock::now();
    auto request = decode_intercept_request(frame, config_.max_body_bytes);
    request.received_at = received_at;
    InterceptHandler handler;
    {
      std::lock_guard lock(mutex_);
      if (state_ != ClientState::Active || !intercept_handler_) {
        throw std::runtime_error("bridge client: intercept received without active handler");
      }
      handler = intercept_handler_;
      ++intercept_received_;
      intercept_started_[frame.header.correlation_id] = received_at;
    }
    const auto id = frame.header.correlation_id;
    completion_pool_->dispatch(
        [handler = std::move(handler), id, request = std::move(request)]() mutable {
          handler(id, std::move(request));
        });
  }

  void on_intercept_cancelled(const Frame& frame) {
    const auto reason = decode_cancel(frame);
    InterceptCancelHandler handler;
    {
      std::lock_guard lock(mutex_);
      if (state_ != ClientState::Active || !intercept_cancel_handler_) return;
      handler = intercept_cancel_handler_;
      intercept_started_.erase(frame.header.correlation_id);
    }
    const auto id = frame.header.correlation_id;
    completion_pool_->dispatch(
        [handler = std::move(handler), id, reason]() mutable { handler(id, reason); });
  }

  void fail(std::string reason) noexcept {
    std::unordered_map<std::uint64_t, PendingOperation> operations;
    CompletionPool* pool = nullptr;
    {
      std::lock_guard lock(mutex_);
      if (state_ == ClientState::Failed || state_ == ClientState::Closed) return;
      state_ = ClientState::Failed;
      failure_reason_ = std::move(reason);
      ++protocol_failures_;
      operations.swap(operations_);
      intercept_started_.clear();
      pool = completion_pool_.get();
      state_changed_.notify_all();
    }
    for (auto& [id, pending] : operations) {
      (void)id;
      auto& completion = pending.completion;
      auto failure = failed_result(ErrorCode::Protocol, failure_reason_);
      if (pool == nullptr) {
        try {
          completion(std::move(failure));
        } catch (...) {
        }
      } else {
        pool->dispatch(
            [completion = std::move(completion), failure = std::move(failure)]() mutable {
              completion(std::move(failure));
            });
      }
    }
  }

  mutable std::mutex mutex_;
  std::condition_variable state_changed_;
  ClientConfig config_;
  RegisterManifest manifest_;
  InterceptHandler intercept_handler_;
  InterceptCancelHandler intercept_cancel_handler_;
  std::unique_ptr<BridgeTransport> transport_;
  std::unique_ptr<CompletionPool> completion_pool_;
  ClientState state_ = ClientState::Closed;
  std::string failure_reason_;
  std::uint64_t scenario_generation_ = 0;
  std::uint64_t session_id_ = 0;
  std::array<std::byte, 32> client_nonce_{};
  std::array<std::byte, 32> agent_nonce_{};
  std::string agent_instance_;
  std::unordered_set<std::uint32_t> expected_targets_;
  std::unordered_set<std::uint32_t> hello_lanes_;
  std::unordered_map<std::uint32_t, TargetSnapshot> snapshots_;
  struct PendingOperation {
    ExecuteCompletion completion;
    std::chrono::steady_clock::time_point submitted_at;
  };
  std::unordered_map<std::uint64_t, PendingOperation> operations_;
  std::unordered_map<std::uint64_t, std::chrono::steady_clock::time_point> intercept_started_;
  std::atomic<std::uint64_t> next_message_{1};
  std::atomic<std::uint64_t> next_correlation_{1};
  std::uint64_t execute_submitted_ = 0;
  std::uint64_t execute_completed_ = 0;
  std::uint64_t intercept_received_ = 0;
  std::uint64_t intercept_completed_ = 0;
  std::uint64_t protocol_failures_ = 0;
  std::uint64_t execute_rtt_ns_total_ = 0;
  std::uint64_t execute_rtt_ns_max_ = 0;
  std::uint64_t agent_queue_ns_total_ = 0;
  std::uint64_t agent_queue_ns_max_ = 0;
  std::uint64_t agent_connect_ns_total_ = 0;
  std::uint64_t agent_connect_ns_max_ = 0;
  std::uint64_t agent_transfer_ns_total_ = 0;
  std::uint64_t agent_transfer_ns_max_ = 0;
  std::uint64_t intercept_turnaround_ns_total_ = 0;
  std::uint64_t intercept_turnaround_ns_max_ = 0;
  std::function<std::unique_ptr<BridgeTransport>()> transport_factory_;
};

BridgeClient::BridgeClient()
    : impl_(std::make_unique<Impl>([] { return make_bridge_transport(); })) {}
BridgeClient::BridgeClient(std::function<std::unique_ptr<BridgeTransport>()> transport_factory)
    : impl_(std::make_unique<Impl>(std::move(transport_factory))) {}
BridgeClient::~BridgeClient() { impl_->shutdown(); }
void BridgeClient::start(ClientConfig config, RegisterManifest manifest,
                         std::uint64_t scenario_generation, InterceptHandler intercept_handler,
                         InterceptCancelHandler intercept_cancel_handler) {
  impl_->start(std::move(config), std::move(manifest), scenario_generation,
               std::move(intercept_handler), std::move(intercept_cancel_handler));
}
bool BridgeClient::submit(ExecuteRequest request, ExecuteCompletion completion,
                          std::uint64_t* correlation_id) {
  return impl_->submit(std::move(request), std::move(completion), correlation_id);
}
bool BridgeClient::cancel_execute(std::uint64_t correlation_id, Cancel reason) {
  return impl_->cancel_execute(correlation_id, std::move(reason));
}
bool BridgeClient::complete_intercept(std::uint64_t correlation_id, CompleteIntercept result) {
  return impl_->complete_intercept(correlation_id, std::move(result));
}
void BridgeClient::shutdown() noexcept { impl_->shutdown(); }
ClientDiagnostics BridgeClient::diagnostics() const { return impl_->diagnostics(); }
TargetSnapshot BridgeClient::target_snapshot(std::uint32_t target_id) const {
  return impl_->target_snapshot(target_id);
}

}  // namespace hybrisim::bridge
