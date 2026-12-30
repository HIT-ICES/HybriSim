#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "utils/export.hpp"

namespace hybrisim::runtime {

struct GlobalThreadPoolDiagnostics {
  std::size_t worker_count = 0;
  std::size_t active_tasks = 0;
  std::size_t running_tasks = 0;
  std::size_t queued_tasks = 0;
  std::size_t max_queued_tasks = 0;
  std::size_t queue_capacity = 0;
  std::uint64_t submitted_tasks = 0;
  std::uint64_t completed_tasks = 0;
  std::uint64_t rejected_tasks = 0;
  double average_queue_wait_ms = 0.0;
  double max_queue_wait_ms = 0.0;
};

/**
 * @brief 全局共享线程池（单例模式）。
 *
 * 所有 PodGroup 和 User runtime 共享同一个后台任务线程池。
 *
 * 线程安全：所有公开方法均为线程安全。
 */
class MWORKS_EXPORT GlobalThreadPool {
 public:
  /// 获取 runtime 任务线程池单例（Pod/User runtime 异步处理与真实 HTTP 出站）
  static GlobalThreadPool& runtime_instance();
  /// 初始化线程池（仅首次调用生效）；等待队列达到容量后 enqueue 返回 false。
  void init(std::size_t worker_count,
            std::size_t max_queued_tasks = 65536);

  /// 关闭线程池（等待所有任务完成后退出）
  void shutdown();

  /// Drain and return the pool to its pre-init state for a new scenario.
  void reset();

  /// 提交任务到线程池；线程池关闭中时返回 false
  bool enqueue(std::function<void()> task);

  /// 当前活跃任务数（近似值）
  std::size_t active_count() const;

  /// 当前等待执行的任务数（近似值）
  std::size_t queued_count() const;

  GlobalThreadPoolDiagnostics diagnostics() const;

  GlobalThreadPool(const GlobalThreadPool&) = delete;
  GlobalThreadPool& operator=(const GlobalThreadPool&) = delete;

 private:
  using Clock = std::chrono::steady_clock;
  struct TaskItem {
    std::function<void()> task;
    Clock::time_point enqueued_at;
  };

  GlobalThreadPool() = default;
  ~GlobalThreadPool();

  void worker_loop();

  std::vector<std::thread> workers_;
  std::deque<TaskItem> tasks_;
  mutable std::mutex mutex_;
  std::mutex lifecycle_mutex_;
  std::condition_variable cv_;
  std::atomic<bool> stopping_{false};
  std::atomic<std::size_t> active_tasks_{0};
  std::atomic<std::size_t> worker_count_{0};
  std::atomic<std::size_t> running_tasks_{0};
  std::atomic<std::uint64_t> submitted_tasks_{0};
  std::atomic<std::uint64_t> started_tasks_{0};
  std::atomic<std::uint64_t> completed_tasks_{0};
  std::atomic<std::uint64_t> rejected_tasks_{0};
  std::atomic<std::uint64_t> total_queue_wait_ns_{0};
  std::atomic<std::uint64_t> max_queue_wait_ns_{0};
  std::atomic<std::size_t> max_queued_tasks_{0};
  std::atomic<std::size_t> queue_capacity_{0};
  std::atomic<bool> initialized_{false};
};

extern "C" MWORKS_EXPORT void global_thread_pool_get_diagnostics(
    std::int32_t* worker_count, std::int32_t* active_tasks,
    std::int32_t* running_tasks, std::int32_t* queued_tasks,
    std::int32_t* max_queued_tasks,
    double* submitted_tasks, double* completed_tasks,
    double* average_queue_wait_ms, double* max_queue_wait_ms);

/// Initialize the shared runtime pool from the current scenario config.
void ensure_global_thread_pools();

/// Shutdown the runtime pool and clear queued tasks.
void reset_global_thread_pools();

}  // namespace hybrisim::runtime
