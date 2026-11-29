#include "check.hpp"
#include "platform/modal_pump.hpp"

#include <cmath>

namespace {

using nvj::platform::ModalLoopPump;
using nvj::platform::ModalLoopStats;

void testOutsideTheLoop() {
    ModalLoopPump pump;
    int calls = 0;
    pump.setTick([&] { ++calls; });
    CHECK(!pump.inside());
    CHECK(!pump.pulse(1.0, 0.0));
    CHECK(calls == 0);
    ModalLoopStats stats;
    CHECK(!pump.leave(2.0, stats));
    CHECK(!pump.inside());
}

void testNeedsATick() {
    ModalLoopPump pump;
    pump.enter(0.0);
    CHECK(pump.inside());
    CHECK(!pump.pulse(1.0, 0.0));
    ModalLoopStats stats;
    CHECK(pump.leave(2.0, stats));
    CHECK(stats.ticks == 0);
    CHECK(std::fabs(stats.seconds - 2.0) < 1e-9);
}

void testMinimumGap() {
    ModalLoopPump pump;
    int calls = 0;
    pump.setTick([&] { ++calls; });
    pump.enter(10.0);
    CHECK(!pump.pulse(10.0625, 0.125));
    CHECK(calls == 0);
    CHECK(pump.pulse(10.125, 0.125));
    CHECK(calls == 1);
    CHECK(!pump.pulse(10.1875, 0.125));
    CHECK(!pump.pulse(10.234375, 0.125));
    CHECK(pump.pulse(10.25, 0.125));
    CHECK(calls == 2);
    CHECK(pump.pulse(10.5, 0.0));
    CHECK(calls == 3);
}

void testNoNestedTick() {
    ModalLoopPump pump;
    int calls = 0;
    bool nested = true;
    bool runningInside = false;
    pump.setTick([&] {
        ++calls;
        runningInside = pump.running();
        nested = pump.pulse(100.0, 0.0);
    });
    pump.enter(0.0);
    CHECK(pump.pulse(1.0, 0.0));
    CHECK(calls == 1);
    CHECK(runningInside);
    CHECK(!nested);
    CHECK(!pump.running());
    CHECK(pump.pulse(2.0, 0.0));
    CHECK(calls == 2);
}

void testStats() {
    ModalLoopPump pump;
    pump.setTick([] {});
    pump.enter(5.0);
    CHECK(pump.pulse(5.25, 0.125));
    CHECK(pump.pulse(5.5, 0.125));
    CHECK(pump.pulse(6.5, 0.125));
    CHECK(pump.pulse(6.75, 0.125));
    ModalLoopStats stats;
    CHECK(pump.leave(7.0, stats));
    CHECK(stats.ticks == 4);
    CHECK(std::fabs(stats.seconds - 2.0) < 1e-9);
    CHECK(std::fabs(stats.longestGap - 1.0) < 1e-9);
    CHECK(!pump.inside());
    CHECK(!pump.pulse(8.0, 0.0));
}

void testGapUntilTheEnd() {
    ModalLoopPump pump;
    pump.setTick([] {});
    pump.enter(0.0);
    CHECK(pump.pulse(0.25, 0.125));
    ModalLoopStats stats;
    CHECK(pump.leave(1.0, stats));
    CHECK(stats.ticks == 1);
    CHECK(std::fabs(stats.longestGap - 0.75) < 1e-9);
}

void testNesting() {
    ModalLoopPump pump;
    int calls = 0;
    pump.setTick([&] { ++calls; });
    pump.enter(0.0);
    pump.enter(1.0);
    CHECK(pump.inside());
    ModalLoopStats stats;
    CHECK(!pump.leave(2.0, stats));
    CHECK(pump.inside());
    CHECK(pump.pulse(2.5, 0.0));
    CHECK(pump.leave(3.0, stats));
    CHECK(!pump.inside());
    CHECK(stats.ticks == 1);
    CHECK(std::fabs(stats.seconds - 3.0) < 1e-9);
    CHECK(calls == 1);
}

void testFreshStatsEachTime() {
    ModalLoopPump pump;
    pump.setTick([] {});
    pump.enter(0.0);
    CHECK(pump.pulse(1.0, 0.0));
    CHECK(pump.pulse(2.0, 0.0));
    ModalLoopStats first;
    CHECK(pump.leave(3.0, first));
    CHECK(first.ticks == 2);
    pump.enter(10.0);
    ModalLoopStats second;
    CHECK(pump.leave(10.5, second));
    CHECK(second.ticks == 0);
    CHECK(std::fabs(second.seconds - 0.5) < 1e-9);
    CHECK(std::fabs(second.longestGap - 0.5) < 1e-9);
}

void testClockGoingBack() {
    ModalLoopPump pump;
    int calls = 0;
    pump.setTick([&] { ++calls; });
    pump.enter(10.0);
    CHECK(!pump.pulse(9.0, 0.125));
    CHECK(calls == 0);
    ModalLoopStats stats;
    CHECK(pump.leave(9.0, stats));
    CHECK(stats.seconds == 0.0);
    CHECK(stats.longestGap == 0.0);
}

void testReplacingTheTick() {
    ModalLoopPump pump;
    int first = 0;
    int second = 0;
    pump.setTick([&] { ++first; });
    pump.enter(0.0);
    CHECK(pump.pulse(1.0, 0.0));
    pump.setTick([&] { ++second; });
    CHECK(pump.pulse(2.0, 0.0));
    CHECK(first == 1);
    CHECK(second == 1);
    pump.setTick(nullptr);
    CHECK(!pump.pulse(3.0, 0.0));
}

}

int main() {
    testOutsideTheLoop();
    testNeedsATick();
    testMinimumGap();
    testNoNestedTick();
    testStats();
    testGapUntilTheEnd();
    testNesting();
    testFreshStatsEachTime();
    testClockGoingBack();
    testReplacingTheTick();
    return testing::finish();
}
