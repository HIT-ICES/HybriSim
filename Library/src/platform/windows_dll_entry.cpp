#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "platform/timer_resolution.hpp"

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID reserved) noexcept {
  switch (reason) {
    case DLL_PROCESS_ATTACH:
      // Keep the loader-lock path deliberately minimal. Failure aborts the DLL
      // load so a Windows simulation can never run with an unknown resolution.
      return hybrisim::platform::initialize_process_timer_resolution() ? TRUE : FALSE;
    case DLL_PROCESS_DETACH:
      // At process termination Windows reclaims process-scoped timer state. A
      // balanced timeEndPeriod call is only needed for an explicit DLL unload.
      if (reserved == nullptr) hybrisim::platform::shutdown_process_timer_resolution();
      break;
    default:
      break;
  }
  return TRUE;
}

#endif
