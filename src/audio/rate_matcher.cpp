#include "audio/rate_matcher.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr size_t kBefore = static_cast<size_t>(SincTable::kBefore);
constexpr size_t kAfter = static_cast<size_t>(SincTable::kAfter);

void mixTaps(const float* first, size_t channels, const float* weights, float* out) {
    if (channels == 2) {
        float left = 0.0f;
        float right = 0.0f;
        for (int tap = 0; tap < SincTable::kTaps; ++tap) {
            left += first[2 * tap] * weights[tap];
            right += first[2 * tap + 1] * weights[tap];
        }
        out[0] = left;
        out[1] = right;
        return;
    }
    for (size_t c = 0; c < channels; ++c) {
        float sum = 0.0f;
        for (int tap = 0; tap < SincTable::kTaps; ++tap) {
            sum += first[static_cast<size_t>(tap) * channels + c] * weights[tap];
        }
        out[c] = sum;
    }
}

}

void RateMatcher::configure(int sourceRate, int targetRate, int channels) {
    sourceRate = std::clamp(sourceRate, 8000, 384000);
    targetRate = std::clamp(targetRate, 8000, 384000);
    channels = std::clamp(channels, 1, 2);
    if (sourceRate == sourceRate_ && targetRate == targetRate_ && channels == channels_) {
        return;
    }
    sourceRate_ = sourceRate;
    targetRate_ = targetRate;
    channels_ = channels;
    reset();
}

void RateMatcher::reset() {
    buffer_.assign(kBefore * static_cast<size_t>(channels_), 0.0f);
    head_ = kBefore;
    position_ = 0.0;
    correction_ = 0.0;
    primed_ = false;
    stats_ = RateMatcherStats{};
    stats_.ratio = static_cast<double>(sourceRate_) / static_cast<double>(targetRate_);
    table_.design(sourceRate_, targetRate_);
}

double RateMatcher::fillFrames() const {
    return buffer_.empty() ? 0.0 : static_cast<double>(storedFrames()) - position_;
}

void RateMatcher::compact() {
    const size_t channels = static_cast<size_t>(channels_);
    if (head_ > 4096 + kBefore && head_ * channels * 2 > buffer_.size()) {
        const size_t drop = head_ - kBefore;
        buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(drop * channels));
        head_ = kBefore;
    }
}

void RateMatcher::push(const float* samples, size_t frames) {
    if (samples == nullptr || frames == 0) {
        return;
    }
    if (buffer_.empty()) {
        reset();
    }
    buffer_.insert(buffer_.end(), samples, samples + frames * static_cast<size_t>(channels_));
    const size_t limit = static_cast<size_t>(static_cast<double>(sourceRate_) * kMaxFillSeconds);
    const size_t available = storedFrames();
    if (available > limit) {
        const size_t drop = available - limit;
        head_ += drop;
        stats_.droppedFrames += drop;
    }
    compact();
}

size_t RateMatcher::pull(size_t frames, std::vector<float>& out) {
    const size_t channels = static_cast<size_t>(channels_);
    out.assign(frames * channels, 0.0f);
    if (frames == 0) {
        return 0;
    }
    const double nominal = static_cast<double>(sourceRate_) / static_cast<double>(targetRate_);
    const double target = static_cast<double>(sourceRate_) * kTargetFillSeconds;
    if (!primed_) {
        if (fillFrames() < target) {
            stats_.ratio = nominal;
            stats_.fillSeconds = fillFrames() / static_cast<double>(sourceRate_);
            return 0;
        }
        primed_ = true;
        correction_ = 0.0;
    }
    const double left = fillFrames() - static_cast<double>(frames) * nominal;
    if (left > static_cast<double>(sourceRate_) * kLateSeconds) {
        const size_t late = static_cast<size_t>(left - target);
        head_ += late;
        stats_.droppedFrames += late;
        correction_ = 0.0;
    }
    const double error = (fillFrames() - target) / target;
    const double wanted = std::clamp(error * 0.02, -0.02, 0.02);
    correction_ += (wanted - correction_) * 0.1;
    const double ratio = nominal * (1.0 + correction_);
    stats_.ratio = ratio;
    const size_t size = buffer_.size() / channels;
    float weights[SincTable::kTaps];
    size_t made = 0;
    for (; made < frames; ++made) {
        const double whole = std::floor(position_);
        const size_t index = head_ + static_cast<size_t>(whole);
        if (index + kAfter >= size) {
            stats_.underrunFrames += frames - made;
            primed_ = false;
            break;
        }
        table_.weights(position_ - whole, weights);
        mixTaps(buffer_.data() + (index - kBefore) * channels, channels, weights, out.data() + made * channels);
        position_ += ratio;
    }
    const double consumed = std::floor(position_);
    head_ += static_cast<size_t>(consumed);
    position_ -= consumed;
    if (head_ > size) {
        head_ = size;
        position_ = 0.0;
    }
    stats_.pulledFrames += frames;
    stats_.fillSeconds = fillFrames() / static_cast<double>(sourceRate_);
    compact();
    return made;
}

void convertStereo(StreamResampler& resampler, const float* stereo, size_t frames, int sourceRate, int targetRate, std::vector<float>& out) {
    if (resampler.sourceRate() != sourceRate || resampler.targetRate() != targetRate) {
        resampler.configure(sourceRate, targetRate);
        resampler.reset();
    }
    resampler.push(stereo, frames);
    out.resize(resampler.available() * 2);
    out.resize(resampler.pull(out.data(), out.size() / 2) * 2);
}

}
