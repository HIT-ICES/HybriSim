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
 * @brief 网络数据包槽，包含网络数据包记录和就绪时间。
 */
struct PacketSlot {
  hybrisim::NetPackageRecord record;
  double ready_time_s;
};

/**
 * @brief 网络数据包队列，继承动态环形队列，添加带宽和延迟仿真功能。
 */
class NetQueue : public DynamicRingQueue<PacketSlot> {
 public:
  NetQueue();

  /**
   * @brief 初始化网络队列实例，设置带宽和延迟参数。
   */
  static NetQueue init(double bandwidth_bps, double prop_delay_s);

  /**
   * @brief 弹出一个已准备好的数据包（达到就绪时间）。
   */
  std::optional<PacketSlot> popReady();

  double bandwidth_bps;  // 链路带宽，单位：比特每秒。
  double prop_delay_s;   // 传播延迟，单位：秒。
  double busy_until_s;   // 下一个可用发送时间点，单位：秒。
  double sim_time_s;     // 当前仿真时间，单位：秒。
};

MWORKS_EXPORT void reset_all_net_queues();

}  // namespace hybrisim::network

extern "C" {

/**
 * @brief 创建并初始化网络队列。
 * @param bandwidth_bps 链路带宽。
 * @param prop_delay_s 传播延迟。
 * @return 队列凭据（cred），失败返回 -1。
 */
MWORKS_EXPORT MoReal netq_init(MoReal bandwidth_bps, MoReal prop_delay_s);

/**
 * @brief 设置网络队列的当前仿真时间。
 *
 * @param cred 队列凭据。
 * @param current_time 当前仿真时间（秒），由 Modelica 的 time 变量直接传入。
 */
MWORKS_EXPORT void netq_tick(MoReal cred, MoReal current_time);

/**
 * @brief 向网络队列添加一个数据包。
 */
MWORKS_EXPORT MoBoolean netq_push(MoReal cred, MoReal pkg_cred);

/**
 * @brief 从网络队列弹出一个已准备好的数据包。
 */
MWORKS_EXPORT MoBoolean netq_pop(MoReal cred, MoReal* pkg_cred);

/**
 * Pop up to max_count packets using the queue's current simulated time, then
 * advance the queue to current_time. The pop-before-tick order preserves the
 * legacy Modelica sequence of repeated netq_pop calls followed by netq_tick.
 */
MWORKS_EXPORT MoInteger netq_pop_ready_batch_and_tick(
    MoReal cred, MoReal current_time, MoReal* pkg_creds, MoInteger max_count);


/**
 * @brief 获取网络队列的当前大小。
 */
MWORKS_EXPORT MoInteger netq_size(MoReal cred);

/**
 * @brief 获取网络队列的容量。
 */
MWORKS_EXPORT MoInteger netq_capacity(MoReal cred);

/**
 * @brief 获取网络队列的丢包计数。
 */
MWORKS_EXPORT MoInteger netq_drop_count(MoReal cred);

/**
 * @brief 销毁网络队列，释放资源。
 * @param cred 资源凭据。
 */
MWORKS_EXPORT void netq_destroy(MoReal cred);

}  // extern "C"
