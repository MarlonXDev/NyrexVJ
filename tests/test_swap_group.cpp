#include "check.hpp"
#include "core/swap_group.hpp"

#include <string>

namespace {

bool contains(const char* text, const char* part) {
    return std::string(text).find(part) != std::string::npos;
}

void testStateNames() {
    CHECK(std::string(nvj::swapGroupStateName(nvj::SwapGroupState::Off)) == "off");
    CHECK(contains(nvj::swapGroupStateName(nvj::SwapGroupState::NotOffered), "not offered"));
    CHECK(contains(nvj::swapGroupStateName(nvj::SwapGroupState::NoGroups), "no swap group"));
    CHECK(contains(nvj::swapGroupStateName(nvj::SwapGroupState::NoWindow), "no output window"));
    CHECK(contains(nvj::swapGroupStateName(nvj::SwapGroupState::Joined), "joined swap group"));
    CHECK(contains(nvj::swapGroupStateName(nvj::SwapGroupState::Bound), "barrier"));
    CHECK(contains(nvj::swapGroupStateName(nvj::SwapGroupState::Failed), "software frame lock"));
}

void testSoftwareOnly() {
    nvj::SwapGroupStatus status;
    for (const nvj::SwapGroupState state : {nvj::SwapGroupState::Off, nvj::SwapGroupState::NotOffered, nvj::SwapGroupState::NoGroups, nvj::SwapGroupState::NoWindow, nvj::SwapGroupState::Failed}) {
        status.state = state;
        const nvj::SyncKinds lock = nvj::describeSyncKinds(true, status);
        CHECK(!lock.hardwareSwapSync);
        CHECK(contains(lock.pacing, "software frame lock"));
        CHECK(contains(lock.swapSync, "none"));
        CHECK(!contains(lock.swapSync, "driver swaps"));
        CHECK(contains(lock.genlock, "not controlled by NyrexVJ"));
        const nvj::SyncKinds free = nvj::describeSyncKinds(false, status);
        CHECK(contains(free.pacing, "off"));
        CHECK(!free.hardwareSwapSync);
    }
}

void testJoined() {
    nvj::SwapGroupStatus status;
    status.state = nvj::SwapGroupState::Joined;
    const nvj::SyncKinds kinds = nvj::describeSyncKinds(true, status);
    CHECK(kinds.hardwareSwapSync);
    CHECK(contains(kinds.swapSync, "no barrier"));
    CHECK(contains(kinds.genlock, "not controlled by NyrexVJ"));
}

void testBoundCounter() {
    nvj::SwapGroupStatus status;
    status.state = nvj::SwapGroupState::Bound;
    nvj::SyncKinds kinds = nvj::describeSyncKinds(true, status);
    CHECK(kinds.hardwareSwapSync);
    CHECK(contains(kinds.swapSync, "not been read yet"));
    status.counterRead = true;
    status.counterRunning = false;
    kinds = nvj::describeSyncKinds(true, status);
    CHECK(contains(kinds.swapSync, "does not run"));
    status.counterRunning = true;
    kinds = nvj::describeSyncKinds(true, status);
    CHECK(contains(kinds.swapSync, "counter of the barrier runs"));
    CHECK(!contains(kinds.genlock, "locked to"));
}

void testCounter() {
    CHECK(nvj::swapGroupCounterAdvanced(10, 70));
    CHECK(!nvj::swapGroupCounterAdvanced(70, 70));
    CHECK(!nvj::swapGroupCounterAdvanced(70, 3));
}

}

int main() {
    testStateNames();
    testSoftwareOnly();
    testJoined();
    testBoundCounter();
    testCounter();
    return testing::finish();
}
