#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "policy/distribution.hpp"

namespace hybrisim::policy {

/// 用户运行模式
enum class UserMode {
  Simulated,  // 虚拟模式（当前行为：从请求池自动发送）
  Real,       // 真实模式（HTTP 监听，接收真实用户请求）
};

/// 源端口范围配置
struct SourcePortRange {
  std::int32_t lo = 49152;  // 默认避开常见端口（与 NAT 表一致）
  std::int32_t hi = 65535;
};

struct UserDuration {
  double start_s = 0.0;
  double end_s = -1.0;
};

/// 真实用户配置
struct RealUserConfig {
  std::int32_t listener_port = 0;   // HTTP 监听端口
  double request_timeout_s = 30.0;  // 单次请求超时（秒）
};

struct UserPolicyConfig {
  // ── 公共字段 ──
  UserMode mode = UserMode::Simulated;
  std::array<std::int32_t, 4> ip{};
  std::int32_t count = 1;
  SourcePortRange source_port_range;  // 子用户源端口范围（顺序分配）
  // simulated 的目标服务；real 模式由 real.fallback_target_service 填入，
  // 作为请求未携带目标服务时的显式 fallback。
  std::string target_service_name;

  // ── 虚拟模式字段 ──
  double response_timeout_s = 0.0;
  std::int32_t outstanding_buffer_size = 0;
  std::string request_pool_path;          // JSONL 文件路径（每行一个 PacketPayload 封装对象）
  std::string request_pool_mode;          // "round_robin" / "random"
  std::int32_t request_pool_handle = -1;  // 池 handle（创建后填充）

  ValueDistributionConfig interval;  // 发包间隔分布配置（秒）
  UserDuration duration;             // 发包时间窗口

  // ── 真实模式字段 ──
  RealUserConfig real;

  // ── 方法 ──
  bool is_simulated() const { return mode == UserMode::Simulated; }
};

UserPolicyConfig load_user_policy_config(const std::string& user_name);

}  // namespace hybrisim::policy
