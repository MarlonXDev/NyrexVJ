#pragma once

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

namespace nvj_test {

struct TimerProbe {
    bool calm = false;
    double p95 = 0.0;
    double worst = 0.0;
};

inline TimerProbe measureTimers(double step = 0.002, int count = 100) {
    std::vector<double> late;
    late.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const auto begin = std::chrono::steady_clock::now();
        std::this_thread::sleep_for(std::chrono::duration<double>(step));
        late.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count() - step);
    }
    std::sort(late.begin(), late.end());
    TimerProbe probe;
    probe.p95 = late[std::min(late.size() - 1, late.size() * 95 / 100)];
    probe.worst = late.back();
    probe.calm = probe.p95 < 0.004 && probe.worst < 0.040;
    return probe;
}

inline bool timersCalm() {
    static const TimerProbe probe = [] {
        const TimerProbe measured = measureTimers();
        std::printf("timer probe: a 2 ms sleep is late by %.2f ms (p95), %.2f ms at worst\n", measured.p95 * 1000.0, measured.worst * 1000.0);
        return measured;
    }();
    const char* strict = std::getenv("NVJ_TIMING_STRICT");
    return probe.calm || (strict != nullptr && *strict == '1');
}

inline bool timingTrusted(const char* what) {
    if (timersCalm()) {
        return true;
    }
    std::printf("skipped the timing checks of %s: the timers of this machine are too coarse\n", what);
    return false;
}

}
