#include "audio/band_power.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kFirstQ = 0.5412;
constexpr double kSecondQ = 1.3066;
constexpr double kLowEdge = 130.0;
constexpr double kMidLowEdge = 900.0;
constexpr double kMidHighEdge = 5000.0;
constexpr double kHighEdge = 7500.0;
constexpr double kDenormal = 1.0e-18;

}

BandPowerMeter::Biquad BandPowerMeter::lowPass(double frequency, double q, double sampleRate) {
    const double w = 2.0 * kPi * std::min(frequency, sampleRate * 0.45) / sampleRate;
    const double alpha = std::sin(w) / (2.0 * q);
    const double cosine = std::cos(w);
    const double a0 = 1.0 + alpha;
    Biquad f;
    f.b0 = (1.0 - cosine) * 0.5 / a0;
    f.b1 = (1.0 - cosine) / a0;
    f.b2 = f.b0;
    f.a1 = -2.0 * cosine / a0;
    f.a2 = (1.0 - alpha) / a0;
    return f;
}

BandPowerMeter::Biquad BandPowerMeter::highPass(double frequency, double q, double sampleRate) {
    const double w = 2.0 * kPi * std::min(frequency, sampleRate * 0.45) / sampleRate;
    const double alpha = std::sin(w) / (2.0 * q);
    const double cosine = std::cos(w);
    const double a0 = 1.0 + alpha;
    Biquad f;
    f.b0 = (1.0 + cosine) * 0.5 / a0;
    f.b1 = -(1.0 + cosine) / a0;
    f.b2 = f.b0;
    f.a1 = -2.0 * cosine / a0;
    f.a2 = (1.0 - alpha) / a0;
    return f;
}

void BandPowerMeter::configure(int sampleRate) {
    const double rate = static_cast<double>(std::max(sampleRate, 8000));
    low_ = {lowPass(kLowEdge, kFirstQ, rate), lowPass(kLowEdge, kSecondQ, rate)};
    mid_ = {highPass(kMidLowEdge, kFirstQ, rate), highPass(kMidLowEdge, kSecondQ, rate), lowPass(kMidHighEdge, kFirstQ, rate), lowPass(kMidHighEdge, kSecondQ, rate)};
    high_ = {highPass(kHighEdge, kFirstQ, rate), highPass(kHighEdge, kSecondQ, rate)};
}

void BandPowerMeter::reset() {
    for (Biquad& f : low_) {
        f.z1 = f.z2 = 0.0;
    }
    for (Biquad& f : mid_) {
        f.z1 = f.z2 = 0.0;
    }
    for (Biquad& f : high_) {
        f.z1 = f.z2 = 0.0;
    }
}

BandPower BandPowerMeter::measure(const float* mono, size_t count) {
    BandPower sum;
    if (count == 0) {
        return sum;
    }
    for (size_t i = 0; i < count; ++i) {
        const double x = std::isfinite(mono[i]) ? static_cast<double>(mono[i]) + kDenormal : kDenormal;
        const double low = low_[1].step(low_[0].step(x));
        const double mid = mid_[3].step(mid_[2].step(mid_[1].step(mid_[0].step(x))));
        const double high = high_[1].step(high_[0].step(x));
        sum.low += low * low;
        sum.mid += mid * mid;
        sum.high += high * high;
        sum.full += x * x;
    }
    const double scale = 1.0 / static_cast<double>(count);
    sum.low *= scale;
    sum.mid *= scale;
    sum.high *= scale;
    sum.full *= scale;
    return sum;
}

}
