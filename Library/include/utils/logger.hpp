#pragma once

#include "utils/log_config.hpp"

#include <spdlog/async.h>
#include <spdlog/fmt/fmt.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace hybrisim::util {

// Severity contract:
// trace    - per-tick/per-packet details needed only for deep tracing
// debug    - diagnostics and normal high-frequency internal state
// info     - low-frequency lifecycle, configuration, and recovery events
// warn     - recoverable abnormal conditions, drops, timeouts, or fallbacks
// error    - an operation failed but the process can continue
// critical - an unrecoverable condition immediately preceding termination

inline constexpr bool should_log_sample(
    std::uint64_t count, std::uint64_t initial_count = 20,
    std::uint64_t interval = 100) noexcept {
  return count <= initial_count || (interval > 0 && count % interval == 0);
}

class Logger final {
 public:
  static Logger& Instance();

  template <typename... Args>
  void log(std::string_view source, spdlog::level::level_enum level,
           spdlog::format_string_t<Args...> fmt, Args&&... args) {
    const auto message = spdlog::fmt_lib::format(fmt, std::forward<Args>(args)...);
    logger_->log(level, SPDLOG_FMT_STRING("[{}] {}"), source, message);
  }

 private:
  Logger();

  void ConfigureDefaultLogger();

  std::shared_ptr<spdlog::logger> logger_;
};

/**
 * @brief LoggerFactory 提供基于源标识的日志记录接口，简化调用者的日志输出。
 *
 * - 每个 LoggerFactory 实例绑定一个 source 字符串，表示日志来源（如模块名、组件名等）。
 *
 * - 提供 Trace/Debug/Info/Warn/Error/Critical 等不同级别的日志方法，内部调用 Logger
 * 单例进行日志记录。
 *
 * - 通过 LoggerFactory，调用者无需每次调用日志方法时都传入 source 参数，提升代码简洁性和可读性。
 *
 * - LoggerFactory 也可以作为日志上下文对象，在需要频繁记录日志的组件中持有一个 LoggerFactory
 * 实例，统一管理日志来源标识。
 */
class LoggerFactory {
 public:
  /**
   * @brief 构造一个 LoggerFactory 实例，绑定指定的 source 字符串。
   * @param source 日志来源标识，默认为 "main"。
   */
  explicit LoggerFactory(std::string source = "main");

  /**
   * @brief 记录一条 Trace 级别的日志。
   * @tparam Args 格式化参数类型。
   * @param fmt 格式化字符串。
   * @param args 格式化参数。
   */
  template <typename... Args>
  void trace(spdlog::format_string_t<Args...> fmt, Args&&... args) {
    if constexpr (kEnableDebugLog) {
      Logger::Instance().log(source_, spdlog::level::trace, fmt, std::forward<Args>(args)...);
    }
  }

  /**
   * @brief 记录一条 Debug 级别的日志。
   * @tparam Args 格式化参数类型。
   * @param fmt 格式化字符串。
   * @param args 格式化参数。
   */
  template <typename... Args>
  void debug(spdlog::format_string_t<Args...> fmt, Args&&... args) {
    if constexpr (kEnableDebugLog) {
      Logger::Instance().log(source_, spdlog::level::debug, fmt, std::forward<Args>(args)...);
    }
  }

  /**
   * @brief 记录一条 Info 级别的日志。
   * @tparam Args 格式化参数类型。
   * @param fmt 格式化字符串。
   * @param args 格式化参数。
   */
  template <typename... Args>
  void info(spdlog::format_string_t<Args...> fmt, Args&&... args) {
    if constexpr (kEnableInfoLog) {
      Logger::Instance().log(source_, spdlog::level::info, fmt, std::forward<Args>(args)...);
    }
  }

  /**
   * @brief 记录一条 Warn 级别的日志。
   * @tparam Args 格式化参数类型。
   * @param fmt 格式化字符串。
   * @param args 格式化参数。
   */
  template <typename... Args>
  void warn(spdlog::format_string_t<Args...> fmt, Args&&... args) {
    if constexpr (kEnableWarnLog) {
      Logger::Instance().log(source_, spdlog::level::warn, fmt, std::forward<Args>(args)...);
    }
  }

  /**
   * @brief 记录一条 Error 级别的日志。
   * @tparam Args 格式化参数类型。
   * @param fmt 格式化字符串。
   * @param args 格式化参数。
   */
  template <typename... Args>
  void error(spdlog::format_string_t<Args...> fmt, Args&&... args) {
    Logger::Instance().log(source_, spdlog::level::err, fmt, std::forward<Args>(args)...);
  }

  /**
   * @brief 记录一条 Critical 级别的日志。
   * @tparam Args 格式化参数类型。
   * @param fmt 格式化字符串。
   * @param args 格式化参数。
   */
  template <typename... Args>
  void critical(spdlog::format_string_t<Args...> fmt, Args&&... args) {
    Logger::Instance().log(source_, spdlog::level::critical, fmt, std::forward<Args>(args)...);
  }

  /**
   * @brief 获取当前 LoggerFactory 实例绑定的日志来源标识。
   * @return 返回日志来源标识字符串视图。
   */
  std::string_view source() const noexcept { return source_; }

 private:
  std::string source_;
};

}  // namespace hybrisim::util

// Log macros forward to LoggerFactory; disabled levels compile to no-ops.
#if HYBRISIM_ENABLE_DEBUG_LOG
#define HYBRISIM_TRACE_LOG(logger, ...) (logger).trace(__VA_ARGS__)
#define HYBRISIM_DEBUG_LOG(logger, ...) (logger).debug(__VA_ARGS__)
#else
#define HYBRISIM_TRACE_LOG(logger, ...) do { } while (false)
#define HYBRISIM_DEBUG_LOG(logger, ...) do { } while (false)
#endif

#if HYBRISIM_ENABLE_INFO_LOG
#define HYBRISIM_INFO_LOG(logger, ...) (logger).info(__VA_ARGS__)
#else
#define HYBRISIM_INFO_LOG(logger, ...) do { } while (false)
#endif

#if HYBRISIM_ENABLE_WARN_LOG
#define HYBRISIM_WARN_LOG(logger, ...) (logger).warn(__VA_ARGS__)
#else
#define HYBRISIM_WARN_LOG(logger, ...) do { } while (false)
#endif
