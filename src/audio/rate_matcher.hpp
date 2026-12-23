#pragma once

#include "audio/clip_audio_dsp.hpp"
#include "audio/sinc_table.hpp"

#include <cstddef>
#include <vector>

namespace nvj {

struct RateMatcherStats {
    size_t pulledFrames = 0;
    size_t underrunFrames = 0;
    size_t droppedFrames = 0;
    double ratio = 1.0;
    double fillSeconds = 0.0;
};

class RateMatcher {
public:
    static constexpr double kTargetFillSeconds = 0.06;
    static constexpr double kMaxFillSeconds = 0.5;
    static constexpr double kLateSeconds = 0.25;

    void configure(int sourceRate, int targetRate, int channels = 1);
    void reset();
    void push(const float* samples, size_t frames);
    size_t pull(size_t frames, std::vector<float>& out);

    bool primed() const { return primed_; }
    int sourceRate() const { return sourceRate_; }
    int targetRate() const { return targetRate_; }
    int channels() const { return channels_; }
    const RateMatcherStats& stats() const { return stats_; }

private:
    double fillFrames() const;
    size_t storedFrames() const { return buffer_.size() / static_cast<size_t>(channels_) - head_; }
    void compact();

    int sourceRate_ = 48000;
    int targetRate_ = 48000;
    int channels_ = 1;
    SincTable table_;
    std::vector<float> buffer_;
    size_t head_ = 0;
    double position_ = 0.0;
    double correction_ = 0.0;
    bool primed_ = false;
    RateMatcherStats stats_;
};

void convertStereo(StreamResampler& resampler, const float* stereo, size_t frames, int sourceRate, int targetRate, std::vector<float>& out);

}
