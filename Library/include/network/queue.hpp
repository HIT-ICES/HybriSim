#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "network/queue_config.hpp"
#include "utils/safe_check.hpp"

namespace hybrisim::network {

/**
 * @brief 动态容量的环形队列基类，封装 push/pop/统计等常用操作。
 * @tparam SlotType 队列元素类型，通常为包含仿真数据的结构体。
 *
 * 内部存储使用动态分配的数组，支持自动扩容（翻倍增长）。
 * 初始容量通过 reset() 设置，当 push 时队列满会自动扩容至 kQueueMaxCapacity 上限。
 */
template <typename SlotType>
class DynamicRingQueue {
 public:
  DynamicRingQueue() = default;

  // 禁止拷贝（持有动态资源）
  DynamicRingQueue(const DynamicRingQueue&) = delete;
  DynamicRingQueue& operator=(const DynamicRingQueue&) = delete;

  DynamicRingQueue(DynamicRingQueue&&) noexcept = default;
  DynamicRingQueue& operator=(DynamicRingQueue&&) noexcept = default;
  ~DynamicRingQueue() = default;

  /**
   * @brief 重置队列状态，使用默认初始容量 kQueueDefaultCapacity。
   *
   * 使用 copy-and-swap 模式：先分配新内存再释放旧内存，保证异常安全。
   * 队列会根据需要自动扩容，无需预先指定容量。
   */
  void reset() {
    auto new_data = std::make_unique<SlotType[]>(kQueueDefaultCapacity);
    data_ = std::move(new_data);
    capacity_ = kQueueDefaultCapacity;
    head_ = 0;
    tail_ = 0;
    count_ = 0;
    drop_count_ = 0;
  }

  /**
   * @brief 向队列尾部添加一个元素，队列满时自动扩容。
   * @return true 成功入队，false 扩容失败（达到上限）后丢弃。
   */
  bool push(const SlotType& slot) {
    return pushImpl(slot);
  }

  /**
   * @brief 向队列尾部添加一个元素（右值引用版本），队列满时自动扩容。
   */
  bool push(SlotType&& slot) {
    return pushImpl(std::move(slot));
  }

  /**
   * @brief 从队列头部弹出一个满足条件的元素（值返回，避免悬垂指针）。
   */
  template <typename Predicate>
  std::optional<SlotType> popIf(Predicate&& predicate) {
    if (count_ == 0) return std::nullopt;
    SlotType& slot = data_[head_];
    if (!predicate(slot)) return std::nullopt;
    SlotType out = std::move(slot);
    head_ = (head_ + 1) % capacity_;
    count_ -= 1;
    return out;
  }

  /**
   * @brief 从队列头部弹出一个元素，不进行条件检查。
   */
  std::optional<SlotType> popFront() {
    return popIf([](SlotType&) { return true; });
  }

  /**
   * @brief Remove the first matching element while preserving FIFO order.
   *
   * This is intentionally O(n) and is used only by low-frequency timeout and
   * shutdown cancellation paths.
   */
  template <typename Predicate>
  std::optional<SlotType> removeFirstIf(Predicate&& predicate) {
    for (std::size_t offset = 0; offset < count_; ++offset) {
      const std::size_t index = (head_ + offset) % capacity_;
      if (!predicate(data_[index])) continue;

      SlotType removed = std::move(data_[index]);
      for (std::size_t move_offset = offset; move_offset + 1 < count_;
           ++move_offset) {
        const std::size_t destination = (head_ + move_offset) % capacity_;
        const std::size_t source = (head_ + move_offset + 1) % capacity_;
        data_[destination] = std::move(data_[source]);
      }
      tail_ = (tail_ + capacity_ - 1) % capacity_;
      count_ -= 1;
      return removed;
    }
    return std::nullopt;
  }

  /**
   * @brief 获取队列中当前元素数量。
   */
  std::size_t size() const { return count_; }

  /**
   * @brief 获取队列当前容量。
   */
  std::size_t capacity() const { return capacity_; }

  /**
   * @brief 获取因队列满而丢弃的元素数量。
   */
  std::int32_t dropCount() const { return drop_count_; }

 private:
  template <typename Value>
  bool pushImpl(Value&& slot) {
    if (count_ >= capacity_) {
      grow();
      if (count_ >= capacity_) {
        drop_count_ += 1;
        return false;
      }
    }
    data_[tail_] = std::forward<Value>(slot);
    tail_ = (tail_ + 1) % capacity_;
    count_ += 1;
    return true;
  }

  /**
   * @brief 自动翻倍扩容。将现有元素从 head 开始顺序排列到新数组中。
   * 如果达到 kQueueMaxCapacity 上限则不做任何操作。
   */
  void grow() {
    HYBRISIM_SAFE_CHECK_CONFIG(capacity_ > 0, "DynamicRingQueue::grow() called with uninitialized capacity (0). Did you forget to call reset()?");
    const std::size_t new_cap = capacity_ * 2;
    if (new_cap > kQueueMaxCapacity) return;  // 达到上限，不扩容
    auto new_data = std::make_unique<SlotType[]>(new_cap);
    // 拷贝现有元素到新数组（从 head 开始顺序排列）
    for (std::size_t i = 0; i < count_; ++i) {
      new_data[i] = std::move(data_[(head_ + i) % capacity_]);
    }
    data_ = std::move(new_data);
    head_ = 0;
    tail_ = count_;
    capacity_ = new_cap;
  }

 protected:
  std::unique_ptr<SlotType[]> data_;  // 动态分配的数组
  std::size_t head_{0};               // 读指针
  std::size_t tail_{0};               // 写指针
  std::size_t count_{0};              // 当前元素数量
  std::size_t capacity_{0};           // 当前容量（0 表示未初始化）
  std::int32_t drop_count_{0};        // 丢弃计数
};

}  // namespace hybrisim::network
