#pragma once

#include <cstdint>

#include "utils/export.hpp"

namespace hybrisim::platform {

inline constexpr std::uint32_t kProcessTimerResolutionMs = 1;

// These two functions are reserved for the Windows DLL entry point. They are
// allocation-free and lock-free because DLL initialization runs while the
// Windows loader lock is held. Non-Windows builds retain no-op implementations.
[[nodiscard]] bool initialize_process_timer_resolution() noexcept;
void shutdown_process_timer_resolution() noexcept;

// Exposed for startup verification. A true value means
// the operating-system request completed successfully for this DLL lifetime.
MWORKS_EXPORT bool process_timer_resolution_active() noexcept;

}  // namespace hybrisim::platform
