#include "policy/user_policy.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_set>

#include "tools/request_pool.hpp"
#include "utils/env.hpp"
#include "utils/file.hpp"
#include "utils/json_utils.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"

namespace {

constexpr const char* kDefaultConfigFile = "policy/user_policy.json";

using hybrisim::util::LoggerFactory;
LoggerFactory logger("UserPolicy");

inline void validate_ipv4(const std::array<std::int32_t, 4>& ip, const char* message) {
  const bool valid =
      std::all_of(ip.begin(), ip.end(), [](std::int32_t part) { return part >= 0 && part <= 255; });
  HYBRISIM_SAFE_CHECK_CONFIG(valid, message);
}

void require_only_keys(const nlohmann::json& value, std::initializer_list<const char*> allowed,
                       const char* context) {
  HYBRISIM_SAFE_CHECK_CONFIG(value.is_object(), context);
  std::unordered_set<std::string> keys;
  keys.reserve(allowed.size());
  for (const char* key : allowed) keys.emplace(key);
  for (const auto& [key, ignored] : value.items()) {
    (void)ignored;
    if (!keys.contains(key)) {
      const std::string message = std::string(context) + ": unknown field '" + key + "'";
      HYBRISIM_SAFE_CHECK_CONFIG(false, message.c_str());
    }
  }
}

}  // namespace

namespace hybrisim::policy {

UserPolicyConfig load_user_policy_config(const std::string& user_name) {
  const std::string path = get_env_or_default("CNS_USER_POLICY_FILE", kDefaultConfigFile);
  const std::filesystem::path policy_path(path);
  const auto cached = hybrisim::util::FileHelper::ReadResourceJsonCached(policy_path);

  const nlohmann::json& resp = hybrisim::util::find_json_item_by_name(
      *cached, "users", "user_name", user_name, "User policy load");
  UserPolicyConfig config{};

  // ── 解析 mode ──
  const std::string mode_str = resp.at("mode").get<std::string>();
  if (mode_str == "real") {
    config.mode = UserMode::Real;
    require_only_keys(resp, {"user_name", "mode", "ip", "count", "source_port_range", "real"},
                      "User policy real user");
  } else if (mode_str == "simulated") {
    config.mode = UserMode::Simulated;
    require_only_keys(
        resp,
        {"user_name", "mode", "ip", "count", "source_port_range", "target_service_name",
         "request_pool", "interval", "response_timeout_s", "outstanding_buffer_size", "duration"},
        "User policy simulated user");
  } else {
    HYBRISIM_SAFE_CHECK_CONFIG(false, "User policy load: mode must be 'real' or 'simulated'");
  }

  config.ip = resp.at("ip").get<std::array<std::int32_t, 4>>();
  config.count = resp.value("count", 1);

  // 解析 source_port_range（数组 [lo, hi]，缺失时默认 [49152, 65535]）
  if (resp.contains("source_port_range") && resp.at("source_port_range").is_array()) {
    const auto& arr = resp.at("source_port_range");
    HYBRISIM_SAFE_CHECK_CONFIG(arr.size() == 2,
                               "User policy load: source_port_range must be [lo, hi]");
    config.source_port_range.lo = arr[0].get<std::int32_t>();
    config.source_port_range.hi = arr[1].get<std::int32_t>();
  }
  // 默认值已在 SourcePortRange 定义中设置（49152, 65535）

  // ── 按模式解析特有字段 ──
  if (config.mode == UserMode::Simulated) {
    config.response_timeout_s = resp.at("response_timeout_s").get<double>();
    config.outstanding_buffer_size = resp.at("outstanding_buffer_size").get<std::int32_t>();
    config.target_service_name = resp.at("target_service_name").get<std::string>();

    // 解析 request_pool 配置
    const auto& pool_cfg = resp.at("request_pool");
    require_only_keys(pool_cfg, {"jsonl_path", "mode"}, "User policy request_pool");
    config.request_pool_path = pool_cfg.at("jsonl_path").get<std::string>();
    config.request_pool_mode = pool_cfg.at("mode").get<std::string>();

    // 解析 interval 分布配置
    config.interval = ValueDistributionConfig::from_json(resp.at("interval"), "user interval", 0.0);

    if (resp.contains("duration")) {
      const auto& dur = resp.at("duration");
      require_only_keys(dur, {"start", "end"}, "User policy duration");
      config.duration.start_s = dur.value("start", 0.0);
      config.duration.end_s = dur.value("end", -1.0);
    }

    // 创建请求池
    hybrisim::tools::PoolConfig pc;
    pc.jsonl_path = config.request_pool_path;
    pc.mode = hybrisim::tools::parse_selection_mode(config.request_pool_mode);
    config.request_pool_handle = hybrisim::tools::RequestPoolStore::instance().get_or_create(pc);

    // 不再创建独立的 header 请求池（header 与 body 合并到 request_pool）
  } else {
    // ── 真实模式：解析 real 配置 ──
    HYBRISIM_SAFE_CHECK_CONFIG(resp.contains("real") && resp.at("real").is_object(),
                               "User policy load: real mode requires a 'real' object");
    const auto& real_cfg = resp.at("real");
    require_only_keys(real_cfg, {"listener_port", "request_timeout_s", "fallback_target_service"},
                      "User policy real");
    config.real.listener_port = real_cfg.at("listener_port").get<std::int32_t>();
    config.real.request_timeout_s = real_cfg.value("request_timeout_s", 30.0);

    if (real_cfg.contains("fallback_target_service")) {
      config.target_service_name = real_cfg.at("fallback_target_service").get<std::string>();
    } else {
      HYBRISIM_DEBUG_LOG(logger,
                         "Real user policy未配置fallback_target_service: "
                         "user_name={}，依赖per-request目标服务映射",
                         user_name);
    }
  }

  // ── 校验 ──
  validate_ipv4(config.ip, "User policy load: ip must contain 4 integers in 0..255");
  HYBRISIM_SAFE_CHECK_CONFIG(config.count >= 1, "User policy load: count must be >= 1");
  HYBRISIM_SAFE_CHECK_CONFIG(
      config.source_port_range.lo > 0 && config.source_port_range.lo <= 65535,
      "User policy load: source_port_range.lo out of range");
  HYBRISIM_SAFE_CHECK_CONFIG(
      config.source_port_range.hi > 0 && config.source_port_range.hi <= 65535,
      "User policy load: source_port_range.hi out of range");
  HYBRISIM_SAFE_CHECK_CONFIG(config.source_port_range.lo <= config.source_port_range.hi,
                             "User policy load: source_port_range.lo must be <= hi");
  HYBRISIM_SAFE_CHECK_CONFIG(
      config.count <= (config.source_port_range.hi - config.source_port_range.lo + 1),
      "User policy load: count exceeds available port range");

  if (config.mode == UserMode::Simulated) {
    HYBRISIM_SAFE_CHECK_CONFIG(config.response_timeout_s >= 0.0,
                               "User policy load: response_timeout_s must be >= 0");
    HYBRISIM_SAFE_CHECK_CONFIG(config.outstanding_buffer_size > 0,
                               "User policy load: outstanding_buffer_size must be > 0");
    HYBRISIM_SAFE_CHECK_CONFIG(config.interval.min > 0.0,
                               "User policy load: interval minimum must be > 0");
    HYBRISIM_SAFE_CHECK_CONFIG(config.duration.start_s >= 0.0,
                               "User policy load: duration.start must be >= 0");
    HYBRISIM_SAFE_CHECK_CONFIG(
        config.duration.end_s < 0 || config.duration.end_s > config.duration.start_s,
        "User policy load: duration.end must be < 0 (unlimited) or > duration.start");
  } else {
    HYBRISIM_SAFE_CHECK_CONFIG(config.real.listener_port > 0 && config.real.listener_port <= 65535,
                               "User policy load: real.listener_port must be in 1..65535");
    HYBRISIM_SAFE_CHECK_CONFIG(config.real.request_timeout_s > 0.0,
                               "User policy load: real.request_timeout_s must be > 0");
  }

  if (config.mode == UserMode::Simulated) {
    HYBRISIM_DEBUG_LOG(logger,
                       "User policy parsed: user_name={} mode=simulated ip={}.{}.{}.{} count={} "
                       "source_port_range=[{},{}] response_timeout_s={} outstanding_buffer_size={}",
                       user_name, config.ip[0], config.ip[1], config.ip[2], config.ip[3],
                       config.count, config.source_port_range.lo, config.source_port_range.hi,
                       config.response_timeout_s, config.outstanding_buffer_size);
  } else {
    HYBRISIM_DEBUG_LOG(logger,
                       "User policy parsed: user_name={} mode=real ip={}.{}.{}.{} count={} "
                       "source_port_range=[{},{}] listener_port={} request_timeout_s={}",
                       user_name, config.ip[0], config.ip[1], config.ip[2], config.ip[3],
                       config.count, config.source_port_range.lo, config.source_port_range.hi,
                       config.real.listener_port, config.real.request_timeout_s);
  }
  return config;
}

}  // namespace hybrisim::policy
