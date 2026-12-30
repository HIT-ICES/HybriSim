#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "bridge/bridge_client.hpp"

namespace hybrisim::policy {

struct BridgePolicy {
  bridge::ClientConfig client;
  std::string name_space;
  std::string scenario_name;
};

[[nodiscard]] BridgePolicy load_bridge_policy();

struct RuntimeBridgeDefinition {
  std::string pod_group;
  std::string service;
  std::string port_name;
  std::uint32_t replicas = 0;
  bool real = false;
};

struct RuntimeBridgeBinding {
  std::uint32_t target_id = 0;
  std::uint32_t replica_offset = 0;
};

struct RuntimeBridgeManifest {
  bridge::RegisterManifest manifest;
  std::unordered_map<std::string, RuntimeBridgeBinding> bindings;
};

[[nodiscard]] RuntimeBridgeManifest build_runtime_bridge_manifest(
    const std::string& name_space, const std::string& scenario_name,
    std::vector<RuntimeBridgeDefinition> definitions);

}  // namespace hybrisim::policy
