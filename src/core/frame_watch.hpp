#pragma once

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr int kProbeColumns = 32;
constexpr int kProbeRows = 18;
constexpr size_t kProbeCells = static_cast<size_t>(kProbeColumns) * static_cast<size_t>(kProbeRows);

struct ProbeFrame {
    std::array<std::uint8_t, kProbeCells> luma{};
};

struct ProbeStats {
    double meanLuma = 0.0;
    double peakLuma = 0.0;
    double litFraction = 0.0;
    std::uint64_t hash = 0;
};

struct FrameWatchParams {
    double blackLuma = 2.0;
    double blackPeak = 12.0;
    double blackSeconds = 3.0;
    double freezeDifference = 0.02;
    double freezeSeconds = 5.0;
    double freezeClockFraction = 0.5;
    double stallSeconds = 1.0;
    double graceSeconds = 1.0;
    double intervalSeconds = 0.1;
};

struct WatchContext {
    bool blackout = false;
    bool masterDark = false;
    bool nothingShows = false;
    bool paused = false;
    bool motionExpected = true;
    double clockSeconds = -1.0;
    bool intendedBlack() const { return blackout || masterDark || nothingShows; }
};

enum class WatchKind { Black, Freeze, Stall };
enum class WatchEnd { Recovered, Explained, Open };

struct WatchEvent {
    WatchKind kind = WatchKind::Black;
    double startSeconds = 0.0;
    double durationSeconds = 0.0;
    WatchEnd ended = WatchEnd::Open;
    bool stallCause = false;
    bool alarmed = false;
};

struct WatchReport {
    long long samples = 0;
    long long blackSamples = 0;
    int blackAlarms = 0;
    double blackSeconds = 0.0;
    double longestBlackSeconds = 0.0;
    double intendedBlackSeconds = 0.0;
    int freezeAlarms = 0;
    double frozenSeconds = 0.0;
    double longestFreezeSeconds = 0.0;
    int stalls = 0;
    double longestStallSeconds = 0.0;
    int recoveries = 0;
    double recoverySecondsMax = 0.0;
    double recoverySecondsTotal = 0.0;
    double recoverySecondsAvg() const { return recoveries > 0 ? recoverySecondsTotal / static_cast<double>(recoveries) : 0.0; }
    double meanLumaMin = 0.0;
    double meanLumaMax = 0.0;
    double meanLumaSum = 0.0;
    std::vector<WatchEvent> events;
    bool ok() const { return blackAlarms == 0 && freezeAlarms == 0; }
};

enum class WatchState { Ok, Black, Frozen };

ProbeStats probeStats(const ProbeFrame& frame, const FrameWatchParams& params);
double probeDifference(const ProbeFrame& a, const ProbeFrame& b);
std::uint8_t probeLuma(std::uint8_t red, std::uint8_t green, std::uint8_t blue);
bool probeIsBlack(const ProbeStats& stats, const FrameWatchParams& params);
const char* watchKindName(WatchKind kind);
const char* watchEndName(WatchEnd end);
bool parseFrameWatchSpec(const std::string& text, FrameWatchParams& params, bool& enabled, bool& strict, std::string& error);

class FrameWatch {
public:
    explicit FrameWatch(const FrameWatchParams& params = FrameWatchParams());

    void feed(double now, const ProbeFrame& frame, const WatchContext& context);
    void finish(double now);
    void rebase(double now);

    const FrameWatchParams& params() const { return params_; }
    const WatchReport& report() const { return report_; }
    WatchState state() const { return state_; }
    double stateSeconds() const { return stateSeconds_; }
    int alarmsRaised() const { return report_.blackAlarms + report_.freezeAlarms; }
    bool takeAlarm(WatchState& state);
    bool takeRecovery(double& seconds);
    double lastSampleSeconds() const { return lastNow_; }

private:
    void closeBlack(double now, WatchEnd end);
    void closeFreeze(double now, WatchEnd end, bool stallCause);
    void addEvent(const WatchEvent& event);

    FrameWatchParams params_;
    WatchReport report_;
    WatchState state_ = WatchState::Ok;
    double stateSeconds_ = 0.0;

    bool haveSample_ = false;
    double lastNow_ = 0.0;
    ProbeFrame previous_;

    bool blackOpen_ = false;
    bool blackAlarmed_ = false;
    double blackStart_ = 0.0;

    bool freezeOpen_ = false;
    bool freezeAlarmed_ = false;
    bool freezeStall_ = false;
    double unchangedSince_ = 0.0;
    double clockSince_ = -1.0;
    double maxGapInSpan_ = 0.0;

    double graceUntil_ = -1.0;
    bool wasIntended_ = false;

    bool pendingAlarm_ = false;
    WatchState pendingState_ = WatchState::Ok;
    bool pendingRecovery_ = false;
    double pendingRecoverySeconds_ = 0.0;
};

nlohmann::json frameWatchJson(const WatchReport& report, const FrameWatchParams& params);

}
