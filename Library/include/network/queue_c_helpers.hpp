#pragma once

#include <cstddef>
#include <cstdint>

#include "utils/instance_store.hpp"
#include "utils/logger.hpp"

namespace hybrisim::network::detail {

template <typename T, std::size_t N>
std::int32_t queue_size(InstanceStore<T, N>& store, double cred,
                        util::LoggerFactory& logger, const char* label) {
  T* queue = store.get(static_cast<std::size_t>(cred));
  if (queue == nullptr) {
    logger.error("{}大小查询失败: 标识符={} 未找到槽位", label, cred);
    return 0;
  }
  return static_cast<std::int32_t>(queue->size());
}

template <typename T, std::size_t N>
std::int32_t queue_capacity(InstanceStore<T, N>& store, double cred,
                            util::LoggerFactory& logger, const char* label) {
  T* queue = store.get(static_cast<std::size_t>(cred));
  if (queue == nullptr) {
    logger.error("{}容量查询失败: 标识符={} 未找到槽位", label, cred);
    return 0;
  }
  return static_cast<std::int32_t>(queue->capacity());
}

template <typename T, std::size_t N>
std::int32_t queue_drop_count(InstanceStore<T, N>& store, double cred,
                              util::LoggerFactory& logger,
                              const char* label) {
  T* queue = store.get(static_cast<std::size_t>(cred));
  if (queue == nullptr) {
    logger.error("{}丢包统计失败: 标识符={} 未找到槽位", label, cred);
    return 0;
  }
  return queue->dropCount();
}

template <typename T, std::size_t N>
void queue_destroy(InstanceStore<T, N>& store, double cred,
                   util::LoggerFactory& logger, const char* label) {
  HYBRISIM_TRACE_LOG(logger, "{}销毁: 标识符={}", label, cred);
  store.free(static_cast<std::size_t>(cred));
}

}  // namespace hybrisim::network::detail
