#pragma once

#include <cstddef>

namespace nvj {

constexpr float kPitchLowHz = 55.0f;
constexpr float kPitchHighHz = 1760.0f;

struct PitchResult {
    float hz = 0.0f;
    float clarity = 0.0f;
};

PitchResult detectPitch(const float* samples, std::size_t count, int sampleRate);
float pitchPosition(float hz);
float noteInOctave(float hz);

}
