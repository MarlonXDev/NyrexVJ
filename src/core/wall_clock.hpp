#pragma once

#include <array>
#include <chrono>

namespace nvj {

struct WallClock {
    int year = 1970;
    int month = 1;
    int day = 1;
    int hour = 0;
    int minute = 0;
    float second = 0.0f;
    float daySeconds = 0.0f;
};

WallClock wallClockAt(std::chrono::system_clock::time_point moment);
std::array<float, 4> wallClockTime(const WallClock& clock);
std::array<float, 4> wallClockDate(const WallClock& clock);

}
