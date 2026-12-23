#pragma once

#include "audio/band_power.hpp"

#include <array>
#include <cstddef>

namespace nvj {

struct SectionState {
    float buildUp = 0.0f;
    float breakdown = 0.0f;
    float drop = 0.0f;
    bool inBreakdown = false;
    bool lowsMissing = false;
    bool breakdownNow = false;
    bool buildUpNow = false;
    bool dropNow = false;
};

class SectionDetector {
public:
    void reset();
    void setSensitivity(float sensitivity);
    const SectionState& step(const BandPower& power, bool accent, double dt);
    const SectionState& state() const { return state_; }

private:
    struct Paces {
        double seconds = 0.0;
        double fast = 0.0;
        float drop = 1.0f;
        double enter = 0.0;
        double leave = 0.0;
        double slowRelease = 0.0;
    };

    static constexpr double kSlot = 0.1;
    static constexpr size_t kPeakSlots = 7;
    static constexpr size_t kRateSlots = 20;

    void setPaces(double dt);
    void closeSlot();
    void finishBreakdown();
    bool announced() const;
    double missingDecibels() const;
    void updateBuildUp(double level, double bright, double rate);

    SectionState state_;
    Paces paces_;
    double sensitivity_ = 0.5;
    BandPower slotSum_;
    int slotSteps_ = 0;
    int slotAccents_ = 0;
    double slotTime_ = 0.0;
    std::array<double, kPeakSlots> lowSlots_{};
    std::array<double, kPeakSlots> fullSlots_{};
    std::array<double, kPeakSlots> brightSlots_{};
    std::array<int, kRateSlots> accentSlots_{};
    size_t slot_ = 0;
    size_t slotsSeen_ = 0;
    double lowFast_ = 0.0;
    double lowReference_ = -120.0;
    double fullReference_ = -120.0;
    double solidTime_ = 0.0;
    double missingTime_ = 0.0;
    double breakdownTime_ = 0.0;
    double quietTime_ = 0.0;
    double returnTime_ = 0.0;
    double returnHeld_ = 0.0;
    double sinceReturn_ = 100.0;
    double brightBase_ = 0.0;
    double levelBase_ = 0.0;
    double rateBase_ = 0.0;
    double buildTarget_ = 0.0;
    bool buildAnnounced_ = false;
    bool baseKnown_ = false;
};

}
