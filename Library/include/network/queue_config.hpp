#pragma once

#include <cstddef>

namespace hybrisim::network {

// 队列容量配置
constexpr std::size_t kQueueDefaultCapacity = 4;     // 初始容量较小，按需自动扩容
constexpr std::size_t kQueueMaxCapacity = 65536;      // 单个队列最大容量

// 各类型队列的最大实例数
constexpr std::size_t kMaxNetQueues = 256;
constexpr std::size_t kMaxVirtualNetQueues = 256;

}  // namespace hybrisim::network
