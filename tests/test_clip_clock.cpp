#include "check.hpp"
#include "core/clip_clock.hpp"

#include <cmath>
#include <limits>

namespace cc = nvj::clipclock;

int main() {
    CHECK(cc::formatTime(0.0, true) == "0:00.0");
    CHECK(cc::formatTime(5.46, true) == "0:05.4");
    CHECK(cc::formatTime(65.0, false) == "1:05");
    CHECK(cc::formatTime(3725.2, false) == "1:02:05");
    CHECK(cc::formatTime(3725.2, true) == "1:02:05.2");
    CHECK(cc::formatTime(-12.5, true) == "-0:12.5");
    CHECK(cc::formatTime(std::numeric_limits<double>::quiet_NaN(), true) == "--:--");
    CHECK(cc::formatTime(1e12, false) == "99:59:59");

    const cc::Reading forward = cc::fromPlayhead(4.0, 1.0, 11.0, false, 1.0);
    CHECK(forward.known);
    CHECK(std::fabs(forward.elapsed - 3.0) < 1e-9);
    CHECK(std::fabs(forward.remaining - 7.0) < 1e-9);
    CHECK(std::fabs(forward.length - 10.0) < 1e-9);
    CHECK(std::fabs(forward.progress - 0.3) < 1e-9);

    const cc::Reading fast = cc::fromPlayhead(4.0, 1.0, 11.0, false, 2.0);
    CHECK(std::fabs(fast.remaining - 3.5) < 1e-9);
    const cc::Reading backwards = cc::fromPlayhead(4.0, 1.0, 11.0, true, -1.0);
    CHECK(std::fabs(backwards.elapsed - 7.0) < 1e-9);
    CHECK(std::fabs(backwards.remaining - 3.0) < 1e-9);
    const cc::Reading paused = cc::fromPlayhead(4.0, 1.0, 11.0, false, 0.0);
    CHECK(std::fabs(paused.remaining - 7.0) < 1e-9);
    CHECK(!cc::fromPlayhead(1.0, 5.0, 5.0, false, 1.0).known);
    CHECK(!cc::fromPlayhead(std::numeric_limits<double>::infinity(), 0.0, 5.0, false, 1.0).known);
    const cc::Reading outside = cc::fromPlayhead(20.0, 0.0, 5.0, false, 1.0);
    CHECK(outside.known && outside.remaining == 0.0 && outside.progress == 1.0);
    return testing::finish();
}
