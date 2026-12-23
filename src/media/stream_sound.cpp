#include "media/stream_sound.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace nvj {

namespace {

float cleaned(float value) {
    return std::isfinite(value) ? std::clamp(value, -1.0f, 1.0f) : 0.0f;
}

}

ToneSource::ToneSource(double leftHertz, double rightHertz, float level) : leftHertz_(leftHertz), rightHertz_(rightHertz), level_(level) {}

size_t ToneSource::read(float* stereo, size_t frames, int sampleRate) {
    if (stereo == nullptr || sampleRate <= 0) {
        return 0;
    }
    const double leftStep = 2.0 * std::numbers::pi * leftHertz_ / static_cast<double>(sampleRate);
    const double rightStep = 2.0 * std::numbers::pi * rightHertz_ / static_cast<double>(sampleRate);
    for (size_t i = 0; i < frames; ++i) {
        stereo[i * 2] = level_ * static_cast<float>(std::sin(leftPhase_));
        stereo[i * 2 + 1] = level_ * static_cast<float>(std::sin(rightPhase_));
        leftPhase_ = std::fmod(leftPhase_ + leftStep, 2.0 * std::numbers::pi);
        rightPhase_ = std::fmod(rightPhase_ + rightStep, 2.0 * std::numbers::pi);
    }
    return frames;
}

void SoundPump::reset() {
    started_ = false;
    given_ = 0;
    silent_ = 0;
    peaks_ = StereoPeaks{};
}

const std::vector<float>& SoundPump::pull(StereoSource* source, double wallSeconds, int sampleRate) {
    buffer_.clear();
    if (sampleRate <= 0 || !std::isfinite(wallSeconds)) {
        return buffer_;
    }
    const std::int64_t due = std::llround(std::max(wallSeconds, 0.0) * static_cast<double>(sampleRate));
    const std::int64_t limit = static_cast<std::int64_t>(kMaxCatchUpSeconds * static_cast<double>(sampleRate));
    if (!started_ || due - given_ > limit || due < given_ - limit) {
        started_ = true;
        given_ = due;
        return buffer_;
    }
    const std::int64_t missing = due - given_;
    if (missing <= 0) {
        return buffer_;
    }
    given_ = due;
    const size_t frames = static_cast<size_t>(missing);
    buffer_.assign(frames * 2u, 0.0f);
    const size_t got = source != nullptr ? std::min(source->read(buffer_.data(), frames, sampleRate), frames) : 0;
    silent_ += static_cast<std::uint64_t>(frames - got);
    for (size_t i = 0; i < buffer_.size(); i += 2) {
        buffer_[i] = cleaned(buffer_[i]);
        buffer_[i + 1] = cleaned(buffer_[i + 1]);
        peaks_.left = std::max(peaks_.left, std::fabs(buffer_[i]));
        peaks_.right = std::max(peaks_.right, std::fabs(buffer_[i + 1]));
    }
    return buffer_;
}

StereoPeaks SoundPump::takePeaks() {
    const StereoPeaks peaks = peaks_;
    peaks_ = StereoPeaks{};
    return peaks;
}

}
