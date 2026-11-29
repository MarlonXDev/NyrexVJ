#pragma once

#include <algorithm>
#include <functional>
#include <utility>

namespace nvj::platform {

struct ModalLoopStats {
    long ticks = 0;
    double seconds = 0.0;
    double longestGap = 0.0;
};

class ModalLoopPump {
public:
    void setTick(std::function<void()> tick) { tick_ = std::move(tick); }
    bool inside() const { return depth_ > 0; }
    bool running() const { return running_; }
    const ModalLoopStats& stats() const { return stats_; }

    void enter(double now) {
        ++depth_;
        if (depth_ == 1) {
            stats_ = ModalLoopStats{};
            enteredAt_ = now;
            lastTick_ = now;
        }
    }

    bool leave(double now, ModalLoopStats& out) {
        if (depth_ == 0) {
            return false;
        }
        --depth_;
        if (depth_ > 0) {
            return false;
        }
        stats_.seconds = std::max(now - enteredAt_, 0.0);
        stats_.longestGap = std::max(stats_.longestGap, std::max(now - lastTick_, 0.0));
        out = stats_;
        return true;
    }

    bool pulse(double now, double minGap) {
        if (depth_ == 0 || running_ || !tick_) {
            return false;
        }
        const double gap = now - lastTick_;
        if (gap < minGap) {
            return false;
        }
        stats_.longestGap = std::max(stats_.longestGap, std::max(gap, 0.0));
        lastTick_ = now;
        running_ = true;
        const std::function<void()> tick = tick_;
        tick();
        running_ = false;
        ++stats_.ticks;
        return true;
    }

private:
    std::function<void()> tick_;
    int depth_ = 0;
    bool running_ = false;
    double enteredAt_ = 0.0;
    double lastTick_ = 0.0;
    ModalLoopStats stats_;
};

}
