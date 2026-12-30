#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "bridge/bridge_protocol.hpp"
#include "mworks/mo_type.h"
#include "network/async_ingress_queue.hpp"
#include "network/queue.hpp"
#include "policy/pod_policy.hpp"
#include "runtime/simulated_resource_scheduler.hpp"
#include "utils/common.hpp"
#include "utils/export.hpp"

namespace hybrisim::runtime {

enum class SubmitKind : std::int32_t {
  None = 0,
  UpstreamRequest = 1,
  DownstreamResponse = 2,
  BridgeInterceptResponse = 3,
};

struct ReadyPacketSlot {
  hybrisim::NetPackageRecord record;
  std::string to_service_name;
  // Only simulated-service downstream outputs own an entry in pending_downstream_.
  // Bridge-intercepted calls have their own cancellation lifecycle.
  bool owns_simulated_downstream_context = false;
  // Present only for a real caller's Bridge-intercepted downstream request.
  // Ordinary real-service completions and simulated outputs remain immediate.
  std::chrono::steady_clock::time_point bridge_received_at{};
};

struct RuntimeDiagnostics {
  std::int32_t inflight_count = 0;
  std::int32_t running_task_count = 0;
  std::int32_t pending_task_count = 0;
  std::int32_t ready_queue_size = 0;
  std::int32_t ready_queue_drop_count = 0;
  std::int32_t resource_running_request_count = 0;
  std::int32_t resource_contended_request_count = 0;
  double resource_used_cores = 0.0;
  double resource_capacity_cores = 0.0;
  double resource_utilization = 0.0;
  double resource_average_queue_wait_s = 0.0;
  double resource_max_queue_wait_s = 0.0;
  double resource_completed_demand_core_s = 0.0;
  std::int32_t bridge_execute_active = 0;
  std::int32_t bridge_completion_pending = 0;
  std::int32_t bridge_intercept_pending = 0;
  double bridge_execute_submitted = 0.0;
  double bridge_execute_completed = 0.0;
  double bridge_intercept_received = 0.0;
  double bridge_protocol_failures = 0.0;
  double bridge_frames_sent = 0.0;
  double bridge_frames_received = 0.0;
  double bridge_iocp_wakeups = 0.0;
  double bridge_send_queue_rejections = 0.0;
};

class ReadyPacketQueue : public hybrisim::network::DynamicRingQueue<ReadyPacketSlot> {
 public:
  static ReadyPacketQueue init();

  std::size_t pop_batch(std::vector<ReadyPacketSlot>* output, std::size_t max_count) {
    if (output == nullptr) return 0;
    output->clear();
    if (max_count == 0) return 0;
    output->reserve(max_count);
    while (output->size() < max_count) {
      auto slot = popFront();
      if (!slot.has_value()) break;
      output->push_back(std::move(*slot));
    }
    return output->size();
  }
};

class RealReadyPacketQueue : public hybrisim::network::AsyncIngressQueue<ReadyPacketSlot> {
 public:
  std::size_t pop_batch(std::vector<ReadyPacketSlot>* output, std::size_t max_count) {
    if (output == nullptr) return 0;
    output->clear();
    if (max_count == 0) return 0;
    output->reserve(max_count);
    while (output->size() < max_count) {
      auto slot = popFront();
      if (!slot.has_value()) break;
      output->push_back(std::move(*slot));
    }
    return output->size();
  }
};

struct PendingDownstreamContext {
  hybrisim::NetPackageRecord upstream_request;
  double upstream_payload_id = 0.0;
  std::int32_t pod_index = 0;
  double pod_ip = 0.0;
  std::int32_t operation_index = -1;       // -1 = service-level simulated config
  std::int32_t next_downstream_index = 0;  // 下一个待处理的下游索引（0-based）
                                           // 等于 downstreams.size() 时表示全部处理完毕
  double expiry_time = 0.0;
};

struct PendingDownstreamExpiry {
  double expiry_time = 0.0;
  double request_id = 0.0;

  bool operator>(const PendingDownstreamExpiry& other) const {
    return expiry_time > other.expiry_time;
  }
};

struct ExpiredDownstreamTombstone {
  double timeout_time = 0.0;
  double expires_at = 0.0;
};

class MWORKS_EXPORT HybridPodRuntime {
 public:
  HybridPodRuntime(std::string pod_name, hybrisim::policy::PodRuntimeConfig config);
  ~HybridPodRuntime();

  void begin_shutdown();
  void update_pods(std::int32_t pod_count, const double* pod_ips, std::int32_t array_size);
  std::int32_t submit_incoming(const hybrisim::NetPackageRecord& packet, SubmitKind* kind_out,
                               double current_time);
  bool pop_ready(ReadyPacketSlot* out);
  std::size_t begin_pop_ready_batch(std::size_t max_count, double current_time);
  bool take_ready_batch_item(std::size_t zero_based_index, ReadyPacketSlot* out,
                             double current_time);
  std::int32_t ready_queue_size() const;
  std::int32_t ready_queue_drop_count() const;
  std::int32_t inflight_count() const;
  RuntimeDiagnostics get_diagnostics() const;
  RuntimeDiagnostics get_diagnostics_at(double current_time);
  bool enqueue_bridge_intercept(std::uint64_t correlation_id, bridge::InterceptRequest request);
  void cancel_bridge_intercept(std::uint64_t correlation_id) noexcept;

 private:
  struct RuntimeAsyncState;
  struct RealRequestContext;

  std::string pod_name_;
  hybrisim::policy::PodRuntimeConfig config_;
  std::shared_ptr<RuntimeAsyncState> async_state_;
  std::vector<double> pod_ips_;
  std::multimap<
      std::pair<std::chrono::steady_clock::time_point, std::uint64_t>, ReadyPacketSlot>
      pending_bridge_ingress_;
  std::multimap<std::pair<double, std::uint64_t>, ReadyPacketSlot> delayed_bridge_ingress_;
  std::uint64_t bridge_ingress_sequence_ = 0;
  std::multimap<std::pair<double, std::uint64_t>, ReadyPacketSlot> delayed_ready_;
  std::uint64_t delayed_sequence_ = 0;
  std::vector<ReadyPacketSlot> ready_batch_;
  std::size_t ready_batch_next_ = 0;
  std::unordered_map<double, PendingDownstreamContext> pending_downstream_;
  std::priority_queue<PendingDownstreamExpiry, std::vector<PendingDownstreamExpiry>,
                      std::greater<PendingDownstreamExpiry>>
      pending_downstream_expiry_;
  std::unordered_map<double, ExpiredDownstreamTombstone> expired_downstream_tombstones_;
  std::unordered_map<double, std::uint64_t> pending_bridge_intercepts_;
  std::unordered_map<std::uint64_t, double> bridge_intercept_requests_;
  std::unordered_set<double> cancelled_bridge_requests_;
  std::deque<double> cancelled_bridge_request_order_;
  struct ResourceJobOutputState {
    std::optional<ReadyPacketSlot> output;
    bool resource_completed = false;
    double resource_completed_at = 0.0;
    std::size_t one_based_pod_index = 0;
  };
  SimulatedResourceScheduler resource_scheduler_;
  std::unordered_map<std::uint64_t, ResourceJobOutputState> resource_job_outputs_;
  std::uint64_t next_resource_job_id_ = 1;

  void validate_config() const;
  double pod_ip_or_panic(std::int32_t pod_index) const;
  void start_downstream_timeout_locked(double request_id, double current_time);
  bool enqueue_ready_or_drop(const hybrisim::NetPackageRecord& packet,
                             const std::string& to_service_name);
  void enqueue_ready_at(const hybrisim::NetPackageRecord& packet,
                        const std::string& to_service_name, double ready_at);
  void enqueue_ready_at_locked(ReadyPacketSlot slot, double ready_at);
  void release_due_ready_locked(double current_time);
  void expire_pending_downstream_locked(double current_time);
  bool cancel_owned_output_locked(double request_id, double current_time);
  void prune_expired_downstream_tombstones_locked(double current_time);
  void drop_all_owned_payloads_locked();
  std::uint64_t submit_resource_job_locked(std::size_t one_based_pod_index,
                                           double service_demand_core_s, double intrinsic_delay_s,
                                           double current_time);
  void drain_resource_completions_locked();
  void publish_simulated_output(std::uint64_t resource_job_id, ReadyPacketSlot output);
  void cancel_resource_job(std::uint64_t resource_job_id, double current_time);
  bool cancel_ready_request(double request_id);
  void mark_task_started();
  void complete_running_task();
  void cancel_queued_task();
  void wait_for_active_tasks_zero();

  void submit_real_upstream_async(hybrisim::NetPackageRecord packet, std::int32_t pod_index,
                                  double pod_ip);
  static void finish_real_upstream_once(const std::shared_ptr<RuntimeAsyncState>& state,
                                        const std::shared_ptr<RealRequestContext>& context,
                                        bridge::ExecuteResult result) noexcept;

  // ── 模拟微服务处理方法 ──
  void handle_upstream_request_simulated(hybrisim::NetPackageRecord packet, std::int32_t pod_index,
                                         double pod_ip, std::int32_t operation_index,
                                         std::uint64_t resource_job_id);
  void handle_downstream_response_simulated(hybrisim::NetPackageRecord packet,
                                            PendingDownstreamContext pending_ctx,
                                            std::uint64_t resource_job_id);
};

MWORKS_EXPORT void begin_all_hybrid_pod_runtime_shutdown();
MWORKS_EXPORT void reset_all_hybrid_pod_runtimes();

}  // namespace hybrisim::runtime

extern "C" {

MWORKS_EXPORT MoReal hybrid_pod_runtime_create(MoString pod_name_ptr);
MWORKS_EXPORT void hybrid_pod_runtime_update_pods(MoReal cred, MoInteger pod_count,
                                                  MoReal pod_ips_cred);
MWORKS_EXPORT MoBoolean hybrid_pod_runtime_submit_incoming(MoReal cred, MoReal pkg_cred,
                                                           MoReal current_time,
                                                           MoInteger* submit_kind,
                                                           MoInteger* assigned_pod_index);
MWORKS_EXPORT MoInteger hybrid_pod_runtime_begin_pop_ready_batch(MoReal cred, MoInteger max_count,
                                                                 MoReal current_time);
MWORKS_EXPORT MoBoolean hybrid_pod_runtime_take_ready_batch_item(MoReal cred,
                                                                 MoInteger one_based_index,
                                                                 MoReal current_time,
                                                                 MoReal* pkg_cred,
                                                                 MoString* to_service_name);
MWORKS_EXPORT MoInteger hybrid_pod_runtime_ready_queue_size(MoReal cred);
MWORKS_EXPORT MoInteger hybrid_pod_runtime_ready_queue_drop_count(MoReal cred);
MWORKS_EXPORT MoInteger hybrid_pod_runtime_inflight_count(MoReal cred);
MWORKS_EXPORT void hybrid_pod_runtime_get_diagnostics(
    MoReal cred, MoReal current_time, MoInteger* inflight, MoInteger* running_tasks,
    MoInteger* pending_tasks, MoInteger* queue_size, MoInteger* queue_drops,
    MoInteger* resource_running_requests, MoInteger* resource_contended_requests,
    MoReal* resource_used_cores, MoReal* resource_capacity_cores, MoReal* resource_utilization,
    MoReal* resource_average_queue_wait_s, MoReal* resource_max_queue_wait_s,
    MoReal* resource_completed_demand_core_s, MoInteger* bridge_execute_active,
    MoInteger* bridge_completion_pending, MoInteger* bridge_intercept_pending,
    MoReal* bridge_execute_submitted, MoReal* bridge_execute_completed,
    MoReal* bridge_intercept_received, MoReal* bridge_protocol_failures, MoReal* bridge_frames_sent,
    MoReal* bridge_frames_received, MoReal* bridge_iocp_wakeups,
    MoReal* bridge_send_queue_rejections);
MWORKS_EXPORT void hybrid_pod_runtime_destroy(MoReal cred);

}  // extern "C"
