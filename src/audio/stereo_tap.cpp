#include "audio/stereo_tap.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

void StereoTap::pushStereo(const float* stereo, size_t frames, int sampleRate) {
    if (stereo == nullptr || frames == 0 || sampleRate <= 0) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    sourceRate_ = sampleRate;
    matcher_.configure(sourceRate_, readRate_, 2);
    matcher_.push(stereo, frames);
    stats_.pushedFrames += frames;
    for (size_t f = 0; f < frames; ++f) {
        level_.left = std::max(level_.left, std::fabs(stereo[2 * f]));
        level_.right = std::max(level_.right, std::fabs(stereo[2 * f + 1]));
    }
}

size_t StereoTap::read(float* stereo, size_t frames, int sampleRate) {
    if (stereo == nullptr || frames == 0) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (sampleRate > 0) {
        readRate_ = sampleRate;
    }
    matcher_.configure(sourceRate_, readRate_, 2);
    const size_t real = matcher_.pull(frames, piece_);
    for (size_t i = 0; i < frames * 2; ++i) {
        stereo[i] = std::isfinite(piece_[i]) ? std::clamp(piece_[i], -1.0f, 1.0f) : 0.0f;
    }
    stats_.readFrames += frames;
    stats_.silentFrames += frames - real;
    return real;
}

void StereoTap::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    matcher_.reset();
    level_ = StereoTapLevel{};
    stats_ = StereoTapStats{};
}

StereoTapLevel StereoTap::takeLevel() {
    std::lock_guard<std::mutex> lock(mutex_);
    const StereoTapLevel level = level_;
    level_ = StereoTapLevel{};
    return level;
}

StereoTapStats StereoTap::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    StereoTapStats result = stats_;
    result.droppedFrames = matcher_.stats().droppedFrames;
    result.bufferedSeconds = matcher_.stats().fillSeconds;
    result.sourceRate = sourceRate_;
    return result;
}

}
