#pragma once

#include "utils/panic.hpp"

// Compile-time safety checks are three independent switches:
//   CONFIG    validates configuration and external input.
//   API       validates the Modelica-C API boundary.
//   INVARIANT validates internal assumptions.
//
// Enabling a more expensive level does not implicitly enable another level.
// Defaults: CONFIG=ON, API=OFF, INVARIANT=OFF. Override with the matching
// HYBRISIM_SAFE_CHECK_* CMake options.

#ifndef HYBRISIM_SAFE_CHECK_CONFIG
#define HYBRISIM_SAFE_CHECK_CONFIG 1
#endif

#ifndef HYBRISIM_SAFE_CHECK_API
#define HYBRISIM_SAFE_CHECK_API 0
#endif

#ifndef HYBRISIM_SAFE_CHECK_INVARIANT
#define HYBRISIM_SAFE_CHECK_INVARIANT 0
#endif

namespace hybrisim::util {

inline constexpr bool kEnableSafeCheckConfig =
    HYBRISIM_SAFE_CHECK_CONFIG != 0;
inline constexpr bool kEnableSafeCheckApi = HYBRISIM_SAFE_CHECK_API != 0;
inline constexpr bool kEnableSafeCheckInvariant =
    HYBRISIM_SAFE_CHECK_INVARIANT != 0;

}  // namespace hybrisim::util

// Level 1: configuration and external-input validation.
#if HYBRISIM_SAFE_CHECK_CONFIG
#undef HYBRISIM_SAFE_CHECK_CONFIG
#define HYBRISIM_SAFE_CHECK_CONFIG(expr, msg) check_or_panic(expr, msg)
#else
#undef HYBRISIM_SAFE_CHECK_CONFIG
#define HYBRISIM_SAFE_CHECK_CONFIG(expr, msg) ((void)0)
#endif

// Level 2: Modelica-C API boundary validation.
#if HYBRISIM_SAFE_CHECK_API
#undef HYBRISIM_SAFE_CHECK_API
#define HYBRISIM_SAFE_CHECK_API(expr, msg) check_or_panic(expr, msg)
#else
#undef HYBRISIM_SAFE_CHECK_API
#define HYBRISIM_SAFE_CHECK_API(expr, msg) ((void)0)
#endif

// Level 3: internal invariant validation.
#if HYBRISIM_SAFE_CHECK_INVARIANT
#undef HYBRISIM_SAFE_CHECK_INVARIANT
#define HYBRISIM_SAFE_CHECK_INVARIANT(expr, msg) check_or_panic(expr, msg)
#else
#undef HYBRISIM_SAFE_CHECK_INVARIANT
#define HYBRISIM_SAFE_CHECK_INVARIANT(expr, msg) ((void)0)
#endif
