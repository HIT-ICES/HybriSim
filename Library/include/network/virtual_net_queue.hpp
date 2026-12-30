#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "mworks/mo_type.h"
#include "network/queue.hpp"
#include "utils/common.hpp"
#include "utils/export.hpp"

namespace hybrisim::network {

/**
 * @brief 虚拟网络队列，提供纯队列语义的包缓冲。
 */
class VirtualNetQueue : public DynamicRingQueue<hybrisim::NetPackageRecord> {
 public:
  VirtualNetQueue() = default;

  /**
   * @brief 初始化虚拟网络队列实例。
   * @return 初始化完成的虚拟网络队列。
   */
  static VirtualNetQueue init();

};

MWORKS_EXPORT void reset_all_virtual_net_queues();

}  // namespace hybrisim::network

extern "C" {

/**
 * @brief 创建并初始化虚拟网络队列。
 * @return 队列凭据（cred），失败返回 -1。
 */
MWORKS_EXPORT MoReal vnetq_init();

/**
 * @brief 将网络包压入虚拟队列。
 */
MWORKS_EXPORT MoBoolean vnetq_push(MoReal cred, MoReal pkg_cred);

/**
 * @brief 从虚拟网络队列中弹出一个数据包。
 */
MWORKS_EXPORT MoBoolean vnetq_pop(MoReal cred, MoReal* pkg_cred);


/**
 * @brief 查询虚拟网络队列大小。
 * @param cred 资源凭据。
 * @return 队列中的元素个数。
 */
MWORKS_EXPORT MoInteger vnetq_size(MoReal cred);

/**
 * @brief 查询虚拟网络队列容量。
 * @param cred 资源凭据。
 * @return 队列容量。
 */
MWORKS_EXPORT MoInteger vnetq_capacity(MoReal cred);

/**
 * @brief 查询虚拟网络队列的丢包计数。
 * @param cred 资源凭据。
 * @return 自上次重置以来的丢包数量。
 */
MWORKS_EXPORT MoInteger vnetq_drop_count(MoReal cred);

/**
 * @brief 销毁虚拟网络队列，释放资源。
 * @param cred 资源凭据。
 */
MWORKS_EXPORT void vnetq_destroy(MoReal cred);

}  // extern "C"
