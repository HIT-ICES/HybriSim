#pragma once

// Minimal export macro for C ABI functions in shared libraries.
// - On Windows: uses __declspec(dllexport) when building the DLL.
// - Elsewhere: uses GCC/Clang visibility attribute.

#if defined(_WIN32) || defined(__CYGWIN__)
#define MWORKS_EXPORT __declspec(dllexport)
#else
#define MWORKS_EXPORT __attribute__((visibility("default")))
#endif
