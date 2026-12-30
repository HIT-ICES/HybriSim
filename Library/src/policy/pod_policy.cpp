#include "policy/pod_policy.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_set>

#include "tools/random_distributions.hpp"
#include "tools/request_pool.hpp"
#include "utils/c_api_guard.hpp"
#include "utils/env.hpp"
#include "utils/file.hpp"
#include "utils/json_utils.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"

namespace {

constexpr const char* kDefaultConfigFile = "policy/pod_policy.json";

using hybrisim::util::LoggerFactory;
LoggerFactory logger("PodPolicy");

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

std::string normalized_http_method(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
  return value;
}

/// 解析一个响应池配置并创建 RequestPool。
///
/// JSONL 每行是完整 PacketPayload 封装对象，header 与 body 在同一文件中。
hybrisim::policy::ResponsePoolConfig parse_response_pool(const nlohmann::json& pool_json) {
  require_only_keys(pool_json, {"jsonl_path", "mode"}, "pod policy response pool");
  hybrisim::policy::ResponsePoolConfig pool_cfg;
  pool_cfg.jsonl_path = pool_json.at("jsonl_path").get<std::string>();
  const std::string mode_str = pool_json.value("mode", "round_robin");
  pool_cfg.mode = hybrisim::tools::parse_selection_mode(mode_str);

  // 创建 RequestPool 并获取 handle
  hybrisim::tools::PoolConfig pc;
  pc.jsonl_path = pool_cfg.jsonl_path;
  pc.mode = pool_cfg.mode;
  pool_cfg.handle = hybrisim::tools::RequestPoolStore::instance().get_or_create(pc);

  return pool_cfg;
}

hybrisim::policy::SimulatedDownstreamMode parse_downstream_mode(const std::string& value) {
  if (value == "sequential_all") {
    return hybrisim::policy::SimulatedDownstreamMode::SequentialAll;
  }
  if (value == "random_one") {
    return hybrisim::policy::SimulatedDownstreamMode::RandomOne;
  }
  HYBRISIM_SAFE_CHECK_CONFIG(false, "Pod策略加载: downstream_mode必须为sequential_all或random_one");
  return hybrisim::policy::SimulatedDownstreamMode::SequentialAll;
}

hybrisim::policy::SimulatedConfig::Downstream parse_simulated_downstream(const nlohmann::json& ds) {
  require_only_keys(ds, {"service_name", "forward_input", "pool", "method", "path"},
                    "pod policy simulated downstream");
  hybrisim::policy::SimulatedConfig::Downstream result;
  result.service_name = ds.at("service_name").get<std::string>();
  result.forward_input = ds.value("forward_input", false);
  if (!result.forward_input) {
    HYBRISIM_SAFE_CHECK_CONFIG(ds.contains("pool") && ds.at("pool").is_object(),
                               "Pod策略加载: 非forward_input下游必须提供pool");
    result.pool = parse_response_pool(ds.at("pool"));
  }
  result.method = ds.value("method", "");
  result.path = ds.value("path", "");
  return result;
}

hybrisim::policy::SimulatedConfig::Operation parse_simulated_operation(
    const nlohmann::json& value) {
  HYBRISIM_SAFE_CHECK_CONFIG(value.is_object(), "Pod策略加载: operation必须是对象");
  require_only_keys(value,
                    {"name", "match", "response_mode", "response_pool", "performance",
                     "downstreams", "downstream_mode"},
                    "pod policy simulated operation");
  hybrisim::policy::SimulatedConfig::Operation operation;
  operation.name = value.at("name").get<std::string>();
  HYBRISIM_SAFE_CHECK_CONFIG(!operation.name.empty(), "Pod策略加载: operation.name不能为空");
  HYBRISIM_SAFE_CHECK_CONFIG(value.contains("match") && value.at("match").is_object(),
                             "Pod策略加载: operation.match必须是对象");
  const auto& match = value.at("match");
  require_only_keys(match, {"default", "method", "path", "path_prefix"},
                    "pod policy operation match");
  operation.is_default = match.value("default", false);
  operation.match_method = match.value("method", "");
  operation.match_path = match.value("path", "");
  operation.path_prefix = match.value("path_prefix", "");
  HYBRISIM_SAFE_CHECK_CONFIG(
      operation.is_default != (!operation.match_path.empty() || !operation.path_prefix.empty()),
      "Pod策略加载: operation必须是default或提供path/path_prefix，不能同时存在");
  HYBRISIM_SAFE_CHECK_CONFIG(operation.match_path.empty() || operation.path_prefix.empty(),
                             "Pod策略加载: operation不能同时提供path和path_prefix");
  HYBRISIM_SAFE_CHECK_CONFIG(
      !operation.is_default || operation.match_method.empty(),
      "Pod策略加载: default operation不能配置match.method（该字段不会参与default匹配）");
  const std::string response_mode = value.value("response_mode", "generated");
  HYBRISIM_SAFE_CHECK_CONFIG(response_mode == "generated" || response_mode == "passthrough",
                             "Pod策略加载: response_mode必须为generated或passthrough");
  operation.passthrough_response = response_mode == "passthrough";
  if (!operation.passthrough_response) {
    HYBRISIM_SAFE_CHECK_CONFIG(
        value.contains("response_pool") && value.at("response_pool").is_object(),
        "Pod策略加载: generated operation必须提供response_pool");
    operation.response_pool = parse_response_pool(value.at("response_pool"));
  }
  if (value.contains("performance")) {
    HYBRISIM_SAFE_CHECK_CONFIG(value.at("performance").is_object(),
                               "Pod策略加载: operation.performance必须是对象");
    const auto& performance = value.at("performance");
    require_only_keys(performance, {"service_demand", "intrinsic_delay"},
                      "pod policy operation performance");
    HYBRISIM_SAFE_CHECK_CONFIG(
        performance.contains("service_demand") && performance.at("service_demand").is_object(),
        "Pod策略加载: operation.performance.service_demand必须是对象");
    hybrisim::policy::SimulatedPerformanceConfig parsed_performance;
    parsed_performance.service_demand = hybrisim::policy::ValueDistributionConfig::from_json(
        performance.at("service_demand"), "operation.performance.service_demand");
    if (performance.contains("intrinsic_delay")) {
      HYBRISIM_SAFE_CHECK_CONFIG(performance.at("intrinsic_delay").is_object(),
                                 "Pod策略加载: operation.performance.intrinsic_delay必须是对象");
      parsed_performance.intrinsic_delay = hybrisim::policy::ValueDistributionConfig::from_json(
          performance.at("intrinsic_delay"), "operation.performance.intrinsic_delay");
    }
    operation.performance = std::move(parsed_performance);
  }
  if (value.contains("downstreams")) {
    for (const auto& downstream : value.at("downstreams")) {
      operation.downstreams.push_back(parse_simulated_downstream(downstream));
    }
  }
  operation.downstream_mode =
      parse_downstream_mode(value.value("downstream_mode", "sequential_all"));
  HYBRISIM_SAFE_CHECK_CONFIG(!operation.passthrough_response || !operation.downstreams.empty(),
                             "Pod策略加载: passthrough operation必须有下游");
  return operation;
}

/// 解析模拟微服务配置
void parse_simulated_config(const nlohmann::json& resp,
                            hybrisim::policy::PodRuntimeConfig& config) {
  const auto& sim = resp.at("simulated");
  require_only_keys(sim,
                    {"has_downstream", "downstreams", "downstream_mode", "downstream_timeout_s",
                     "response_pool", "resource", "performance", "operations"},
                    "pod policy simulated");
  // ── 下游标记（显式读取） ──
  config.simulated.has_downstream = sim.value("has_downstream", false);

  // ── 下游服务列表（每个下游携带自己的请求池） ──
  if (sim.contains("downstreams") && sim.at("downstreams").is_array()) {
    for (const auto& ds : sim.at("downstreams")) {
      config.simulated.downstreams.push_back(parse_simulated_downstream(ds));
    }
  }

  config.simulated.downstream_mode =
      parse_downstream_mode(sim.value("downstream_mode", "sequential_all"));
  config.simulated.downstream_timeout_s = sim.value("downstream_timeout_s", 30.0);
  HYBRISIM_SAFE_CHECK_CONFIG(std::isfinite(config.simulated.downstream_timeout_s) &&
                                 config.simulated.downstream_timeout_s > 0.0,
                             "Pod策略加载: simulated.downstream_timeout_s必须为正数");

  // ── 交叉校验：has_downstream 与 downstreams 一致性 ──
  const bool actual_has_downstream = !config.simulated.downstreams.empty();
  HYBRISIM_SAFE_CHECK_CONFIG(config.simulated.has_downstream == actual_has_downstream,
                             "Pod策略加载: simulated.has_downstream 与 downstreams 数组不一致");

  // ── 响应池（response_pool，必填） ──
  HYBRISIM_SAFE_CHECK_CONFIG(sim.contains("response_pool") && sim.at("response_pool").is_object(),
                             "Pod策略加载: simulated.response_pool 必须提供");
  config.simulated.response_pool = parse_response_pool(sim.at("response_pool"));

  HYBRISIM_SAFE_CHECK_CONFIG(sim.contains("resource") && sim.at("resource").is_object(),
                             "Pod策略加载: simulated.resource必须是对象");
  const auto& resource = sim.at("resource");
  require_only_keys(resource, {"capacity_cores", "max_cores_per_request"},
                    "pod policy simulated resource");
  config.simulated.resource.capacity_cores = resource.at("capacity_cores").get<double>();
  config.simulated.resource.max_cores_per_request = resource.value("max_cores_per_request", 1.0);
  HYBRISIM_SAFE_CHECK_CONFIG(std::isfinite(config.simulated.resource.capacity_cores) &&
                                 config.simulated.resource.capacity_cores > 0.0,
                             "Pod策略加载: simulated.resource.capacity_cores必须为正数");
  HYBRISIM_SAFE_CHECK_CONFIG(std::isfinite(config.simulated.resource.max_cores_per_request) &&
                                 config.simulated.resource.max_cores_per_request > 0.0,
                             "Pod策略加载: simulated.resource.max_cores_per_request必须为正数");

  HYBRISIM_SAFE_CHECK_CONFIG(sim.contains("performance") && sim.at("performance").is_object(),
                             "Pod策略加载: simulated.performance必须是对象");
  const auto& performance = sim.at("performance");
  require_only_keys(performance, {"service_demand", "intrinsic_delay"},
                    "pod policy simulated performance");
  HYBRISIM_SAFE_CHECK_CONFIG(
      performance.contains("service_demand") && performance.at("service_demand").is_object(),
      "Pod策略加载: simulated.performance.service_demand必须是对象");
  config.simulated.performance.service_demand =
      hybrisim::policy::ValueDistributionConfig::from_json(performance.at("service_demand"),
                                                           "simulated.performance.service_demand");
  if (performance.contains("intrinsic_delay")) {
    HYBRISIM_SAFE_CHECK_CONFIG(performance.at("intrinsic_delay").is_object(),
                               "Pod策略加载: simulated.performance.intrinsic_delay必须是对象");
    config.simulated.performance.intrinsic_delay =
        hybrisim::policy::ValueDistributionConfig::from_json(
            performance.at("intrinsic_delay"), "simulated.performance.intrinsic_delay");
  }

  if (sim.contains("operations")) {
    HYBRISIM_SAFE_CHECK_CONFIG(sim.at("operations").is_array() && !sim.at("operations").empty(),
                               "Pod策略加载: simulated.operations必须是非空数组");
    std::size_t default_count = 0;
    std::unordered_set<std::string> operation_names;
    for (const auto& operation : sim.at("operations")) {
      auto parsed = parse_simulated_operation(operation);
      const std::string duplicate_message = "Pod策略加载: operation.name重复: " + parsed.name;
      HYBRISIM_SAFE_CHECK_CONFIG(operation_names.insert(parsed.name).second,
                                 duplicate_message.c_str());
      if (parsed.is_default) ++default_count;
      config.simulated.operations.push_back(std::move(parsed));
    }
    HYBRISIM_SAFE_CHECK_CONFIG(default_count == 1,
                               "Pod策略加载: simulated.operations必须且只能包含一个default规则");

    const auto method_covers = [](const auto& earlier, const auto& later) {
      return earlier.match_method.empty() ||
             (!later.match_method.empty() && normalized_http_method(earlier.match_method) ==
                                                 normalized_http_method(later.match_method));
    };
    const auto path_covers = [](const auto& earlier, const auto& later) {
      if (!earlier.match_path.empty()) {
        return !later.match_path.empty() && earlier.match_path == later.match_path;
      }
      if (!earlier.path_prefix.empty()) {
        if (!later.match_path.empty()) {
          return later.match_path.starts_with(earlier.path_prefix);
        }
        return !later.path_prefix.empty() && later.path_prefix.starts_with(earlier.path_prefix);
      }
      return false;
    };
    for (std::size_t later_index = 0; later_index < config.simulated.operations.size();
         ++later_index) {
      const auto& later = config.simulated.operations[later_index];
      if (later.is_default) continue;
      for (std::size_t earlier_index = 0; earlier_index < later_index; ++earlier_index) {
        const auto& earlier = config.simulated.operations[earlier_index];
        if (earlier.is_default) continue;
        if (method_covers(earlier, later) && path_covers(earlier, later)) {
          const std::string shadow_message = "Pod策略加载: operation '" + later.name +
                                             "' 被更早的 operation '" + earlier.name +
                                             "' 完全遮蔽，永远无法匹配";
          HYBRISIM_SAFE_CHECK_CONFIG(false, shadow_message.c_str());
        }
      }
    }
  }
}

/// 解析真实微服务配置（从 real 子对象读取）
void parse_real_config(const nlohmann::json& resp, hybrisim::policy::PodRuntimeConfig& config) {
  HYBRISIM_SAFE_CHECK_CONFIG(resp.contains("real") && resp.at("real").is_object(),
                             "Pod策略加载: real模式必须包含 'real' 子对象");
  const auto& r = resp.at("real");
  require_only_keys(r, {"request_timeout_s", "default_method", "port_name"},
                    "pod policy real");
  config.real.request_timeout_s = r.value("request_timeout_s", 5.0);
  HYBRISIM_SAFE_CHECK_CONFIG(
      std::isfinite(config.real.request_timeout_s) && config.real.request_timeout_s > 0.0,
      "Pod策略加载: real.request_timeout_s必须为正数");
  config.real.default_method = r.value("default_method", "POST");
  config.real.port_name = r.value("port_name", "http");
  HYBRISIM_SAFE_CHECK_CONFIG(!config.real.port_name.empty(),
                             "Pod策略加载: real.port_name不能为空");
}

}  // namespace

namespace hybrisim::policy {

namespace {

std::string path_without_query(const std::string& value) {
  return value.substr(0, value.find('?'));
}

}  // namespace

bool SimulatedConfig::Operation::matches(const std::string& method, const std::string& path) const {
  if (is_default) return false;
  if (!match_method.empty() &&
      normalized_http_method(method) != normalized_http_method(match_method)) {
    return false;
  }
  const std::string clean_path = path_without_query(path);
  if (!match_path.empty()) return clean_path == match_path;
  if (!path_prefix.empty()) return clean_path.starts_with(path_prefix);
  return false;
}

std::size_t SimulatedConfig::select_operation_index(const std::string& method,
                                                    const std::string& path) const {
  std::size_t default_index = operations.size();
  for (std::size_t i = 0; i < operations.size(); ++i) {
    if (operations[i].is_default) {
      default_index = i;
    } else if (operations[i].matches(method, path)) {
      return i;
    }
  }
  HYBRISIM_SAFE_CHECK_CONFIG(
      default_index < operations.size(),
      "SimulatedConfig: no operation matched and no default operation exists");
  return default_index;
}

std::size_t SimulatedConfig::select_downstream_index() const {
  HYBRISIM_SAFE_CHECK_CONFIG(!downstreams.empty(),
                             "SimulatedConfig: cannot select from empty downstreams");
  if (downstream_mode == SimulatedDownstreamMode::RandomOne) {
    return hybrisim::tools::random_index(downstreams.size());
  }
  return 0;
}

std::int32_t SimulatedConfig::next_downstream_index_after(std::size_t selected_index) const {
  HYBRISIM_SAFE_CHECK_CONFIG(selected_index < downstreams.size(),
                             "SimulatedConfig: selected downstream index out of range");
  if (downstream_mode == SimulatedDownstreamMode::RandomOne) {
    return static_cast<std::int32_t>(downstreams.size());
  }
  return static_cast<std::int32_t>(selected_index + 1);
}

PodRuntimeConfig load_pod_runtime_config(const std::string& pod_group_name) {
  const std::string path = get_env_or_default("CNS_POD_POLICY_FILE", kDefaultConfigFile);
  const std::filesystem::path policy_path(path);
  const auto cached = hybrisim::util::FileHelper::ReadResourceJsonCached(policy_path);

  const nlohmann::json& resp = hybrisim::util::find_json_item_by_name(
      *cached, "pod_groups", "pod_group_name", pod_group_name, "Pod策略加载");
  PodRuntimeConfig config{};
  config.service_name = resp.at("service_name").get<std::string>();
  config.map_port = resp.at("map_port").get<std::int32_t>();
  config.selection_policy = resp.value("selection_policy", "round_robin");
  HYBRISIM_SAFE_CHECK_CONFIG(
      config.selection_policy == "round_robin" || config.selection_policy == "random",
      "Pod policy load: selection_policy must be 'round_robin' or 'random'");

  // ── 模式判断（mode 字段必须显式声明） ──
  const std::string mode_str = resp.at("mode").get<std::string>();
  if (mode_str == "simulated") {
    config.mode = PodMode::Simulated;
    require_only_keys(resp,
                      {"pod_group_name", "service_name", "map_port", "selection_policy", "mode",
                       "initial_count", "simulated"},
                      "pod policy simulated group");
  } else if (mode_str == "real") {
    config.mode = PodMode::Real;
    require_only_keys(resp,
                      {"pod_group_name", "service_name", "map_port", "selection_policy", "mode",
                       "initial_count", "real"},
                      "pod policy real group");
  } else {
    HYBRISIM_SAFE_CHECK_CONFIG(false, "Pod策略加载: mode字段必须显式指定为 'real' 或 'simulated'");
  }

  // ── 模式特有配置 ──
  if (config.mode == PodMode::Simulated) {
    parse_simulated_config(resp, config);
  } else {
    parse_real_config(resp, config);
  }

  // ── 初始 pod 数量 ──
  if (resp.contains("initial_count")) {
    const std::int32_t json_count = resp.at("initial_count").get<std::int32_t>();
    HYBRISIM_SAFE_CHECK_CONFIG(json_count >= 1, "Pod策略加载: initial_count 必须 >= 1");
    config.initial_count = json_count;
  } else if (config.mode == PodMode::Real) {
    HYBRISIM_SAFE_CHECK_CONFIG(false, "Pod策略加载: real模式必须显式提供initial_count");
  }

  HYBRISIM_DEBUG_LOG(
      logger,
      "Pod策略解析完成: pod_group_name={} service_name={} map_port={} mode={} has_downstream={}",
      pod_group_name, config.service_name, config.map_port,
      config.is_simulated() ? "simulated" : "real", config.has_downstream());
  return config;
}

}  // namespace hybrisim::policy

extern "C" {

MWORKS_EXPORT void pod_load_pod_policy(const char* pod_group_name_ptr, std::int32_t* map_port,
                                       const char** service_name, const char** selection_policy,
                                       std::int32_t* initial_count) {
  return hybrisim::util::guard_c_api("pod_load_pod_policy failed", [&] {
    HYBRISIM_DEBUG_LOG(logger, "加载Pod策略配置: pod_group_name={}",
                       pod_group_name_ptr ? pod_group_name_ptr : "<null>");
    HYBRISIM_SAFE_CHECK_API(pod_group_name_ptr != nullptr, "Pod策略加载: pod_group_name为空");
    HYBRISIM_SAFE_CHECK_API(map_port != nullptr && service_name != nullptr &&
                                selection_policy != nullptr && initial_count != nullptr,
                            "Pod策略加载: 输出参数为空");

    // NOTE: All returned string pointers are valid only until the next call to this function.
    // MWORKS Modelica side must copy each string immediately after the call.
    static thread_local std::string svc_buf;
    static thread_local std::string sel_buf;

    const hybrisim::policy::PodRuntimeConfig config =
        hybrisim::policy::load_pod_runtime_config(std::string(pod_group_name_ptr));

    svc_buf = config.service_name;
    sel_buf = config.selection_policy;

    *map_port = config.map_port;
    *service_name = svc_buf.c_str();
    *selection_policy = sel_buf.c_str();
    *initial_count = config.initial_count;
  });
}

}  // extern "C"
