#pragma once

#include "audio/audio_sink.hpp"
#include "audio/rate_matcher.hpp"
#include "audio/stereo_source.hpp"

#include <cstddef>
#include <mutex>
#include <vector>

namespace nvj {

struct StereoTapLevel {
    float left = 0.0f;
    float right = 0.0f;
};

struct StereoTapStats {
    size_t pushedFrames = 0;
    size_t readFrames = 0;
    size_t silentFrames = 0;
    size_t droppedFrames = 0;
    double bufferedSeconds = 0.0;
    int sourceRate = 0;
};

class StereoTap final : public AudioSink, public StereoSource {
public:
    void pushStereo(const float* stereo, size_t frames, int sampleRate) override;
    size_t read(float* stereo, size_t frames, int sampleRate) override;
    void clear();

    StereoTapLevel takeLevel();
    StereoTapStats stats() const;

private:
    mutable std::mutex mutex_;
    RateMatcher matcher_;
    std::vector<float> piece_;
    int sourceRate_ = 48000;
    int readRate_ = 48000;
    StereoTapLevel level_;
    StereoTapStats stats_;
};

}
