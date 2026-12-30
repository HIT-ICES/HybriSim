#include <atomic>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_set>
#include <utility>

#include "policy/topology_policy.hpp"
#include "utils/c_api_guard.hpp"
#include "utils/env.hpp"
#include "utils/file.hpp"
#include "utils/json_utils.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"

namespace {

constexpr const char* kDefaultConfigFile = "policy/topology.json";

using hybrisim::util::LoggerFactory;
LoggerFactory logger("TopologyPolicy");

std::string make_link_key(const std::string& from, const std::string& to) {
  std::string key;
  key.reserve(from.size() + 1 + to.size());
  key.append(from);
  key.push_back('\0');
  key.append(to);
  return key;
}

bool should_log_missing_policy_once(std::string key) {
  static std::mutex mutex;
  static std::uint64_t cached_generation =
      std::numeric_limits<std::uint64_t>::max();
  static std::unordered_set<std::string> logged_keys;

  const auto generation =
      hybrisim::util::FileHelper::GetScenarioGeneration();
  std::lock_guard<std::mutex> lock(mutex);
  if (cached_generation != generation) {
    cached_generation = generation;
    logged_keys.clear();
  }
  return logged_keys.insert(std::move(key)).second;
}

struct TopologySnapshot {
  std::uint64_t generation = 0;
  std::shared_ptr<const hybrisim::policy::TopologyConfig> config;
};

}  // namespace

namespace hybrisim::policy {

std::shared_ptr<const TopologyConfig> load_topology_config() {
  static std::mutex cache_mutex;
  static std::atomic<std::shared_ptr<const TopologySnapshot>> cached;

  for (;;) {
    auto generation = hybrisim::util::FileHelper::GetScenarioGeneration();
    auto snapshot = cached.load(std::memory_order_acquire);
    if (snapshot && snapshot->generation == generation) {
      return snapshot->config;
    }

    std::lock_guard<std::mutex> lock(cache_mutex);
    generation = hybrisim::util::FileHelper::GetScenarioGeneration();
    snapshot = cached.load(std::memory_order_relaxed);
    if (snapshot && snapshot->generation == generation) {
      return snapshot->config;
    }

    auto config = std::make_shared<TopologyConfig>();
    const std::string path =
        get_env_or_default("CNS_TOPOLOGY_FILE", kDefaultConfigFile);
    const std::filesystem::path policy_path(path);
    const auto json_snapshot =
        hybrisim::util::FileHelper::ReadResourceJsonCached(policy_path);
    const nlohmann::json& root = *json_snapshot;

    HYBRISIM_SAFE_CHECK_CONFIG(root.contains("links"),
                               "Topology config: missing links array");
    const auto& links = root.at("links");
    HYBRISIM_SAFE_CHECK_CONFIG(links.is_array(),
                               "Topology config: links must be an array");
    for (const auto& item : links) {
      TopologyLink link;
      link.from = item.at("from").get<std::string>();
      link.to = item.at("to").get<std::string>();
      link.policy = item.value("policy", "round_robin");
      const auto [_, inserted] = config->link_policy_by_key.emplace(
          make_link_key(link.from, link.to), link.policy);
      const std::string duplicate_message =
          "Topology config: duplicate link from='" + link.from +
          "' to='" + link.to + "'";
      HYBRISIM_SAFE_CHECK_CONFIG(inserted, duplicate_message.c_str());
      config->links.push_back(std::move(link));
    }

    if (root.contains("ingress") && root.at("ingress").is_array()) {
      for (const auto& item : root.at("ingress")) {
        TopologyIngress ingress;
        ingress.service_name = item.at("service_name").get<std::string>();
        ingress.policy = item.value("policy", "round_robin");
        const auto [_, inserted] =
            config->ingress_policy_by_service.emplace(
                ingress.service_name, ingress.policy);
        const std::string duplicate_message =
            "Topology config: duplicate ingress service_name='" +
            ingress.service_name + "'";
        HYBRISIM_SAFE_CHECK_CONFIG(inserted, duplicate_message.c_str());
        config->ingress.push_back(std::move(ingress));
      }
    }

    if (hybrisim::util::FileHelper::GetScenarioGeneration() != generation) {
      continue;
    }
    auto replacement = std::make_shared<const TopologySnapshot>(
        TopologySnapshot{generation, config});
    cached.store(std::move(replacement), std::memory_order_release);
    return config;
  }
}

std::string get_link_policy(const std::string& from_service,
                            const std::string& to_service) {
  const auto config = load_topology_config();
  const auto found = config->link_policy_by_key.find(
      make_link_key(from_service, to_service));
  if (found != config->link_policy_by_key.end()) return found->second;

  if (should_log_missing_policy_once(
          "link:" + make_link_key(from_service, to_service))) {
    HYBRISIM_WARN_LOG(logger,
        "Link policy not found: from={} to={}; using round_robin",
        from_service, to_service);
  }
  return "round_robin";
}

std::string get_ingress_policy(const std::string& service_name) {
  const auto config = load_topology_config();
  const auto found = config->ingress_policy_by_service.find(service_name);
  if (found != config->ingress_policy_by_service.end()) return found->second;

  if (should_log_missing_policy_once("ingress:" + service_name)) {
    HYBRISIM_WARN_LOG(logger,
        "Ingress policy not found: service={}; using round_robin",
        service_name);
  }
  return "round_robin";
}

}  // namespace hybrisim::policy

extern "C" {

MWORKS_EXPORT const char* topology_get_policy(const char* from_service, const char* to_service) {
  return hybrisim::util::guard_c_api("topology_get_policy failed", [&] {
    HYBRISIM_SAFE_CHECK_API(from_service != nullptr && to_service != nullptr,
                            "topology_get_policy: null argument");
    static thread_local std::string buffer;
    buffer = hybrisim::policy::get_link_policy(std::string(from_service), std::string(to_service));
    return buffer.c_str();
  });
}

}  // extern "C"
