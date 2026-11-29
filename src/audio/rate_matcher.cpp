#include "audio/rate_matcher.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

void RateMatcher::configure(int sourceRate, int targetRate) {
    sourceRate = std::clamp(sourceRate, 8000, 384000);
    targetRate = std::clamp(targetRate, 8000, 384000);
    if (sourceRate == sourceRate_ && targetRate == targetRate_) {
        return;
    }
    sourceRate_ = sourceRate;
    targetRate_ = targetRate;
    reset();
}

void RateMatcher::reset() {
    buffer_.clear();
    head_ = 0;
    position_ = 0.0;
    correction_ = 0.0;
    primed_ = false;
    stats_ = RateMatcherStats{};
    stats_.ratio = static_cast<double>(sourceRate_) / static_cast<double>(targetRate_);
}

double RateMatcher::fillSamples() const {
    return static_cast<double>(buffer_.size() - head_) - position_;
}

void RateMatcher::compact() {
    if (head_ > 4096 && head_ * 2 > buffer_.size()) {
        buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(head_));
        head_ = 0;
    }
}

void RateMatcher::push(const float* samples, size_t count) {
    if (samples == nullptr || count == 0) {
        return;
    }
    buffer_.insert(buffer_.end(), samples, samples + count);
    const size_t limit = static_cast<size_t>(static_cast<double>(sourceRate_) * kMaxFillSeconds);
    const size_t available = buffer_.size() - head_;
    if (available > limit) {
        const size_t drop = available - limit;
        head_ += drop;
        stats_.droppedFrames += drop;
    }
    compact();
}

void RateMatcher::pull(size_t frames, std::vector<float>& out) {
    out.assign(frames, 0.0f);
    if (frames == 0) {
        return;
    }
    const double nominal = static_cast<double>(sourceRate_) / static_cast<double>(targetRate_);
    const double target = static_cast<double>(sourceRate_) * kTargetFillSeconds;
    if (!primed_) {
        if (fillSamples() < target) {
            stats_.ratio = nominal;
            stats_.fillSeconds = fillSamples() / static_cast<double>(sourceRate_);
            return;
        }
        primed_ = true;
        correction_ = 0.0;
    }
    const double error = (fillSamples() - target) / target;
    const double wanted = std::clamp(error * 0.02, -0.02, 0.02);
    correction_ += (wanted - correction_) * 0.1;
    const double ratio = nominal * (1.0 + correction_);
    stats_.ratio = ratio;
    const size_t size = buffer_.size();
    for (size_t i = 0; i < frames; ++i) {
        const double whole = std::floor(position_);
        const size_t index = head_ + static_cast<size_t>(whole);
        if (index + 1 >= size) {
            stats_.underrunFrames += frames - i;
            primed_ = false;
            break;
        }
        const float fraction = static_cast<float>(position_ - whole);
        out[i] = buffer_[index] + (buffer_[index + 1] - buffer_[index]) * fraction;
        position_ += ratio;
    }
    const double consumed = std::floor(position_);
    head_ += static_cast<size_t>(consumed);
    position_ -= consumed;
    if (head_ > buffer_.size()) {
        head_ = buffer_.size();
        position_ = 0.0;
    }
    stats_.pulledFrames += frames;
    stats_.fillSeconds = fillSamples() / static_cast<double>(sourceRate_);
    compact();
}

}
