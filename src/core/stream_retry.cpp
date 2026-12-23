#include "core/stream_retry.hpp"

#include <algorithm>
#include <mutex>

namespace nvj {
namespace streamout {

namespace {

constexpr double kSlotSeconds = 0.25;

std::mutex rulesMutex;
RetryRules currentRules;

}

RetryRules retryRules() {
    std::lock_guard<std::mutex> lock(rulesMutex);
    return currentRules;
}

void setRetryRulesForTesting(const RetryRules& rules) {
    std::lock_guard<std::mutex> lock(rulesMutex);
    currentRules = rules;
}

RetryPlan::RetryPlan(const RetryRules& rules, bool judgeQuickLosses, bool liveBefore) : rules_(rules), judgeQuickLosses_(judgeQuickLosses), live_(liveBefore) {}

void RetryPlan::connected(double now) {
    connectedAt_ = now;
}

bool RetryPlan::sent(double now) {
    if (live_ || now - connectedAt_ < rules_.liveSeconds) {
        return false;
    }
    live_ = true;
    startOver();
    return true;
}

void RetryPlan::startOver() {
    refusedSince_ = -1.0;
    quickLosses_ = 0;
}

RetryPlan::Step RetryPlan::next(double now, bool refused) {
    ++attempt_;
    Step step;
    step.refused = refused;
    step.delay = rules_.pauses.delayFor(attempt_);
    if (refused && !live_) {
        const double left = refusedSince_ + rules_.refusalSeconds - now;
        step.giveUp = left <= 0.0;
        step.delay = std::clamp(step.delay, 0.0, std::max(left, 0.0));
    }
    return step;
}

RetryPlan::Step RetryPlan::failed(double now, bool refused) {
    if (!refused) {
        startOver();
    } else if (refusedSince_ < 0.0) {
        refusedSince_ = now;
    }
    return next(now, refused);
}

RetryPlan::Step RetryPlan::lost(double now, Loss loss) {
    const double held = now - connectedAt_;
    if (held >= rules_.stableSeconds) {
        attempt_ = 0;
    }
    if (held >= rules_.liveSeconds || loss == Loss::Stalled) {
        startOver();
    }
    if (loss == Loss::Closed && judgeQuickLosses_ && held < rules_.liveSeconds) {
        ++quickLosses_;
    }
    if (refusedSince_ < 0.0 && (loss == Loss::Refused || quickLosses_ > 0)) {
        refusedSince_ = now;
    }
    return next(now, loss == Loss::Refused || quickLosses_ >= rules_.quickLosses);
}

RateMeter::RateMeter(double windowSeconds) : window_(std::max(windowSeconds, kSlotSeconds)) {}

void RateMeter::reset() {
    slots_.clear();
    begun_ = -1.0;
}

void RateMeter::add(double now, std::uint64_t bytes) {
    if (begun_ < 0.0) {
        begun_ = now;
    }
    if (slots_.empty() || now - slots_.back().start >= kSlotSeconds) {
        slots_.push_back({now, 0});
    }
    slots_.back().bytes += bytes;
    while (!slots_.empty() && now - slots_.front().start > window_) {
        slots_.pop_front();
    }
}

double RateMeter::kilobitsPerSecond(double now) const {
    if (begun_ < 0.0) {
        return 0.0;
    }
    std::uint64_t bytes = 0;
    for (const Slot& slot : slots_) {
        if (now - slot.start <= window_) {
            bytes += slot.bytes;
        }
    }
    const double span = std::clamp(now - begun_, kSlotSeconds, window_);
    return static_cast<double>(bytes) * 8.0 / 1000.0 / span;
}

}
}
