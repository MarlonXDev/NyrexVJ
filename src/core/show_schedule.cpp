#include "core/show_schedule.hpp"

#include <cmath>
#include <cstdio>

namespace nvj {

int parsePlanTime(const std::string& text) {
    size_t at = 0;
    while (at < text.size() && text[at] == ' ') {
        ++at;
    }
    int hour = 0;
    int digits = 0;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9' && digits < 2) {
        hour = hour * 10 + (text[at] - '0');
        ++at;
        ++digits;
    }
    if (digits == 0 || at >= text.size() || (text[at] != ':' && text[at] != '.')) {
        return -1;
    }
    ++at;
    int minute = 0;
    digits = 0;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9' && digits < 2) {
        minute = minute * 10 + (text[at] - '0');
        ++at;
        ++digits;
    }
    while (at < text.size() && text[at] == ' ') {
        ++at;
    }
    if (digits != 2 || at != text.size() || hour > 23 || minute > 59) {
        return -1;
    }
    return hour * 60 + minute;
}

std::string planTimeText(int minutes) {
    if (minutes < 0 || minutes >= kMinutesPerDay) {
        return std::string();
    }
    char out[8];
    std::snprintf(out, sizeof(out), "%02d:%02d", minutes / 60, minutes % 60);
    return out;
}

double planOffsetSeconds(int planMinutes, double daySeconds) {
    double offset = daySeconds - planMinutes * 60.0;
    if (offset > 43200.0) {
        offset -= 86400.0;
    } else if (offset < -43200.0) {
        offset += 86400.0;
    }
    return offset;
}

int nextPlannedIndex(const std::vector<PlannedColumn>& plan, double daySeconds) {
    int best = -1;
    double bestWait = 1e9;
    for (size_t i = 0; i < plan.size(); ++i) {
        const double wait = -planOffsetSeconds(plan[i].minutes, daySeconds);
        if (wait >= 0.0 && wait < bestWait) {
            bestWait = wait;
            best = static_cast<int>(i);
        }
    }
    return best;
}

}
