#pragma once

#include <cstdlib>
#include <exception>
#include <utility>

#include "utils/logger.hpp"

namespace hybrisim::util {

[[noreturn]] inline void abort_c_api_exception(const char* context, const char* detail) noexcept {
  try {
    LoggerFactory("CAbi").critical("{}: {}", context == nullptr ? "C API call failed" : context,
                                   detail == nullptr ? "unknown exception" : detail);
    spdlog::shutdown();
  } catch (...) {
    // Diagnostics are best effort; never allow a second exception to cross C.
  }
  std::abort();
}

template <typename Function>
decltype(auto) guard_c_api(const char* context, Function&& function) noexcept {
  try {
    return std::forward<Function>(function)();
  } catch (const std::exception& exception) {
    abort_c_api_exception(context, exception.what());
  } catch (...) {
    abort_c_api_exception(context, "unknown C++ exception");
  }
}

}  // namespace hybrisim::util
