#include "core/clip_clock.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace nvj::clipclock {

std::string formatTime(double seconds, bool tenths) {
    if (!std::isfinite(seconds)) {
        return "--:--";
    }
    const bool negative = seconds < 0.0;
    double value = std::fabs(seconds);
    value = std::min(value, 359999.9);
    long long tenthsTotal = static_cast<long long>(std::floor(value * 10.0 + 1e-6));
    if (!tenths) {
        tenthsTotal = (tenthsTotal / 10) * 10;
    }
    const long long whole = tenthsTotal / 10;
    const int tenth = static_cast<int>(tenthsTotal % 10);
    const long long hours = whole / 3600;
    const int minutes = static_cast<int>((whole / 60) % 60);
    const int secs = static_cast<int>(whole % 60);
    char text[40];
    if (hours > 0) {
        if (tenths) {
            std::snprintf(text, sizeof(text), "%s%lld:%02d:%02d.%d", negative ? "-" : "", hours, minutes, secs, tenth);
        } else {
            std::snprintf(text, sizeof(text), "%s%lld:%02d:%02d", negative ? "-" : "", hours, minutes, secs);
        }
    } else if (tenths) {
        std::snprintf(text, sizeof(text), "%s%d:%02d.%d", negative ? "-" : "", minutes, secs, tenth);
    } else {
        std::snprintf(text, sizeof(text), "%s%d:%02d", negative ? "-" : "", minutes, secs);
    }
    return text;
}

Reading fromPlayhead(double position, double in, double out, bool reverse, double speed) {
    Reading reading;
    if (!std::isfinite(position) || !std::isfinite(in) || !std::isfinite(out) || !(out > in)) {
        return reading;
    }
    const double clamped = std::clamp(position, in, out);
    reading.known = true;
    reading.length = out - in;
    reading.elapsed = reverse ? out - clamped : clamped - in;
    const double left = reverse ? clamped - in : out - clamped;
    const double rate = std::isfinite(speed) ? std::fabs(speed) : 1.0;
    reading.remaining = rate > 1e-6 ? left / rate : left;
    reading.progress = std::clamp(reading.elapsed / reading.length, 0.0, 1.0);
    return reading;
}

}
