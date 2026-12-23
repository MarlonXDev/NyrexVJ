#pragma once

#include <array>
#include <cstddef>

namespace nvj {

class SincTable {
public:
    static constexpr int kTaps = 24;
    static constexpr int kPhases = 128;
    static constexpr int kBefore = kTaps / 2 - 1;
    static constexpr int kAfter = kTaps / 2;

    void design(double sourceRate, double targetRate);
    void weights(double fraction, float* out) const;

private:
    std::array<float, static_cast<size_t>((kPhases + 1) * kTaps)> table_{};
    double cutoff_ = 0.0;
};

}
