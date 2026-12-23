#pragma once

#include "core/live_source.hpp"

#include <cstdint>
#include <deque>

namespace nvj {
namespace streamout {

struct RetryRules {
    ReconnectPolicy pauses;
    double stableSeconds = 20.0;
    double liveSeconds = 6.0;
    double refusalSeconds = 90.0;
    int quickLosses = 4;
};

RetryRules retryRules();
void setRetryRulesForTesting(const RetryRules& rules);

enum class Loss { Stalled, Closed, Refused };

class RetryPlan {
public:
    struct Step {
        bool refused = false;
        bool giveUp = false;
        double delay = 0.0;
    };

    explicit RetryPlan(const RetryRules& rules = RetryRules(), bool judgeQuickLosses = false, bool liveBefore = false);

    void connected(double now);
    bool sent(double now);
    Step failed(double now, bool refused);
    Step lost(double now, Loss loss);
    int attempt() const { return attempt_; }
    bool live() const { return live_; }

private:
    Step next(double now, bool refused);
    void startOver();

    RetryRules rules_;
    bool judgeQuickLosses_ = false;
    bool live_ = false;
    double connectedAt_ = 0.0;
    double refusedSince_ = -1.0;
    int attempt_ = 0;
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
