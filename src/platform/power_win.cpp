#include "platform/power.hpp"

#include "core/log.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <timeapi.h>

#include <string>

namespace nvj::platform {

namespace {

constexpr int kPowerThrottlingClass = 4;
constexpr ULONG kPowerThrottlingVersion = 1;
constexpr ULONG kThrottleExecutionSpeed = 0x1;
constexpr ULONG kIgnoreTimerResolution = 0x4;
constexpr UINT kTimerMilliseconds = 1;

struct PowerThrottling {
    ULONG version = kPowerThrottlingVersion;
    ULONG controlMask = 0;
    ULONG stateMask = 0;
};

using SetProcessInformationFn = BOOL(WINAPI*)(HANDLE, int, LPVOID, DWORD);

bool timerRaised = false;

bool allowFullSpeed(SetProcessInformationFn set, ULONG controls) {
    PowerThrottling request;
    request.controlMask = controls;
    return set(GetCurrentProcess(), kPowerThrottlingClass, &request, sizeof(request)) != 0;
}

}

void tuneProcessForLive() {
    const HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    const auto set = kernel != nullptr ? reinterpret_cast<SetProcessInformationFn>(reinterpret_cast<void*>(GetProcAddress(kernel, "SetProcessInformation"))) : nullptr;
    if (set == nullptr) {
        logLine("Power throttling: this Windows has no setting for it");
    } else if (allowFullSpeed(set, kThrottleExecutionSpeed | kIgnoreTimerResolution)) {
        logLine("Power throttling is off for NyrexVJ, the timer stays exact when the window is covered or minimised");
    } else if (allowFullSpeed(set, kThrottleExecutionSpeed)) {
        logLine("Power throttling is off for NyrexVJ");
    } else {
        logLine("Power throttling could not be switched off, Windows error " + std::to_string(static_cast<unsigned long>(GetLastError())));
    }
    if (!timerRaised) {
        timerRaised = timeBeginPeriod(kTimerMilliseconds) == TIMERR_NOERROR;
    }
}

void restoreProcessTuning() {
    if (timerRaised) {
        timeEndPeriod(kTimerMilliseconds);
        timerRaised = false;
    }
}

bool keepAwake(bool on) {
    return SetThreadExecutionState(on ? ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED : ES_CONTINUOUS) != 0;
}

}
