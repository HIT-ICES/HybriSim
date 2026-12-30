#include "runtime/simulated_resource_scheduler.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "utils/safe_check.hpp"

namespace {

constexpr double kTimeEpsilon = 1e-12;
constexpr double kTagEpsilon = 1e-12;

}  // namespace

namespace hybrisim::runtime {

SimulatedResourceScheduler::SimulatedResourceScheduler(
    const SimulatedResourceSchedulerConfig& config) {
  configure(config);
}

void SimulatedResourceScheduler::configure(const SimulatedResourceSchedulerConfig& config) {
  HYBRISIM_SAFE_CHECK_CONFIG(std::isfinite(config.capacity_cores) && config.capacity_cores > 0.0,
                             "SimulatedResourceScheduler: capacity_cores must be positive");
  HYBRISIM_SAFE_CHECK_CONFIG(
      std::isfinite(config.max_cores_per_request) && config.max_cores_per_request > 0.0,
      "SimulatedResourceScheduler: max_cores_per_request must be positive");
  config_ = config;
}

void SimulatedResourceScheduler::reset(std::size_t pod_count) {
  pods_.clear();
  pods_.resize(pod_count);
  completions_.clear();
}

void SimulatedResourceScheduler::submit(std::uint64_t job_id, std::size_t one_based_pod_index,
                                        double service_demand_core_s, double intrinsic_delay_s,
                                        double current_time) {
  HYBRISIM_SAFE_CHECK_INVARIANT(job_id != 0, "SimulatedResourceScheduler: job_id must be nonzero");
  HYBRISIM_SAFE_CHECK_CONFIG(std::isfinite(service_demand_core_s) && service_demand_core_s >= 0.0,
                             "SimulatedResourceScheduler: service demand must be non-negative");
  HYBRISIM_SAFE_CHECK_CONFIG(std::isfinite(intrinsic_delay_s) && intrinsic_delay_s >= 0.0,
                             "SimulatedResourceScheduler: intrinsic delay must be non-negative");

  PodState& pod = pod_or_panic(one_based_pod_index);
  advance_pod(pod, current_time);
  HYBRISIM_SAFE_CHECK_INVARIANT(
      !pod.active_by_id.contains(job_id) && !pod.delayed_by_id.contains(job_id),
      "SimulatedResourceScheduler: duplicate job id within pod");

  if (service_demand_core_s <= kTagEpsilon && intrinsic_delay_s <= kTimeEpsilon) {
    completions_.push_back({job_id, current_time});
    return;
  }

  activate_job(pod, job_id, service_demand_core_s, intrinsic_delay_s, current_time);
  advance_pod(pod, current_time);
}

bool SimulatedResourceScheduler::cancel(std::uint64_t job_id, std::size_t one_based_pod_index) {
  const PodState& pod = pod_or_panic(one_based_pod_index);
  return cancel(job_id, one_based_pod_index, pod.current_time);
}

bool SimulatedResourceScheduler::cancel(std::uint64_t job_id, std::size_t one_based_pod_index,
                                        double current_time) {
  PodState& pod = pod_or_panic(one_based_pod_index);
  advance_pod(pod, current_time);
  if (pod.active_by_id.erase(job_id) > 0) return true;
  return pod.delayed_by_id.erase(job_id) > 0;
}

void SimulatedResourceScheduler::advance(double current_time) {
  for (PodState& pod : pods_) advance_pod(pod, current_time);
}

const std::vector<SimulatedResourceCompletion>& SimulatedResourceScheduler::completions() const {
  return completions_;
}

void SimulatedResourceScheduler::clear_completions() { completions_.clear(); }

std::vector<SimulatedResourceCompletion> SimulatedResourceScheduler::take_completions() {
  std::vector<SimulatedResourceCompletion> result;
  result.swap(completions_);
  return result;
}

SimulatedResourceDiagnostics SimulatedResourceScheduler::diagnostics() const {
  SimulatedResourceDiagnostics result;
  result.capacity_cores = config_.capacity_cores * static_cast<double>(pods_.size());
  double total_queue_wait_s = 0.0;
  std::uint64_t completed_jobs = 0;
  for (const PodState& pod : pods_) {
    const std::size_t active_count = pod.active_by_id.size();
    result.running_requests += active_count;
    const double exclusive_rate = std::min(config_.capacity_cores, config_.max_cores_per_request);
    const double per_job_rate = active_count == 0 ? 0.0
                                                  : aggregate_service_rate(active_count) /
                                                        static_cast<double>(active_count);
    if (per_job_rate + kTagEpsilon < exclusive_rate) {
      result.queued_requests += active_count;
    }
    result.used_cores += aggregate_service_rate(active_count);
    total_queue_wait_s += pod.total_queue_wait_s;
    completed_jobs += pod.completed_jobs;
    result.max_queue_wait_s = std::max(result.max_queue_wait_s, pod.max_queue_wait_s);
    result.completed_service_demand_core_s += pod.completed_service_demand_core_s;
    result.state_advances += pod.state_advances;
  }
  if (result.capacity_cores > 0.0) {
    result.utilization = result.used_cores / result.capacity_cores;
  }
  if (completed_jobs > 0) {
    result.average_queue_wait_s = total_queue_wait_s / static_cast<double>(completed_jobs);
  }
  return result;
}

SimulatedResourceDiagnostics SimulatedResourceScheduler::diagnostics_at(double current_time) {
  advance(current_time);
  return diagnostics();
}

std::size_t SimulatedResourceScheduler::job_count() const {
  std::size_t count = 0;
  for (const PodState& pod : pods_) {
    count += pod.active_by_id.size() + pod.delayed_by_id.size();
  }
  return count;
}

SimulatedResourceScheduler::PodState& SimulatedResourceScheduler::pod_or_panic(
    std::size_t one_based_pod_index) {
  HYBRISIM_SAFE_CHECK_INVARIANT(one_based_pod_index > 0 && one_based_pod_index <= pods_.size(),
                                "SimulatedResourceScheduler: pod index out of range");
  return pods_[one_based_pod_index - 1];
}

const SimulatedResourceScheduler::PodState& SimulatedResourceScheduler::pod_or_panic(
    std::size_t one_based_pod_index) const {
  HYBRISIM_SAFE_CHECK_INVARIANT(one_based_pod_index > 0 && one_based_pod_index <= pods_.size(),
                                "SimulatedResourceScheduler: pod index out of range");
  return pods_[one_based_pod_index - 1];
}

void SimulatedResourceScheduler::advance_pod(PodState& pod, double current_time) {
  HYBRISIM_SAFE_CHECK_INVARIANT(current_time + kTimeEpsilon >= pod.current_time,
                                "SimulatedResourceScheduler: model time moved backwards");
  current_time = std::max(current_time, pod.current_time);

  while (true) {
    remove_stale_active_top(pod);
    remove_stale_delay_top(pod);
    const double active_at = next_active_completion_time(pod);
    const double delayed_at =
        pod.delayed.empty() ? std::numeric_limits<double>::infinity() : pod.delayed.top().ready_at;
    const double next_event = std::min(active_at, delayed_at);
    if (next_event > current_time + kTimeEpsilon) break;

    const double event_time = std::max(pod.current_time, next_event);
    const std::size_t active_count = pod.active_by_id.size();
    if (active_count > 0 && event_time > pod.current_time) {
      pod.virtual_service += per_job_service_rate(active_count) * (event_time - pod.current_time);
    }
    pod.current_time = event_time;
    ++pod.state_advances;

    remove_stale_active_top(pod);
    while (!pod.active.empty() &&
           pod.active.top().finish_tag <= pod.virtual_service + kTagEpsilon) {
      const ActiveJob completed = pod.active.top();
      pod.active.pop();
      const auto it = pod.active_by_id.find(completed.job_id);
      if (it == pod.active_by_id.end() ||
          std::abs(it->second.finish_tag - completed.finish_tag) > kTagEpsilon) {
        continue;
      }
      const double queue_wait_s =
          std::max(0.0, event_time - completed.resource_ready_at -
                            completed.service_demand_core_s /
                                std::min(config_.capacity_cores, config_.max_cores_per_request));
      pod.total_queue_wait_s += queue_wait_s;
      pod.max_queue_wait_s = std::max(pod.max_queue_wait_s, queue_wait_s);
      pod.completed_service_demand_core_s += completed.service_demand_core_s;
      ++pod.completed_jobs;
      pod.active_by_id.erase(it);
      if (completed.intrinsic_delay_s <= kTimeEpsilon) {
        completions_.push_back({completed.job_id, event_time});
      } else {
        const DelayJob delayed{event_time + completed.intrinsic_delay_s, completed.job_id};
        pod.delayed.push(delayed);
        pod.delayed_by_id.emplace(delayed.job_id, delayed);
      }
    }
    complete_due_delays(pod, event_time);
  }

  const std::size_t active_count = pod.active_by_id.size();
  if (active_count > 0 && current_time > pod.current_time) {
    pod.virtual_service += per_job_service_rate(active_count) * (current_time - pod.current_time);
  }
  pod.current_time = current_time;
  complete_due_delays(pod, current_time);
}

void SimulatedResourceScheduler::complete_due_delays(PodState& pod, double current_time) {
  remove_stale_delay_top(pod);
  while (!pod.delayed.empty() && pod.delayed.top().ready_at <= current_time + kTimeEpsilon) {
    const DelayJob job = pod.delayed.top();
    pod.delayed.pop();
    const auto it = pod.delayed_by_id.find(job.job_id);
    if (it == pod.delayed_by_id.end() ||
        std::abs(it->second.ready_at - job.ready_at) > kTimeEpsilon) {
      continue;
    }
    pod.delayed_by_id.erase(it);
    completions_.push_back({job.job_id, job.ready_at});
    remove_stale_delay_top(pod);
  }
}

void SimulatedResourceScheduler::activate_job(PodState& pod, std::uint64_t job_id,
                                              double service_demand_core_s,
                                              double intrinsic_delay_s, double current_time) {
  if (service_demand_core_s <= kTagEpsilon) {
    if (intrinsic_delay_s <= kTimeEpsilon) {
      completions_.push_back({job_id, current_time});
    } else {
      const DelayJob delayed{current_time + intrinsic_delay_s, job_id};
      pod.delayed.push(delayed);
      pod.delayed_by_id.emplace(job_id, delayed);
    }
    return;
  }
  ActiveJob active{pod.virtual_service + service_demand_core_s, service_demand_core_s, current_time,
                   intrinsic_delay_s, job_id};
  pod.active.push(active);
  pod.active_by_id.emplace(active.job_id, active);
}

double SimulatedResourceScheduler::aggregate_service_rate(std::size_t active_count) const {
  if (active_count == 0) return 0.0;
  return std::min(config_.capacity_cores,
                  config_.max_cores_per_request * static_cast<double>(active_count));
}

double SimulatedResourceScheduler::per_job_service_rate(std::size_t active_count) const {
  HYBRISIM_SAFE_CHECK_INVARIANT(active_count > 0,
                                "SimulatedResourceScheduler: per-job rate needs active work");
  return aggregate_service_rate(active_count) / static_cast<double>(active_count);
}

double SimulatedResourceScheduler::next_active_completion_time(const PodState& pod) const {
  if (pod.active.empty() || pod.active_by_id.empty()) {
    return std::numeric_limits<double>::infinity();
  }
  const double remaining = std::max(0.0, pod.active.top().finish_tag - pod.virtual_service);
  return pod.current_time + remaining / per_job_service_rate(pod.active_by_id.size());
}

void SimulatedResourceScheduler::remove_stale_active_top(PodState& pod) {
  while (!pod.active.empty()) {
    const ActiveJob& top = pod.active.top();
    const auto it = pod.active_by_id.find(top.job_id);
    if (it != pod.active_by_id.end() &&
        std::abs(it->second.finish_tag - top.finish_tag) <= kTagEpsilon) {
      break;
    }
    pod.active.pop();
  }
}

void SimulatedResourceScheduler::remove_stale_delay_top(PodState& pod) {
  while (!pod.delayed.empty()) {
    const DelayJob& top = pod.delayed.top();
    const auto it = pod.delayed_by_id.find(top.job_id);
    if (it != pod.delayed_by_id.end() &&
        std::abs(it->second.ready_at - top.ready_at) <= kTimeEpsilon) {
      break;
    }
    pod.delayed.pop();
  }
}

}  // namespace hybrisim::runtime
