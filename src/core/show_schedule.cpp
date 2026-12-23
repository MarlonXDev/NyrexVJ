#include "core/show_schedule.hpp"

#include "core/composition_shape.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <ctime>
#include <utility>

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

double localDaySeconds() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    return local.tm_hour * 3600.0 + local.tm_min * 60.0 + local.tm_sec;
}

namespace {

void orderByEvening(std::vector<PlannedColumn>& plan) {
    constexpr int kDay = 24 * 60;
    if (plan.size() < 2) {
        return;
    }
    std::stable_sort(plan.begin(), plan.end(), [](const PlannedColumn& a, const PlannedColumn& b) { return a.minutes < b.minutes; });
    size_t first = 0;
    int widest = plan.front().minutes + kDay - plan.back().minutes;
    for (size_t i = 1; i < plan.size(); ++i) {
        const int gap = plan[i].minutes - plan[i - 1].minutes;
        if (gap > widest) {
            widest = gap;
            first = i;
        }
    }
    std::rotate(plan.begin(), plan.begin() + static_cast<std::ptrdiff_t>(first), plan.end());
}

}

std::vector<PlannedColumn> plannedColumns(const Composition& comp) {
    std::vector<PlannedColumn> plan;
    const int columns = std::clamp(comp.columnCount, 1, kColumnCount);
    for (int d = 0; d < kDeckCount; ++d) {
        const bool active = d == comp.activeDeck;
        if (!active && !comp.deckUsed[static_cast<size_t>(d)]) {
            continue;
        }
        const Master& master = active ? comp.master : std::as_const(comp.decks)[static_cast<size_t>(d)].master;
        for (int c = 0; c < columns; ++c) {
            if (master.columnPlan[static_cast<size_t>(c)] != 0) {
                plan.push_back({c, static_cast<int>(master.columnPlan[static_cast<size_t>(c)]) - 1, d});
            }
        }
    }
    orderByEvening(plan);
    return plan;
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

std::uint32_t plannedNumber(int deck, int column) {
    return static_cast<std::uint32_t>(deck * kColumnCount + column + 1);
}

std::uint32_t movedPlannedNumber(std::uint32_t number, const ShapeChange& change) {
    const int place = static_cast<int>(number) - 1;
    if (place < 0 || place >= kDeckCount * kColumnCount) {
        return number;
    }
    return plannedNumber(movedIndex(change.decks, place / kColumnCount), movedIndex(change.columns, place % kColumnCount));
}

}
