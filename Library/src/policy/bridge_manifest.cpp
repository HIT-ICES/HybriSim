#include "policy/bridge_policy.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace hybrisim::policy {
namespace {

void require(bool condition, const char* message) {
  if (!condition) throw std::invalid_argument(message);
}

}  // namespace

RuntimeBridgeManifest build_runtime_bridge_manifest(
    const std::string& name_space, const std::string& scenario_name,
    std::vector<RuntimeBridgeDefinition> definitions) {
  require(!name_space.empty() && !scenario_name.empty(),
          "bridge manifest: namespace and scenario are required");
  require(!definitions.empty(), "bridge manifest: no active Pod runtimes");

  std::sort(definitions.begin(), definitions.end(), [](const auto& lhs, const auto& rhs) {
    if (lhs.service != rhs.service) return lhs.service < rhs.service;
    if (lhs.port_name != rhs.port_name) return lhs.port_name < rhs.port_name;
    return lhs.pod_group < rhs.pod_group;
  });

  RuntimeBridgeManifest result;
  result.manifest.scenario_name = scenario_name;
  std::map<std::string, std::vector<RuntimeBridgeDefinition>> real_by_service;
  std::unordered_set<std::string> pod_groups;
  std::unordered_set<std::string> services;
  for (const auto& definition : definitions) {
    require(!definition.pod_group.empty() && !definition.service.empty(),
            "bridge manifest: runtime has an empty PodGroup or service name");
    require(pod_groups.insert(definition.pod_group).second,
            "bridge manifest: duplicate PodGroup runtime");
    services.insert(definition.service);
    if (!definition.real) continue;
    require(!definition.port_name.empty() && definition.replicas > 0,
            "bridge manifest: invalid real runtime target");
    real_by_service[definition.service].push_back(definition);
  }
  require(!real_by_service.empty(),
          "bridge manifest: scenario contains no real runtimes");

  std::unordered_map<std::string, std::uint32_t> target_by_service;
  std::uint32_t target_id = 0;
  for (const auto& [service, groups] : real_by_service) {
    const std::string& port_name = groups.front().port_name;
    std::uint64_t replica_total = 0;
    for (const auto& group : groups) {
      require(group.port_name == port_name,
              "bridge manifest: one logical service cannot use multiple K8s port names");
      replica_total += group.replicas;
      require(replica_total <= std::numeric_limits<std::uint32_t>::max(),
              "bridge manifest: replica count overflow");
    }
    ++target_id;
    target_by_service.emplace(service, target_id);
    result.manifest.targets.push_back(bridge::TargetDefinition{
        target_id, name_space, service, port_name,
        static_cast<std::uint32_t>(replica_total)});

    std::uint32_t offset = 0;
    for (const auto& group : groups) {
      result.bindings.emplace(group.pod_group,
                              RuntimeBridgeBinding{target_id, offset});
      offset += group.replicas;
    }
  }

  result.manifest.routes.reserve(services.size());
  std::vector<std::string> ordered_services(services.begin(), services.end());
  std::sort(ordered_services.begin(), ordered_services.end());
  for (const auto& service : ordered_services) {
    const auto found = target_by_service.find(service);
    result.manifest.routes.push_back(bridge::RouteDefinition{
        service, found == target_by_service.end() ? 0U : found->second});
  }
  return result;
}

}  // namespace hybrisim::policy
