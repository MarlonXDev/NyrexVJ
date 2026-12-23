#include "core/stream_retry.hpp"

#include <algorithm>

namespace nvj {
namespace streamout {

namespace {

constexpr double kSlotSeconds = 0.25;

}

RetryPlan::RetryPlan(const ReconnectPolicy& policy, bool judgeQuickLosses) : policy_(policy), judgeQuickLosses_(judgeQuickLosses) {}

void RetryPlan::connected(double now) {
    connectedAt_ = now;
    refusals_ = 0;
}

RetryPlan::Step RetryPlan::next(bool refused) {
    ++attempt_;
    refusals_ = refused ? refusals_ + 1 : 0;
    Step step;
    step.delay = policy_.delayFor(attempt_);
    step.giveUp = !proven_ && (refusals_ >= kRefusalLimit || quickLosses_ >= kQuickLossLimit);
    return step;
}

RetryPlan::Step RetryPlan::failed(bool refused) {
    return next(refused);
}

RetryPlan::Step RetryPlan::lost(double now, bool refused) {
    const double held = now - connectedAt_;
    if (held >= kStableSeconds) {
        proven_ = true;
        attempt_ = 0;
        quickLosses_ = 0;
    } else if (judgeQuickLosses_ && held < kQuickLossSeconds) {
        ++quickLosses_;
    }
    return next(refused);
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
