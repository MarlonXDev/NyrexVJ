#include "audio/pitch_detect.hpp"

#include "audio/lanes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace nvj {

namespace {

constexpr int kTogether = 4;

class LagSum {
public:
    void add(Lanes4 low, Lanes4 high, const float* shifted) {
        low_ = low_ + low * Lanes4::load(shifted);
        high_ = high_ + high * Lanes4::load(shifted + 4);
    }

    float with(float rest) const {
        float lanes[8];
        low_.store(lanes);
        high_.store(lanes + 4);
        for (const float lane : lanes) {
            rest += lane;
        }
        return rest;
    }

private:
    Lanes4 low_ = Lanes4::all(0.0f);
    Lanes4 high_ = Lanes4::all(0.0f);
};

template <int Count>
void correlate(const float* data, int size, int lag, float* out) {
    std::array<LagSum, Count> sums;
    const auto addAt = [&](int i, int first, int last) {
        const Lanes4 low = Lanes4::load(data + i);
        const Lanes4 high = Lanes4::load(data + i + 4);
        for (int k = first; k < last; ++k) {
            sums[static_cast<std::size_t>(k)].add(low, high, data + lag + k + i);
        }
    };
    const int shared = (size - lag - Count + 1) / 8 * 8;
    for (int i = 0; i < shared; i += 8) {
        addAt(i, 0, Count);
    }
    for (int k = 0; k < Count; ++k) {
        const int length = size - lag - k;
        const int whole = length / 8 * 8;
        for (int i = shared; i < whole; i += 8) {
            addAt(i, k, k + 1);
        }
        float rest = 0.0f;
        for (int i = whole; i < length; ++i) {
            rest += data[i] * data[lag + k + i];
        }
        out[k] = sums[static_cast<std::size_t>(k)].with(rest);
    }
}

}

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
    int lag = minLag - 1;
    for (; lag + kTogether <= maxLag + 2; lag += kTogether) {
        correlate<kTogether>(x.data(), n, lag, nsdf.data() + lag);
    }
    for (; lag <= maxLag + 1; ++lag) {
        correlate<1>(x.data(), n, lag, nsdf.data() + lag);
    }
    for (lag = minLag - 1; lag <= maxLag + 1; ++lag) {
        const std::size_t at = static_cast<std::size_t>(lag);
        const double m = squares[static_cast<std::size_t>(n - lag)] + (squares[static_cast<std::size_t>(n)] - squares[at]);
        nsdf[at] = m > 0.0 ? static_cast<float>(2.0 * static_cast<double>(nsdf[at]) / m) : 0.0f;
    }
    float best = 0.0f;
    for (lag = minLag; lag <= maxLag; ++lag) {
        best = std::max(best, nsdf[static_cast<std::size_t>(lag)]);
    }
    if (best <= 0.3f) {
        return result;
    }
    const float threshold = best * 0.9f;
    int chosen = -1;
    for (lag = minLag; lag <= maxLag; ++lag) {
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
