#include "utils/logger.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace hybrisim::util {

namespace {
constexpr const char* kDefaultSource = "main";
}

Logger& Logger::Instance() {
  static Logger instance;
  return instance;
}

Logger::Logger() { ConfigureDefaultLogger(); }

void Logger::ConfigureDefaultLogger() {
  namespace fs = std::filesystem;

  const fs::path log_dir = fs::path("logs");
  std::error_code ec;
  fs::create_directories(log_dir, ec);  // ignore failure; sink handles remaining cases
  const fs::path log_file = log_dir / "hybrisim.log";

  auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
  console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");

  constexpr std::size_t kMaxFileSize = 5 * 1024 * 1024;  // 5 MiB
  constexpr std::size_t kMaxFiles = 3;
  auto rotating_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
      log_file.string(), kMaxFileSize, kMaxFiles);
  rotating_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] %v");

  std::vector<spdlog::sink_ptr> sinks{console_sink, rotating_sink};

  logger_ = std::make_shared<spdlog::logger>("hybrisim_logger", sinks.begin(), sinks.end());

  const auto active_level =
      kEnableDebugLog ? spdlog::level::trace
                      : (kEnableInfoLog ? spdlog::level::info
                                        : (kEnableWarnLog ? spdlog::level::warn
                                                          : spdlog::level::err));
  logger_->set_level(active_level);
  logger_->flush_on(active_level);
  spdlog::register_logger(logger_);
}

LoggerFactory::LoggerFactory(std::string source)
    : source_(source.empty() ? std::string{kDefaultSource} : std::move(source)) {}

}  // namespace hybrisim::util
