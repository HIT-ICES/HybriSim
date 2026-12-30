#pragma once

#include <cstddef>
#include <cstdint>
#include <queue>
#include <unordered_map>
#include <vector>

#include "utils/export.hpp"

namespace hybrisim::runtime {

struct SimulatedResourceCompletion {
  std::uint64_t job_id = 0;
  double completed_at = 0.0;
};

// Capacity is expressed in core-seconds per model second. A request may use at
// most max_cores_per_request so an idle multi-core pod does not accidentally
// accelerate a single-threaded request by the full pod capacity.
struct SimulatedResourceSchedulerConfig {
  double capacity_cores = 1.0;
  double max_cores_per_request = 1.0;
};

struct SimulatedResourceDiagnostics {
  std::size_t running_requests = 0;
  std::size_t queued_requests = 0;
  double used_cores = 0.0;
  double capacity_cores = 0.0;
  double utilization = 0.0;
  double average_queue_wait_s = 0.0;
  double max_queue_wait_s = 0.0;
  double completed_service_demand_core_s = 0.0;
  std::uint64_t state_advances = 0;
};

// Event-driven, work-conserving processor-sharing station. Jobs are represented
// by finish tags in a virtual service clock, so advancing to an ordinary model
// time is O(pods) and each submit/complete/cancel is logarithmic in active jobs.
class MWORKS_EXPORT SimulatedResourceScheduler {
 public:
  SimulatedResourceScheduler() = default;
  explicit SimulatedResourceScheduler(const SimulatedResourceSchedulerConfig& config);

  void configure(const SimulatedResourceSchedulerConfig& config);
  void reset(std::size_t pod_count);

  void submit(std::uint64_t job_id, std::size_t one_based_pod_index, double service_demand_core_s,
              double intrinsic_delay_s, double current_time);
  bool cancel(std::uint64_t job_id, std::size_t one_based_pod_index);
  bool cancel(std::uint64_t job_id, std::size_t one_based_pod_index, double current_time);
  void advance(double current_time);

  const std::vector<SimulatedResourceCompletion>& completions() const;
  void clear_completions();
  std::vector<SimulatedResourceCompletion> take_completions();
  SimulatedResourceDiagnostics diagnostics() const;
  SimulatedResourceDiagnostics diagnostics_at(double current_time);
  std::size_t job_count() const;

 private:
  struct ActiveJob {
    double finish_tag = 0.0;
    double service_demand_core_s = 0.0;
    double resource_ready_at = 0.0;
    double intrinsic_delay_s = 0.0;
    std::uint64_t job_id = 0;
  };

  struct ActiveJobLater {
    bool operator()(const ActiveJob& lhs, const ActiveJob& rhs) const {
      if (lhs.finish_tag != rhs.finish_tag) {
        return lhs.finish_tag > rhs.finish_tag;
      }
      return lhs.job_id > rhs.job_id;
    }
  };

  struct DelayJob {
    double ready_at = 0.0;
    std::uint64_t job_id = 0;
  };

  struct DelayJobLater {
    bool operator()(const DelayJob& lhs, const DelayJob& rhs) const {
      if (lhs.ready_at != rhs.ready_at) return lhs.ready_at > rhs.ready_at;
      return lhs.job_id > rhs.job_id;
    }
  };

  struct PodState {
    double current_time = 0.0;
    double virtual_service = 0.0;
    std::priority_queue<ActiveJob, std::vector<ActiveJob>, ActiveJobLater> active;
    std::priority_queue<DelayJob, std::vector<DelayJob>, DelayJobLater> delayed;
    std::unordered_map<std::uint64_t, ActiveJob> active_by_id;
    std::unordered_map<std::uint64_t, DelayJob> delayed_by_id;
    double total_queue_wait_s = 0.0;
    double max_queue_wait_s = 0.0;
    double completed_service_demand_core_s = 0.0;
    std::uint64_t completed_jobs = 0;
    std::uint64_t state_advances = 0;
  };

  SimulatedResourceSchedulerConfig config_;
  std::vector<PodState> pods_;
  std::vector<SimulatedResourceCompletion> completions_;

  PodState& pod_or_panic(std::size_t one_based_pod_index);
  const PodState& pod_or_panic(std::size_t one_based_pod_index) const;
  void advance_pod(PodState& pod, double current_time);
  void complete_due_delays(PodState& pod, double current_time);
  void activate_job(PodState& pod, std::uint64_t job_id, double service_demand_core_s,
                    double intrinsic_delay_s, double current_time);
  double aggregate_service_rate(std::size_t active_count) const;
  double per_job_service_rate(std::size_t active_count) const;
  double next_active_completion_time(const PodState& pod) const;
  void remove_stale_active_top(PodState& pod);
  void remove_stale_delay_top(PodState& pod);
};

}  // namespace hybrisim::runtime
