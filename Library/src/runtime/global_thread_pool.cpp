#include "runtime/global_thread_pool.hpp"
#include "runtime/sim_runtime_config.hpp"
#include "tools/random_distributions.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <thread>

namespace hybrisim::runtime {

namespace {
using hybrisim::util::LoggerFactory;
LoggerFactory logger("GlobalThreadPool");

template <typename T>
void update_max(std::atomic<T>& target, T value) {
  T current = target.load(std::memory_order_relaxed);
  while (current < value &&
         !target.compare_exchange_weak(current, value, std::memory_order_relaxed)) {
  }
}

std::int32_t to_modelica_integer(std::size_t value) {
  return static_cast<std::int32_t>(
      std::min(value, static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())));
}

}  // namespace

GlobalThreadPool& GlobalThreadPool::runtime_instance() {
  static GlobalThreadPool pool;
  return pool;
}


void GlobalThreadPool::init(std::size_t worker_count,
                            std::size_t max_queued_tasks) {
  std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
  if (initialized_.load(std::memory_order_acquire)) return;

  HYBRISIM_SAFE_CHECK_CONFIG(worker_count > 0,
                              "GlobalThreadPool: worker_count must be positive");
  HYBRISIM_SAFE_CHECK_CONFIG(max_queued_tasks > 0,
      "GlobalThreadPool: max_queued_tasks must be positive");
  {
    std::lock_guard<std::mutex> lock(mutex_);
    stopping_.store(false, std::memory_order_release);
    tasks_.clear();
  }
  active_tasks_.store(0, std::memory_order_release);
  running_tasks_.store(0, std::memory_order_release);
  submitted_tasks_.store(0, std::memory_order_release);
  started_tasks_.store(0, std::memory_order_release);
  completed_tasks_.store(0, std::memory_order_release);
  rejected_tasks_.store(0, std::memory_order_release);
  total_queue_wait_ns_.store(0, std::memory_order_release);
  max_queue_wait_ns_.store(0, std::memory_order_release);
  max_queued_tasks_.store(0, std::memory_order_release);
  queue_capacity_.store(max_queued_tasks, std::memory_order_release);

  try {
    workers_.reserve(worker_count);
    constexpr std::uint64_t stream_base = 1ULL;
    for (std::size_t i = 0; i < worker_count; ++i) {
      workers_.emplace_back([this, stream_id = stream_base + i]() {
        hybrisim::tools::set_random_thread_stream(stream_id);
        worker_loop();
      });
    }
  } catch (...) {
    stopping_.store(true, std::memory_order_release);
    cv_.notify_all();
    for (auto& worker : workers_) {
      if (worker.joinable()) worker.join();
    }
    workers_.clear();
    worker_count_.store(0, std::memory_order_release);
    throw;
  }

  worker_count_.store(worker_count, std::memory_order_release);
  initialized_.store(true, std::memory_order_release);
  HYBRISIM_INFO_LOG(
      logger, "GlobalThreadPool started: workers={} queue_capacity={}",
      worker_count, max_queued_tasks);
}

void GlobalThreadPool::shutdown() {
  std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
  if (!initialized_.load(std::memory_order_acquire)) return;

  {
    std::lock_guard<std::mutex> lock(mutex_);
    stopping_.store(true, std::memory_order_release);
  }
  cv_.notify_all();

  for (auto& worker : workers_) {
    if (worker.joinable()) worker.join();
  }
  workers_.clear();
  worker_count_.store(0, std::memory_order_release);
  active_tasks_.store(0, std::memory_order_release);
  initialized_.store(false, std::memory_order_release);
  queue_capacity_.store(0, std::memory_order_release);
}

void GlobalThreadPool::reset() {
  shutdown();
}

GlobalThreadPool::~GlobalThreadPool() {
  shutdown();
}


bool GlobalThreadPool::enqueue(std::function<void()> task) {
  const auto enqueued_at = Clock::now();
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!initialized_.load(std::memory_order_acquire) ||
        stopping_.load(std::memory_order_acquire)) {
      rejected_tasks_.fetch_add(1, std::memory_order_relaxed);
      HYBRISIM_DEBUG_LOG(logger, "GlobalThreadPool rejected a task while stopped");
      return false;
    }
    const std::size_t capacity =
        queue_capacity_.load(std::memory_order_relaxed);
    if (tasks_.size() >= capacity) {
      const auto rejected =
          rejected_tasks_.fetch_add(1, std::memory_order_relaxed) + 1;
      if (hybrisim::util::should_log_sample(rejected)) {
        HYBRISIM_WARN_LOG(
            logger,
            "GlobalThreadPool queue capacity reached: rejected={} queued={} capacity={}",
            rejected, tasks_.size(), capacity);
      }
      return false;
    }
    active_tasks_.fetch_add(1, std::memory_order_relaxed);
    submitted_tasks_.fetch_add(1, std::memory_order_relaxed);
    tasks_.push_back(TaskItem{std::move(task), enqueued_at});
    update_max(max_queued_tasks_, tasks_.size());
  }
  cv_.notify_one();
  return true;
}

std::size_t GlobalThreadPool::active_count() const {
  return active_tasks_.load(std::memory_order_relaxed);
}

std::size_t GlobalThreadPool::queued_count() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return tasks_.size();
}

GlobalThreadPoolDiagnostics GlobalThreadPool::diagnostics() const {
  GlobalThreadPoolDiagnostics result;
  result.worker_count = worker_count_.load(std::memory_order_relaxed);
  result.active_tasks = active_tasks_.load(std::memory_order_relaxed);
  result.running_tasks = running_tasks_.load(std::memory_order_relaxed);
  {
    std::lock_guard<std::mutex> lock(mutex_);
    result.queued_tasks = tasks_.size();
  }
  result.max_queued_tasks = max_queued_tasks_.load(std::memory_order_relaxed);
  result.queue_capacity = queue_capacity_.load(std::memory_order_relaxed);
  result.submitted_tasks = submitted_tasks_.load(std::memory_order_relaxed);
  result.completed_tasks = completed_tasks_.load(std::memory_order_relaxed);
  result.rejected_tasks = rejected_tasks_.load(std::memory_order_relaxed);
  const auto started = started_tasks_.load(std::memory_order_relaxed);
  const auto total_wait_ns = total_queue_wait_ns_.load(std::memory_order_relaxed);
  result.average_queue_wait_ms = started == 0
                                     ? 0.0
                                     : static_cast<double>(total_wait_ns) /
                                           static_cast<double>(started) / 1e6;
  result.max_queue_wait_ms =
      static_cast<double>(max_queue_wait_ns_.load(std::memory_order_relaxed)) / 1e6;
  return result;
}

void GlobalThreadPool::worker_loop() {
  for (;;) {
    TaskItem item;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      cv_.wait(lock, [this]() {
        return stopping_.load(std::memory_order_acquire) || !tasks_.empty();
      });
      if (stopping_.load(std::memory_order_acquire) && tasks_.empty()) return;
      item = std::move(tasks_.front());
      tasks_.pop_front();
    }
    const auto queue_wait_ns = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            Clock::now() - item.enqueued_at)
            .count());
    total_queue_wait_ns_.fetch_add(queue_wait_ns, std::memory_order_relaxed);
    update_max(max_queue_wait_ns_, queue_wait_ns);
    started_tasks_.fetch_add(1, std::memory_order_relaxed);
    running_tasks_.fetch_add(1, std::memory_order_relaxed);
    try {
      item.task();
    } catch (const std::exception& ex) {
      logger.error("Global thread-pool task failed: error={}", ex.what());
    } catch (...) {
      logger.error("Global thread-pool task failed with unknown exception");
    }
    running_tasks_.fetch_sub(1, std::memory_order_relaxed);
    completed_tasks_.fetch_add(1, std::memory_order_relaxed);
    active_tasks_.fetch_sub(1, std::memory_order_relaxed);
  }
}

void ensure_global_thread_pools() {
  const auto& config = sim_runtime_config();
  GlobalThreadPool::runtime_instance().init(
      static_cast<std::size_t>(config.runtime_worker_count),
      static_cast<std::size_t>(config.runtime_max_queued_tasks));
}

void reset_global_thread_pools() {
  GlobalThreadPool::runtime_instance().reset();
}

extern "C" MWORKS_EXPORT void global_thread_pool_get_diagnostics(
    std::int32_t* worker_count, std::int32_t* active_tasks,
    std::int32_t* running_tasks, std::int32_t* queued_tasks,
    std::int32_t* max_queued_tasks,
    double* submitted_tasks, double* completed_tasks,
    double* average_queue_wait_ms, double* max_queue_wait_ms) {
  HYBRISIM_SAFE_CHECK_API(
      worker_count != nullptr && active_tasks != nullptr && running_tasks != nullptr &&
          queued_tasks != nullptr && max_queued_tasks != nullptr &&
          submitted_tasks != nullptr && completed_tasks != nullptr &&
          average_queue_wait_ms != nullptr && max_queue_wait_ms != nullptr,
      "GlobalThreadPool: diagnostics output pointer must not be null");
  const auto d = GlobalThreadPool::runtime_instance().diagnostics();
  *worker_count = to_modelica_integer(d.worker_count);
  *active_tasks = to_modelica_integer(d.active_tasks);
  *running_tasks = to_modelica_integer(d.running_tasks);
  *queued_tasks = to_modelica_integer(d.queued_tasks);
  *max_queued_tasks = to_modelica_integer(d.max_queued_tasks);
  *submitted_tasks = static_cast<double>(d.submitted_tasks);
  *completed_tasks = static_cast<double>(d.completed_tasks);
  *average_queue_wait_ms = d.average_queue_wait_ms;
  *max_queue_wait_ms = d.max_queue_wait_ms;
}

}  // namespace hybrisim::runtime
