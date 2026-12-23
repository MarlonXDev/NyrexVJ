#include "audio/sinc_table.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kPassband = 0.94;

double kaiserTerm(double x) {
    double sum = 1.0;
    double term = 1.0;
    for (int k = 1; k < 24; ++k) {
        term *= (x * 0.5 / k) * (x * 0.5 / k);
        sum += term;
    }
    return sum;
}

}

void SincTable::design(double sourceRate, double targetRate) {
    const double cutoff = kPassband * std::min(1.0, targetRate / std::max(sourceRate, 1.0));
    if (cutoff == cutoff_) {
        return;
    }
    cutoff_ = cutoff;
    constexpr double kBeta = 7.0;
    const double half = kTaps * 0.5;
    for (int phase = 0; phase <= kPhases; ++phase) {
        const double fraction = static_cast<double>(phase) / kPhases;
        std::array<double, kTaps> row{};
        double sum = 0.0;
        for (int tap = 0; tap < kTaps; ++tap) {
            const double x = static_cast<double>(tap - kBefore) - fraction;
            const double angle = kPi * x * cutoff;
            const double sinc = std::fabs(x) < 1e-9 ? 1.0 : std::sin(angle) / angle;
            const double edge = std::clamp(x / half, -1.0, 1.0);
            const double window = kaiserTerm(kBeta * std::sqrt(1.0 - edge * edge)) / kaiserTerm(kBeta);
            row[static_cast<size_t>(tap)] = sinc * window;
            sum += row[static_cast<size_t>(tap)];
        }
        for (int tap = 0; tap < kTaps; ++tap) {
            table_[static_cast<size_t>(phase * kTaps + tap)] = static_cast<float>(row[static_cast<size_t>(tap)] / sum);
        }
    }
}

void SincTable::weights(double fraction, float* out) const {
    const double position = std::clamp(fraction, 0.0, 1.0) * kPhases;
    const int phase = std::min(static_cast<int>(position), kPhases - 1);
    const float blend = static_cast<float>(position - phase);
    const float* a = table_.data() + phase * kTaps;
    const float* b = a + kTaps;
    for (int tap = 0; tap < kTaps; ++tap) {
        out[tap] = a[tap] + (b[tap] - a[tap]) * blend;
    }
}

}
