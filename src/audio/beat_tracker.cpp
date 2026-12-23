#include "audio/beat_tracker.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

constexpr double kTwoPi = 6.283185307179586;
constexpr double kPairLimit = 3.05;
constexpr double kMinPair = 0.25;
constexpr double kPairWeights[4] = {1.0, 0.8, 0.6, 0.5};
constexpr double kEnterLock = 0.4;
constexpr double kLeaveLock = 0.25;
constexpr double kSilenceHold = 1.5;
constexpr double kHoldGrace = 4.0;
constexpr double kOctaveBalance = 0.5;

double decayed(double age) {
    return std::exp2(-age / 3.0);
}

double wrapHalf(double value) {
    return value - std::floor(value + 0.5);
}

double rangeCentre(const TempoLimits& limits) {
    return std::sqrt(limits.low * limits.high);
}

}

TempoLimits tempoLimits(TempoRange range) {
    switch (range) {
    case TempoRange::Slow:
        return {60.0, 120.0};
    case TempoRange::Fast:
        return {102.0, 204.0};
    default:
        return {80.0, 200.0};
    }
}

const char* tempoRangeName(TempoRange range) {
    switch (range) {
    case TempoRange::Slow:
        return "slow";
    case TempoRange::Fast:
        return "fast";
    default:
        return "auto";
    }
}

TempoRange tempoRangeFromName(const char* name) {
    if (name != nullptr) {
        for (int i = 0; i < kTempoRangeCount; ++i) {
            if (std::strcmp(name, tempoRangeName(static_cast<TempoRange>(i))) == 0) {
                return static_cast<TempoRange>(i);
            }
        }
    }
    return TempoRange::Auto;
}

const char* beatFoldName(BeatFold fold) {
    switch (fold) {
    case BeatFold::Half:
        return "half";
    case BeatFold::Double:
        return "double";
    default:
        return "off";
    }
}

BeatFold beatFoldFromName(const char* name) {
    if (name != nullptr) {
        for (int i = 0; i < kBeatFoldCount; ++i) {
            if (std::strcmp(name, beatFoldName(static_cast<BeatFold>(i))) == 0) {
                return static_cast<BeatFold>(i);
            }
        }
    }
    return BeatFold::Off;
}

double beatFoldFactor(BeatFold fold) {
    return fold == BeatFold::Half ? 0.5 : (fold == BeatFold::Double ? 2.0 : 1.0);
}

void BeatTracker::reset() {
    onsets_.clear();
    histogram_.fill(0.0f);
    state_ = TrackerState{};
    bpm_ = 0.0;
    gridPhase_ = 0.0;
    gridBeat_ = 0.0;
    gridKnown_ = false;
    lastEvaluation_ = -10.0;
    lastAdvance_ = 0.0;
    lastFire_ = -10.0;
    lastActive_ = 0.0;
    previousFraction_ = -1.0;
    candidateBpm_ = 0.0;
    candidateCount_ = 0;
    totalWeight_ = 0.0;
    holdReleased_ = -100.0;
    hold_ = false;
    locked_ = false;
}

void BeatTracker::setRange(TempoRange range) {
    if (range == range_) {
        return;
    }
    range_ = range;
    preferenceKnown_ = false;
    const TempoLimits limits = tempoLimits(range);
    if (bpm_ > 0.0 && (bpm_ < limits.low || bpm_ > limits.high)) {
        bpm_ = 0.0;
        state_ = TrackerState{};
        candidateBpm_ = 0.0;
        candidateCount_ = 0;
        locked_ = false;
        gridKnown_ = false;
        previousFraction_ = -1.0;
    }
}

void BeatTracker::setHold(bool hold, double now) {
    if (hold == hold_) {
        return;
    }
    hold_ = hold;
    if (!hold) {
        holdReleased_ = now;
        onsets_.clear();
        candidateCount_ = 0;
    }
}

void BeatTracker::addOnset(double time, float strength) {
    if (hold_) {
        return;
    }
    if (!onsets_.empty() && time <= onsets_.back().time) {
        return;
    }
    onsets_.push_back({time, std::clamp(strength, 0.0f, 1.0f)});
    while (onsets_.size() > kMaxOnsets) {
        onsets_.pop_front();
    }
}

float BeatTracker::confidenceFor(double strength, double weight) const {
    const double shaped = std::clamp((strength - 0.3) / 0.7, 0.0, 1.0);
    const double evidence = std::clamp(weight / 2.5, 0.0, 1.0);
    return static_cast<float>(shaped * evidence);
}

BeatTracker::Alignment BeatTracker::align(double bpm, double now, double horizon) const {
    Alignment result;
    if (bpm <= 0.0) {
        return result;
    }
    const double period = 60.0 / bpm;
    double cosSum = 0.0;
    double sinSum = 0.0;
    double weightSum = 0.0;
    for (size_t i = 0; i < onsets_.size(); ++i) {
        if (now - onsets_[i].time > horizon) {
            continue;
        }
        const double squared = weights_[i] * weights_[i];
        const double angle = kTwoPi * (onsets_[i].time / period);
        cosSum += squared * std::cos(angle);
        sinSum += squared * std::sin(angle);
        weightSum += squared;
    }
    if (weightSum <= 1e-9) {
        return result;
    }
    result.strength = std::sqrt(cosSum * cosSum + sinSum * sinSum) / weightSum;
    double cycles = std::atan2(sinSum, cosSum) / kTwoPi;
    cycles -= std::floor(cycles);
    result.phase = cycles;
    return result;
}

double BeatTracker::chooseOctave(double bpm, double now) const {
    const TempoLimits limits = tempoLimits(range_);
    double slow = bpm;
    while (slow * 0.5 >= limits.low) {
        slow *= 0.5;
    }
    const double fast = slow * 2.0;
    if (fast > limits.high) {
        return slow;
    }
    const double slowFit = align(slow, now, kWindow).strength;
    const double fastFit = align(fast, now, kWindow).strength;
    return slowFit < kOctaveBalance && fastFit > slowFit * 1.2 ? fast : slow;
}

void BeatTracker::weighTempos() {
    const double favourite = range_ == TempoRange::Auto ? 125.0 : rangeCentre(tempoLimits(range_));
    for (int bin = 0; bin < kBins; ++bin) {
        const double octave = std::log2((kFirstBpm + bin * kBinStep) / favourite) / 0.7;
        preference_[static_cast<size_t>(bin)] = static_cast<float>(std::exp(-0.5 * octave * octave));
    }
    preferenceKnown_ = true;
}

void BeatTracker::evaluate(double now) {
    lastEvaluation_ = now;
    if (hold_) {
        return;
    }
    const bool grace = now - holdReleased_ < kHoldGrace;
    const TempoLimits limits = tempoLimits(range_);
    while (!onsets_.empty() && now - onsets_.front().time > kWindow) {
        onsets_.pop_front();
    }
    const size_t count = onsets_.size();
    totalWeight_ = 0.0;
    for (size_t i = 0; i < count; ++i) {
        weights_[i] = static_cast<double>(onsets_[i].strength) * decayed(now - onsets_[i].time);
        totalWeight_ += weights_[i];
    }
    if (count < 4 || totalWeight_ < 0.4) {
        if (grace && locked_) {
            state_.beatConfidence *= 0.9f;
            return;
        }
        state_.tempoConfidence *= 0.9f;
        state_.beatConfidence *= 0.9f;
        if (locked_ && state_.tempoConfidence < kLeaveLock) {
            locked_ = false;
        }
        return;
    }

    histogram_.fill(0.0f);
    for (size_t j = 1; j < count; ++j) {
        for (size_t i = j; i-- > 0;) {
            const double distance = onsets_[j].time - onsets_[i].time;
            if (distance > kPairLimit) {
                break;
            }
            if (distance < kMinPair) {
                continue;
            }
            const double pairWeight = weights_[i] * weights_[j];
            for (int k = 1; k <= 4; ++k) {
                const double period = distance / static_cast<double>(k);
                if (period < 60.0 / limits.high || period > 60.0 / limits.low) {
                    continue;
                }
                const double bpm = 60.0 / period;
                const double sigma = bpm * 0.012;
                const double centre = (bpm - kFirstBpm) / kBinStep;
                const int radius = static_cast<int>(std::ceil(2.5 * sigma / kBinStep));
                const int from = std::max(0, static_cast<int>(std::floor(centre)) - radius);
                const int to = std::min(kBins - 1, static_cast<int>(std::floor(centre)) + radius);
                const double offset = (kFirstBpm + from * kBinStep - bpm) / sigma;
                const double stride = kBinStep / sigma;
                const double bend = std::exp(-stride * stride);
                double ratio = std::exp(-stride * (offset + 0.5 * stride));
                double height = pairWeight * kPairWeights[k - 1] * std::exp(-0.5 * offset * offset);
                for (int bin = from; bin <= to; ++bin) {
                    histogram_[static_cast<size_t>(bin)] += static_cast<float>(height);
                    height *= ratio;
                    ratio *= bend;
                }
            }
        }
    }
    if (!preferenceKnown_) {
        weighTempos();
    }
    int best = -1;
    float bestValue = 0.0f;
    for (int bin = 0; bin < kBins; ++bin) {
        const float shaped = histogram_[static_cast<size_t>(bin)] * preference_[static_cast<size_t>(bin)];
        if (shaped > bestValue) {
            bestValue = shaped;
            best = bin;
        }
    }
    if (best < 0) {
        return;
    }
    double refinedSum = 0.0;
    double refinedWeight = 0.0;
    const double bestBpm = kFirstBpm + best * kBinStep;
    for (int bin = 0; bin < kBins; ++bin) {
        const double bpm = kFirstBpm + bin * kBinStep;
        if (std::fabs(bpm - bestBpm) <= bestBpm * 0.025) {
            refinedSum += histogram_[static_cast<size_t>(bin)] * bpm;
            refinedWeight += histogram_[static_cast<size_t>(bin)];
        }
    }
    const double candidate = chooseOctave(refinedWeight > 0.0 ? refinedSum / refinedWeight : bestBpm, now);
    const Alignment candidateAlign = align(candidate, now, kWindow);
    const float candidateConfidence = confidenceFor(candidateAlign.strength, totalWeight_);

    if (bpm_ <= 0.0) {
        if (candidateConfidence >= 0.35f) {
            if (candidateBpm_ > 0.0 && std::fabs(candidate - candidateBpm_) < candidateBpm_ * 0.04) {
                candidateCount_ += 1;
            } else {
                candidateCount_ = 1;
            }
            candidateBpm_ = candidate;
            if (candidateCount_ >= 2) {
                bpm_ = candidate;
                candidateCount_ = 0;
            }
        } else {
            candidateCount_ = 0;
        }
    } else {
        const Alignment currentAlign = align(bpm_, now, kWindow);
        const float currentConfidence = confidenceFor(currentAlign.strength, totalWeight_);
        if (std::fabs(candidate - bpm_) < bpm_ * 0.04) {
            bpm_ += (candidate - bpm_) * 0.35;
            candidateCount_ = 0;
        } else if ((candidateConfidence >= 0.35f && candidateConfidence > currentConfidence * 1.25f + 0.05f) || (currentConfidence < 0.2f && candidateConfidence >= 0.3f)) {
            if (candidateBpm_ > 0.0 && std::fabs(candidate - candidateBpm_) < candidateBpm_ * 0.04) {
                candidateCount_ += 1;
            } else {
                candidateCount_ = 1;
            }
            candidateBpm_ = candidate;
            if (candidateCount_ >= 3) {
                bpm_ = candidate;
                candidateCount_ = 0;
            }
        } else {
            candidateCount_ = 0;
        }
    }

    if (bpm_ <= 0.0) {
        state_.tempoConfidence = candidateConfidence;
        state_.beatConfidence = 0.0f;
        return;
    }
    const Alignment current = align(bpm_, now, kWindow);
    const double period = 60.0 / bpm_;
    const Alignment recent = align(bpm_, now, period * 4.5);
    gridPhase_ = current.phase;
    state_.bpm = static_cast<float>(bpm_ * beatFoldFactor(fold_));
    state_.hasTempo = true;
    state_.tempoConfidence = confidenceFor(current.strength, totalWeight_);
    double recentWeight = 0.0;
    for (const Onset& onset : onsets_) {
        if (now - onset.time <= period * 4.5) {
            recentWeight += static_cast<double>(onset.strength);
        }
    }
    const double shapedRecent = std::clamp((recent.strength - 0.3) / 0.7, 0.0, 1.0);
    state_.beatConfidence = static_cast<float>(shapedRecent * std::clamp(recentWeight / 1.2, 0.0, 1.0));
    if (!locked_ && state_.tempoConfidence >= kEnterLock) {
        locked_ = true;
    } else if (locked_ && !grace && state_.tempoConfidence < kLeaveLock) {
        locked_ = false;
    }
}

int BeatTracker::advance(double now, bool active) {
    if (active) {
        lastActive_ = now;
    }
    if (now - lastEvaluation_ >= 0.2) {
        evaluate(now);
    }
    const double previous = lastAdvance_;
    lastAdvance_ = now;
    const bool silent = now - lastActive_ > kSilenceHold;
    state_.locked = locked_ && bpm_ > 0.0 && !silent;
    if (!state_.locked) {
        state_.phase = -1.0f;
        previousFraction_ = -1.0;
        gridKnown_ = false;
        return 0;
    }
    const double factor = beatFoldFactor(fold_);
    const double period = 60.0 / bpm_;
    const double position = (now + latency_) / period - gridPhase_;
    if (!gridKnown_) {
        gridKnown_ = true;
        gridBeat_ = position - std::floor(position);
    } else {
        gridBeat_ += (now - previous) / period;
        gridBeat_ += wrapHalf(position - gridBeat_);
        if (gridBeat_ > 1.0e6) {
            gridBeat_ -= 2.0 * std::floor(gridBeat_ * 0.5);
        }
    }
    const double folded = gridBeat_ * factor;
    const double fraction = folded - std::floor(folded);
    const double foldedPeriod = period / factor;
    state_.phase = static_cast<float>(std::min(fraction, 0.999999));
    int fired = 0;
    if (previousFraction_ >= 0.0 && now > previous) {
        const double forward = fraction - previousFraction_ + (fraction < previousFraction_ ? 1.0 : 0.0);
        if (fraction < previousFraction_ && forward <= 0.5 && now - lastFire_ > foldedPeriod * 0.6) {
            fired = 1;
            lastFire_ = now - fraction * foldedPeriod;
        }
    }
    previousFraction_ = fraction;
    return fired;
}

}
