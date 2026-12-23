#pragma once

#include "audio/audio_features.hpp"
#include "audio/band_power.hpp"
#include "audio/beat_tracker.hpp"
#include "audio/drum_detector.hpp"
#include "audio/gap_filler.hpp"
#include "audio/power_spectrum.hpp"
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
    void setSmoothing(float smoothing);
    void setBeatSensitivity(float sensitivity) { sensitivity_ = sensitivity; }
    void setEventSensitivity(float sensitivity);
    void setAutoGain(bool on) { autoGainOn_ = on; }
    void setTempoRange(TempoRange range);
    void setBeatFold(BeatFold fold);
    void setActive(bool active) { features_.active = active; }
    void setImproved(bool improved);
    void setPitchWanted(bool wanted) { pitchWanted_ = wanted; }
    void setCrossovers(float low, float high);
    void setLatency(double seconds);
    bool improved() const { return improved_; }
    double lastOnsetTime() const { return lastOnsetAt_; }
    float autoGain() const { return autoGainOn_ ? autoGain_ : 1.0f; }
    bool settled() const;
    int hopSize() const { return static_cast<int>(hop_); }

    const AudioFeatures& features() const { return features_; }

private:
    static constexpr int kFftSize = static_cast<int>(PowerSpectrum::kSamples);
    static constexpr size_t kLag = 3;
    static constexpr size_t kMaxSteps = 72;

    struct Paces {
        double loudStart = 0.0;
        double loudUp = 0.0;
        double loudDown = 0.0;
        float gain = 0.0f;
        float snare = 0.0f;
        float hat = 0.0f;
        float kick = 0.0f;
        float agcUp = 0.0f;
        float agcDown = 0.0f;
        float attack = 0.0f;
        float release = 0.0f;
        float flux = 0.0f;
        float onsetPeak = 0.0f;
        float onsetStrength = 0.0f;
        float pitch = 0.0f;
        float forgetTempo = 0.0f;
    };

    struct BinPart {
        std::int16_t bin = 0;
        std::int16_t lower = 0;
        float share = 0.0f;
    };

    void step();
    void takeHop();
    void fillGaps(double dt);
    double hopSeconds() const { return static_cast<double>(hop_) / static_cast<double>(sampleRate_); }
    void updatePaces();
    void updateBandBins();
    void trackLoudness(double power, double dt);
    void trackSections(const BandPower& power, double dt);
    void trackPitch(float levelValue);
    void showWave();
    float recentRms() const;
    void updateTrust();
    void computeSpectrum();
    void detectBeat(float lowEnergy, bool emit);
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
    std::vector<float> pitchScratch_;
    bool pitchWanted_ = true;
    Paces paces_;
    std::vector<BinPart> narrowBins_;
    size_t highestBin_ = 0;
    size_t lowBins_ = 0;
    size_t midBins_ = 0;
    size_t kickBins_ = 0;
    size_t shownBins_ = 0;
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
