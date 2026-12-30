#include "network/net_queue.hpp"
#include "network/queue_c_helpers.hpp"
#include "runtime/packet_record_store.hpp"
#include "utils/instance_store.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"



namespace {
using hybrisim::network::NetQueue;
using hybrisim::network::PacketSlot;
using hybrisim::network::kMaxNetQueues;
using hybrisim::util::LoggerFactory;

LoggerFactory logger("NetQueue");
hybrisim::InstanceStore<NetQueue, kMaxNetQueues> g_store;
}  // namespace

namespace hybrisim::network {

NetQueue::NetQueue() : bandwidth_bps(0.0), prop_delay_s(0.0), busy_until_s(0.0), sim_time_s(0.0) {}

NetQueue NetQueue::init(double bandwidth_bps_in, double prop_delay_s_in) {
  NetQueue q{};
  q.reset();
  q.bandwidth_bps = bandwidth_bps_in;
  q.prop_delay_s = prop_delay_s_in;
  return q;
}

std::optional<PacketSlot> NetQueue::popReady() {
  return this->popIf([this](PacketSlot& packet) { return packet.ready_time_s <= sim_time_s; });
}

}  // namespace hybrisim::network

namespace hybrisim::network {

void reset_all_net_queues() {
  for (std::size_t slot = 0; slot < kMaxNetQueues; ++slot) {
    if (g_store.is_used(slot)) ::netq_destroy(static_cast<double>(slot));
  }
}

}  // namespace hybrisim::network

extern "C" {

MWORKS_EXPORT double netq_init(double bandwidth_bps, double prop_delay_s) {
  HYBRISIM_DEBUG_LOG(logger, "队列初始化: 带宽={}bps, 传播延迟={}s", bandwidth_bps, prop_delay_s);

  if (bandwidth_bps <= 0.0) {
    HYBRISIM_SAFE_CHECK_API(false, "netq_init: bandwidth_bps must be positive");
    return -1.0;
  }
  if (prop_delay_s < 0.0) {
    HYBRISIM_SAFE_CHECK_API(false, "netq_init: prop_delay_s must be non-negative");
    return -1.0;
  }

  const std::size_t slot = g_store.alloc();
  if (slot == hybrisim::kInvalidSlot) {
    HYBRISIM_SAFE_CHECK_API(false, "netq_init: no free slot");
    return -1.0;
  }

  NetQueue* q = g_store.get(slot);
  *q = NetQueue::init(bandwidth_bps, prop_delay_s);
  HYBRISIM_DEBUG_LOG(logger, "队列初始化完成: 槽位={}, 带宽={}bps, 传播延迟={}s",
                    slot, bandwidth_bps, prop_delay_s);
  return static_cast<double>(slot);
}

MWORKS_EXPORT void netq_tick(double cred, double current_time) {
  HYBRISIM_DEBUG_LOG(logger, "队列仿真时间设置: 标识符={}, 当前时间={}s", cred, current_time);
  NetQueue* q = g_store.get(static_cast<std::size_t>(cred));
  if (!q) {
    logger.error("队列仿真时间设置失败: 标识符={} 槽位未找到", cred);
    return;
  }
  q->sim_time_s = current_time;
  HYBRISIM_DEBUG_LOG(logger, "队列仿真时间设置完成: 标识符={}, 模拟时间={}s", cred, q->sim_time_s);
}

MWORKS_EXPORT std::int32_t netq_push(double cred, double pkg_cred) {
  hybrisim::NetPackageRecord record;
  if (!hybrisim::runtime::take_packet_record(pkg_cred, &record)) {
    logger.error("队列添加数据包失败: pkg_cred={} 未找到或为空", pkg_cred);
    return 0;
  }
  HYBRISIM_TRACE_LOG(
      logger,
      "队列添加数据包: 标识符={}, pkg_cred={}, 来源IP={}, 目的IP={}, 来源端口={}, 目的端口={}, 包ID={}, 负载大小={}bytes, 时间戳={}s",
      cred, pkg_cred, record.ip_from, record.ip_to, record.port_from, record.port_to,
      record.pkg_id, record.payload_size, record.timestamp);
  NetQueue* q = g_store.get(static_cast<std::size_t>(cred));
  if (!q) {
    logger.error("队列添加数据包失败: 标识符={} 槽位未找到", cred);
    hybrisim::runtime::drop_packet_payload(record);
    return 0;
  }

  const double arrival_time = q->sim_time_s;
  const double serialized_bits = record.payload_size * 8.0;
  const double tx_time = serialized_bits / q->bandwidth_bps;
  const double start_time = (arrival_time > q->busy_until_s) ? arrival_time : q->busy_until_s;
  const double finish_tx_time = start_time + tx_time;
  const double ready_time = finish_tx_time + q->prop_delay_s;

  PacketSlot packet{};
  packet.record = record;
  packet.ready_time_s = ready_time;
  if (q->push(packet)) {
    q->busy_until_s = finish_tx_time;
    HYBRISIM_DEBUG_LOG(logger,
                       "队列添加数据包完成: 标识符={}, 结果=1, 准备时间={}s, 忙碌结束时间={}s",
                       cred, ready_time, q->busy_until_s);
    return 1;
  }
  HYBRISIM_DEBUG_LOG(logger,
                     "队列添加数据包丢弃: 标识符={}, 队列已满", cred);
  hybrisim::runtime::drop_packet_payload(record);
  return 0;
}

MWORKS_EXPORT int netq_pop(double cred, double* pkg_cred) {
  HYBRISIM_DEBUG_LOG(logger, "队列弹出数据包: 标识符={}", cred);
  HYBRISIM_SAFE_CHECK_API(pkg_cred != nullptr, "netq_pop: output pointer is null");
  NetQueue* q = g_store.get(static_cast<std::size_t>(cred));
  if (!q) {
    logger.error("队列弹出数据包失败: 标识符={} 槽位未找到", cred);
    return 0;
  }
  auto packet_opt = q->popReady();
  if (!packet_opt.has_value()) {
    HYBRISIM_DEBUG_LOG(logger,
                       "队列弹出数据包失败: 标识符={} 空或未准备好 count={} 模拟时间={}s",
                       cred, q->size(), q->sim_time_s);
    return 0;
  }

  const hybrisim::NetPackageRecord& p = packet_opt->record;
  if (!hybrisim::runtime::register_packet_record_or_drop(p, pkg_cred)) {
    logger.error("队列弹出后无法注册报文句柄，已释放payload: queue={}", cred);
    return 0;
  }
  HYBRISIM_TRACE_LOG(
      logger,
      "队列弹出数据包完成: 标识符={}, pkg_cred={}, 来源IP={}, 目的IP={}, 来源端口={}, 目的端口={}, 包ID={}, 负载大小={}bytes, 时间戳={}s",
      cred, *pkg_cred, p.ip_from, p.ip_to, p.port_from, p.port_to, p.pkg_id,
      p.payload_size, p.timestamp);
  return 1;
}

MWORKS_EXPORT std::int32_t netq_pop_ready_batch_and_tick(
    double cred, double current_time, double* pkg_creds,
    std::int32_t max_count) {
  HYBRISIM_SAFE_CHECK_API(max_count >= 0,
                          "netq_pop_ready_batch_and_tick: max_count is negative");
  HYBRISIM_SAFE_CHECK_API(max_count == 0 || pkg_creds != nullptr,
                          "netq_pop_ready_batch_and_tick: output pointer is null");
  NetQueue* q = g_store.get(static_cast<std::size_t>(cred));
  if (!q) {
    logger.error("netq_pop_ready_batch_and_tick: queue {} not found", cred);
    return 0;
  }

  std::int32_t count = 0;
  while (count < max_count) {
    auto packet = q->popReady();
    if (!packet.has_value()) break;
    double packet_cred = hybrisim::runtime::kInvalidPacketRecordCred;
    if (!hybrisim::runtime::register_packet_record_or_drop(
            packet->record, &packet_cred)) {
      logger.error("批量出队后无法注册报文句柄，已释放payload: queue={}", cred);
      break;
    }
    pkg_creds[count++] = packet_cred;
  }
  q->sim_time_s = current_time;
  return count;
}


MWORKS_EXPORT std::int32_t netq_size(double cred) {
  HYBRISIM_TRACE_LOG(logger, "队列大小查询: 标识符={}", cred);
  return hybrisim::network::detail::queue_size(g_store, cred, logger, "队列");
}

MWORKS_EXPORT std::int32_t netq_capacity(double cred) {
  HYBRISIM_TRACE_LOG(logger, "队列容量查询: 标识符={}", cred);
  return hybrisim::network::detail::queue_capacity(g_store, cred, logger, "队列");
}

MWORKS_EXPORT std::int32_t netq_drop_count(double cred) {
  HYBRISIM_TRACE_LOG(logger, "队列丢弃数据包计数: 标识符={}", cred);
  return hybrisim::network::detail::queue_drop_count(g_store, cred, logger, "队列");
}

MWORKS_EXPORT void netq_destroy(double cred) {
  if (auto* q = g_store.get(static_cast<std::size_t>(cred))) {
    while (auto slot = q->popFront()) {
      hybrisim::runtime::drop_packet_payload(slot->record);
    }
  }
  hybrisim::network::detail::queue_destroy(g_store, cred, logger, "队列");
}

}  // extern "C"
