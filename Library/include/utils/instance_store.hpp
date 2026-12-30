#pragma once

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "utils/common.hpp"
#include "utils/safe_check.hpp"

namespace hybrisim {

/**
 * @brief 固定容量的实例存储池，自动管理 slot 分配与释放。
 *
 * 使用连续数组存储实例，通过 alloc() 获取空闲 slot 索引作为 cred，
 * 通过 get() 按索引访问实例。替代原来分散在各 .cpp 中的
 * g_queues + g_cred_map + ensure_init 模式。
 *
 * @tparam T 实例类型
 * @tparam MaxInstances 最大实例数量
 */
template <typename T, std::size_t MaxInstances>
class InstanceStore {
 public:
  InstanceStore() { used_.fill(false); }

  // 禁止拷贝
  InstanceStore(const InstanceStore&) = delete;
  InstanceStore& operator=(const InstanceStore&) = delete;

  /**
   * @brief 分配一个空闲 slot。
   * @return slot 索引，失败返回 kInvalidSlot。
   */
  std::size_t alloc() {
    for (std::size_t i = 0; i < MaxInstances; ++i) {
      if (!used_[i]) {
        used_[i] = true;
        return i;
      }
    }
    return kInvalidSlot;
  }

  /**
   * @brief 通过索引获取实例指针。
   * @param index slot 索引（即 cred 值）。
   * @return 实例指针，索引越界或未分配返回 nullptr。
   */
  T* get(std::size_t index) {
    if (index >= MaxInstances || !used_[index]) return nullptr;
    return &instances_[index];
  }

  const T* get(std::size_t index) const {
    if (index >= MaxInstances || !used_[index]) return nullptr;
    return &instances_[index];
  }

  /**
   * @brief 释放 slot，标记为未使用。
   */
  void free(std::size_t index) {
    if (index < MaxInstances && used_[index]) {
      instances_[index] = T{};
      used_[index] = false;
    }
  }

  bool is_used(std::size_t index) const { return index < MaxInstances && used_[index]; }

  static constexpr std::size_t maxInstances() { return MaxInstances; }

 private:
  std::array<T, MaxInstances> instances_{};
  std::array<bool, MaxInstances> used_{};
};

/**
 * @brief 指针版本的实例存储池，用于存储 std::unique_ptr 管理的对象。
 *
 * 适用于实例需要动态创建（如 HybridPodRuntime）的场景。
 */
template <typename T, std::size_t MaxInstances>
class PtrInstanceStore {
 public:
  PtrInstanceStore() {
    used_.fill(false);
    generations_.fill(0);
  }

  PtrInstanceStore(const PtrInstanceStore&) = delete;
  PtrInstanceStore& operator=(const PtrInstanceStore&) = delete;

  std::size_t alloc() {
    for (std::size_t i = 0; i < MaxInstances; ++i) {
      if (!used_[i] && generations_[i] < kMaxGeneration) {
        ++generations_[i];
        used_[i] = true;
        return i;
      }
    }
    return kInvalidSlot;
  }

  T* get(std::size_t index) {
    if (index >= MaxInstances || !used_[index]) return nullptr;
    return ptrs_[index].get();
  }

  const T* get(std::size_t index) const {
    if (index >= MaxInstances || !used_[index]) return nullptr;
    return ptrs_[index].get();
  }

  /**
   * @brief Return an exact-double credential containing slot and generation.
   *
   * Direct slot APIs remain available for registry maintenance. External
   * callers should use credentials so a stale handle cannot alias a slot that
   * was freed and allocated again.
   */
  double credential(std::size_t index) const {
    if (index >= MaxInstances || !used_[index] || generations_[index] == 0) {
      return -1.0;
    }
    const std::uint64_t encoded =
        (generations_[index] << kSlotBits) | static_cast<std::uint64_t>(index);
    return static_cast<double>(encoded);
  }

  T* get_credential(double value) {
    std::size_t index = 0;
    std::uint64_t generation = 0;
    if (!decode_credential(value, &index, &generation) || generations_[index] != generation) {
      return nullptr;
    }
    return get(index);
  }

  const T* get_credential(double value) const {
    std::size_t index = 0;
    std::uint64_t generation = 0;
    if (!decode_credential(value, &index, &generation) || generations_[index] != generation) {
      return nullptr;
    }
    return get(index);
  }

  void set(std::size_t index, std::unique_ptr<T> ptr) {
    if (index < MaxInstances && ptr) {
      ptrs_[index] = std::move(ptr);
    }
  }

  void free(std::size_t index) {
    if (index < MaxInstances) {
      ptrs_[index].reset();
      used_[index] = false;
    }
  }

  bool free_credential(double value) {
    std::size_t index = 0;
    std::uint64_t generation = 0;
    if (!decode_credential(value, &index, &generation) || generations_[index] != generation ||
        !used_[index]) {
      return false;
    }
    free(index);
    return true;
  }

  bool is_used(std::size_t index) const { return index < MaxInstances && used_[index]; }

  static constexpr std::size_t maxInstances() { return MaxInstances; }

 private:
  static constexpr std::uint64_t kMaxExactCredential = (std::uint64_t{1} << 53U) - 1U;
  static constexpr std::size_t kSlotBits =
      std::bit_width(static_cast<std::uint64_t>(MaxInstances > 0 ? MaxInstances - 1U : 0U));
  static constexpr std::uint64_t kSlotMask =
      kSlotBits == 0 ? 0 : (std::uint64_t{1} << kSlotBits) - 1U;
  static constexpr std::uint64_t kMaxGeneration = kMaxExactCredential >> kSlotBits;

  static_assert(MaxInstances > 0, "PtrInstanceStore must have capacity");
  static_assert(kSlotBits < 53, "PtrInstanceStore capacity leaves no generation bits");

  static bool decode_credential(double value, std::size_t* index, std::uint64_t* generation) {
    if (index == nullptr || generation == nullptr || !std::isfinite(value) || value < 0.0 ||
        value != std::trunc(value) || value > static_cast<double>(kMaxExactCredential)) {
      return false;
    }
    const auto encoded = static_cast<std::uint64_t>(value);
    const auto decoded_index = static_cast<std::size_t>(encoded & kSlotMask);
    const auto decoded_generation = encoded >> kSlotBits;
    if (decoded_index >= MaxInstances || decoded_generation == 0) {
      return false;
    }
    *index = decoded_index;
    *generation = decoded_generation;
    return true;
  }

  std::array<std::unique_ptr<T>, MaxInstances> ptrs_{};
  std::array<bool, MaxInstances> used_{};
  std::array<std::uint64_t, MaxInstances> generations_{};
};

/// 从 PtrInstanceStore 中获取实例引用，若槽位为空则 panic
template <typename T, std::size_t N>
T& get_ptr_instance_or_panic(PtrInstanceStore<T, N>& store, double cred, const char* error_msg) {
  auto* ptr = store.get_credential(cred);
  HYBRISIM_SAFE_CHECK_API(ptr != nullptr, error_msg);
  (void)error_msg;  // 参数在安全检查禁用时未被使用
  return *ptr;
}

}  // namespace hybrisim
