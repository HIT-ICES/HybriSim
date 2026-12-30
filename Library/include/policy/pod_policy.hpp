#pragma once

#include <cstddef>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "mworks/mo_type.h"
#include "policy/distribution.hpp"
#include "tools/request_pool.hpp"
#include "utils/export.hpp"

namespace hybrisim::policy {

/// Pod 运行模式
enum class PodMode {
  Real,       // 对接真实微服务
  Simulated,  // 模拟微服务（数据池 + 随机延迟）
};

enum class SimulatedDownstreamMode {
  SequentialAll,
  RandomOne,
};

/// 数据池配置（用于模拟微服务的各阶段响应池）
///
/// 新版每行 JSONL 是一个完整的 PacketPayload 封装对象（{"body":..,"header":..,"status":..}），
/// body 和 header 使用字符串或 null，header 字符串的内容为 JSON 对象。
struct ResponsePoolConfig {
  std::string jsonl_path;  // JSONL 文件路径
  tools::SelectionMode mode = tools::SelectionMode::RoundRobin;
  std::int32_t handle = -1;  // 运行时填充（RequestPoolStore handle）
};

/// Per-pod work-conserving CPU resource station.
struct MWORKS_EXPORT SimulatedResourceConfig {
  double capacity_cores = 1.0;
  double max_cores_per_request = 1.0;
};

/// Local execution cost of one simulated operation. Service demand is measured
/// in core-seconds; intrinsic delay is measured in model seconds.
struct MWORKS_EXPORT SimulatedPerformanceConfig {
  ValueDistributionConfig service_demand;
  ValueDistributionConfig intrinsic_delay;
};

/// 模拟微服务完整配置
struct MWORKS_EXPORT SimulatedConfig {
  // ── 下游标记（显式声明，与 RealConfig 一致） ──
  bool has_downstream = false;  // 是否有下游依赖

  // ── 下游服务列表（每个下游携带自己的请求池） ──
  struct Downstream {
    std::string service_name;
    ResponsePoolConfig pool;     // 发送给此下游的请求数据池
    std::string method;          // HTTP 方法（可选，空=不生成 RequestMeta）
    std::string path;            // URL 路径（可选，空=不生成 RequestMeta）
    bool forward_input = false;  // 克隆并转发当前输入payload
  };
  std::vector<Downstream> downstreams;
  SimulatedDownstreamMode downstream_mode = SimulatedDownstreamMode::SequentialAll;
  double downstream_timeout_s = 30.0;  // 模型时间；每个下游阶段独立计时

  // ── 统一响应池（返回给上游的数据） ──
  ResponsePoolConfig response_pool;

  // ── 资源与性能配置 ──
  SimulatedResourceConfig resource;
  SimulatedPerformanceConfig performance;

  struct Operation {
    std::string name;
    std::string match_method;
    std::string match_path;
    std::string path_prefix;
    bool is_default = false;
    bool passthrough_response = false;
    std::vector<Downstream> downstreams;
    SimulatedDownstreamMode downstream_mode = SimulatedDownstreamMode::SequentialAll;
    ResponsePoolConfig response_pool;
    std::optional<SimulatedPerformanceConfig> performance;

    bool matches(const std::string& method, const std::string& path) const;
  };
  std::vector<Operation> operations;

  std::size_t select_downstream_index() const;
  std::int32_t next_downstream_index_after(std::size_t selected_index) const;
  std::size_t select_operation_index(const std::string& method, const std::string& path) const;
};

/// 由 Kubernetes Bridge Agent 执行的真实微服务配置。
struct RealConfig {
  std::string port_name = "http";
  double request_timeout_s = 5.0;

  std::string default_method = "POST";  // 默认 HTTP 方法（无 RequestMeta 时使用）
};

struct PodRuntimeConfig {
  // ── 公共字段 ──
  std::string service_name;
  std::int32_t map_port = 0;
  std::string selection_policy = "round_robin";
  PodMode mode = PodMode::Real;
  std::int32_t initial_count = 1;

  // ── 模式特有配置 ──
  RealConfig real;
  SimulatedConfig simulated;

  // ── 方法 ──
  bool is_simulated() const { return mode == PodMode::Simulated; }

  bool has_downstream() const { return is_simulated() && simulated.has_downstream; }
};

MWORKS_EXPORT PodRuntimeConfig load_pod_runtime_config(const std::string& pod_group_name);

}  // namespace hybrisim::policy

extern "C" {

MWORKS_EXPORT void pod_load_pod_policy(MoString pod_group_name_ptr, MoInteger* map_port,
                                       MoString* service_name, MoString* selection_policy,
                                       MoInteger* initial_count);

}  // extern "C"
