#include "core/plan_clock.hpp"

#include "core/show_schedule.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace nvj {

const char* planModeName(PlanMode mode) {
    switch (mode) {
    case PlanMode::Ask:
        return "ask";
    case PlanMode::Auto:
        return "auto";
    default:
        return "off";
    }
}

PlanMode planModeFromName(const std::string& name) {
    if (name == "ask") {
        return PlanMode::Ask;
    }
    return name == "auto" ? PlanMode::Auto : PlanMode::Off;
}

std::uint64_t planKey(std::uint32_t what, int minutes) {
    return (static_cast<std::uint64_t>(what) << 16) | static_cast<std::uint64_t>((minutes & 0x7FFF) + 1);
}

void PlanClock::forgetOld(std::int64_t now) {
    const auto old = [now](const auto& item) { return static_cast<double>(std::llabs(now - item.second)) > kPlanMemorySeconds; };
    std::erase_if(settled_, old);
    std::erase_if(postponed_, [now](const auto& item) { return static_cast<double>(now - item.second) > kPlanMemorySeconds; });
}

std::uint64_t PlanClock::update(const std::vector<PlannedStart>& starts, const PlanTiming& timing, double daySeconds, std::int64_t now) {
    const std::uint64_t asked = accepted_ ? notice_.key : 0;
    accepted_ = false;
    notice_ = PlanNotice{};
    if (timing.mode == PlanMode::Off) {
        return 0;
    }
    forgetOld(now);
    const double warn = std::clamp(timing.warnSeconds, kPlanMinWarnSeconds, kPlanMaxWarnSeconds);
    const double grace = std::clamp(timing.graceSeconds, kPlanMinGraceSeconds, kPlanMaxGraceSeconds);
    const PlannedStart* best = nullptr;
    double bestOffset = 0.0;
    for (const PlannedStart& start : starts) {
        double offset = planOffsetSeconds(start.minutes, daySeconds);
        if (start.running) {
            if (offset >= -warn && offset <= grace) {
                settled_[start.key] = now;
            }
            continue;
        }
        if (settled_.count(start.key) > 0) {
            continue;
        }
        const auto later = postponed_.find(start.key);
        if (later != postponed_.end()) {
            offset = std::min(offset, static_cast<double>(now - later->second));
            if (static_cast<double>(now - later->second) > grace) {
                continue;
            }
        } else if (offset > grace) {
            continue;
        }
        if (offset < -warn) {
            continue;
        }
        if (best == nullptr || (bestOffset < 0.0 ? offset > bestOffset : offset >= 0.0 && offset < bestOffset)) {
            best = &start;
            bestOffset = offset;
        }
    }
    if (best == nullptr) {
        return 0;
    }
    if (asked == best->key || (timing.mode == PlanMode::Auto && bestOffset >= 0.0)) {
        for (const PlannedStart& start : starts) {
            const double offset = planOffsetSeconds(start.minutes, daySeconds);
            if (start.key == best->key || (offset > bestOffset && offset >= 0.0 && offset <= grace)) {
                settled_[start.key] = now;
                postponed_.erase(start.key);
            }
        }
        return best->key;
    }
    notice_.key = best->key;
    notice_.secondsLeft = -bestOffset;
    notice_.step = bestOffset >= 0.0 ? PlanStep::Asking : PlanStep::Soon;
    return 0;
}

void PlanClock::accept() {
    accepted_ = notice_.key != 0;
}

void PlanClock::skip(std::int64_t now) {
    if (notice_.key != 0) {
        settled_[notice_.key] = now;
        postponed_.erase(notice_.key);
        notice_ = PlanNotice{};
    }
}

void PlanClock::postpone(double seconds, std::int64_t now) {
    if (notice_.key != 0) {
        const double base = std::max(notice_.secondsLeft, 0.0);
        postponed_[notice_.key] = now + static_cast<std::int64_t>(std::llround(base + std::max(seconds, 1.0)));
        notice_ = PlanNotice{};
    }
}

void PlanClock::armFromNow(const std::vector<PlannedStart>& starts, double daySeconds, std::int64_t now) {
    for (const PlannedStart& start : starts) {
        const double offset = planOffsetSeconds(start.minutes, daySeconds);
        if (offset >= 0.0 && offset <= kPlanMaxGraceSeconds) {
            settled_[start.key] = now;
        }
    }
}

void PlanClock::renumber(const std::function<std::uint32_t(std::uint32_t)>& moved) {
    const auto place = [&moved](std::uint64_t key) { return (static_cast<std::uint64_t>(moved(static_cast<std::uint32_t>(key >> 16))) << 16) | (key & 0xFFFFu); };
    for (std::map<std::uint64_t, std::int64_t>* times : {&settled_, &postponed_}) {
        std::map<std::uint64_t, std::int64_t> after;
        for (const auto& [key, when] : *times) {
            after[place(key)] = when;
        }
        *times = std::move(after);
    }
    if (notice_.key != 0) {
        notice_.key = place(notice_.key);
    }
}

void PlanClock::forget() {
    notice_ = PlanNotice{};
    accepted_ = false;
    settled_.clear();
    postponed_.clear();
}

}
