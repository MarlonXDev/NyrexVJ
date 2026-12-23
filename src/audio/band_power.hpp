#pragma once

#include <array>
#include <cstddef>

namespace nvj {

struct BandPower {
    double low = 0.0;
    double mid = 0.0;
    double high = 0.0;
    double full = 0.0;
};

class BandPowerMeter {
public:
    void configure(int sampleRate);
    void reset();
    BandPower measure(const float* mono, size_t count);

private:
    struct Biquad {
        double b0 = 1.0;
        double b1 = 0.0;
        double b2 = 0.0;
        double a1 = 0.0;
        double a2 = 0.0;
        double z1 = 0.0;
        double z2 = 0.0;

        double step(double x) {
            const double y = b0 * x + z1;
            z1 = b1 * x + z2 - a1 * y;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    class BiquadPair;

    static Biquad lowPass(double frequency, double q, double sampleRate);
    static Biquad highPass(double frequency, double q, double sampleRate);
    void measureOneByOne(const float* mono, size_t count, BandPower& sum);
    void measureInPairs(const float* mono, size_t count, BandPower& sum);

    std::array<Biquad, 2> low_{};
    std::array<Biquad, 4> mid_{};
    std::array<Biquad, 2> high_{};
};

}
