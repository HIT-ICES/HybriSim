#include "utils/file.hpp"

#include <atomic>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#include "utils/logger.hpp"
#include "utils/json_utils.hpp"
#include "utils/safe_check.hpp"

namespace hybrisim::util {

namespace {
namespace fs = std::filesystem;
constexpr const char* kResourcesDir = "../../resources";
constexpr const char* kDefaultScenarioDir = "default";

LoggerFactory logger("FileHelper");

std::string g_scenario_dir(kDefaultScenarioDir);
std::atomic<std::uint64_t> g_scenario_generation{0};
std::mutex g_scenario_mutex;
std::mutex g_json_cache_mutex;
std::unordered_map<std::string, std::shared_ptr<const nlohmann::json>>
    g_json_cache;
}

void FileHelper::SetScenarioDir(const std::string& dir) {
  const std::string effective_dir =
      dir.empty() ? std::string{kDefaultScenarioDir} : dir;
  {
    std::lock_guard<std::mutex> lock(g_scenario_mutex);
    g_scenario_dir = effective_dir;
    g_scenario_generation.fetch_add(1, std::memory_order_release);
  }
  {
    std::lock_guard<std::mutex> lock(g_json_cache_mutex);
    g_json_cache.clear();
  }
  HYBRISIM_INFO_LOG(logger, "Scenario directory set to \"{}\"", effective_dir);
}

std::string FileHelper::GetScenarioDir() {
  std::lock_guard<std::mutex> lock(g_scenario_mutex);
  return g_scenario_dir;
}

std::uint64_t FileHelper::GetScenarioGeneration() {
  return g_scenario_generation.load(std::memory_order_acquire);
}

fs::path FileHelper::GetResourcesDirectory() {
  const fs::path source_file_path = __FILE__;
  const fs::path source_dir = source_file_path.parent_path();
  return (source_dir / kResourcesDir).lexically_normal();
}

fs::path FileHelper::ResolveResourcePath(const fs::path& path) {
  HYBRISIM_SAFE_CHECK_CONFIG(!path.empty(), "FileHelper: resource path is empty");
  HYBRISIM_SAFE_CHECK_CONFIG(path.is_relative(), "FileHelper: resource path must be relative");

  std::lock_guard<std::mutex> lock(g_scenario_mutex);
  const auto base = GetResourcesDirectory();

  auto primary = (base / g_scenario_dir / path).lexically_normal();
  if (fs::exists(primary)) return primary;

  if (g_scenario_dir != kDefaultScenarioDir) {
    auto fallback = (base / kDefaultScenarioDir / path).lexically_normal();
    if (fs::exists(fallback)) {
      HYBRISIM_DEBUG_LOG(logger, "Fallback: {} -> {}", primary.string(), fallback.string());
      return fallback;
    }
  }

  return primary;
}

std::string FileHelper::ReadResourceFile(const fs::path& path) {
  const fs::path resolved_path = ResolveResourcePath(path);
  std::ifstream in(resolved_path, std::ios::binary);
  HYBRISIM_SAFE_CHECK_CONFIG(in.good(), "FileHelper: cannot open resource file");

  const std::string content{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  HYBRISIM_SAFE_CHECK_CONFIG(!in.bad(), "FileHelper: failed while reading resource file");
  return content;
}

nlohmann::json FileHelper::ReadResourceJson(const fs::path& path) {
  const fs::path resolved_path = ResolveResourcePath(path);
  std::ifstream in(resolved_path);
  HYBRISIM_SAFE_CHECK_CONFIG(in.good(), "FileHelper: cannot open resource json");

  try {
    return parse_json_strict(in);
  } catch (const std::exception& ex) {
    const std::string message = "FileHelper: invalid resource json '" +
        resolved_path.generic_string() + "': " + ex.what();
    panic(message.c_str());
  }
}

std::shared_ptr<const nlohmann::json> FileHelper::ReadResourceJsonCached(
    const fs::path& path) {
  const fs::path resolved_path = ResolveResourcePath(path);
  const std::string key = resolved_path.generic_string();

  std::lock_guard<std::mutex> lock(g_json_cache_mutex);
  const auto found = g_json_cache.find(key);
  if (found != g_json_cache.end()) return found->second;

  std::ifstream in(resolved_path);
  HYBRISIM_SAFE_CHECK_CONFIG(in.good(), "FileHelper: cannot open cached resource json");
  nlohmann::json value;
  try {
    value = parse_json_strict(in);
  } catch (const std::exception& ex) {
    const std::string message = "FileHelper: invalid cached resource json '" +
        resolved_path.generic_string() + "': " + ex.what();
    panic(message.c_str());
  }
  auto snapshot =
      std::make_shared<const nlohmann::json>(std::move(value));
  return g_json_cache.emplace(key, std::move(snapshot)).first->second;
}

}  // namespace hybrisim::util
