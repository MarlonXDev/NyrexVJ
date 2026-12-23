#pragma once

#include <array>
#include <cstdint>

namespace nvj {

constexpr int kSpectrumBins = 128;
constexpr int kWaveSamples = 128;
constexpr int kAudioInputMax = 8;
constexpr int kInputBandCount = 5;

struct AudioFeatures {
    bool active = false;
    float bass = 0.0f;
    float mid = 0.0f;
    float high = 0.0f;
    float level = 0.0f;
    float kick = 0.0f;
    float bpm = 0.0f;
    float bpmConfidence = 0.0f;
    bool beatNow = false;
    std::uint32_t beatCount = 0;
    float beatConfidence = 0.0f;
    float beatPhase = -1.0f;
    float onsetStrength = 0.0f;
    bool tracking = false;
    float beatTrust = 0.0f;
    double beatAge = 0.0;
    float snare = 0.0f;
    float hat = 0.0f;
    float buildUp = 0.0f;
    float breakdown = 0.0f;
    float drop = 0.0f;
    bool snareNow = false;
    bool hatNow = false;
    bool dropNow = false;
    bool breakdownNow = false;
    bool buildUpNow = false;
    float pitch = 0.0f;
    float note = 0.0f;
    float pitchClarity = 0.0f;
    std::array<float, kSpectrumBins> spectrum{};
    std::array<float, kWaveSamples> wave{};

    float band(int band) const;
};

struct AudioInputBands {
    std::array<bool, kAudioInputMax> active{};
    std::array<std::array<float, kInputBandCount>, kAudioInputMax> value{};

    float band(int input, int band) const;
};

AudioFeatures virtualAudio(double beat, double time);

}
