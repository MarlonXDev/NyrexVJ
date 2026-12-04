#include "core/frame_watch.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>

namespace nvj {

namespace {

constexpr std::uint64_t kFnvOffset = 14695981039346656037ull;
constexpr std::uint64_t kFnvPrime = 1099511628211ull;

bool parseNumber(const std::string& text, double& value) {
    if (text.empty() || text.find_first_not_of("0123456789.eE+-") != std::string::npos) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const double parsed = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0' || errno == ERANGE || !std::isfinite(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

}

std::uint8_t probeLuma(std::uint8_t red, std::uint8_t green, std::uint8_t blue) {
    const unsigned value = (54u * red + 183u * green + 19u * blue + 128u) >> 8;
    return static_cast<std::uint8_t>(std::min(value, 255u));
}

ProbeStats probeStats(const ProbeFrame& frame, const FrameWatchParams& params) {
    ProbeStats stats;
    std::uint64_t hash = kFnvOffset;
    double sum = 0.0;
    size_t lit = 0;
    for (const std::uint8_t value : frame.luma) {
        sum += value;
        stats.peakLuma = std::max(stats.peakLuma, static_cast<double>(value));
        if (static_cast<double>(value) > params.blackLuma) {
            ++lit;
        }
        hash = (hash ^ value) * kFnvPrime;
    }
    stats.meanLuma = sum / static_cast<double>(kProbeCells);
    stats.litFraction = static_cast<double>(lit) / static_cast<double>(kProbeCells);
    stats.hash = hash;
    return stats;
}

double probeDifference(const ProbeFrame& a, const ProbeFrame& b) {
    double sum = 0.0;
    for (size_t i = 0; i < kProbeCells; ++i) {
        sum += std::abs(static_cast<int>(a.luma[i]) - static_cast<int>(b.luma[i]));
    }
    return sum / static_cast<double>(kProbeCells);
}

bool probeIsBlack(const ProbeStats& stats, const FrameWatchParams& params) {
    return stats.meanLuma <= params.blackLuma && stats.peakLuma <= params.blackPeak;
}

const char* watchKindName(WatchKind kind) {
    switch (kind) {
    case WatchKind::Black: return "black";
    case WatchKind::Freeze: return "freeze";
    case WatchKind::Stall: return "stall";
    }
    return "black";
}

const char* watchEndName(WatchEnd end) {
    switch (end) {
    case WatchEnd::Recovered: return "recovered";
    case WatchEnd::Explained: return "explained";
    case WatchEnd::Open: return "open";
    }
    return "open";
}

bool parseFrameWatchSpec(const std::string& text, FrameWatchParams& params, bool& enabled, bool& strict, std::string& error) {
    FrameWatchParams parsed = params;
    bool on = true;
    bool hard = false;
    size_t from = 0;
    while (from <= text.size()) {
        const size_t comma = text.find(',', from);
        const std::string token = text.substr(from, comma == std::string::npos ? std::string::npos : comma - from);
        from = comma == std::string::npos ? text.size() + 1 : comma + 1;
        if (token.empty() || token == "on") {
            continue;
        }
        if (token == "off") {
            on = false;
            continue;
        }
        if (token == "strict") {
            hard = true;
            continue;
        }
        const size_t equals = token.find('=');
        double value = 0.0;
        if (equals == std::string::npos || !parseNumber(token.substr(equals + 1), value)) {
            error = "the picture watch option '" + token + "' is not off, strict or KEY=NUMBER";
            return false;
        }
        const std::string key = token.substr(0, equals);
        if (key == "black-luma" && value >= 0.0 && value <= 255.0) {
            parsed.blackLuma = value;
        } else if (key == "black-peak" && value >= 0.0 && value <= 255.0) {
            parsed.blackPeak = value;
        } else if (key == "black-seconds" && value >= 0.1 && value <= 3600.0) {
            parsed.blackSeconds = value;
        } else if (key == "freeze-diff" && value >= 0.0 && value <= 255.0) {
            parsed.freezeDifference = value;
        } else if (key == "freeze-seconds" && value >= 0.1 && value <= 3600.0) {
            parsed.freezeSeconds = value;
        } else if (key == "freeze-clock" && value >= 0.0 && value <= 1.0) {
            parsed.freezeClockFraction = value;
        } else if (key == "stall-seconds" && value >= 0.05 && value <= 3600.0) {
            parsed.stallSeconds = value;
        } else if (key == "grace-seconds" && value >= 0.0 && value <= 60.0) {
            parsed.graceSeconds = value;
        } else if (key == "interval" && value >= 0.02 && value <= 5.0) {
            parsed.intervalSeconds = value;
        } else {
            error = "the picture watch option '" + token + "' has an unknown name or a value out of range";
            return false;
        }
    }
    params = parsed;
    enabled = on;
    strict = hard;
    return true;
}

FrameWatch::FrameWatch(const FrameWatchParams& params) : params_(params) {}

void FrameWatch::addEvent(const WatchEvent& event) {
    const long long same = std::count_if(report_.events.begin(), report_.events.end(), [&event](const WatchEvent& item) { return item.alarmed == event.alarmed; });
    if (same < 100) {
        report_.events.push_back(event);
    }
}

void FrameWatch::closeBlack(double now, WatchEnd end) {
    if (!blackOpen_) {
        return;
    }
    const double duration = std::max(0.0, now - blackStart_);
    if (blackAlarmed_) {
        report_.blackSeconds += duration;
        report_.longestBlackSeconds = std::max(report_.longestBlackSeconds, duration);
        WatchEvent event;
        event.kind = WatchKind::Black;
        event.startSeconds = blackStart_;
        event.durationSeconds = duration;
        event.ended = end;
        event.alarmed = true;
        addEvent(event);
        if (end == WatchEnd::Recovered) {
            ++report_.recoveries;
            report_.recoverySecondsMax = std::max(report_.recoverySecondsMax, duration);
            report_.recoverySecondsTotal += duration;
            pendingRecovery_ = true;
            pendingRecoverySeconds_ = duration;
        }
    }
    blackOpen_ = false;
    blackAlarmed_ = false;
    if (state_ == WatchState::Black) {
        state_ = freezeOpen_ ? WatchState::Frozen : WatchState::Ok;
        stateSeconds_ = 0.0;
    }
}

void FrameWatch::closeFreeze(double now, WatchEnd end, bool stallCause) {
    if (!freezeOpen_) {
        return;
    }
    const double duration = std::max(0.0, now - unchangedSince_);
    report_.frozenSeconds += duration;
    report_.longestFreezeSeconds = std::max(report_.longestFreezeSeconds, duration);
    WatchEvent event;
    event.kind = WatchKind::Freeze;
    event.startSeconds = unchangedSince_;
    event.durationSeconds = duration;
    event.ended = end;
    event.stallCause = stallCause;
    event.alarmed = true;
    addEvent(event);
    if (end == WatchEnd::Recovered) {
        ++report_.recoveries;
        report_.recoverySecondsMax = std::max(report_.recoverySecondsMax, duration);
        report_.recoverySecondsTotal += duration;
        pendingRecovery_ = true;
        pendingRecoverySeconds_ = duration;
    }
    freezeOpen_ = false;
    freezeStall_ = false;
    if (state_ == WatchState::Frozen) {
        state_ = blackOpen_ && blackAlarmed_ ? WatchState::Black : WatchState::Ok;
        stateSeconds_ = 0.0;
    }
}

void FrameWatch::feed(double now, const ProbeFrame& frame, const WatchContext& context) {
    const ProbeStats stats = probeStats(frame, params_);
    const bool black = probeIsBlack(stats, params_);
    const bool intended = context.intendedBlack();
    const bool expectMotion = context.motionExpected && !context.paused && !intended && !black;
    const double gap = haveSample_ ? std::max(0.0, now - lastNow_) : 0.0;
    const double clockNow = context.clockSeconds;
    const bool haveClock = clockNow >= 0.0;
    if (haveClock && clockSince_ >= 0.0 && clockNow < clockSince_) {
        clockSince_ = clockNow;
    }

    ++report_.samples;
    if (report_.samples == 1) {
        report_.meanLumaMin = stats.meanLuma;
        report_.meanLumaMax = stats.meanLuma;
    } else {
        report_.meanLumaMin = std::min(report_.meanLumaMin, stats.meanLuma);
        report_.meanLumaMax = std::max(report_.meanLumaMax, stats.meanLuma);
    }
    report_.meanLumaSum += stats.meanLuma;
    if (black) {
        ++report_.blackSamples;
    }
    if (haveSample_ && black && intended) {
        report_.intendedBlackSeconds += gap;
    }

    if (haveSample_ && gap >= params_.stallSeconds) {
        ++report_.stalls;
        report_.longestStallSeconds = std::max(report_.longestStallSeconds, gap);
        WatchEvent event;
        event.kind = WatchKind::Stall;
        event.startSeconds = lastNow_;
        event.durationSeconds = gap;
        event.ended = WatchEnd::Recovered;
        event.stallCause = true;
        event.alarmed = false;
        addEvent(event);
    }

    if (wasIntended_ && !intended) {
        graceUntil_ = now + params_.graceSeconds;
    }
    wasIntended_ = intended;

    if (black && !intended) {
        if (now >= graceUntil_) {
            if (!blackOpen_) {
                blackOpen_ = true;
                blackStart_ = now;
                blackAlarmed_ = false;
            }
            if (!blackAlarmed_ && now - blackStart_ >= params_.blackSeconds) {
                blackAlarmed_ = true;
                ++report_.blackAlarms;
                state_ = WatchState::Black;
                pendingAlarm_ = true;
                pendingState_ = WatchState::Black;
            }
        }
    } else if (blackOpen_) {
        closeBlack(now, black ? WatchEnd::Explained : WatchEnd::Recovered);
    }

    if (!haveSample_) {
        previous_ = frame;
        unchangedSince_ = now;
        clockSince_ = haveClock ? clockNow : -1.0;
        maxGapInSpan_ = 0.0;
    } else {
        maxGapInSpan_ = std::max(maxGapInSpan_, gap);
        const bool changed = probeDifference(previous_, frame) > params_.freezeDifference;
        const auto longEnough = [&]() {
            const double span = now - unchangedSince_;
            if (span < params_.freezeSeconds) {
                return false;
            }
            if (maxGapInSpan_ >= params_.freezeSeconds || !haveClock || clockSince_ < 0.0) {
                return true;
            }
            return clockNow - clockSince_ >= params_.freezeSeconds * params_.freezeClockFraction;
        };
        if (!expectMotion) {
            if (freezeOpen_) {
                closeFreeze(now, WatchEnd::Explained, freezeStall_);
            }
            if (changed) {
                previous_ = frame;
            }
            unchangedSince_ = now;
            clockSince_ = haveClock ? clockNow : -1.0;
            maxGapInSpan_ = 0.0;
        } else if (changed) {
            if (longEnough() && !freezeOpen_) {
                freezeOpen_ = true;
                freezeStall_ = maxGapInSpan_ >= params_.stallSeconds;
                ++report_.freezeAlarms;
                state_ = WatchState::Frozen;
                pendingAlarm_ = true;
                pendingState_ = WatchState::Frozen;
            }
            if (freezeOpen_) {
                closeFreeze(now, WatchEnd::Recovered, freezeStall_);
            }
            previous_ = frame;
            unchangedSince_ = now;
            clockSince_ = haveClock ? clockNow : -1.0;
            maxGapInSpan_ = 0.0;
        } else {
            if (longEnough() && !freezeOpen_) {
                freezeOpen_ = true;
                freezeStall_ = maxGapInSpan_ >= params_.stallSeconds;
                ++report_.freezeAlarms;
                state_ = WatchState::Frozen;
                pendingAlarm_ = true;
                pendingState_ = WatchState::Frozen;
            }
        }
    }

    if (state_ == WatchState::Black) {
        stateSeconds_ = now - blackStart_;
    } else if (state_ == WatchState::Frozen) {
        stateSeconds_ = now - unchangedSince_;
    }
    haveSample_ = true;
    lastNow_ = now;
}

void FrameWatch::finish(double now) {
    if (blackOpen_ && blackAlarmed_) {
        closeBlack(now, WatchEnd::Open);
    }
    if (freezeOpen_) {
        closeFreeze(now, WatchEnd::Open, freezeStall_);
    }
}

void FrameWatch::rebase(double now) {
    if (blackOpen_) {
        closeBlack(now, WatchEnd::Explained);
    }
    if (freezeOpen_) {
        closeFreeze(now, WatchEnd::Explained, freezeStall_);
    }
    haveSample_ = false;
    graceUntil_ = now + params_.graceSeconds;
    unchangedSince_ = now;
    clockSince_ = -1.0;
    maxGapInSpan_ = 0.0;
    wasIntended_ = false;
}

bool FrameWatch::takeAlarm(WatchState& state) {
    if (!pendingAlarm_) {
        return false;
    }
    pendingAlarm_ = false;
    state = pendingState_;
    return true;
}

bool FrameWatch::takeRecovery(double& seconds) {
    if (!pendingRecovery_) {
        return false;
    }
    pendingRecovery_ = false;
    seconds = pendingRecoverySeconds_;
    return true;
}

nlohmann::json frameWatchJson(const WatchReport& report, const FrameWatchParams& params) {
    using json = nlohmann::json;
    json item;
    item["params"] = {{"blackLuma", params.blackLuma}, {"blackPeak", params.blackPeak}, {"blackSeconds", params.blackSeconds}, {"freezeDifference", params.freezeDifference}, {"freezeSeconds", params.freezeSeconds}, {"freezeClockFraction", params.freezeClockFraction}, {"stallSeconds", params.stallSeconds}, {"graceSeconds", params.graceSeconds}, {"intervalSeconds", params.intervalSeconds}};
    item["samples"] = report.samples;
    item["meanLuma"] = {{"min", report.meanLumaMin}, {"avg", report.samples > 0 ? report.meanLumaSum / static_cast<double>(report.samples) : 0.0}, {"max", report.meanLumaMax}};
    item["blackAlarms"] = report.blackAlarms;
    item["blackSeconds"] = report.blackSeconds;
    item["longestBlackSeconds"] = report.longestBlackSeconds;
    item["intendedBlackSeconds"] = report.intendedBlackSeconds;
    item["freezeAlarms"] = report.freezeAlarms;
    item["frozenSeconds"] = report.frozenSeconds;
    item["longestFreezeSeconds"] = report.longestFreezeSeconds;
    item["stalls"] = report.stalls;
    item["longestStallSeconds"] = report.longestStallSeconds;
    item["recoveries"] = report.recoveries;
    item["recoverySecondsMax"] = report.recoverySecondsMax;
    item["recoverySecondsAvg"] = report.recoveries > 0 ? report.recoverySecondsTotal / static_cast<double>(report.recoveries) : 0.0;
    json events = json::array();
    for (const WatchEvent& event : report.events) {
        json entry;
        entry["kind"] = watchKindName(event.kind);
        entry["startSeconds"] = event.startSeconds;
        entry["durationSeconds"] = event.durationSeconds;
        entry["ended"] = watchEndName(event.ended);
        entry["cause"] = event.stallCause ? "stall" : "picture";
        entry["alarmed"] = event.alarmed;
        events.push_back(entry);
    }
    item["events"] = events;
    item["ok"] = report.ok();
    return item;
}

}
