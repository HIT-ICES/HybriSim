#pragma once

namespace hybrisim::util {

#ifndef HYBRISIM_ENABLE_WARN_LOG
#define HYBRISIM_ENABLE_WARN_LOG 1
#endif

#ifndef HYBRISIM_ENABLE_INFO_LOG
#define HYBRISIM_ENABLE_INFO_LOG 0
#endif

#ifndef HYBRISIM_ENABLE_DEBUG_LOG
#define HYBRISIM_ENABLE_DEBUG_LOG 0
#endif

#if HYBRISIM_ENABLE_INFO_LOG && !HYBRISIM_ENABLE_WARN_LOG
#error "HYBRISIM_ENABLE_INFO_LOG requires HYBRISIM_ENABLE_WARN_LOG"
#endif

#if HYBRISIM_ENABLE_DEBUG_LOG && !HYBRISIM_ENABLE_INFO_LOG
#error "HYBRISIM_ENABLE_DEBUG_LOG requires HYBRISIM_ENABLE_INFO_LOG"
#endif

// These switches form a severity threshold: WARN -> INFO -> DEBUG/TRACE.
// Invalid holes are rejected above instead of silently compiling calls out.
// Error and critical logs are always enabled.
inline constexpr bool kEnableWarnLog = HYBRISIM_ENABLE_WARN_LOG != 0;
inline constexpr bool kEnableInfoLog = HYBRISIM_ENABLE_INFO_LOG != 0;
inline constexpr bool kEnableDebugLog = HYBRISIM_ENABLE_DEBUG_LOG != 0;

}  // namespace hybrisim::util
