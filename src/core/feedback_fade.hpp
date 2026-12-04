#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nvj {

constexpr double kFadeReferenceFps = 60.0;
constexpr double kFadeMaxStepSeconds = 0.1;
constexpr double kFadeMaxRate = 6.0;
constexpr double kFadeSnapRate = 0.002;
constexpr double kFadeStochasticBelowRate = 0.999;
constexpr double kFadeLevels = 255.0;

constexpr double kFadeToleranceReal = 0.005;
constexpr double kFadeToleranceLevels = 4.0;

enum class FadePacing { Steady, Jitter, Burst, Drops, Stutter, Stall };

constexpr int kFadePacingCount = 6;

struct FadeSchedule {
    std::vector<double> frameSeconds;

    size_t frames() const { return frameSeconds.size(); }
    double total() const;
    double engineTotal() const;
    double longestFrame() const;
};

const char* fadePacingName(FadePacing pacing);
FadeSchedule makeFadeSchedule(FadePacing pacing, int fps, double seconds, std::uint32_t seed = 1);

double fadeEngineStep(double frameSeconds);
double fadeRate(double frameSeconds);
double fadeFactor(double base, double rate);
double fadeRound(double level);
double fadeStallLevel(double base, double rate);

double fadeByFrame(double level, double base, size_t frames, bool quantise);
double fadeByTime(double level, double base, const FadeSchedule& schedule, bool quantise);
double fadeIdeal(double level, double base, double seconds);

}
