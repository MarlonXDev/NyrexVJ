#include "audio/sample_math.hpp"

#include "audio/lanes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace nvj {

namespace {

constexpr float kQuietest = 1e-7f;
constexpr float kDecibelsPerLog = 8.685889638f;
constexpr float kLogOfTwo = 0.6931471806f;
constexpr float kRootOfHalf = 0.7071067812f;
constexpr std::array<float, 9> kLogSeries = {7.0376836292e-2f, -1.1514610310e-1f, 1.1676998740e-1f, -1.2420140846e-1f, 1.4249322787e-1f, -1.6668057665e-1f, 2.0000714765e-1f, -2.4999993993e-1f, 3.3333331174e-1f};

Lanes4 naturalLog(Lanes4 value) {
    const PowerOfTwo parts = powerOfTwo(value);
    const Lanes4 one = Lanes4::all(1.0f);
    const Lanes4 small = keepWhereBelow(parts.fraction, Lanes4::all(kRootOfHalf), one);
    const Lanes4 x = parts.fraction + parts.fraction * small - one;
    const Lanes4 squared = x * x;
    Lanes4 series = Lanes4::all(kLogSeries[0]);
    for (std::size_t i = 1; i < kLogSeries.size(); ++i) {
        series = series * x + Lanes4::all(kLogSeries[i]);
    }
    return x + (series * x * squared - Lanes4::all(0.5f) * squared) + (parts.exponent - small) * Lanes4::all(kLogOfTwo);
}

Lanes4 levelOf(Lanes4 amplitude) {
    const Lanes4 decibels = naturalLog(amplitude + Lanes4::all(kQuietest)) * Lanes4::all(kDecibelsPerLog);
    return lower(higher((decibels + Lanes4::all(80.0f)) * Lanes4::all(1.0f / 70.0f), Lanes4::all(0.0f)), Lanes4::all(1.0f));
}

}

float cleanSamples(const float* raw, float* clean, std::size_t count) {
    const Lanes4 endless = Lanes4::all(std::numeric_limits<float>::infinity());
    const Lanes4 highest = Lanes4::all(kLoudestSample);
    const Lanes4 lowest = Lanes4::all(-kLoudestSample);
    Lanes4 loudest = Lanes4::all(0.0f);
    std::size_t i = 0;
    for (; i + 4 <= count; i += 4) {
        const Lanes4 sample = Lanes4::load(raw + i);
        const Lanes4 kept = lower(higher(keepWhereBelow(size(sample), endless, sample), lowest), highest);
        kept.store(clean + i);
        loudest = higher(loudest, size(kept));
    }
    float peak = highestOf(loudest);
    for (; i < count; ++i) {
        clean[i] = std::isfinite(raw[i]) ? std::clamp(raw[i], -kLoudestSample, kLoudestSample) : 0.0f;
        peak = std::max(peak, std::fabs(clean[i]));
    }
    return peak;
}

void scaleSamples(const float* from, float* to, std::size_t count, float gain) {
    const Lanes4 loud = Lanes4::all(gain);
    std::size_t i = 0;
    for (; i + 4 <= count; i += 4) {
        (Lanes4::load(from + i) * loud).store(to + i);
    }
    for (; i < count; ++i) {
        to[i] = from[i] * gain;
    }
}

void addSamples(const float* from, float* to, std::size_t count, float gain) {
    const Lanes4 loud = Lanes4::all(gain);
    std::size_t i = 0;
    for (; i + 4 <= count; i += 4) {
        (Lanes4::load(to + i) + Lanes4::load(from + i) * loud).store(to + i);
    }
    for (; i < count; ++i) {
        to[i] += from[i] * gain;
    }
}

float squareSum(const float* samples, std::size_t count) {
    std::array<Lanes4, 4> sums = {Lanes4::all(0.0f), Lanes4::all(0.0f), Lanes4::all(0.0f), Lanes4::all(0.0f)};
    std::size_t i = 0;
    for (; i + 16 <= count; i += 16) {
        for (std::size_t k = 0; k < sums.size(); ++k) {
            const Lanes4 value = Lanes4::load(samples + i + 4 * k);
            sums[k] = sums[k] + value * value;
        }
    }
    float sum = sumOf((sums[0] + sums[1]) + (sums[2] + sums[3]));
    for (; i < count; ++i) {
        sum += samples[i] * samples[i];
    }
    return sum;
}

void loudnessLevels(const float* amplitudes, float* levels, std::size_t count) {
    std::size_t i = 0;
    for (; i + 4 <= count; i += 4) {
        levelOf(Lanes4::load(amplitudes + i)).store(levels + i);
    }
    if (i < count) {
        std::array<float, 4> rest{};
        std::copy(amplitudes + i, amplitudes + count, rest.begin());
        levelOf(Lanes4::load(rest.data())).store(rest.data());
        std::copy_n(rest.begin(), count - i, levels + i);
    }
}

}
