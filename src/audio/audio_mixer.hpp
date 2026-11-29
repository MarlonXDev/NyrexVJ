#pragma once

#include "audio/audio_analyzer.hpp"
#include "audio/audio_features.hpp"
#include "audio/audio_sink.hpp"
#include "audio/rate_matcher.hpp"

#include <array>
#include <vector>

namespace nvj {

class AudioMixer {
public:
    static constexpr int kRate = 48000;

    AudioMixer();

    void setInput(int input, bool inMix, float gain);
    void feed(int input, const float* mono, size_t count, int sampleRate);
    void setSink(AudioSink* sink) { sink_ = sink; }
    void update(double dt);
    void reset();

    bool active() const { return contributing_ > 0; }
    int contributing() const { return contributing_; }
    AudioAnalyzer& analyzer() { return analyzer_; }
    const AudioFeatures& features() const { return analyzer_.features(); }
    const RateMatcherStats& stats(int input) const { return slots_[static_cast<size_t>(input)].matcher.stats(); }

private:
    struct Slot {
        RateMatcher matcher;
        bool inMix = true;
        bool fed = false;
        float gain = 1.0f;
        double idle = 0.0;
    };

    std::array<Slot, kAudioInputMax> slots_;
    AudioAnalyzer analyzer_;
    AudioSink* sink_ = nullptr;
    std::vector<float> mix_;
    std::vector<float> piece_;
    double carry_ = 0.0;
    int contributing_ = 0;
    bool wasActive_ = false;
};

class AudioMixerTap final : public AudioSink {
public:
    AudioMixerTap() = default;
    AudioMixerTap(AudioMixer* mixer, int input) : mixer_(mixer), input_(input) {}

    void pushSamples(const float* samples, size_t count, int sampleRate) override {
        if (mixer_ != nullptr) {
            mixer_->feed(input_, samples, count, sampleRate);
        }
    }

private:
    AudioMixer* mixer_ = nullptr;
    int input_ = 0;
};

}
