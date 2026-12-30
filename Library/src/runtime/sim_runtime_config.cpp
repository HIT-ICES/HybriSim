#include "runtime/sim_runtime_config.hpp"

#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>

#include <nlohmann/json.hpp>

#include "utils/env.hpp"
#include "utils/file.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"

namespace hybrisim::runtime {
namespace {
using hybrisim::util::LoggerFactory;
LoggerFactory logger("SimRuntimeConfig");

template <typename T>
T read_or(const nlohmann::json& j, const char* key, T fallback) {
  auto it = j.find(key);
  if (it == j.end() || it->is_null()) {
    return fallback;
  }
  return it->get<T>();
}

std::int32_t read_bounded_i32(
    const nlohmann::json& j, const char* key, std::int32_t fallback,
    std::int32_t min_value, std::int32_t max_value) {
  const std::int32_t value = read_or<std::int32_t>(j, key, fallback);
  const std::string message =
      std::string("sim_config.json: ") + key + " must be in " +
      std::to_string(min_value) + ".." + std::to_string(max_value) +
      "; got " + std::to_string(value);
  HYBRISIM_SAFE_CHECK_CONFIG(
      value >= min_value && value <= max_value, message.c_str());
  return value;
}

struct ConfigSnapshot {
  std::uint64_t generation = 0;
  SimRuntimeConfig config;
};
}  // namespace

SimRuntimeConfig sim_runtime_config() {
  static std::mutex cache_mutex;
  static std::atomic<std::shared_ptr<const ConfigSnapshot>> cached;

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

    SimRuntimeConfig c;
    const std::string path =
        get_env_or_default("CNS_SIM_CONFIG_FILE", "sim_config.json");
    const std::filesystem::path config_path(path);
    const auto json_snapshot =
        hybrisim::util::FileHelper::ReadResourceJsonCached(config_path);
    const nlohmann::json& j = *json_snapshot;
    HYBRISIM_SAFE_CHECK_CONFIG(j.is_object(), "sim_config.json: root must be an object");
    static const std::unordered_set<std::string> allowed{
        "random_seed", "runtime_worker_count", "runtime_max_queued_tasks",
        "packet_fixed_overhead_bytes", "bridge"};
    for (const auto& [key, ignored] : j.items()) {
      (void)ignored;
      const std::string message = "sim_config.json: unknown field '" + key + "'";
      HYBRISIM_SAFE_CHECK_CONFIG(allowed.contains(key), message.c_str());
    }

    c.random_seed = read_or<std::uint64_t>(j, "random_seed", c.random_seed);
    c.runtime_worker_count = read_bounded_i32(
        j, "runtime_worker_count", c.runtime_worker_count, 1, 8192);
    c.runtime_max_queued_tasks = read_bounded_i32(
        j, "runtime_max_queued_tasks", c.runtime_max_queued_tasks,
        1, 10000000);
    c.packet_fixed_overhead_bytes = read_bounded_i32(
        j, "packet_fixed_overhead_bytes", c.packet_fixed_overhead_bytes,
        0, 65535);
    HYBRISIM_INFO_LOG(logger,
        "Sim运行时配置: runtime_worker_count={} runtime_max_queued_tasks={} "
        "packet_fixed_overhead_bytes={}",
        c.runtime_worker_count, c.runtime_max_queued_tasks,
        c.packet_fixed_overhead_bytes);
    if (hybrisim::util::FileHelper::GetScenarioGeneration() != generation) {
      continue;
    }
    auto replacement = std::make_shared<const ConfigSnapshot>(
        ConfigSnapshot{generation, c});
    cached.store(std::move(replacement), std::memory_order_release);
    return c;
  }
}

}  // namespace hybrisim::runtime
