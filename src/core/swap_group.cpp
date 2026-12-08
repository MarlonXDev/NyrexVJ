#include "core/swap_group.hpp"

namespace nvj {

const char* swapGroupStateName(SwapGroupState state) {
    switch (state) {
    case SwapGroupState::NotOffered:
        return "not offered by this graphics driver";
    case SwapGroupState::NoGroups:
        return "the driver offers no swap group on this computer";
    case SwapGroupState::NoWindow:
        return "no output window is open";
    case SwapGroupState::Joined:
        return "output window joined swap group";
    case SwapGroupState::Bound:
        return "output window joined swap group and barrier";
    case SwapGroupState::Failed:
        return "failed, the software frame lock is used";
    default:
        return "off";
    }
}

SyncKinds describeSyncKinds(bool softwareLock, const SwapGroupStatus& status) {
    SyncKinds kinds;
    kinds.pacing = softwareLock ? "Frame pacing: the software frame lock draws every output first and then swaps them" : "Frame pacing: off, each output swaps as soon as it is drawn";
    if (status.state == SwapGroupState::Bound) {
        if (!status.counterRead) {
            kinds.swapSync = "Swap sync: the output window is in a swap group with a barrier, the frame counter of the barrier has not been read yet";
        } else if (status.counterRunning) {
            kinds.swapSync = "Swap sync: the driver swaps the joined output window with the barrier, and the frame counter of the barrier runs";
        } else {
            kinds.swapSync = "Swap sync: the output window is in a swap group with a barrier, but the frame counter of the barrier does not run, so the barrier does not seem to work";
        }
        kinds.hardwareSwapSync = true;
    } else if (status.state == SwapGroupState::Joined) {
        kinds.swapSync = "Swap sync: the driver swaps the joined output window in its group, no barrier to other systems";
        kinds.hardwareSwapSync = true;
    } else {
        kinds.swapSync = "Swap sync: none, only the software frame lock";
    }
    kinds.genlock = "Genlock: not controlled by NyrexVJ. Whether the sync board follows a house sync is set and shown in the driver's own tool";
    return kinds;
}

bool swapGroupCounterAdvanced(unsigned long long before, unsigned long long after) {
    return after > before;
}

}
