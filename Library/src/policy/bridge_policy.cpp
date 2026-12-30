#include "policy/bridge_policy.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include <nlohmann/json.hpp>

#include "utils/env.hpp"
#include "utils/file.hpp"
#include "utils/safe_check.hpp"

namespace hybrisim::policy {
namespace {

void require_only_keys(const nlohmann::json& value,
                       std::initializer_list<const char*> allowed,
                       const char* context) {
  HYBRISIM_SAFE_CHECK_CONFIG(value.is_object(),
                             (std::string(context) + " must be an object").c_str());
  std::unordered_set<std::string> keys;
  keys.reserve(allowed.size());
  for (const char* key : allowed) keys.emplace(key);
  for (const auto& [key, ignored] : value.items()) {
    (void)ignored;
    const std::string message = std::string(context) + ": unknown field '" + key + "'";
    HYBRISIM_SAFE_CHECK_CONFIG(keys.contains(key), message.c_str());
  }
}

template <typename T>
T read_or(const nlohmann::json& value, const char* key, T fallback) {
  const auto found = value.find(key);
  return found == value.end() || found->is_null() ? fallback : found->get<T>();
}

std::uint32_t read_u32(const nlohmann::json& value, const char* key,
                       std::uint32_t fallback, std::uint32_t minimum,
                       std::uint32_t maximum) {
  const auto candidate = read_or<std::int64_t>(value, key, fallback);
  const std::string message = std::string("bridge config: ") + key + " must be in " +
                              std::to_string(minimum) + ".." + std::to_string(maximum);
  HYBRISIM_SAFE_CHECK_CONFIG(candidate >= minimum && candidate <= maximum, message.c_str());
  return static_cast<std::uint32_t>(candidate);
}

std::size_t read_size(const nlohmann::json& value, const char* key,
                      std::size_t fallback, std::size_t minimum,
                      std::size_t maximum) {
  const auto candidate = read_or<std::int64_t>(value, key, static_cast<std::int64_t>(fallback));
  const std::string message = std::string("bridge config: ") + key + " must be in " +
                              std::to_string(minimum) + ".." + std::to_string(maximum);
  HYBRISIM_SAFE_CHECK_CONFIG(candidate >= 0 && static_cast<std::uint64_t>(candidate) >= minimum &&
                                 static_cast<std::uint64_t>(candidate) <= maximum,
                             message.c_str());
  return static_cast<std::size_t>(candidate);
}

std::vector<std::byte> read_token(const std::string& path) {
  HYBRISIM_SAFE_CHECK_CONFIG(!path.empty(),
                             "bridge config: token_file or HYBRISIM_BRIDGE_TOKEN_FILE is required");
  std::ifstream stream(std::filesystem::path(path), std::ios::binary);
  HYBRISIM_SAFE_CHECK_CONFIG(stream.good(), "bridge config: cannot open token file");
  std::string token{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
  while (!token.empty() && std::isspace(static_cast<unsigned char>(token.back()))) token.pop_back();
  while (!token.empty() && std::isspace(static_cast<unsigned char>(token.front()))) token.erase(token.begin());
  HYBRISIM_SAFE_CHECK_CONFIG(token.size() >= 32, "bridge config: token must contain at least 32 bytes");
  std::vector<std::byte> result;
  result.reserve(token.size());
  for (const unsigned char ch : token) result.push_back(static_cast<std::byte>(ch));
  return result;
}

}  // namespace

BridgePolicy load_bridge_policy() {
  const auto sim = hybrisim::util::FileHelper::ReadResourceJsonCached(
      get_env_or_default("CNS_SIM_CONFIG_FILE", "sim_config.json"));
  HYBRISIM_SAFE_CHECK_CONFIG(sim->contains("bridge") && sim->at("bridge").is_object(),
                             "sim_config.json: real mode requires bridge object");
  const auto& config = sim->at("bridge");
  require_only_keys(
      config,
      {"control_host", "control_port", "namespace", "token_file", "lane_count",
       "connect_timeout_ms", "handshake_timeout_ms", "drain_timeout_ms",
       "max_frame_bytes", "max_body_bytes", "send_queue_frames_per_lane",
       "completion_threads", "completion_queue_capacity"},
      "bridge config");

  BridgePolicy result;
  result.client.transport.host = get_env_or_default(
      "HYBRISIM_BRIDGE_HOST", config.value("control_host", std::string{}));
  HYBRISIM_SAFE_CHECK_CONFIG(!result.client.transport.host.empty(),
                             "bridge config: control_host is required");
  result.client.transport.port = static_cast<std::uint16_t>(
      read_u32(config, "control_port", 30090, 1, 65535));
  result.client.transport.lane_count = read_u32(config, "lane_count", 4, 1, 16);
  result.client.transport.max_frame_bytes =
      read_u32(config, "max_frame_bytes", 16U << 20U, 4096, 256U << 20U);
  result.client.transport.send_queue_frames_per_lane =
      read_size(config, "send_queue_frames_per_lane", 8192, 1, 1000000);
  result.client.transport.connect_timeout_ms =
      read_u32(config, "connect_timeout_ms", 5000, 100, 120000);
  result.client.handshake_timeout = std::chrono::milliseconds(
      read_u32(config, "handshake_timeout_ms", 10000, 100, 120000));
  result.client.drain_timeout = std::chrono::milliseconds(
      read_u32(config, "drain_timeout_ms", 2000, 0, 120000));
  result.client.max_body_bytes =
      read_size(config, "max_body_bytes", 16U << 20U, 1, 256U << 20U);
  result.client.completion_threads =
      read_size(config, "completion_threads", 4, 1, 64);
  result.client.completion_queue_capacity =
      read_size(config, "completion_queue_capacity", 32768, 1, 1000000);

  const auto generation = hybrisim::util::FileHelper::GetScenarioGeneration();
  const auto scenario = hybrisim::util::FileHelper::GetScenarioDir();
  result.client.client_instance = get_env_or_default(
      "HYBRISIM_BRIDGE_CLIENT_INSTANCE", "hybrisim-" + scenario + "-" + std::to_string(generation));
  const std::string token_path = get_env_or_default(
      "HYBRISIM_BRIDGE_TOKEN_FILE", config.value("token_file", std::string{}));
  result.client.token = read_token(token_path);

  result.name_space = config.value("namespace", std::string{});
  HYBRISIM_SAFE_CHECK_CONFIG(!result.name_space.empty(),
                             "bridge config: namespace is required");
  result.scenario_name = scenario;
  return result;
}

}  // namespace hybrisim::policy
