#pragma once

#include <filesystem>
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>

namespace hybrisim::util {

/**
 * @brief 文件读取辅助工具，统一从 resources 目录解析并读取文件。
 *
 * - 对外暴露资源目录定位、相对路径解析、文本读取和 JSON 读取能力。
 * - 约定输入路径为相对 resources 的路径，便于配置与资源文件统一管理。
 */
class FileHelper final {
 public:
  /**
   * @brief 获取 resources 目录的绝对路径。
   * @return resources 目录路径。
   */
  static std::filesystem::path GetResourcesDirectory();

  /**
   * @brief 设置场景目录名（resources 下的子目录）。
   * @param dir 子目录名，例如 "sock-shop"。
   */
  static void SetScenarioDir(const std::string& dir);

  /**
   * @brief 获取当前场景目录名。
   * @return 场景子目录名，默认 "default"。
   */
  static std::string GetScenarioDir();

  /// Monotonic generation incremented by every SetScenarioDir call.
  static std::uint64_t GetScenarioGeneration();

  /**
   * @brief 将 resources 相对路径解析为可读取的完整路径。
   *
   * 依次尝试 resources/<scenario_dir>/<path> 和 resources/default/<path>。
   * @param path 相对 resources 的路径。
   * @return 解析后的完整路径。
   */
  static std::filesystem::path ResolveResourcePath(const std::filesystem::path& path);

  /**
   * @brief 读取 resources 下指定文件并返回文本内容。
   * @param path 相对 resources 的文件路径。
   * @return 文件文本内容。
   */
  static std::string ReadResourceFile(const std::filesystem::path& path);

  /**
   * @brief 读取 resources 下指定 JSON 文件并返回解析结果。
   * @param path 相对 resources 的 JSON 文件路径。
   * @return 解析后的 JSON 对象。
   */
  static nlohmann::json ReadResourceJson(const std::filesystem::path& path);

  /**
   * Read and cache immutable JSON for the current scenario.  The returned
   * snapshot remains valid across a concurrent scenario-cache reset.
   */
  static std::shared_ptr<const nlohmann::json> ReadResourceJsonCached(
      const std::filesystem::path& path);
};

}  // namespace hybrisim::util
