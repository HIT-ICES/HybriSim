#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "mworks/mo_type.h"
#include "utils/export.hpp"

namespace hybrisim::policy {

struct TopologyLink {
  std::string from;
  std::string to;
  std::string policy;
};

struct TopologyIngress {
  std::string service_name;
  std::string policy;
};

struct TopologyConfig {
  std::vector<TopologyLink> links;
  std::vector<TopologyIngress> ingress;
  std::unordered_map<std::string, std::string> link_policy_by_key;
  std::unordered_map<std::string, std::string> ingress_policy_by_service;
};

std::shared_ptr<const TopologyConfig> load_topology_config();

std::string get_link_policy(const std::string& from_service,
                            const std::string& to_service);

/**
 * @brief 查询服务的入口调度策略（用户→服务的负载均衡策略）。
 * @param service_name 目标服务名称（如 "svc-i"）。
 * @return 策略字符串快照，未配置时默认 "round_robin"。
 */
std::string get_ingress_policy(const std::string& service_name);

}  // namespace hybrisim::policy

extern "C" {

MWORKS_EXPORT const char* topology_get_policy(MoString from_service, MoString to_service);

}  // extern "C"
