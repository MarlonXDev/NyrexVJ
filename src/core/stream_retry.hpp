#pragma once

#include "core/live_source.hpp"

#include <cstdint>
#include <deque>

namespace nvj {
namespace streamout {

constexpr double kStableSeconds = 20.0;
constexpr double kQuickLossSeconds = 6.0;
constexpr int kRefusalLimit = 3;
constexpr int kQuickLossLimit = 4;

class RetryPlan {
public:
    struct Step {
        bool giveUp = false;
        double delay = 0.0;
    };

    explicit RetryPlan(const ReconnectPolicy& policy = ReconnectPolicy(), bool judgeQuickLosses = false);

    void connected(double now);
    Step failed(bool refused);
    Step lost(double now, bool refused);
    int attempt() const { return attempt_; }
    bool proven() const { return proven_; }

private:
    Step next(bool refused);

    ReconnectPolicy policy_;
    bool judgeQuickLosses_ = false;
    bool proven_ = false;
    double connectedAt_ = 0.0;
    int attempt_ = 0;
    int refusals_ = 0;
    int quickLosses_ = 0;
};

class RateMeter {
public:
    explicit RateMeter(double windowSeconds = 3.0);

    void reset();
    void add(double now, std::uint64_t bytes);
    double kilobitsPerSecond(double now) const;

private:
    struct Slot {
        double start = 0.0;
        std::uint64_t bytes = 0;
    };

    double window_;
    double begun_ = -1.0;
    std::deque<Slot> slots_;
};

}
}
