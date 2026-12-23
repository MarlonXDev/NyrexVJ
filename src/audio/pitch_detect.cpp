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
    const int step = std::max(1, sampleRate / 12000);
    const float rate = static_cast<float>(sampleRate) / static_cast<float>(step);
    thread_local std::vector<float> x;
    x.clear();
    x.reserve(count / static_cast<std::size_t>(step));
    double mean = 0.0;
    for (std::size_t i = 0; i + static_cast<std::size_t>(step) <= count; i += static_cast<std::size_t>(step)) {
        float value = 0.0f;
        for (int k = 0; k < step; ++k) {
            value += samples[i + static_cast<std::size_t>(k)];
        }
        value /= static_cast<float>(step);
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
    thread_local std::vector<double> squares;
    squares.assign(static_cast<std::size_t>(n) + 1, 0.0);
    for (int i = 0; i < n; ++i) {
        squares[static_cast<std::size_t>(i) + 1] = squares[static_cast<std::size_t>(i)] + static_cast<double>(x[static_cast<std::size_t>(i)]) * x[static_cast<std::size_t>(i)];
    }
    thread_local std::vector<float> nsdf;
    nsdf.assign(static_cast<std::size_t>(maxLag + 2), 0.0f);
    const float* data = x.data();
    for (int lag = minLag - 1; lag <= maxLag + 1; ++lag) {
        const int length = n - lag;
        const float* const shifted = data + lag;
        float lanes[8] = {};
        const int whole = length - length % 8;
        for (int i = 0; i < whole; i += 8) {
            for (int k = 0; k < 8; ++k) {
                lanes[k] += data[i + k] * shifted[i + k];
            }
        }
        float acf = 0.0f;
        for (int i = whole; i < length; ++i) {
            acf += data[i] * shifted[i];
        }
        for (float lane : lanes) {
            acf += lane;
        }
        const double m = squares[static_cast<std::size_t>(length)] + (squares[static_cast<std::size_t>(n)] - squares[static_cast<std::size_t>(lag)]);
        nsdf[static_cast<std::size_t>(lag)] = m > 0.0 ? static_cast<float>(2.0 * static_cast<double>(acf) / m) : 0.0f;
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
