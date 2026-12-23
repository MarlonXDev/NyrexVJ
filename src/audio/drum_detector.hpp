#pragma once

#include "audio/band_power.hpp"

#include <array>
#include <cstddef>

namespace nvj {

struct DrumHits {
    float snare = 0.0f;
    float hat = 0.0f;
    bool accent = false;
};

class DrumDetector {
public:
    void reset();
    void setSensitivity(float sensitivity);
    DrumHits step(const BandPower& power, double dt);

private:
    static constexpr size_t kHistory = 12;

    struct Rise {
        double before = 0.0;
        double gain = 0.0;
    };

    Rise riseOf(double now, const std::array<double, kHistory>& past) const;

    std::array<double, kHistory> low_{};
    std::array<double, kHistory> mid_{};
    std::array<double, kHistory> high_{};
    size_t at_ = 0;
    double lowPeak_ = 0.0;
    double midPeak_ = 0.0;
    double highPeak_ = 0.0;
    double loudness_ = 0.0;
    double sinceSnare_ = 1.0;
    double sinceHat_ = 1.0;
    double sinceAccent_ = 1.0;
    int gathering_ = 0;
    double bestLow_ = 0.0;
    double bestMid_ = 0.0;
    double bestHigh_ = 0.0;
    double sensitivity_ = 0.5;
    double paceFor_ = 0.0;
    double forget_ = 1.0;
    double settle_ = 0.0;
};

}
