#pragma once

#include <cstddef>

namespace nvj {

constexpr float kLoudestSample = 8.0f;

float cleanSamples(const float* raw, float* clean, std::size_t count);
void scaleSamples(const float* from, float* to, std::size_t count, float gain);
void addSamples(const float* from, float* to, std::size_t count, float gain);
float squareSum(const float* samples, std::size_t count);
void loudnessLevels(const float* amplitudes, float* levels, std::size_t count);

}
