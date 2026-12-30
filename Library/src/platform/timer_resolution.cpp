#include "platform/timer_resolution.hpp"

#include <atomic>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// WinMM timer declarations depend on the base Windows types above.
#include <timeapi.h>
#endif

namespace hybrisim::platform {
namespace {

static_assert(std::atomic_bool::is_always_lock_free,
              "DLL timer initialization must not acquire a runtime lock");
std::atomic_bool process_timer_resolution_enabled{false};

}  // namespace

bool initialize_process_timer_resolution() noexcept {
#ifdef _WIN32
  if (process_timer_resolution_enabled.load(std::memory_order_acquire)) return true;
  if (timeBeginPeriod(static_cast<UINT>(kProcessTimerResolutionMs)) != TIMERR_NOERROR) {
    return false;
  }
  process_timer_resolution_enabled.store(true, std::memory_order_release);
#endif
  return true;
}

void shutdown_process_timer_resolution() noexcept {
#ifdef _WIN32
  if (process_timer_resolution_enabled.exchange(false, std::memory_order_acq_rel)) {
    (void)timeEndPeriod(static_cast<UINT>(kProcessTimerResolutionMs));
  }
#endif
}

bool process_timer_resolution_active() noexcept {
  return process_timer_resolution_enabled.load(std::memory_order_acquire);
}

}  // namespace hybrisim::platform
