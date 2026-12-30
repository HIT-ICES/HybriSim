#pragma once

#include <cstdlib>
#include <string>
#include <string_view>

namespace hybrisim::util {

/**
 * @brief 读取环境变量，若不存在则返回默认值。
 *
 * 跨平台兼容 Windows (_dupenv_s) 和 POSIX (getenv)。
 *
 * @param name 环境变量名。
 * @param fallback 环境变量不存在时的默认值。
 * @return 环境变量值或默认值。
 */
inline std::string get_env_or_default(const char* name, std::string_view fallback) {
#if defined(_WIN32) && defined(_MSC_VER)
  char* buffer = nullptr;
  size_t len = 0;
  if (_dupenv_s(&buffer, &len, name) == 0 && buffer != nullptr) {
    std::string result(buffer);
    free(buffer);
    return result;
  }
  return std::string(fallback);
#else
  if (const char* v = std::getenv(name)) {
    return std::string(v);
  }
  return std::string(fallback);
#endif
}

}  // namespace hybrisim::util

// 保持全局命名空间的便捷访问，兼容现有调用代码
using hybrisim::util::get_env_or_default;
