#include "audio/section_detector.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kSilence = -58.0;
constexpr double kSolidNeeded = 4.0;
constexpr double kReferenceRise = 1.2;
constexpr double kReferenceFall = 60.0;
constexpr double kLongestBreakdown = 120.0;
constexpr double kBuildSeconds = 4.0;
constexpr double kReturnWindow = 1.1;
constexpr double kFastSeconds = 0.012;

double decibel(double power) {
    return 10.0 * std::log10(power + 1.0e-12);
}

template <size_t N>
double peakOf(const std::array<double, N>& slots) {
    return decibel(*std::max_element(slots.begin(), slots.end()));
}

}

void SectionDetector::reset() {
    const double sensitivity = sensitivity_;
    *this = SectionDetector{};
    sensitivity_ = sensitivity;
}

void SectionDetector::setSensitivity(float sensitivity) {
    sensitivity_ = std::clamp(static_cast<double>(sensitivity), 0.0, 1.0);
}

void SectionDetector::setPaces(double dt) {
    paces_.seconds = dt;
    paces_.fast = 1.0 - std::exp(-dt / kFastSeconds);
    paces_.drop = static_cast<float>(std::exp(-dt * 1.5));
    paces_.enter = 1.0 - std::exp(-dt / 0.3);
    paces_.leave = 1.0 - std::exp(-dt / 0.12);
    paces_.slowRelease = 1.0 - std::exp(-dt / 1.5);
}

const SectionState& SectionDetector::step(const BandPower& power, bool accent, double dt) {
    if (dt != paces_.seconds) {
        setPaces(dt);
    }
    state_.breakdownNow = false;
    state_.buildUpNow = false;
    state_.dropNow = false;
    slotSum_.low += power.low;
    slotSum_.mid += power.mid;
    slotSum_.high += power.high;
    slotSum_.full += power.full;
    slotSteps_ += 1;
    slotAccents_ += accent ? 1 : 0;
    slotTime_ += dt;
    lowFast_ += (power.low - lowFast_) * paces_.fast;
    if (state_.inBreakdown && announced() && decibel(lowFast_) > lowReference_ - missingDecibels() * 0.5) {
        finishBreakdown();
    }
    if (slotTime_ >= kSlot) {
        closeSlot();
    }
    state_.drop *= paces_.drop;
    if (state_.dropNow) {
        state_.drop = 1.0f;
    }
    const double breakdownTarget = state_.inBreakdown ? 1.0 : 0.0;
    state_.breakdown += static_cast<float>((breakdownTarget - state_.breakdown) * (state_.inBreakdown ? paces_.enter : paces_.leave));
    const double difference = buildTarget_ - static_cast<double>(state_.buildUp);
    if (difference > 0.0) {
        state_.buildUp += static_cast<float>(std::min(difference, dt / kBuildSeconds));
    } else {
        state_.buildUp += static_cast<float>(difference * (state_.inBreakdown || state_.lowsMissing ? paces_.slowRelease : paces_.leave));
    }
    state_.buildUp = std::clamp(state_.buildUp, 0.0f, 1.0f);
    if (state_.buildUp < 0.3f) {
        buildAnnounced_ = false;
    } else if (!buildAnnounced_ && state_.buildUp >= 0.5f) {
        buildAnnounced_ = true;
        state_.buildUpNow = true;
    }
    return state_;
}

void SectionDetector::closeSlot() {
    const double scale = 1.0 / static_cast<double>(std::max(slotSteps_, 1));
    const double length = slotTime_;
    const double lowNow = slotSum_.low * scale;
    lowSlots_[slot_ % kPeakSlots] = lowNow;
    fullSlots_[slot_ % kPeakSlots] = slotSum_.full * scale;
    brightSlots_[slot_ % kPeakSlots] = (slotSum_.mid + slotSum_.high) * scale;
    accentSlots_[slot_ % kRateSlots] = slotAccents_;
    ++slot_;
    ++slotsSeen_;
    slotSum_ = BandPower{};
    slotSteps_ = 0;
    slotAccents_ = 0;
    slotTime_ = 0.0;

    const double low = peakOf(lowSlots_);
    const double level = peakOf(fullSlots_);
    const double bright = peakOf(brightSlots_);
    int accents = 0;
    for (int count : accentSlots_) {
        accents += count;
    }
    const double rate = static_cast<double>(accents) / (static_cast<double>(kRateSlots) * kSlot);
    sinceReturn_ += length;

    quietTime_ = level < kSilence ? quietTime_ + length : 0.0;
    if (quietTime_ > 1.5) {
        state_.inBreakdown = false;
        state_.lowsMissing = false;
        missingTime_ = 0.0;
        breakdownTime_ = 0.0;
        solidTime_ = 0.0;
        buildTarget_ = 0.0;
        baseKnown_ = false;
        return;
    }
    if (slotsSeen_ < kPeakSlots) {
        return;
    }

    const double dropDb = missingDecibels();
    const double enterSeconds = 2.4 - 1.0 * sensitivity_;
    const bool missing = low < lowReference_ - dropDb;
    const bool hit = decibel(lowNow) > lowReference_ - dropDb * 0.5;

    if (!missing) {
        const double pace = low > lowReference_ ? kReferenceRise : kReferenceFall;
        lowReference_ += (low - lowReference_) * (lowReference_ < -110.0 ? 1.0 : 1.0 - std::exp(-length / pace));
    }
    const double levelPace = level > fullReference_ ? kReferenceRise : kReferenceFall;
    fullReference_ += (level - fullReference_) * (fullReference_ < -110.0 ? 1.0 : 1.0 - std::exp(-length / levelPace));

    if (!state_.inBreakdown) {
        solidTime_ = missing ? solidTime_ : std::min(solidTime_ + length, kSolidNeeded);
        missingTime_ = missing ? missingTime_ + length : 0.0;
        state_.lowsMissing = missing && solidTime_ >= kSolidNeeded;
        if (state_.lowsMissing && missingTime_ >= enterSeconds && level > fullReference_ - 40.0) {
            state_.inBreakdown = true;
            state_.breakdownNow = true;
            breakdownTime_ = missingTime_;
            returnTime_ = 0.0;
            returnHeld_ = 0.0;
        }
    } else {
        breakdownTime_ += length;
        if (hit) {
            if (sinceReturn_ > kReturnWindow) {
                returnTime_ = 0.0;
                returnHeld_ = 0.0;
                sinceReturn_ = 0.0;
            }
            returnHeld_ += length;
        }
        returnTime_ = sinceReturn_;
        const bool secondHit = hit && returnTime_ > 0.25 && returnTime_ <= kReturnWindow;
        const bool held = returnHeld_ >= 0.65;
        if (secondHit || held) {
            finishBreakdown();
        } else if (breakdownTime_ > kLongestBreakdown) {
            state_.inBreakdown = false;
            state_.lowsMissing = false;
            lowReference_ = low;
            solidTime_ = 0.0;
            missingTime_ = 0.0;
        }
    }
    updateBuildUp(level, bright, rate);
}

void SectionDetector::finishBreakdown() {
    state_.inBreakdown = false;
    state_.lowsMissing = false;
    state_.dropNow = breakdownTime_ >= 3.6 - 1.2 * sensitivity_;
    missingTime_ = 0.0;
    solidTime_ = kSolidNeeded * 0.5;
    buildTarget_ = 0.0;
    baseKnown_ = false;
    sinceReturn_ = 100.0;
    lowSlots_.fill(std::pow(10.0, lowReference_ / 10.0));
}

bool SectionDetector::announced() const {
    return state_.buildUp >= 0.55f - 0.2f * static_cast<float>(sensitivity_ - 0.5);
}

double SectionDetector::missingDecibels() const {
    return 18.0 - 10.0 * sensitivity_;
}

void SectionDetector::updateBuildUp(double level, double bright, double rate) {
    if (!state_.lowsMissing && !state_.inBreakdown) {
        buildTarget_ = 0.0;
        baseKnown_ = false;
        return;
    }
    const double since = std::max(missingTime_, breakdownTime_);
    if (since < 1.0) {
        return;
    }
    if (!baseKnown_) {
        baseKnown_ = true;
        brightBase_ = bright;
        levelBase_ = level;
        rateBase_ = rate;
    }
    brightBase_ = std::min(brightBase_, bright);
    levelBase_ = std::min(levelBase_, level);
    rateBase_ = std::min(rateBase_, rate);
    const double brighter = std::clamp((bright - brightBase_ - 2.0) / 12.0, 0.0, 1.0);
    const double busier = std::clamp((rate - rateBase_ - 1.0) / 6.0, 0.0, 1.0);
    const double louder = std::clamp((level - levelBase_ - 1.5) / 9.0, 0.0, 1.0);
    const double push = 0.85 + 0.3 * sensitivity_;
    buildTarget_ = std::clamp((0.55 * brighter + 0.4 * busier + 0.2 * louder) * push, 0.0, 1.0);
}

}
