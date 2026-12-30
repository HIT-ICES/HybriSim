#include "runtime/user_runtime.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "policy/user_policy.hpp"
#include "runtime/hybrid_user_listener.hpp"
#include "runtime/packet_data_store.hpp"
#include "runtime/packet_payload.hpp"
#include "runtime/packet_record_store.hpp"
#include "runtime/sim_runtime_config.hpp"
#include "tools/ip_tool.hpp"
#include "tools/request_pool.hpp"
#include "utils/c_api_guard.hpp"
#include "utils/env.hpp"
#include "utils/file.hpp"
#include "utils/instance_store.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"
#include "utils/uuid.hpp"

namespace {

constexpr std::size_t kMaxUserRuntimes = 64;

using hybrisim::runtime::UserRuntime;
using hybrisim::util::LoggerFactory;

LoggerFactory logger("UserRuntime");
hybrisim::PtrInstanceStore<UserRuntime, kMaxUserRuntimes> g_store;

UserRuntime& get_runtime_or_panic(double cred) {
  return hybrisim::get_ptr_instance_or_panic(
      g_store, cred, "UserRuntime: runtime cred not found or slot is empty");
}

}  // namespace

namespace hybrisim::runtime {

UserRuntime::UserRuntime(const std::string& user_name) {
  const auto config = hybrisim::policy::load_user_policy_config(user_name);

  // 模式
  mode_ = config.mode;

  // 共享 IP（所有子用户相同）
  ip_ = ipv4_to_float(config.ip.data());

  // 创建子用户：每个子用户分配独立端口
  sub_users_.resize(static_cast<std::size_t>(config.count));
  for (std::int32_t i = 0; i < config.count; ++i) {
    auto& u = sub_users_[static_cast<std::size_t>(i)];
    u.source_port = config.source_port_range.lo + i;
  }

  if (mode_ == policy::UserMode::Simulated) {
    // ── 虚拟模式初始化 ──
    response_timeout_s_ = config.response_timeout_s;
    outstanding_buffer_size_ = config.outstanding_buffer_size;
    const std::size_t cap = static_cast<std::size_t>(outstanding_buffer_size_);
    outstanding_.resize(cap);
    free_outstanding_slots_.reserve(cap);
    for (std::size_t i = 0; i < cap; ++i) {
      free_outstanding_slots_.push_back(cap - 1 - i);
    }
    outstanding_by_pkg_id_.reserve(cap);

    interval_config_ = config.interval;
    duration_start_s_ = config.duration.start_s;
    duration_end_s_ = config.duration.end_s;
    request_pool_handle_ = config.request_pool_handle;
    for (std::int32_t i = 0; i < config.count; ++i) {
      auto& u = sub_users_[static_cast<std::size_t>(i)];
      const auto initial_key =
          static_cast<std::uint64_t>(static_cast<std::uint32_t>(u.source_port));
      u.next_emit_time =
          duration_start_s_ + interval_config_.sample_for_key(initial_key, 0x555345525F494E49ULL);
      HYBRISIM_DEBUG_LOG(logger, "子用户初始化(虚拟): idx={} port={}", i, u.source_port);
    }
  } else {
    // ── 真实模式初始化 ──
    listener_ = std::make_unique<HybridUserListener>(
        config.real.listener_port, user_name, config.count, *this, config.real.request_timeout_s);
    listener_->start();

    HYBRISIM_INFO_LOG(logger, "UserRuntime真实模式初始化: user={} port={}", user_name,
                      config.real.listener_port);
  }
}

UserRuntime::~UserRuntime() {
  if (listener_) {
    listener_->stop();
  }
  while (auto slot = ready_queue_.popFront()) {
    hybrisim::runtime::remove_packet_json(slot->record.payload_id);
  }
  for (const OutstandingSlot& slot : outstanding_) {
    if (slot.active) {
      hybrisim::runtime::remove_packet_json(slot.payload_id);
    }
  }
}

void UserRuntime::record_real_emit(const UserReadyPacketSlot& slot, NetPackageRecord* out_packet) {
  *out_packet = slot.record;
  total_pkgs_sent_ += 1;
  total_bytes_sent_ += slot.record.payload_size;

  if (total_pkgs_sent_ <= 20 || total_pkgs_sent_ % 100 == 0) {
    HYBRISIM_DEBUG_LOG(logger,
                       "UserRuntime真实模式emit: count={} target={} ip_from={} port_from={} "
                       "pkg_id={} payload={} request_id={} payload_id={}",
                       total_pkgs_sent_, slot.target_service_name, slot.record.ip_from,
                       slot.record.port_from, slot.record.pkg_id, slot.record.payload_size,
                       slot.record.request_id, slot.record.payload_id);
  }
  HYBRISIM_DEBUG_LOG(logger, "emit(real) target={} pkg_size={:.0f}", slot.target_service_name,
                     slot.record.payload_size);
}

bool UserRuntime::try_emit(double current_time, NetPackageRecord* out_packet) {
  if (mode_ == policy::UserMode::Real) {
    // ── 真实模式：从 ready queue 取包 ──
    UserReadyPacketSlot slot;
    if (!pop_ready(&slot)) return false;
    record_real_emit(slot, out_packet);
    return true;
  }

  // ── 虚拟模式：现有逻辑 ──
  if (current_time < duration_start_s_) return false;
  if (duration_end_s_ > 0 && current_time >= duration_end_s_) return false;

  // 轮询所有子用户，找到第一个可以发射的
  const std::int32_t n = static_cast<std::int32_t>(sub_users_.size());
  for (std::int32_t probe = 0; probe < n; ++probe) {
    const std::int32_t idx = (next_emit_user_ + probe) % n;
    auto& user = sub_users_[static_cast<std::size_t>(idx)];

    if (current_time < user.next_emit_time) continue;

    // 检查是否有空闲 outstanding 槽（不 pop，等 payload 准备完成后再 pop）
    if (free_outstanding_slots_.empty()) {
      ++outstanding_full_count_;
      if (hybrisim::util::should_log_sample(outstanding_full_count_)) {
        HYBRISIM_WARN_LOG(logger, "outstanding buffer full, skipping emit: count={} sub_user={}",
                          outstanding_full_count_, idx);
      }
      next_emit_user_ = (idx + 1) % n;
      continue;
    }

    // 1. 全局 pkg_seq 递增（保证唯一性）
    pkg_seq_ += 1;

    // 2. RequestID 与 PayloadID 使用独立命名空间；业务随机选择只依赖稳定 RequestID。
    const double request_id = hybrisim::next_request_uuid();
    const double payload_id = hybrisim::next_packet_uuid();
    const auto logical_key = static_cast<std::uint64_t>(request_id);

    // 3. 选择启动时已解析的 JSON 模板，选择结果绑定逻辑请求而非工作线程。
    const auto& pool_entry = hybrisim::tools::RequestPoolStore::instance().entry_for_key(
        request_pool_handle_, logical_key, 0x555345525F504F4FULL);

    // 4. 零拷贝注册：模板 payload 在池加载时已预构造，直接共享注册为本次请求的 UUID。
    hybrisim::runtime::register_packet_payload_or_panic(payload_id, pool_entry.payload);

    // 5. 消费 free slot 并注册 outstanding
    const std::size_t slot_idx = free_outstanding_slots_.back();
    free_outstanding_slots_.pop_back();

    const double expiry = current_time + response_timeout_s_;
    OutstandingSlot& slot = outstanding_[slot_idx];
    slot.active = true;
    slot.pkg_id = pkg_seq_;
    slot.sent_time = current_time;
    slot.expiry_time = expiry;
    slot.payload_id = payload_id;

    outstanding_by_pkg_id_[pkg_seq_] = slot_idx;
    outstanding_expiry_heap_.push(OutstandingExpiry{expiry, pkg_seq_});
    outstanding_count_ += 1;

    // 6. 建包（使用共享 IP + 子用户独立端口；不再需要 header_id）
    const double wire_size = static_cast<double>(
        pool_entry.payload_wire_size_bytes +
        static_cast<std::size_t>(
            hybrisim::runtime::sim_runtime_config().packet_fixed_overhead_bytes));
    *out_packet = NetPackageRecord::init(ip_, 0.0, user.source_port, 0, pkg_seq_, wire_size,
                                         current_time, request_id, payload_id);

    // 7. 更新下次发射时间（每次发射后重新采样间隔）
    const double sampled_interval =
        interval_config_.sample_for_key(logical_key, 0x555345525F4E4558ULL);
    user.next_emit_time = current_time + sampled_interval;

    // 8. 更新统计
    total_pkgs_sent_ += 1;
    total_bytes_sent_ += wire_size;

    // 9. 推进轮询指针
    next_emit_user_ = (idx + 1) % n;

    HYBRISIM_DEBUG_LOG(logger,
                       "emit(simulated) sub_user={} port={} interval={:.4f}s pkg_seq={} "
                       "request_id={} payload_id={}",
                       idx, user.source_port, sampled_interval, pkg_seq_, request_id, payload_id);

    return true;
  }

  return false;  // 所有子用户都未到发射时间
}

std::size_t UserRuntime::try_emit_batch(double current_time, NetPackageRecord* output,
                                        std::size_t max_count) {
  if (output == nullptr || max_count == 0) return 0;

  if (mode_ == policy::UserMode::Real) {
    std::size_t count = 0;
    while (count < max_count) {
      auto slot = ready_queue_.popFront();
      if (!slot.has_value()) break;
      bool cancelled = false;
      {
        std::lock_guard lock(cancelled_ready_mutex_);
        cancelled = cancelled_ready_requests_.erase(slot->record.request_id) != 0;
      }
      if (cancelled) {
        hybrisim::runtime::remove_packet_json(slot->record.payload_id);
        continue;
      }
      record_real_emit(*slot, &output[count]);
      ++count;
    }
    return count;
  }

  std::size_t count = 0;
  while (count < max_count && try_emit(current_time, &output[count])) {
    ++count;
  }
  return count;
}

bool UserRuntime::handle_response(std::int32_t pkg_id, double payload_size, double current_time,
                                  double* response_delay, double request_id, double payload_id) {
  // ── 1. 尝试 Listener 匹配（真实模式）──
  if (listener_ && listener_->try_match_response(request_id, payload_id)) {
    total_responses_received_ += 1;
    total_response_bytes_ += payload_size;
    *response_delay = 0.0;  // 真实模式下延迟由外部测量
    return true;
  }

  // The UserRuntime is the terminal consumer for simulated and orphan responses.
  // Payload entries are per-packet instances and must not survive consumption.
  hybrisim::runtime::remove_packet_json(payload_id);

  // ── 2. 虚拟模式：outstanding 匹配 ──
  total_responses_received_ += 1;
  total_response_bytes_ += payload_size;

  const auto it = outstanding_by_pkg_id_.find(pkg_id);
  if (it != outstanding_by_pkg_id_.end()) {
    const std::size_t slot_idx = it->second;
    OutstandingSlot& slot = outstanding_[slot_idx];
    if (slot.active && slot.pkg_id == pkg_id) {
      *response_delay = current_time - slot.sent_time;
      hybrisim::runtime::remove_packet_json(slot.payload_id);
      slot = OutstandingSlot{};
      outstanding_by_pkg_id_.erase(it);
      free_outstanding_slots_.push_back(slot_idx);
      total_response_delay_ += *response_delay;
      outstanding_count_ -= 1;
      return true;
    }
  }

  // 孤儿响应
  orphan_responses_ += 1;
  *response_delay = 0.0;
  return false;
}

std::int32_t UserRuntime::check_timeouts(double current_time) {
  std::int32_t timed_out = 0;

  while (!outstanding_expiry_heap_.empty()) {
    const auto top = outstanding_expiry_heap_.top();
    if (top.expiry_time > current_time) break;
    outstanding_expiry_heap_.pop();

    // 跳过已被 handle_response 处理的旧 heap 条目
    const auto it = outstanding_by_pkg_id_.find(top.pkg_id);
    if (it == outstanding_by_pkg_id_.end()) {
      continue;
    }

    const std::size_t slot_idx = it->second;
    OutstandingSlot& slot = outstanding_[slot_idx];

    // 防御性检查：确认 slot 仍活跃且匹配
    if (!slot.active || slot.pkg_id != top.pkg_id || slot.expiry_time != top.expiry_time) {
      continue;
    }

    // 超时处理
    hybrisim::runtime::remove_packet_json(slot.payload_id);
    slot = OutstandingSlot{};
    outstanding_by_pkg_id_.erase(it);
    free_outstanding_slots_.push_back(slot_idx);
    timed_out += 1;
    total_timeouts_ += 1;
    outstanding_count_ -= 1;
  }

  return timed_out;
}

bool UserRuntime::enqueue_ready_or_drop(const hybrisim::NetPackageRecord& packet,
                                        const std::string& target_service_name) {
  const bool pushed = ready_queue_.push(UserReadyPacketSlot{packet, target_service_name});
  if (!pushed) {
    hybrisim::runtime::remove_packet_json(packet.payload_id);
    const auto drop_count = static_cast<std::uint64_t>(ready_queue_.dropCount());
    if (hybrisim::util::should_log_sample(drop_count)) {
      HYBRISIM_WARN_LOG(logger, "ready队列已满，丢弃包: count={} target={}", drop_count,
                        target_service_name);
    }
  }
  return pushed;
}

bool UserRuntime::cancel_ready_request(double request_id) {
  std::lock_guard lock(cancelled_ready_mutex_);
  cancelled_ready_requests_.insert(request_id);
  cancelled_ready_request_order_.push_back(request_id);
  while (cancelled_ready_request_order_.size() > 65536) {
    cancelled_ready_requests_.erase(cancelled_ready_request_order_.front());
    cancelled_ready_request_order_.pop_front();
  }
  return true;
}

bool UserRuntime::pop_ready(UserReadyPacketSlot* out) {
  for (;;) {
    auto slot = ready_queue_.popFront();
    if (!slot.has_value()) return false;
    bool cancelled = false;
    {
      std::lock_guard lock(cancelled_ready_mutex_);
      cancelled = cancelled_ready_requests_.erase(slot->record.request_id) != 0;
    }
    if (cancelled) {
      hybrisim::runtime::remove_packet_json(slot->record.payload_id);
      continue;
    }
    *out = std::move(*slot);
    return true;
  }
}

std::int32_t UserRuntime::get_sub_user_port(std::int32_t user_index) const {
  // user_index 是 1-based
  HYBRISIM_SAFE_CHECK_INVARIANT(
      user_index >= 1 && user_index <= static_cast<std::int32_t>(sub_users_.size()),
      "UserRuntime: user_index out of range");
  return sub_users_[static_cast<std::size_t>(user_index - 1)].source_port;
}

DeferredHttpServerDiagnostics UserRuntime::listener_diagnostics() const {
  return listener_ ? listener_->server_diagnostics() : DeferredHttpServerDiagnostics{};
}

void reset_all_user_runtimes() {
  for (std::size_t slot = 0; slot < kMaxUserRuntimes; ++slot) {
    g_store.free(slot);
  }
}

}  // namespace hybrisim::runtime

extern "C" {

MWORKS_EXPORT double user_runtime_create(const char* user_name_ptr) {
  return hybrisim::util::guard_c_api("user_runtime_create failed", [&] {
    HYBRISIM_SAFE_CHECK_API(user_name_ptr != nullptr, "UserRuntime: user_name must not be null");

    const std::size_t slot = g_store.alloc();
    HYBRISIM_SAFE_CHECK_API(slot != hybrisim::kInvalidSlot, "UserRuntime: no free runtime slot");

    const std::string user_name(user_name_ptr);
    try {
      g_store.set(slot, std::make_unique<UserRuntime>(user_name));
    } catch (...) {
      g_store.free(slot);
      throw;
    }
    HYBRISIM_INFO_LOG(logger, "创建UserRuntime完成: user={} slot={}", user_name, slot);
    return g_store.credential(slot);
  });
}

MWORKS_EXPORT void user_runtime_destroy(double cred) {
  if (!g_store.free_credential(cred)) {
    HYBRISIM_DEBUG_LOG(logger, "销毁UserRuntime: cred={} 未找到、已销毁或已过期", cred);
    return;
  }
  HYBRISIM_INFO_LOG(logger, "销毁UserRuntime完成: cred={}", cred);
}

MWORKS_EXPORT std::int32_t user_runtime_get_user_count(double cred) {
  return get_runtime_or_panic(cred).user_count();
}

MWORKS_EXPORT double user_runtime_get_ip(double cred) { return get_runtime_or_panic(cred).ip(); }

MWORKS_EXPORT std::int32_t user_runtime_get_outstanding_buffer_size(double cred) {
  return get_runtime_or_panic(cred).outstanding_buffer_size();
}

MWORKS_EXPORT int user_runtime_try_emit(double cred, double current_time, double* pkg_cred) {
  HYBRISIM_SAFE_CHECK_API(pkg_cred != nullptr, "UserRuntime: try_emit output pointer is null");

  hybrisim::NetPackageRecord packet;
  if (!get_runtime_or_panic(cred).try_emit(current_time, &packet)) {
    *pkg_cred = hybrisim::runtime::kInvalidPacketRecordCred;
    return 0;
  }

  return hybrisim::runtime::register_packet_record_or_drop(packet, pkg_cred) ? 1 : 0;
}

MWORKS_EXPORT std::int32_t user_runtime_try_emit_batch(double cred, double current_time,
                                                       double* pkg_creds, std::int32_t max_count) {
  HYBRISIM_SAFE_CHECK_API(pkg_creds != nullptr, "UserRuntime: batch output pointer is null");
  if (pkg_creds == nullptr || max_count <= 0) return 0;

  static thread_local std::vector<hybrisim::NetPackageRecord> packets;
  packets.resize(static_cast<std::size_t>(max_count));
  const auto count =
      get_runtime_or_panic(cred).try_emit_batch(current_time, packets.data(), packets.size());
  std::size_t output_count = 0;
  for (std::size_t i = 0; i < count; ++i) {
    double packet_cred = hybrisim::runtime::kInvalidPacketRecordCred;
    if (hybrisim::runtime::register_packet_record_or_drop(packets[i], &packet_cred)) {
      pkg_creds[output_count++] = packet_cred;
    }
  }
  for (std::size_t i = output_count; i < packets.size(); ++i) {
    pkg_creds[i] = hybrisim::runtime::kInvalidPacketRecordCred;
  }
  return static_cast<std::int32_t>(output_count);
}

MWORKS_EXPORT int user_runtime_handle_response(double cred, double pkg_cred, double current_time,
                                               double* response_delay) {
  HYBRISIM_SAFE_CHECK_API(response_delay != nullptr,
                          "UserRuntime: handle_response output pointer is null");
  hybrisim::NetPackageRecord packet;
  if (!hybrisim::runtime::take_packet_record(pkg_cred, &packet)) {
    return 0;
  }
  return get_runtime_or_panic(cred).handle_response(packet.pkg_id, packet.payload_size,
                                                    current_time, response_delay, packet.request_id,
                                                    packet.payload_id)
             ? 1
             : 0;
}

MWORKS_EXPORT std::int32_t user_runtime_check_timeouts(double cred, double current_time) {
  return get_runtime_or_panic(cred).check_timeouts(current_time);
}

// ── 统计查询 C API ──

MWORKS_EXPORT std::int32_t user_runtime_get_total_pkgs_sent(double cred) {
  return get_runtime_or_panic(cred).total_pkgs_sent();
}

MWORKS_EXPORT double user_runtime_get_total_bytes_sent(double cred) {
  return get_runtime_or_panic(cred).total_bytes_sent();
}

MWORKS_EXPORT std::int32_t user_runtime_get_total_responses_received(double cred) {
  return get_runtime_or_panic(cred).total_responses_received();
}

MWORKS_EXPORT double user_runtime_get_total_response_bytes(double cred) {
  return get_runtime_or_panic(cred).total_response_bytes();
}

MWORKS_EXPORT double user_runtime_get_total_response_delay(double cred) {
  return get_runtime_or_panic(cred).total_response_delay();
}

MWORKS_EXPORT std::int32_t user_runtime_get_total_timeouts(double cred) {
  return get_runtime_or_panic(cred).total_timeouts();
}

MWORKS_EXPORT std::int32_t user_runtime_get_outstanding_count(double cred) {
  return get_runtime_or_panic(cred).outstanding_count();
}

MWORKS_EXPORT std::int32_t user_runtime_get_orphan_responses(double cred) {
  return get_runtime_or_panic(cred).orphan_responses();
}

MWORKS_EXPORT void user_runtime_get_listener_diagnostics(
    double cred, std::int32_t* listener_connection_count, std::int32_t* listener_active_responses,
    std::int32_t* listener_max_active_responses, std::int32_t* listener_pending_timeouts,
    std::int32_t* listener_max_pending_timeouts, double* listener_timeouts_scheduled,
    double* listener_timeouts_cancelled, double* listener_timeouts_fired,
    double* listener_response_dispatch_count, double* listener_response_dispatch_wait_ms_total,
    double* listener_response_dispatch_wait_ms_max) {
  HYBRISIM_SAFE_CHECK_API(
      listener_connection_count != nullptr && listener_active_responses != nullptr &&
          listener_max_active_responses != nullptr && listener_pending_timeouts != nullptr &&
          listener_max_pending_timeouts != nullptr && listener_timeouts_scheduled != nullptr &&
          listener_timeouts_cancelled != nullptr && listener_timeouts_fired != nullptr &&
          listener_response_dispatch_count != nullptr &&
          listener_response_dispatch_wait_ms_total != nullptr &&
          listener_response_dispatch_wait_ms_max != nullptr,
      "UserRuntime: listener diagnostics output pointers must not be null");
  const auto diagnostics = get_runtime_or_panic(cred).listener_diagnostics();
  *listener_connection_count = static_cast<std::int32_t>(diagnostics.connection_count);
  *listener_active_responses = static_cast<std::int32_t>(diagnostics.active_responses);
  *listener_max_active_responses = static_cast<std::int32_t>(diagnostics.max_active_responses);
  *listener_pending_timeouts = static_cast<std::int32_t>(diagnostics.pending_timeouts);
  *listener_max_pending_timeouts = static_cast<std::int32_t>(diagnostics.max_pending_timeouts);
  *listener_timeouts_scheduled = static_cast<double>(diagnostics.timeouts_scheduled);
  *listener_timeouts_cancelled = static_cast<double>(diagnostics.timeouts_cancelled);
  *listener_timeouts_fired = static_cast<double>(diagnostics.timeouts_fired);
  *listener_response_dispatch_count = static_cast<double>(diagnostics.response_dispatch_count);
  *listener_response_dispatch_wait_ms_total =
      static_cast<double>(diagnostics.response_dispatch_wait_us_total) / 1000.0;
  *listener_response_dispatch_wait_ms_max =
      static_cast<double>(diagnostics.response_dispatch_wait_us_max) / 1000.0;
}

}  // extern "C"
