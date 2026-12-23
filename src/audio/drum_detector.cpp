#include "audio/drum_detector.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kFloor = 1.0e-9;
constexpr double kPeakMemory = 6.0;
constexpr double kGatherSeconds = 0.011;
constexpr double kSnareGap = 0.055;
constexpr double kHatGap = 0.05;
constexpr double kKickClickLimit = 0.012;
constexpr double kHatBrightness = 8.0;
constexpr double kSnareBelowKick = 0.0016;
constexpr double kHatBelowKick = 0.0001;

}

void DrumDetector::reset() {
    const double sensitivity = sensitivity_;
    *this = DrumDetector{};
    sensitivity_ = sensitivity;
}

void DrumDetector::setSensitivity(float sensitivity) {
    sensitivity_ = std::clamp(static_cast<double>(sensitivity), 0.0, 1.0);
}

DrumDetector::Rise DrumDetector::riseOf(double now, const std::array<double, kHistory>& past) const {
    Rise rise;
    double sum = 0.0;
    for (size_t back = 3; back < kHistory; ++back) {
        sum += past[(at_ + kHistory - back) % kHistory];
    }
    rise.before = sum / static_cast<double>(kHistory - 3);
    rise.gain = std::max(0.0, now - rise.before);
    return rise;
}

DrumHits DrumDetector::step(const BandPower& power, double dt) {
    DrumHits hits;
    const Rise low = riseOf(power.low, low_);
    const Rise mid = riseOf(power.mid, mid_);
    const Rise high = riseOf(power.high, high_);
    low_[at_] = power.low;
    mid_[at_] = power.mid;
    high_[at_] = power.high;
    at_ = (at_ + 1) % kHistory;

    sinceSnare_ += dt;
    sinceHat_ += dt;
    sinceAccent_ += dt;
    if (dt != paceFor_) {
        paceFor_ = dt;
        forget_ = std::exp(-dt / kPeakMemory);
        settle_ = 1.0 - std::exp(-dt / 3.0);
    }
    lowPeak_ = std::max(lowPeak_ * forget_, low.gain);
    midPeak_ *= forget_;
    highPeak_ *= forget_;
    loudness_ += (power.full - loudness_) * settle_;

    const double jump = 2.0 + (1.0 - sensitivity_) * 4.0;
    const double share = 0.12 + (1.0 - sensitivity_) * 0.36;
    const double quiet = std::max(kFloor, loudness_ * 1.0e-5);
    const double quietMid = std::max(quiet, lowPeak_ * kSnareBelowKick);
    const double quietHigh = std::max(quiet, lowPeak_ * kHatBelowKick);
    const bool midJump = mid.gain > quietMid && power.mid > mid.before * jump && mid.gain > midPeak_ * share;
    const bool highJump = high.gain > quietHigh && power.high > high.before * jump && high.gain > highPeak_ * share;

    if (gathering_ == 0 && (midJump || highJump)) {
        gathering_ = std::max(1, static_cast<int>(std::lround(kGatherSeconds / dt)));
        bestLow_ = 0.0;
        bestMid_ = 0.0;
        bestHigh_ = 0.0;
    }
    if (gathering_ == 0) {
        return hits;
    }
    bestLow_ = std::max(bestLow_, low.gain);
    bestMid_ = std::max(bestMid_, mid.gain);
    bestHigh_ = std::max(bestHigh_, high.gain);
    if (--gathering_ > 0) {
        return hits;
    }
    const bool bright = bestHigh_ > bestMid_ * kHatBrightness;
    const bool snareLoud = bestMid_ > quietMid && bestMid_ > midPeak_ * share;
    const bool hatLoud = bestHigh_ > quietHigh && bestHigh_ > highPeak_ * share;
    const bool click = bestMid_ < bestLow_ * kKickClickLimit;
    if (snareLoud && !bright && !click && sinceSnare_ > kSnareGap) {
        midPeak_ = std::max(midPeak_, bestMid_);
        hits.snare = static_cast<float>(std::clamp(std::sqrt(bestMid_ / midPeak_), 0.3, 1.0));
        sinceSnare_ = 0.0;
    } else if (hatLoud && bright && sinceHat_ > kHatGap) {
        highPeak_ = std::max(highPeak_, bestHigh_);
        hits.hat = static_cast<float>(std::clamp(std::sqrt(bestHigh_ / highPeak_), 0.3, 1.0));
        sinceHat_ = 0.0;
    }
    if ((hits.snare > 0.0f || hits.hat > 0.0f) && sinceAccent_ > kHatGap) {
        hits.accent = true;
        sinceAccent_ = 0.0;
    }
    return hits;
}

}
