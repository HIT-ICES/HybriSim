#include <atomic>
#include <cstdint>
#include <mutex>

#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "policy/sidecar_dispatch_policy.hpp"
#include "policy/topology_policy.hpp"
#include "policy/user_policy.hpp"
#include "tools/random_distributions.hpp"
#include "utils/c_api_guard.hpp"
#include "utils/safe_check.hpp"
#include "utils/logger.hpp"

namespace {

using hybrisim::util::LoggerFactory;
LoggerFactory logger("SidecarPolicy");

struct RegisteredTarget {
  std::string pod_group_name;
  double vm_ip;
  std::int32_t map_port;
};

static std::unordered_map<std::string, std::vector<RegisteredTarget>> registry_;
static std::unordered_map<std::string, std::string> pod_group_to_service_;
static std::unordered_map<std::string, std::size_t> next_index_;

// ── Per-request 目标服务映射（真实用户模式使用）──
static std::unordered_map<double, std::string> request_target_service_map_;
static std::mutex request_target_service_mutex_;
static std::atomic<std::uint64_t> empty_target_warning_count_{0};

std::string registered_service_keys_for_debug() {
  std::ostringstream oss;
  bool first = true;
  for (const auto& [service, targets] : registry_) {
    if (!first) oss << ',';
    first = false;
    oss << service << '(' << targets.size() << ')';
  }
  return oss.str();
}

void upsert_registered_target(const std::string& service_name, RegisteredTarget target) {
  std::vector<RegisteredTarget>& targets = registry_[service_name];
  for (RegisteredTarget& existing : targets) {
    if (existing.pod_group_name == target.pod_group_name) {
      existing = std::move(target);
      return;
    }
  }
  targets.push_back(std::move(target));
}

void remove_registered_target_if_present(const std::string& service_name,
                                         const std::string& pod_group_name) {
  auto it = registry_.find(service_name);
  if (it == registry_.end()) return;

  auto& targets = it->second;
  for (auto target_it = targets.begin(); target_it != targets.end(); ++target_it) {
    if (target_it->pod_group_name == pod_group_name) {
      targets.erase(target_it);
      break;
    }
  }
  if (targets.empty()) {
    registry_.erase(it);
  }
}

const std::string& resolve_registered_service_name_or_panic(const char* pod_group_name_ptr) {
  HYBRISIM_SAFE_CHECK_API(pod_group_name_ptr != nullptr, "Sidecar目标选择: pod_group_name为空指针");
  const auto it = pod_group_to_service_.find(std::string(pod_group_name_ptr));
  HYBRISIM_SAFE_CHECK_INVARIANT(it != pod_group_to_service_.end(),
                 "Sidecar目标选择: 源PodGroup尚未注册service_name");
  return it->second;
}

std::size_t select_target_index(std::size_t count, const std::string& route_key,
                                const std::string& policy) {
  if (count == 0) panic("调度策略: 无可用目标");
  if (policy == "random") {
    return hybrisim::tools::random_index(count);
  }
  if (policy == "round_robin") {
    std::size_t& idx = next_index_[route_key];
    const std::size_t out = idx % count;
    idx = (idx + 1) % count;
    return out;
  }
  panic("调度策略: 不支持的策略类型");
}

/**
 * @brief 公共函数：根据服务名和策略选择一个目标 PodGroup。
 * Sidecar 和 IngressGateway 共用此核心逻辑。
 *
 * @param service_name 目标服务名
 * @param route_key    轮询路由键（保证同键同序）
 * @param policy       调度策略（"round_robin" / "random"）
 * @return pair<vm_ip, map_port> 选中目标的 VM IP 和映射端口
 */
std::pair<double, std::int32_t> select_podgroup_for_service(
    const std::string& service_name,
    const std::string& route_key,
    const std::string& policy) {
  auto it = registry_.find(service_name);
  HYBRISIM_SAFE_CHECK_INVARIANT(it != registry_.end() && !it->second.empty(),
                 "调度策略: 未找到已注册的服务目标");

  const auto& targets = it->second;
  const std::size_t idx = select_target_index(targets.size(), route_key, policy);
  const auto& target = targets[idx];
  return {target.vm_ip, target.map_port};
}

}  // namespace

namespace hybrisim::policy {

void store_request_target_service(double request_id, const std::string& service_name) {
  std::lock_guard<std::mutex> lock(request_target_service_mutex_);
  request_target_service_map_[request_id] = service_name;
  HYBRISIM_DEBUG_LOG(logger,
      "存储per-request目标服务: request_id={} service={} map_size={}",
      request_id, service_name, request_target_service_map_.size());
}

std::string pop_request_target_service(double request_id) {
  std::lock_guard<std::mutex> lock(request_target_service_mutex_);
  if (request_id <= 0) {
    HYBRISIM_DEBUG_LOG(logger,
        "per-request目标服务跳过无效request_id: request_id={} map_size={}",
        request_id, request_target_service_map_.size());
    return "";
  }
  auto it = request_target_service_map_.find(request_id);
  if (it == request_target_service_map_.end()) {
    HYBRISIM_DEBUG_LOG(logger,
        "per-request目标服务未命中: request_id={} map_size={}，将回退到user policy",
        request_id, request_target_service_map_.size());
    return "";
  }
  std::string result = std::move(it->second);
  request_target_service_map_.erase(it);
  HYBRISIM_DEBUG_LOG(logger,
      "取出per-request目标服务: request_id={} service={} map_size={}",
      request_id, result, request_target_service_map_.size());
  return result;
}

void discard_request_target_service(double request_id) {
  std::lock_guard<std::mutex> lock(request_target_service_mutex_);
  request_target_service_map_.erase(request_id);
}

}  // namespace hybrisim::policy

extern "C" {

MWORKS_EXPORT void sidecar_reset_state() {
  registry_.clear();
  pod_group_to_service_.clear();
  next_index_.clear();
  empty_target_warning_count_.store(0, std::memory_order_release);
  std::lock_guard<std::mutex> lock(request_target_service_mutex_);
  request_target_service_map_.clear();
}

MWORKS_EXPORT void sidecar_register_pod(const char* pod_group_name_ptr,
                                        const char* service_name_ptr,
                                        double vm_ip, std::int32_t map_port) {
  HYBRISIM_SAFE_CHECK_API(pod_group_name_ptr != nullptr, "Sidecar注册: pod_group_name为空");
  HYBRISIM_SAFE_CHECK_API(service_name_ptr != nullptr, "Sidecar注册: service_name为空");

  const std::string pod_group_name(pod_group_name_ptr);
  const std::string service_name(service_name_ptr);
  const auto existing_service_it = pod_group_to_service_.find(pod_group_name);
  if (existing_service_it != pod_group_to_service_.end() &&
      existing_service_it->second != service_name) {
    remove_registered_target_if_present(existing_service_it->second, pod_group_name);
  }

  RegisteredTarget target;
  target.pod_group_name = pod_group_name;
  target.vm_ip = vm_ip;
  target.map_port = map_port;

  upsert_registered_target(service_name, std::move(target));
  pod_group_to_service_[pod_group_name] = service_name;

  HYBRISIM_DEBUG_LOG(logger, "PodGroup已注册: service_name={} pod_group_name={} vm_ip={} map_port={}",
                     service_name, pod_group_name_ptr, vm_ip, map_port);
}

MWORKS_EXPORT void sidecar_decide_destination(const char* pod_name_ptr,
                                              const char* service_name_ptr, double ip_from,
                                              std::int32_t port_from, std::int32_t pkg_id,
                                              double payload_size, double timestamp, double* ip_to,
                                              std::int32_t* port_to) {
  return hybrisim::util::guard_c_api("sidecar_decide_destination failed", [&] {
    // 以下参数为未来保留，用于更精细的路由策略（如基于包大小、时间戳等）
    (void)ip_from;
    (void)port_from;
    (void)pkg_id;
    (void)payload_size;
    (void)timestamp;

    HYBRISIM_TRACE_LOG(
        logger,
        "开始选择目标地址: pod={} service={} ip_from={} port_from={} pkg_id={} payload={} "
        "timestamp={}s",
        pod_name_ptr ? pod_name_ptr : "<null>", service_name_ptr ? service_name_ptr : "<null>",
        ip_from, port_from, pkg_id, payload_size, timestamp);

    const std::string& from_service_name = resolve_registered_service_name_or_panic(pod_name_ptr);
    HYBRISIM_SAFE_CHECK_API(service_name_ptr != nullptr, "Sidecar目标选择: service_name为空指针");
    const std::string service_name(service_name_ptr);

    const std::string policy = hybrisim::policy::get_link_policy(from_service_name, service_name);
    const std::string route_key = std::string(pod_name_ptr) + "|" + service_name;

    const auto [vm_ip, map_port] = select_podgroup_for_service(service_name, route_key, policy);
    *ip_to = vm_ip;
    *port_to = map_port;

    HYBRISIM_DEBUG_LOG(
        logger,
        "Sidecar目标地址选择结果: from_service={} to_service={} ip_to={} port_to={} policy={}",
        from_service_name, service_name, *ip_to, *port_to, policy);
  });
}

MWORKS_EXPORT const char* ingress_get_target_service(const char* user_name_ptr) {
  return hybrisim::util::guard_c_api("ingress_get_target_service failed", [&] {
    HYBRISIM_SAFE_CHECK_API(user_name_ptr != nullptr, "Ingress: user_name为空指针");
    // NOTE: The returned pointer is valid only until the next call to this function.
    // MWORKS Modelica side must copy the string immediately after the call.
    static thread_local std::string buf;
    const auto config = hybrisim::policy::load_user_policy_config(std::string(user_name_ptr));
    buf = config.target_service_name;
    HYBRISIM_DEBUG_LOG(logger, "Ingress获取目标服务: user={} service={}", user_name_ptr, buf);
    if (buf.empty()) {
      HYBRISIM_DEBUG_LOG(logger,
                         "Ingress user policy返回空目标服务: "
                         "user={}；real模式若per-request映射miss会导致service为空",
                         user_name_ptr);
    }
    return buf.c_str();
  });
}

MWORKS_EXPORT void ingress_decide_destination(const char* target_service_name_ptr, double ip_from,
                                              std::int32_t port_from, std::int32_t pkg_id,
                                              double payload_size, double timestamp, double* ip_to,
                                              std::int32_t* port_to) {
  return hybrisim::util::guard_c_api("ingress_decide_destination failed", [&] {
    // 以下参数为未来保留，用于更精细的路由策略（如基于包大小、时间戳等）
    (void)ip_from;
    (void)port_from;
    (void)pkg_id;
    (void)payload_size;
    (void)timestamp;

    HYBRISIM_SAFE_CHECK_API(target_service_name_ptr != nullptr,
                            "Ingress目标选择: service_name为空指针");
    HYBRISIM_SAFE_CHECK_API(ip_to != nullptr && port_to != nullptr,
                            "Ingress目标选择: 输出指针为空");

    const std::string service_name(target_service_name_ptr);

    const bool invalid_empty_packet = service_name.empty() && ip_from == 0 && port_from == 0 &&
                                      pkg_id == 0 && payload_size == 0 && timestamp == 0;
    if (invalid_empty_packet) {
      HYBRISIM_DEBUG_LOG(logger,
                         "Ingress丢弃无效空包: service为空 ip_from={} port_from={} pkg_id={} "
                         "payload={} timestamp={}",
                         ip_from, port_from, pkg_id, payload_size, timestamp);
      *ip_to = 0;
      *port_to = 0;
      return;
    }

    if (service_name.empty()) {
      const auto warning_count =
          empty_target_warning_count_.fetch_add(1, std::memory_order_relaxed) + 1;
      if (hybrisim::util::should_log_sample(warning_count)) {
        HYBRISIM_WARN_LOG(logger,
                          "Ingress收到空目标服务: count={} ip_from={} port_from={} pkg_id={} "
                          "payload={} timestamp={} registered_services=[{}]",
                          warning_count, ip_from, port_from, pkg_id, payload_size, timestamp,
                          registered_service_keys_for_debug());
      }
      *ip_to = 0;
      *port_to = 0;
      return;
    }

    HYBRISIM_TRACE_LOG(
        logger,
        "Ingress开始选择目标地址: service={} ip_from={} port_from={} pkg_id={} payload={} "
        "timestamp={}s",
        service_name, ip_from, port_from, pkg_id, payload_size, timestamp);

    const std::string policy = hybrisim::policy::get_ingress_policy(service_name);
    const std::string route_key = "ingress|" + service_name;

    const auto [vm_ip, map_port] = select_podgroup_for_service(service_name, route_key, policy);
    *ip_to = vm_ip;
    *port_to = map_port;

    HYBRISIM_DEBUG_LOG(logger,
                       "Ingress目标地址选择结果: to_service={} ip_to={} port_to={} policy={}",
                       service_name, *ip_to, *port_to, policy);
  });
}

MWORKS_EXPORT const char* ingress_get_target_service_for_request(const char* user_name_ptr,
                                                                 double request_id) {
  return hybrisim::util::guard_c_api("ingress_get_target_service_for_request failed", [&] {
    HYBRISIM_SAFE_CHECK_API(user_name_ptr != nullptr, "Ingress: user_name为空指针");

    // 0. 无效空包防御：EMPTY_PKG 的 RequestID 为 0，不应回退 user policy。
    if (request_id <= 0) {
      static thread_local std::string empty_buf;
      empty_buf.clear();
      HYBRISIM_DEBUG_LOG(logger, "Ingress跳过无效request_id: user={} request_id={}", user_name_ptr,
                         request_id);
      return empty_buf.c_str();
    }

    // 1. 先查 per-request 映射
    std::string per_req = hybrisim::policy::pop_request_target_service(request_id);
    if (!per_req.empty()) {
      static thread_local std::string buf;
      buf = std::move(per_req);
      HYBRISIM_DEBUG_LOG(logger, "Ingress获取per-request目标服务: user={} request_id={} service={}",
                         user_name_ptr, request_id, buf);
      return buf.c_str();
    }

    HYBRISIM_DEBUG_LOG(logger,
                       "Ingress per-request目标服务为空，回退到user policy: user={} request_id={}",
                       user_name_ptr, request_id);

    // 2. 回退到 per-user 配置
    return ingress_get_target_service(user_name_ptr);
  });
}

}  // extern "C"
