#pragma once

#include "audio/clip_audio_types.hpp"

#include <cstddef>
#include <vector>

namespace nvj {

struct BiquadCoefficients {
    double b0 = 1.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double a1 = 0.0;
    double a2 = 0.0;
};

BiquadCoefficients lowShelf(double rate, double hz, double gainDb);
BiquadCoefficients highShelf(double rate, double hz, double gainDb);
BiquadCoefficients peaking(double rate, double hz, double q, double gainDb);
BiquadCoefficients lowPass(double rate, double hz, double q);
BiquadCoefficients highPass(double rate, double hz, double q);
double biquadMagnitudeDb(const BiquadCoefficients& c, double rate, double hz);

class Biquad {
public:
    void set(const BiquadCoefficients& coefficients);
    void reset();
    void process(float* stereo, size_t frames);

private:
    BiquadCoefficients c_;
    double z1_[2] = {0.0, 0.0};
    double z2_[2] = {0.0, 0.0};
};

class StripDsp {
public:
    static constexpr double kLowHz = 120.0;
    static constexpr double kMidHz = 1000.0;
    static constexpr double kHighHz = 8000.0;
    static constexpr double kMidQ = 0.9;
    static constexpr double kFilterQ = 0.7071;

    void prepare(int rate);
    void reset();
    void process(const AudioStrip& strip, bool audible, float* stereo, size_t frames);
    bool eqActive() const { return eqActive_; }
    bool filterActive() const { return filterActive_; }

private:
    void configure(const AudioStrip& strip);

    int rate_ = kClipAudioRate;
    AudioStrip applied_;
    bool configured_ = false;
    bool eqActive_ = false;
    bool filterActive_ = false;
    Biquad low_;
    Biquad mid_;
    Biquad high_;
    Biquad filter_;
    float gain_ = 0.0f;
    float gainRight_ = 1.0f;
    bool gainValid_ = false;
};

struct LimiterStats {
    unsigned long long overSamples = 0;
    unsigned long long limitedSamples = 0;
    unsigned long long clampedSamples = 0;
    float maxReductionDb = 0.0f;
    float peak = 0.0f;
};

class Limiter {
public:
    static constexpr int kLookahead = 96;

    void prepare(int rate);
    void reset();
    void setCeilingDb(float db);
    void process(float* stereo, size_t frames);
    const LimiterStats& stats() const { return stats_; }
    void clearStats() { stats_ = LimiterStats{}; }
    int latencyFrames() const { return kLookahead; }

private:
    float ceiling_ = 0.891f;
    float releaseCoefficient_ = 0.999f;
    float gain_ = 1.0f;
    size_t head_ = 0;
    float delay_[kLookahead][2] = {};
    float need_[kLookahead] = {};
    LimiterStats stats_;
};

class StreamResampler {
public:
    static constexpr int kHalfTaps = 24;
    static constexpr int kPhases = 256;

    void configure(int sourceRate, int targetRate);
    void reset(double startOffset = 0.0);
    size_t historyFrames() const;
    void push(const float* stereo, size_t frames);
    size_t available() const;
    size_t pull(float* stereo, size_t frames);
    int sourceRate() const { return sourceRate_; }
    int targetRate() const { return targetRate_; }

private:
    void buildTable();
    void compact();

    int sourceRate_ = kClipAudioRate;
    int targetRate_ = kClipAudioRate;
    double step_ = 1.0;
    double cutoff_ = 1.0;
    double position_ = 0.0;
    bool passthrough_ = true;
    std::vector<float> table_;
    std::vector<float> input_;
    size_t consumed_ = 0;
};

}
