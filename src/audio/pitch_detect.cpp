#include "audio/pitch_detect.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace nvj {

PitchResult detectPitch(const float* samples, std::size_t count, int sampleRate) {
    PitchResult result;
    if (samples == nullptr || count < 256 || sampleRate < 8000) {
        return result;
    }
    const int step = sampleRate > 32000 ? 2 : 1;
    const float rate = static_cast<float>(sampleRate) / static_cast<float>(step);
    std::vector<float> x;
    x.reserve(count / static_cast<std::size_t>(step));
    double mean = 0.0;
    for (std::size_t i = 0; i + static_cast<std::size_t>(step) <= count; i += static_cast<std::size_t>(step)) {
        float value = samples[i];
        if (step == 2) {
            value = 0.5f * (samples[i] + samples[i + 1]);
        }
        x.push_back(value);
        mean += value;
    }
    const int n = static_cast<int>(x.size());
    mean /= std::max(n, 1);
    double energy = 0.0;
    for (float& value : x) {
        value -= static_cast<float>(mean);
        energy += static_cast<double>(value) * value;
    }
    if (energy / std::max(n, 1) < 1e-6) {
        return result;
    }
    const int minLag = std::max(2, static_cast<int>(std::floor(rate / kPitchHighHz)));
    const int maxLag = std::min(n / 2, static_cast<int>(std::ceil(rate / kPitchLowHz)));
    if (maxLag <= minLag + 2) {
        return result;
    }
    std::vector<float> nsdf(static_cast<std::size_t>(maxLag + 2), 0.0f);
    for (int lag = minLag - 1; lag <= maxLag + 1; ++lag) {
        double acf = 0.0;
        double m = 0.0;
        for (int i = 0; i + lag < n; ++i) {
            acf += static_cast<double>(x[static_cast<std::size_t>(i)]) * x[static_cast<std::size_t>(i + lag)];
            m += static_cast<double>(x[static_cast<std::size_t>(i)]) * x[static_cast<std::size_t>(i)] + static_cast<double>(x[static_cast<std::size_t>(i + lag)]) * x[static_cast<std::size_t>(i + lag)];
        }
        nsdf[static_cast<std::size_t>(lag)] = m > 0.0 ? static_cast<float>(2.0 * acf / m) : 0.0f;
    }
    float best = 0.0f;
    for (int lag = minLag; lag <= maxLag; ++lag) {
        best = std::max(best, nsdf[static_cast<std::size_t>(lag)]);
    }
    if (best <= 0.3f) {
        return result;
    }
    const float threshold = best * 0.9f;
    int chosen = -1;
    for (int lag = minLag; lag <= maxLag; ++lag) {
        const float v = nsdf[static_cast<std::size_t>(lag)];
        if (v >= threshold && v >= nsdf[static_cast<std::size_t>(lag - 1)] && v >= nsdf[static_cast<std::size_t>(lag + 1)]) {
            chosen = lag;
            break;
        }
    }
    if (chosen < 0) {
        return result;
    }
    const float a = nsdf[static_cast<std::size_t>(chosen - 1)];
    const float b = nsdf[static_cast<std::size_t>(chosen)];
    const float c = nsdf[static_cast<std::size_t>(chosen + 1)];
    const float denominator = a - 2.0f * b + c;
    const float shift = std::fabs(denominator) > 1e-9f ? std::clamp(0.5f * (a - c) / denominator, -0.5f, 0.5f) : 0.0f;
    const float period = static_cast<float>(chosen) + shift;
    result.hz = rate / period;
    result.clarity = std::clamp(b, 0.0f, 1.0f);
    if (result.hz < kPitchLowHz * 0.97f || result.hz > kPitchHighHz * 1.03f) {
        result = PitchResult{};
    }
    return result;
}

float pitchPosition(float hz) {
    if (!(hz > 0.0f)) {
        return 0.0f;
    }
    return std::clamp(std::log2(hz / kPitchLowHz) / std::log2(kPitchHighHz / kPitchLowHz), 0.0f, 1.0f);
}

float noteInOctave(float hz) {
    if (!(hz > 0.0f)) {
        return 0.0f;
    }
    const float midi = 69.0f + 12.0f * std::log2(hz / 440.0f);
    const int rounded = static_cast<int>(std::lround(midi));
    const int note = ((rounded % 12) + 12) % 12;
    return static_cast<float>(note) / 11.0f;
}

}
