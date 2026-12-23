#pragma once

#include "audio/audio_features.hpp"
#include "audio/band_power.hpp"
#include "audio/beat_tracker.hpp"
#include "audio/drum_detector.hpp"
#include "audio/gap_filler.hpp"
#include "audio/section_detector.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

namespace nvj {

class AudioAnalyzer {
public:
    AudioAnalyzer();

    void configure(int sampleRate);
    void setScale(int scale);
    int scale() const { return scale_; }
    void reset();
    void push(const float* mono, size_t count);
    void advance(double dt);

    void setGain(float gain) { gain_ = gain; }
    void setSmoothing(float smoothing) { smoothing_ = smoothing; }
    void setBeatSensitivity(float sensitivity) { sensitivity_ = sensitivity; }
    void setEventSensitivity(float sensitivity);
    void setAutoGain(bool on) { autoGainOn_ = on; }
    void setTempoRange(TempoRange range);
    void setBeatFold(BeatFold fold);
    void setActive(bool active) { features_.active = active; }
    void setImproved(bool improved);
    void setCrossovers(float low, float high);
    void setLatency(double seconds);
    bool improved() const { return improved_; }
    double lastOnsetTime() const { return lastOnsetAt_; }
    float autoGain() const { return autoGainOn_ ? autoGain_ : 1.0f; }
    bool settled() const;
    int hopSize() const { return static_cast<int>(hop_); }

    const AudioFeatures& features() const { return features_; }

private:
    static constexpr int kFftSize = 2048;
    static constexpr size_t kHalfFft = kFftSize / 2;
    static constexpr size_t kLag = 3;
    static constexpr size_t kMaxSteps = 72;

    void step();
    void takeHop();
    void fillGaps(double dt);
    void trackLoudness(double dt);
    void trackSections(double dt);
    void trackPitch(double dt, float levelValue);
    void updateTrust();
    void transform();
    void computeSpectrum();
    void detectBeat(double dt, float lowEnergy, bool emit);
    void estimateTempo();
    void detectOnsets(double dt, bool active);

    int sampleRate_ = 48000;
    int scale_ = 0;
    float gain_ = 1.0f;
    float smoothing_ = 0.5f;
    float sensitivity_ = 0.5f;
    std::vector<float> ring_;
    size_t writeIndex_ = 0;
    std::vector<float> pending_;
    size_t pendingHead_ = 0;
    size_t arrived_ = 0;
    size_t hop_ = 256;
    size_t silentRun_ = 0;
    std::uint64_t stepCount_ = 0;
    double wall_ = 0.0;
    double leadNow_ = 0.0;
    double leadBefore_ = 0.0;
    double leadFor_ = 0.0;
    bool leadKnown_ = false;
    GapFiller gaps_;
    std::vector<float> hopSamples_;
    float totalGain_ = 1.0f;
    bool autoGainOn_ = false;
    float autoGain_ = 1.0f;
    double loudness_ = 0.0;
    double heardFor_ = 0.0;
    BandPowerMeter powers_;
    DrumDetector drums_;
    SectionDetector sections_;
    std::vector<float> window_;
    std::vector<float> cosTable_;
    std::vector<float> sinTable_;
    std::vector<float> splitCos_;
    std::vector<float> splitSin_;
    std::vector<size_t> bitReverse_;
    std::vector<float> re_;
    std::vector<float> im_;
    std::vector<float> magnitude_;
    std::vector<float> pitchScratch_;
    std::array<float, kSpectrumBins> rawSpectrum_{};
    std::array<int, kSpectrumBins + 1> binEdges_{};
    std::array<float, kSpectrumBins> binFrequency_{};
    float agcPeak_ = 0.5f;
    std::array<float, kLag> lowPast_{};
    float fluxMean_ = 0.0f;
    float fluxDeviation_ = 0.0f;
    double clock_ = 0.0;
    double lastBeatTime_ = -10.0;
    double lastBeatAt_ = 0.0;
    std::deque<double> intervals_;
    float bpmSmoothed_ = 0.0f;
    TempoRange range_ = TempoRange::Auto;
    BeatFold fold_ = BeatFold::Off;
    float crossLow_ = 150.0f;
    float crossHigh_ = 2000.0f;
    bool improved_ = false;
    BeatTracker tracker_;
    std::array<std::array<float, kSpectrumBins>, kLag> rawPast_{};
    size_t rawAt_ = 0;
    float onsetOlder_ = 0.0f;
    float onsetPrevious_ = 0.0f;
    float onsetThresholdPrevious_ = 0.0f;
    double previousTime_ = 0.0;
    double humpStart_ = 0.0;
    bool inHump_ = false;
    float onsetMean_ = 0.0f;
    float onsetDeviation_ = 0.0f;
    float onsetPeak_ = 0.0f;
    double lastOnsetTime_ = -10.0;
    double lastOnsetAt_ = 0.0;
    AudioFeatures features_;
};

}
