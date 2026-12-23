#include "audio/sound_delay.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nvj {

void SoundDelay::configure(int sampleRate, double seconds) {
    sampleRate = std::clamp(sampleRate, 8000, 384000);
    const double clean = std::isfinite(seconds) ? std::clamp(seconds, 0.0, kMaxSeconds) : 0.0;
    const size_t length = static_cast<size_t>(std::llround(clean * static_cast<double>(sampleRate)));
    if (length == length_ && sampleRate == sampleRate_) {
        return;
    }
    if (sampleRate != sampleRate_ || length_ == 0 || length == 0) {
        sampleRate_ = sampleRate;
        length_ = length;
        std::vector<float>(length * 2, 0.0f).swap(ring_);
        at_ = 0;
        return;
    }
    std::vector<float> next(length * 2, 0.0f);
    const size_t kept = std::min(length, length_);
    for (size_t i = 0; i < kept; ++i) {
        const size_t from = (at_ + length_ - kept + i) % length_;
        const size_t to = length - kept + i;
        next[2 * to] = ring_[2 * from];
        next[2 * to + 1] = ring_[2 * from + 1];
    }
    ring_ = std::move(next);
    length_ = length;
    at_ = 0;
}

void SoundDelay::reset() {
    std::fill(ring_.begin(), ring_.end(), 0.0f);
    at_ = 0;
}

double SoundDelay::seconds() const {
    return static_cast<double>(length_) / static_cast<double>(sampleRate_);
}

void SoundDelay::process(std::vector<float>& stereo) {
    if (length_ == 0) {
        return;
    }
    const size_t frames = stereo.size() / 2;
    for (size_t f = 0; f < frames; ++f) {
        std::swap(stereo[2 * f], ring_[2 * at_]);
        std::swap(stereo[2 * f + 1], ring_[2 * at_ + 1]);
        at_ = at_ + 1 == length_ ? 0 : at_ + 1;
    }
}

}
