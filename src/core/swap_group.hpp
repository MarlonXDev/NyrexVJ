#pragma once

#include <string>

namespace nvj {

enum class SwapGroupState { Off, NotOffered, NoGroups, NoWindow, Joined, Bound, Failed };

struct SwapGroupStatus {
    SwapGroupState state = SwapGroupState::Off;
    unsigned group = 0;
    unsigned barrier = 0;
    unsigned maxGroups = 0;
    unsigned maxBarriers = 0;
    int output = -1;
    bool counterRead = false;
    bool counterRunning = false;
    unsigned long long frameCount = 0;
    std::string reason;
};

struct SyncKinds {
    const char* pacing = "";
    const char* swapSync = "";
    const char* genlock = "";
    bool hardwareSwapSync = false;
};

const char* swapGroupStateName(SwapGroupState state);
SyncKinds describeSyncKinds(bool softwareLock, const SwapGroupStatus& status);
bool swapGroupCounterAdvanced(unsigned long long before, unsigned long long after);

}
