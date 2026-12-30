#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "mworks/mo_type.h"
#include "network/async_ingress_queue.hpp"
#include "network/queue.hpp"
#include "policy/pod_policy.hpp"
#include "policy/user_policy.hpp"
#include "utils/common.hpp"
#include "utils/export.hpp"

namespace hybrisim::runtime {

class HybridUserListener;
struct DeferredHttpServerDiagnostics;

/**
 * @brief 子用户状态 —— 每个虚拟用户拥有独立端口和发射计时器。
 *
 * 所有子用户共享同一 IP，通过不同源端口区分。
 */
struct SubUser {
  std::int32_t source_port = 0;  // 子用户独立源端口
  double next_emit_time = 0.0;   // 下次发射时间
};

/**
 * @brief Outstanding 跟踪槽位。
 */
struct OutstandingSlot {
  bool active = false;
  std::int32_t pkg_id = 0;
  double sent_time = 0.0;
  double expiry_time = 0.0;
  double payload_id = 0.0;
};

struct OutstandingExpiry {
  double expiry_time = 0.0;
  std::int32_t pkg_id = 0;

  bool operator>(const OutstandingExpiry& other) const { return expiry_time > other.expiry_time; }
};

/**
 * @brief Ready queue 的 slot 类型（真实模式使用）。
 */
struct UserReadyPacketSlot {
  hybrisim::NetPackageRecord record;
  std::string target_service_name;
};

/**
 * @brief 用户运行时的 Ready Queue 类型。
 */
class UserReadyPacketQueue : public hybrisim::network::AsyncIngressQueue<UserReadyPacketSlot> {
 public:
  std::size_t pop_batch(UserReadyPacketSlot* output, std::size_t max_count) {
    if (output == nullptr) return 0;
    std::size_t count = 0;
    while (count < max_count) {
      auto slot = popFront();
      if (!slot.has_value()) break;
      output[count] = std::move(*slot);
      ++count;
    }
    return count;
  }
};

/**
 * @brief 用户运行时 —— 管理多个功能相同的虚拟用户。
 *
 * 每个 UserRuntime 实例可包含 N 个子用户（由策略中的 count 决定），
 * 各子用户拥有独立端口、独立随机间隔，共享同一 IP 和配置（请求池、超时等）。
 *
 * Outstanding 跟踪、超时检测、统计均在 C++ 层完成，
 * Modelica 层通过 TryEmit / HandleResponse / CheckTimeouts 等接口交互。
 *
 * 支持两种模式：
 * - Simulated：虚拟模式，从请求池自动发送
 * - Real：真实模式，通过 HybridUserListener 接收真实用户 HTTP 请求
 */
class MWORKS_EXPORT UserRuntime {
 public:
  explicit UserRuntime(const std::string& user_name);
  ~UserRuntime();

  /// 子用户数量
  std::int32_t user_count() const { return static_cast<std::int32_t>(sub_users_.size()); }

  /// 共享 IP（所有子用户相同）
  double ip() const { return ip_; }

  /// simulated模式的outstanding缓冲区大小；real模式返回0
  std::int32_t outstanding_buffer_size() const { return outstanding_buffer_size_; }

  /// simulated模式的模型时间响应超时（秒）；real模式为0
  double response_timeout_s() const { return response_timeout_s_; }

  /// 是否为虚拟模式
  bool is_simulated() const { return mode_ == policy::UserMode::Simulated; }

  /**
   * @brief 尝试发射下一个包。
   *
   * 虚拟模式：轮询所有子用户，返回第一个到达发射时间的子用户的包。
   * 真实模式：从 ready queue 中取出一个由 HybridUserListener 注入的包。
   *
   * @param current_time 当前仿真时间
   * @param out_packet   输出包（仅在返回 true 时有效）
   * @return true 表示生成了包，false 表示无包就绪
   */
  bool try_emit(double current_time, NetPackageRecord* out_packet);
  std::size_t try_emit_batch(double current_time, NetPackageRecord* output, std::size_t max_count);

  /**
   * @brief 处理收到的响应包。
   *
   * 真实模式下先尝试 Listener 匹配（通过 request_id），
   * 虚拟模式下在 outstanding 表中查找匹配的 pkg_id。
   *
   * @param pkg_id        响应包的 ID
   * @param payload_size  响应载荷大小
   * @param current_time  当前仿真时间
   * @param response_delay 输出响应延迟（秒）
   * @param request_id    响应包的 RequestID（用于 Listener 匹配）
   * @param payload_id    响应包的 PayloadID（用于从 PacketDataStore 获取 JSON）
   * @return true 表示匹配成功，false 表示孤儿响应
   */
  bool handle_response(std::int32_t pkg_id, double payload_size, double current_time,
                       double* response_delay, double request_id, double payload_id);

  /**
   * @brief 检测超时请求。
   * @param current_time 当前仿真时间
   * @return 本 tick 超时的请求数量
   */
  std::int32_t check_timeouts(double current_time);

  // ── Ready queue 操作（供 HybridUserListener 使用）──
  bool enqueue_ready_or_drop(const hybrisim::NetPackageRecord& packet,
                             const std::string& target_service_name);
  bool pop_ready(UserReadyPacketSlot* out);

  // ── 子用户端口查询（供 HybridUserListener 使用）──
  std::int32_t get_sub_user_port(std::int32_t user_index) const;

  // ── 统计查询 ──
  /// 累计发送的包数
  std::int32_t total_pkgs_sent() const { return total_pkgs_sent_; }
  /// 累计发送的载荷字节数
  double total_bytes_sent() const { return total_bytes_sent_; }
  std::int32_t total_responses_received() const { return total_responses_received_; }
  double total_response_bytes() const { return total_response_bytes_; }
  double total_response_delay() const { return total_response_delay_; }
  std::int32_t total_timeouts() const { return total_timeouts_; }
  std::int32_t outstanding_count() const { return outstanding_count_; }
  std::int32_t orphan_responses() const { return orphan_responses_; }
  DeferredHttpServerDiagnostics listener_diagnostics() const;

 private:
  friend class HybridUserListener;

  bool cancel_ready_request(double request_id);
  void record_real_emit(const UserReadyPacketSlot& slot, NetPackageRecord* out_packet);

  // ── 子用户管理 ──
  std::vector<SubUser> sub_users_;
  std::int32_t next_emit_user_ = 0;  // 下一个尝试发射的子用户索引（轮询）

  // ── 模式 ──
  policy::UserMode mode_ = policy::UserMode::Simulated;

  // ── 共享配置 ──
  double ip_;  // 共享 IP
  std::int32_t request_pool_handle_;
  double response_timeout_s_ = 0.0;                            // 仅simulated模式使用
  std::int32_t outstanding_buffer_size_ = 0;                   // 仅simulated模式使用
  hybrisim::policy::ValueDistributionConfig interval_config_;  // 发包间隔（秒）
  double duration_start_s_ = 0.0;
  double duration_end_s_ = -1.0;

  // ── 全局包序号 ──
  std::int32_t pkg_seq_ = 0;

  // ── Outstanding 跟踪（虚拟模式使用）──
  std::vector<OutstandingSlot> outstanding_;
  std::vector<std::size_t> free_outstanding_slots_;
  std::unordered_map<std::int32_t, std::size_t> outstanding_by_pkg_id_;
  std::priority_queue<OutstandingExpiry, std::vector<OutstandingExpiry>,
                      std::greater<OutstandingExpiry>>
      outstanding_expiry_heap_;
  std::int32_t outstanding_count_ = 0;  // 当前活跃 outstanding 数
  std::uint64_t outstanding_full_count_ = 0;

  // ── Ready queue（真实模式使用）──
  UserReadyPacketQueue ready_queue_;

  mutable std::mutex cancelled_ready_mutex_;
  std::unordered_set<double> cancelled_ready_requests_;
  std::deque<double> cancelled_ready_request_order_;

  // ── HybridUserListener（仅真实模式创建）──
  std::unique_ptr<HybridUserListener> listener_;

  // ── 统计 ──
  std::int32_t total_pkgs_sent_ = 0;
  double total_bytes_sent_ = 0.0;
  std::int32_t total_responses_received_ = 0;
  double total_response_bytes_ = 0.0;
  double total_response_delay_ = 0.0;
  std::int32_t total_timeouts_ = 0;
  std::int32_t orphan_responses_ = 0;
};

MWORKS_EXPORT void reset_all_user_runtimes();

}  // namespace hybrisim::runtime

extern "C" {

/// 创建 UserRuntime 实例，返回凭证（slot index as double）
MWORKS_EXPORT MoReal user_runtime_create(MoString user_name_ptr);

/// 销毁实例
MWORKS_EXPORT void user_runtime_destroy(MoReal cred);

/// 获取子用户数量
MWORKS_EXPORT MoInteger user_runtime_get_user_count(MoReal cred);

/// 获取共享 IP（所有子用户相同）
MWORKS_EXPORT MoReal user_runtime_get_ip(MoReal cred);

/// 获取 outstanding 缓冲区大小
MWORKS_EXPORT MoInteger user_runtime_get_outstanding_buffer_size(MoReal cred);

/**
 * @brief 尝试获取下一个待发送的包。
 * @return 1 表示有包，0 表示无包
 */
MWORKS_EXPORT MoBoolean user_runtime_try_emit(MoReal cred, MoReal current_time, MoReal* pkg_cred);
MWORKS_EXPORT MoInteger user_runtime_try_emit_batch(MoReal cred, MoReal current_time,
                                                    MoReal* pkg_creds, MoInteger max_count);

/// 处理收到的响应包，返回 1=匹配成功, 0=孤儿响应
MWORKS_EXPORT MoBoolean user_runtime_handle_response(MoReal cred, MoReal pkg_cred,
                                                     MoReal current_time, MoReal* response_delay);

/// 检测超时请求，返回本 tick 超时数量
MWORKS_EXPORT MoInteger user_runtime_check_timeouts(MoReal cred, MoReal current_time);

/// 统计查询
MWORKS_EXPORT MoInteger user_runtime_get_total_pkgs_sent(MoReal cred);
MWORKS_EXPORT MoReal user_runtime_get_total_bytes_sent(MoReal cred);
MWORKS_EXPORT MoInteger user_runtime_get_total_responses_received(MoReal cred);
MWORKS_EXPORT MoReal user_runtime_get_total_response_bytes(MoReal cred);
MWORKS_EXPORT MoReal user_runtime_get_total_response_delay(MoReal cred);
MWORKS_EXPORT MoInteger user_runtime_get_total_timeouts(MoReal cred);
MWORKS_EXPORT MoInteger user_runtime_get_outstanding_count(MoReal cred);
MWORKS_EXPORT MoInteger user_runtime_get_orphan_responses(MoReal cred);
MWORKS_EXPORT void user_runtime_get_listener_diagnostics(
    MoReal cred, MoInteger* listener_connection_count, MoInteger* listener_active_responses,
    MoInteger* listener_max_active_responses, MoInteger* listener_pending_timeouts,
    MoInteger* listener_max_pending_timeouts, MoReal* listener_timeouts_scheduled,
    MoReal* listener_timeouts_cancelled, MoReal* listener_timeouts_fired,
    MoReal* listener_response_dispatch_count, MoReal* listener_response_dispatch_wait_ms_total,
    MoReal* listener_response_dispatch_wait_ms_max);

}  // extern "C"
