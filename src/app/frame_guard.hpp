#pragma once

#include "core/frame_watch.hpp"
#include "core/stall_watchdog.hpp"
#include "render/engine.hpp"
#include "render/frame_probe.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <deque>
#include <utility>

namespace nvj {

WatchContext frameWatchContext(const Engine& engine);

class FrameGuard {
public:
    bool start(const FrameWatchParams& params, bool useWatchdog, StallWatchdog::Notice onStall);
    void stop();
    bool active() const { return active_; }
    void afterRender(const Engine& engine);
    void finish();
    void rebase();
    bool takeAlarm(WatchState& state) { return watch_.takeAlarm(state); }
    bool takeRecovery(double& seconds) { return watch_.takeRecovery(seconds); }

    double now() const;
    const FrameWatch& watch() const { return watch_; }
    const FrameProbe& probe() const { return probe_; }
    StallWatchdog& watchdog() { return watchdog_; }
    const std::string& error() const { return probe_.error(); }
    nlohmann::json json() const;

private:
    bool active_ = false;
    bool useWatchdog_ = false;
    FrameWatchParams params_;
    FrameWatch watch_;
    FrameProbe probe_;
    StallWatchdog watchdog_;
    std::chrono::steady_clock::time_point epoch_;
    double lastCapture_ = -1.0;
    std::deque<std::pair<double, WatchContext>> contexts_;
};

}
