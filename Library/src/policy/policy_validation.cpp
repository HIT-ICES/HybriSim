#include "policy/policy_validation.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "utils/env.hpp"
#include "utils/file.hpp"
#include "utils/json_utils.hpp"
#include "utils/safe_check.hpp"

namespace hybrisim::policy {
namespace {

void register_listener_port(
    std::unordered_map<std::int32_t, std::string>& owners,
    std::int32_t port,
    std::string owner) {
  HYBRISIM_SAFE_CHECK_CONFIG(
      port > 0 && port <= 65535,
      ("Listener preflight: " + owner +
       " listener_port must be in 1..65535").c_str());
  const auto [found, inserted] = owners.emplace(port, owner);
  HYBRISIM_SAFE_CHECK_CONFIG(
      inserted,
      ("Listener preflight: port " + std::to_string(port) +
       " is assigned to both " + found->second + " and " + owner).c_str());
}

}  // namespace

void validate_scenario_policy_ports() {
  std::unordered_map<std::int32_t, std::string> owners;

  const std::filesystem::path user_path(get_env_or_default(
      "CNS_USER_POLICY_FILE", "policy/user_policy.json"));
  const auto user_root =
      hybrisim::util::FileHelper::ReadResourceJsonCached(user_path);
  const auto& users = hybrisim::util::validated_named_json_array(
      *user_root, "users", "user_name", "Listener preflight/User policy");
  for (const auto& user : users) {
    const std::string mode = user.value("mode", "simulated");
    HYBRISIM_SAFE_CHECK_CONFIG(
        mode == "real" || mode == "simulated",
        "Listener preflight: User mode must be 'real' or 'simulated'");
    if (mode != "real") continue;
    HYBRISIM_SAFE_CHECK_CONFIG(
        user.contains("real") && user.at("real").is_object(),
        "Listener preflight: real User requires a 'real' object");
    const auto& real = user.at("real");
    register_listener_port(
        owners, real.at("listener_port").get<std::int32_t>(),
        "User '" + user.at("user_name").get<std::string>() + "'");
  }

}

}  // namespace hybrisim::policy
