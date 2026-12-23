#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace nvj {

class SincTable {
public:
    static constexpr int kTaps = 24;
    static constexpr int kPhases = 128;
    static constexpr int kBefore = kTaps / 2 - 1;
    static constexpr int kAfter = kTaps / 2;

    struct Weights {
        const float* near = nullptr;
        const float* far = nullptr;
        float share = 0.0f;
    };

    void design(double sourceRate, double targetRate);

    Weights weightsAt(double fraction) const {
        const double position = std::clamp(fraction, 0.0, 1.0) * kPhases;
        const int phase = std::min(static_cast<int>(position), kPhases - 1);
        const float* const near = table_.data() + phase * kTaps;
        return {near, near + kTaps, static_cast<float>(position - phase)};
    }

private:
    std::array<float, static_cast<size_t>((kPhases + 1) * kTaps)> table_{};
    double cutoff_ = 0.0;
};

}
