#include "network/virtual_net_queue.hpp"
#include "network/queue_c_helpers.hpp"
#include "runtime/packet_record_store.hpp"
#include "utils/instance_store.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"



namespace {
using hybrisim::network::VirtualNetQueue;
using hybrisim::network::kMaxVirtualNetQueues;
using hybrisim::util::LoggerFactory;

LoggerFactory logger("VirtualNetQueue");
hybrisim::InstanceStore<VirtualNetQueue, kMaxVirtualNetQueues> g_store;
}  // namespace

namespace hybrisim::network {

VirtualNetQueue VirtualNetQueue::init() {
  VirtualNetQueue q{};
  q.reset();
  return q;
}


}  // namespace hybrisim::network

namespace hybrisim::network {

void reset_all_virtual_net_queues() {
  for (std::size_t slot = 0; slot < kMaxVirtualNetQueues; ++slot) {
    if (g_store.is_used(slot)) ::vnetq_destroy(static_cast<double>(slot));
  }
}

}  // namespace hybrisim::network

extern "C" {

MWORKS_EXPORT double vnetq_init() {
  HYBRISIM_DEBUG_LOG(logger, "虚拟网络队列初始化: 开始申请槽位");
  const std::size_t slot = g_store.alloc();
  if (slot == hybrisim::kInvalidSlot) {
    HYBRISIM_SAFE_CHECK_API(false, "vnetq_init: no free slot");
    return -1.0;
  }

  VirtualNetQueue* q = g_store.get(slot);
  *q = VirtualNetQueue::init();
  HYBRISIM_DEBUG_LOG(logger, "虚拟网络队列初始化完成: 槽位={}", slot);
  return static_cast<double>(slot);
}

MWORKS_EXPORT std::int32_t vnetq_push(double cred, double pkg_cred) {
  hybrisim::NetPackageRecord packet;
  if (!hybrisim::runtime::take_packet_record(pkg_cred, &packet)) {
    logger.error("虚拟网络队列推入失败: pkg_cred={} 未找到或为空", pkg_cred);
    return 0;
  }
  HYBRISIM_TRACE_LOG(
      logger,
      "虚拟网络队列推入数据包: 标识符{} pkg_cred={} 源IP={} 目标IP={} 源端口={} 目标端口={} 包ID={} 载荷={}bytes "
      "时间戳={}s",
      cred, pkg_cred, packet.ip_from, packet.ip_to, packet.port_from, packet.port_to,
      packet.pkg_id, packet.payload_size, packet.timestamp);
  VirtualNetQueue* q = g_store.get(static_cast<std::size_t>(cred));
  if (!q) {
    logger.error("虚拟网络队列推入失败: 标识符{} 未找到槽位", cred);
    hybrisim::runtime::drop_packet_payload(packet);
    return 0;
  }

  const std::int32_t result = q->push(packet) ? 1 : 0;
  if (result == 0) {
    hybrisim::runtime::drop_packet_payload(packet);
  }
  HYBRISIM_DEBUG_LOG(logger, "虚拟网络队列推入完成: 标识符={} 结果={} 当前数量={} 容量={}",
                     cred, result, q->size(), q->capacity());
  return result;
}

MWORKS_EXPORT int vnetq_pop(double cred, double* pkg_cred) {
  HYBRISIM_DEBUG_LOG(logger, "虚拟网络队列弹出请求: 标识符{}", cred);
  HYBRISIM_SAFE_CHECK_API(pkg_cred != nullptr, "vnetq_pop: output pointer is null");
  VirtualNetQueue* q = g_store.get(static_cast<std::size_t>(cred));
  if (!q) {
    logger.error("虚拟网络队列弹出失败: 标识符{} 未找到槽位", cred);
    return 0;
  }

  auto packet_opt = q->popFront();
  if (!packet_opt.has_value()) {
    HYBRISIM_DEBUG_LOG(logger, "虚拟网络队列弹出失败: 标识符{} 队列为空", cred);
    return 0;
  }

  const hybrisim::NetPackageRecord& packet = *packet_opt;
  if (!hybrisim::runtime::register_packet_record_or_drop(packet, pkg_cred)) {
    logger.error("虚拟队列弹出后无法注册报文句柄，已释放payload: queue={}",
                 cred);
    return 0;
  }
  HYBRISIM_TRACE_LOG(
      logger,
      "虚拟网络队列弹出完成: 标识符{} 槽位={} pkg_cred={} 源IP={} 目标IP={} 源端口={} 目标端口={} 包ID={} 载荷={}bytes 时间戳={}s",
      cred, static_cast<std::size_t>(cred), *pkg_cred, packet.ip_from, packet.ip_to,
      packet.port_from, packet.port_to, packet.pkg_id, packet.payload_size, packet.timestamp);
  return 1;
}


MWORKS_EXPORT std::int32_t vnetq_size(double cred) {
  HYBRISIM_TRACE_LOG(logger, "虚拟网络队列大小查询: 标识符{}", cred);
  return hybrisim::network::detail::queue_size(g_store, cred, logger, "虚拟网络队列");
}

MWORKS_EXPORT std::int32_t vnetq_capacity(double cred) {
  HYBRISIM_TRACE_LOG(logger, "虚拟网络队列容量查询: 标识符{}", cred);
  return hybrisim::network::detail::queue_capacity(g_store, cred, logger, "虚拟网络队列");
}

MWORKS_EXPORT std::int32_t vnetq_drop_count(double cred) {
  HYBRISIM_TRACE_LOG(logger, "虚拟网络队列丢包统计: 标识符{}", cred);
  return hybrisim::network::detail::queue_drop_count(g_store, cred, logger, "虚拟网络队列");
}

MWORKS_EXPORT void vnetq_destroy(double cred) {
  if (auto* q = g_store.get(static_cast<std::size_t>(cred))) {
    while (auto packet = q->popFront()) {
      hybrisim::runtime::drop_packet_payload(*packet);
    }
  }
  hybrisim::network::detail::queue_destroy(g_store, cred, logger, "虚拟网络队列");
}

}  // extern "C"
