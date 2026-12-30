#pragma once

#include <istream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "utils/safe_check.hpp"

namespace hybrisim::util {

/**
 * Parse JSON while rejecting duplicate keys in every object.
 *
 * nlohmann::json normally keeps only the last value of a duplicate key.  That
 * is unsafe for configuration files because an apparently visible value can
 * be silently replaced.  Keep this helper at every resource-file boundary.
 */
template <typename Input>
nlohmann::json parse_json_strict(Input&& input) {
  std::vector<std::unordered_set<std::string>> object_keys;
  const auto callback = [&object_keys](
                            int, nlohmann::json::parse_event_t event,
                            nlohmann::json& parsed) {
    if (event == nlohmann::json::parse_event_t::object_start) {
      object_keys.emplace_back();
    } else if (event == nlohmann::json::parse_event_t::object_end) {
      if (!object_keys.empty()) object_keys.pop_back();
    } else if (event == nlohmann::json::parse_event_t::key) {
      const std::string key = parsed.get<std::string>();
      if (object_keys.empty() || !object_keys.back().insert(key).second) {
        throw std::runtime_error("duplicate JSON object key: '" + key + "'");
      }
    }
    return true;
  };
  return nlohmann::json::parse(std::forward<Input>(input), callback, true, true);
}

/** Validate a named configuration array and reject empty/duplicate names. */
inline const nlohmann::json& validated_named_json_array(
    const nlohmann::json& root,
    std::string_view array_key,
    std::string_view name_key,
    std::string_view error_ctx) {
  const std::string ctx(error_ctx);
  HYBRISIM_SAFE_CHECK_CONFIG(root.is_object(),
      (ctx + ": root must be an object").c_str());
  HYBRISIM_SAFE_CHECK_CONFIG(root.contains(array_key),
      (ctx + ": missing '" + std::string(array_key) + "' array").c_str());
  const auto& arr = root.at(array_key);
  HYBRISIM_SAFE_CHECK_CONFIG(arr.is_array(),
      (ctx + ": '" + std::string(array_key) + "' must be an array").c_str());

  std::unordered_set<std::string> names;
  for (const auto& item : arr) {
    HYBRISIM_SAFE_CHECK_CONFIG(item.is_object(),
        (ctx + ": every item in '" + std::string(array_key) +
         "' must be an object").c_str());
    HYBRISIM_SAFE_CHECK_CONFIG(item.contains(name_key) &&
                                   item.at(name_key).is_string(),
        (ctx + ": item missing string '" + std::string(name_key) +
         "' field").c_str());
    const std::string name = item.at(name_key).get<std::string>();
    HYBRISIM_SAFE_CHECK_CONFIG(!name.empty(),
        (ctx + ": '" + std::string(name_key) + "' must not be empty").c_str());
    HYBRISIM_SAFE_CHECK_CONFIG(names.insert(name).second,
        (ctx + ": duplicate '" + std::string(name_key) + "': " + name).c_str());
  }
  return arr;
}

/**
 * @brief 在 JSON 数组中按名称字段查找匹配项。
 *
 * 遍历 root[array_key] 数组，对每个元素取 name_key 字段与 name_value 比较。
 * 找到则返回该元素的 const 引用，否则按配置错误调用 panic 终止。
 *
 * @param root        JSON 根对象
 * @param array_key   数组字段名（如 "pod_groups"、"users"）
 * @param name_key    每个元素中的名称字段（如 "pod_group_name"、"user_name"）
 * @param name_value  要匹配的名称值
 * @param error_ctx   错误上下文描述（用于 panic 消息）
 * @return 匹配项的 const 引用
 */
inline const nlohmann::json& find_json_item_by_name(
    const nlohmann::json& root,
    std::string_view array_key,
    std::string_view name_key,
    const std::string& name_value,
    std::string_view error_ctx) {
  const std::string ctx(error_ctx);
  const auto& arr = validated_named_json_array(
      root, array_key, name_key, error_ctx);
  for (const auto& item : arr) {
    const std::string name = item.at(name_key).get<std::string>();
    if (name == name_value) return item;
  }
  panic((ctx + ": item '" + name_value + "' not found in '" + std::string(array_key) + "'").c_str());
}

}  // namespace hybrisim::util
