#pragma once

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

    void configure(int sourceRate, int targetRate);
    void reset();
    void push(const float* samples, size_t count);
    void pull(size_t frames, std::vector<float>& out);

    bool primed() const { return primed_; }
    int sourceRate() const { return sourceRate_; }
    int targetRate() const { return targetRate_; }
    const RateMatcherStats& stats() const { return stats_; }

private:
    double fillSamples() const;
    void compact();

    int sourceRate_ = 48000;
    int targetRate_ = 48000;
    std::vector<float> buffer_;
    size_t head_ = 0;
    double position_ = 0.0;
    double correction_ = 0.0;
    bool primed_ = false;
    RateMatcherStats stats_;
};

}
