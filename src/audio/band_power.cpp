#include "audio/band_power.hpp"

#include "audio/lanes.hpp"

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

double heard(float sample) {
    return std::isfinite(sample) ? static_cast<double>(sample) + kDenormal : kDenormal;
}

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

class BandPowerMeter::BiquadPair {
public:
    BiquadPair(Biquad& first, Biquad& second)
        : first_(first), second_(second), b0_(Lanes2::of(first.b0, second.b0)), b1_(Lanes2::of(first.b1, second.b1)), b2_(Lanes2::of(first.b2, second.b2)), a1_(Lanes2::of(first.a1, second.a1)), a2_(Lanes2::of(first.a2, second.a2)), z1_(Lanes2::of(first.z1, second.z1)), z2_(Lanes2::of(first.z2, second.z2)) {}

    Lanes2 step(Lanes2 x) {
        const Lanes2 y = b0_ * x + z1_;
        z1_ = b1_ * x + z2_ - a1_ * y;
        z2_ = b2_ * x - a2_ * y;
        return y;
    }

    void keep() {
        first_.z1 = z1_.first();
        first_.z2 = z2_.first();
        second_.z1 = z1_.second();
        second_.z2 = z2_.second();
    }

private:
    Biquad& first_;
    Biquad& second_;
    Lanes2 b0_;
    Lanes2 b1_;
    Lanes2 b2_;
    Lanes2 a1_;
    Lanes2 a2_;
    Lanes2 z1_;
    Lanes2 z2_;
};

void BandPowerMeter::measureOneByOne(const float* mono, size_t count, BandPower& sum) {
    for (size_t i = 0; i < count; ++i) {
        const double x = heard(mono[i]);
        const double low = low_[1].step(low_[0].step(x));
        const double mid = mid_[3].step(mid_[2].step(mid_[1].step(mid_[0].step(x))));
        const double high = high_[1].step(high_[0].step(x));
        sum.low += low * low;
        sum.mid += mid * mid;
        sum.high += high * high;
        sum.full += x * x;
    }
}

void BandPowerMeter::measureInPairs(const float* mono, size_t count, BandPower& sum) {
    const double x0 = heard(mono[0]);
    const double x1 = heard(mono[1]);
    const double afterFirst0 = mid_[0].step(x0);
    const double afterFirst1 = mid_[0].step(x1);
    const double afterSecond0 = mid_[1].step(afterFirst0);
    double third = mid_[2].step(afterSecond0);
    double first = afterFirst1;

    BiquadPair edges(low_[0], high_[0]);
    BiquadPair edgesAgain(low_[1], high_[1]);
    BiquadPair front(mid_[0], mid_[1]);
    BiquadPair back(mid_[2], mid_[3]);
    Lanes2 outer = Lanes2::all(0.0);
    Lanes2 inner = Lanes2::of(0.0, x0 * x0 + x1 * x1);
    for (const double x : {x0, x1}) {
        const Lanes2 passed = edgesAgain.step(edges.step(Lanes2::all(x)));
        outer = outer + passed * passed;
    }
    for (size_t i = 2; i < count; ++i) {
        const double x = heard(mono[i]);
        const Lanes2 passed = edgesAgain.step(edges.step(Lanes2::all(x)));
        outer = outer + passed * passed;
        const Lanes2 early = front.step(Lanes2::of(x, first));
        const Lanes2 late = back.step(Lanes2::of(early.second(), third));
        first = early.first();
        third = late.first();
        const Lanes2 both = Lanes2::of(late.second(), x);
        inner = inner + both * both;
    }
    edges.keep();
    edgesAgain.keep();
    front.keep();
    back.keep();
    const double thirdLast = mid_[2].step(mid_[1].step(first));
    const double middle = mid_[3].step(third);
    const double last = mid_[3].step(thirdLast);
    sum.low = outer.first();
    sum.high = outer.second();
    sum.mid = inner.first() + middle * middle + last * last;
    sum.full = inner.second();
}

BandPower BandPowerMeter::measure(const float* mono, size_t count) {
    BandPower sum;
    if (count == 0) {
        return sum;
    }
    if (count < 4) {
        measureOneByOne(mono, count, sum);
    } else {
        measureInPairs(mono, count, sum);
    }
    const double scale = 1.0 / static_cast<double>(count);
    sum.low *= scale;
    sum.mid *= scale;
    sum.high *= scale;
    sum.full *= scale;
    return sum;
}

}
