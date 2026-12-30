#pragma once

#include "utils/logger.hpp"

namespace hybrisim::util {

/**
 * @brief 记录 critical 日志后终止进程。
 *
 * 用于不可恢复的错误场景。调用 spdlog::shutdown() 确保日志刷出，
 * 然后调用 std::abort() 终止进程。
 */
[[noreturn]] inline void panic(const char* msg) {
  hybrisim::util::LoggerFactory("panic").critical("{}", msg);
  spdlog::shutdown();
  std::abort();
}

/**
 * @brief 断言检查，条件不满足时调用 panic 终止进程。
 *
 * @param ok 期望为 true 的条件。
 * @param msg 条件不满足时的错误消息。
 */
inline void check_or_panic(bool ok, const char* msg) {
  if (!ok) panic(msg);
}

}  // namespace hybrisim::util

// 保持全局命名空间的便捷访问，兼容现有调用代码
using hybrisim::util::panic;
using hybrisim::util::check_or_panic;
