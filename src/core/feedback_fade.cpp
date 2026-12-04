#include "core/feedback_fade.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

class Prng {
public:
    explicit Prng(std::uint32_t seed) : state_(seed != 0 ? seed : 0x9e3779b9u) {}

    double next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return static_cast<double>(state_ >> 8) / 16777216.0;
    }

private:
    std::uint32_t state_;
};

constexpr double kStutterSeconds = 0.09;
constexpr double kStutterEvery = 0.5;
constexpr double kStallSeconds = 0.25;
constexpr double kStallAt = 0.3;
constexpr double kEpsilon = 1e-12;

}

double FadeSchedule::total() const {
    double sum = 0.0;
    for (const double dt : frameSeconds) {
        sum += dt;
    }
    return sum;
}

double FadeSchedule::engineTotal() const {
    double sum = 0.0;
    for (const double dt : frameSeconds) {
        sum += fadeEngineStep(dt);
    }
    return sum;
}

double FadeSchedule::longestFrame() const {
    double longest = 0.0;
    for (const double dt : frameSeconds) {
        longest = std::max(longest, dt);
    }
    return longest;
}

const char* fadePacingName(FadePacing pacing) {
    switch (pacing) {
    case FadePacing::Steady: return "steady";
    case FadePacing::Jitter: return "jitter";
    case FadePacing::Burst: return "burst";
    case FadePacing::Drops: return "drops";
    case FadePacing::Stutter: return "stutter";
    case FadePacing::Stall: return "stall";
    }
    return "steady";
}

FadeSchedule makeFadeSchedule(FadePacing pacing, int fps, double seconds, std::uint32_t seed) {
    FadeSchedule schedule;
    if (!(seconds > 0.0) || !std::isfinite(seconds)) {
        return schedule;
    }
    const double period = 1.0 / static_cast<double>(std::clamp(fps, 1, 1000));
    Prng random(seed);
    double elapsed = 0.0;
    double nextHitch = kStutterEvery;
    bool stalled = false;
    size_t index = 0;
    while (seconds - elapsed > kEpsilon) {
        double dt = period;
        switch (pacing) {
        case FadePacing::Steady:
            break;
        case FadePacing::Jitter:
            dt = period * (1.0 + 0.5 * (2.0 * random.next() - 1.0));
            break;
        case FadePacing::Burst:
            dt = index % 2 == 0 ? period * 1.8 : period * 0.2;
            break;
        case FadePacing::Drops:
            dt = index % 17 == 16 ? std::min(period * 4.0, kStutterSeconds) : period;
            break;
        case FadePacing::Stutter:
            if (elapsed + kEpsilon >= nextHitch) {
                dt = kStutterSeconds;
                nextHitch += kStutterEvery;
            }
            break;
        case FadePacing::Stall:
            if (!stalled && elapsed + kEpsilon >= kStallAt) {
                dt = kStallSeconds;
                stalled = true;
            }
            break;
        }
        dt = std::min(dt, seconds - elapsed);
        schedule.frameSeconds.push_back(dt);
        elapsed += dt;
        ++index;
    }
    return schedule;
}

double fadeEngineStep(double frameSeconds) {
    if (!(frameSeconds > 0.0)) {
        return 0.0;
    }
    return std::min(frameSeconds, kFadeMaxStepSeconds);
}

double fadeRate(double frameSeconds) {
    const double rate = std::clamp(fadeEngineStep(frameSeconds) * kFadeReferenceFps, 0.0, kFadeMaxRate);
    return std::fabs(rate - 1.0) < kFadeSnapRate ? 1.0 : rate;
}

double fadeFactor(double base, double rate) {
    if (!(rate > 0.0)) {
        return 1.0;
    }
    if (rate == 1.0) {
        return base;
    }
    return base > 0.0 ? std::pow(base, rate) : 0.0;
}

double fadeRound(double level) {
    return std::clamp(std::floor(level + 0.5), 0.0, kFadeLevels);
}

double fadeStallLevel(double base, double rate) {
    const double factor = fadeFactor(base, rate);
    if (!(factor < 1.0)) {
        return kFadeLevels;
    }
    return std::clamp(std::floor(0.5 / (1.0 - factor)), 0.0, kFadeLevels);
}

double fadeByFrame(double level, double base, size_t frames, bool quantise) {
    for (size_t i = 0; i < frames; ++i) {
        level *= base;
        if (quantise) {
            level = fadeRound(level);
        }
    }
    return level;
}

double fadeByTime(double level, double base, const FadeSchedule& schedule, bool quantise) {
    for (const double dt : schedule.frameSeconds) {
        const double rate = fadeRate(dt);
        if (!(rate > 0.0)) {
            continue;
        }
        level *= fadeFactor(base, rate);
        if (quantise && rate >= kFadeStochasticBelowRate) {
            level = fadeRound(level);
        }
    }
    return level;
}

double fadeIdeal(double level, double base, double seconds) {
    if (!(seconds > 0.0) || !std::isfinite(seconds)) {
        return level;
    }
    if (!(base > 0.0)) {
        return 0.0;
    }
    return level * std::pow(base, seconds * kFadeReferenceFps);
}

}
