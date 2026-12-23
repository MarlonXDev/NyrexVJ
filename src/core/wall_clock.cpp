#include "core/wall_clock.hpp"

#include <algorithm>
#include <ctime>

namespace nvj {

WallClock wallClockAt(std::chrono::system_clock::time_point moment) {
    const std::time_t whole = std::chrono::system_clock::to_time_t(moment);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &whole);
#else
    localtime_r(&whole, &local);
#endif
    const double fraction = std::chrono::duration<double>(moment - std::chrono::system_clock::from_time_t(whole)).count();
    WallClock clock;
    clock.year = local.tm_year + 1900;
    clock.month = local.tm_mon + 1;
    clock.day = local.tm_mday;
    clock.hour = local.tm_hour;
    clock.minute = local.tm_min;
    clock.second = static_cast<float>(std::min(local.tm_sec, 59)) + static_cast<float>(std::clamp(fraction, 0.0, 0.999));
    clock.daySeconds = static_cast<float>(clock.hour * 3600 + clock.minute * 60) + clock.second;
    return clock;
}

std::array<float, 4> wallClockTime(const WallClock& clock) {
    return {static_cast<float>(clock.hour), static_cast<float>(clock.minute), clock.second, clock.daySeconds};
}

std::array<float, 4> wallClockDate(const WallClock& clock) {
    return {static_cast<float>(clock.year), static_cast<float>(clock.month), static_cast<float>(clock.day), clock.daySeconds};
}

}
