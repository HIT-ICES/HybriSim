#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>

#include "network/queue.hpp"
#include "network/queue_config.hpp"

namespace hybrisim::network {

/**
 * Multi-producer/single-consumer queue for asynchronous runtime ingress.
 *
 * Producers append to an inbox protected only from other producers. The
 * simulation thread drains a private queue and, when it becomes empty, uses a
 * non-blocking O(1) swap to take ownership of the current inbox. Consequently
 * the 10 kHz Modelica poller never waits for an OS thread and never repeatedly
 * reacquires the same mutex ahead of a producer that is trying to publish a
 * completed request.
 */
template <typename SlotType>
class AsyncIngressQueue {
 public:
  AsyncIngressQueue() { reset(); }

  AsyncIngressQueue(const AsyncIngressQueue&) = delete;
  AsyncIngressQueue& operator=(const AsyncIngressQueue&) = delete;

  void reset() {
    std::lock_guard lock(inbox_mutex_);
    inbox_.reset();
    ready_.reset();
    size_.store(0, std::memory_order_release);
    drop_count_.store(0, std::memory_order_release);
  }

  bool push(const SlotType& slot) { return push_impl(slot); }
  bool push(SlotType&& slot) { return push_impl(std::move(slot)); }

  std::optional<SlotType> popFront() {
    if (ready_.size() == 0) {
      std::unique_lock lock(inbox_mutex_, std::try_to_lock);
      if (!lock.owns_lock() || inbox_.size() == 0) return std::nullopt;
      std::swap(ready_, inbox_);
    }
    auto result = ready_.popFront();
    if (result.has_value()) size_.fetch_sub(1, std::memory_order_relaxed);
    return result;
  }

  std::size_t size() const noexcept { return size_.load(std::memory_order_relaxed); }

  std::int32_t dropCount() const noexcept {
    return static_cast<std::int32_t>(drop_count_.load(std::memory_order_relaxed));
  }

 private:
  template <typename Value>
  bool push_impl(Value&& slot) {
    std::size_t current = size_.load(std::memory_order_relaxed);
    while (current < kQueueMaxCapacity &&
           !size_.compare_exchange_weak(current, current + 1, std::memory_order_acq_rel,
                                        std::memory_order_relaxed)) {
    }
    if (current >= kQueueMaxCapacity) {
      drop_count_.fetch_add(1, std::memory_order_relaxed);
      return false;
    }

    bool pushed = false;
    {
      std::lock_guard lock(inbox_mutex_);
      pushed = inbox_.push(std::forward<Value>(slot));
    }
    if (!pushed) {
      size_.fetch_sub(1, std::memory_order_relaxed);
      drop_count_.fetch_add(1, std::memory_order_relaxed);
    }
    return pushed;
  }

  mutable std::mutex inbox_mutex_;
  DynamicRingQueue<SlotType> inbox_;
  DynamicRingQueue<SlotType> ready_;
  std::atomic<std::size_t> size_{0};
  std::atomic<std::uint64_t> drop_count_{0};
};

}  // namespace hybrisim::network
