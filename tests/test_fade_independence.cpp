#include "check.hpp"

#include "core/feedback_fade.hpp"
#include "core/layer_fade.hpp"
#include "core/transform_smooth.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace nvj;

constexpr FadePacing kPatterns[] = {FadePacing::Steady, FadePacing::Jitter, FadePacing::Burst, FadePacing::Drops, FadePacing::Stutter, FadePacing::Stall};
constexpr int kRates[] = {30, 60, 120, 144};
constexpr double kBases[] = {0.985, 0.982, 0.9, 0.5};
constexpr double kSeconds[] = {0.25, 0.5, 1.0, 2.0, 3.0};

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

void testSchedules() {
    for (const FadePacing pacing : kPatterns) {
        for (const int fps : kRates) {
            for (const double seconds : kSeconds) {
                const FadeSchedule schedule = makeFadeSchedule(pacing, fps, seconds, 5);
                CHECK(!schedule.frameSeconds.empty());
                CHECK(std::fabs(schedule.total() - seconds) < 1e-9);
                bool positive = true;
                for (const double dt : schedule.frameSeconds) {
                    positive = positive && dt > 0.0 && std::isfinite(dt);
                }
                CHECK(positive);
                if (pacing == FadePacing::Stall) {
                    CHECK(schedule.longestFrame() <= 0.25 + 1e-12);
                    CHECK(seconds < 0.6 || std::fabs(schedule.longestFrame() - 0.25) < 1e-12);
                } else {
                    CHECK(schedule.longestFrame() <= kFadeMaxStepSeconds);
                    CHECK(std::fabs(schedule.engineTotal() - schedule.total()) < 1e-9);
                }
                if (pacing == FadePacing::Steady) {
                    CHECK(std::abs(static_cast<int>(schedule.frames()) - static_cast<int>(std::lround(seconds * fps))) <= 1);
                }
            }
        }
    }
    const FadeSchedule first = makeFadeSchedule(FadePacing::Jitter, 60, 1.0, 9);
    const FadeSchedule again = makeFadeSchedule(FadePacing::Jitter, 60, 1.0, 9);
    const FadeSchedule other = makeFadeSchedule(FadePacing::Jitter, 60, 1.0, 10);
    CHECK(first.frameSeconds == again.frameSeconds);
    CHECK(first.frameSeconds != other.frameSeconds);
    CHECK(makeFadeSchedule(FadePacing::Steady, 60, 0.0).frames() == 0);
    CHECK(makeFadeSchedule(FadePacing::Steady, 60, -1.0).frames() == 0);
    CHECK(makeFadeSchedule(FadePacing::Steady, 60, std::nan("")).frames() == 0);
    CHECK(makeFadeSchedule(FadePacing::Steady, 0, 0.1).frames() == 1);
    CHECK(makeFadeSchedule(FadePacing::Stutter, 30, 2.0).longestFrame() <= 0.09 + 1e-12);
    CHECK(makeFadeSchedule(FadePacing::Stall, 144, 1.0).engineTotal() < 1.0 - 0.1);
}

void testRate() {
    CHECK(fadeRate(1.0 / 60.0) == 1.0);
    CHECK(std::fabs(fadeRate(1.0 / 30.0) - 2.0) < 1e-12);
    CHECK(std::fabs(fadeRate(1.0 / 120.0) - 0.5) < 1e-12);
    CHECK(std::fabs(fadeRate(1.0 / 144.0) - 60.0 / 144.0) < 1e-12);
    CHECK(fadeRate(0.0) == 0.0);
    CHECK(fadeRate(-1.0) == 0.0);
    CHECK(fadeRate(std::nan("")) == 0.0);
    CHECK(fadeRate(0.1) == 6.0);
    CHECK(fadeRate(0.25) == 6.0);
    CHECK(fadeRate(HUGE_VAL) == 6.0);
    CHECK(fadeRate(1.0 / 60.0 * 1.001) == 1.0);
    CHECK(fadeRate(1.0 / 60.0 * 0.999) == 1.0);
    CHECK(fadeRate(1.0 / 60.0 * 1.003) > 1.0);
    CHECK(fadeRate(1.0 / 60.0 * 0.997) < 1.0);
    CHECK(fadeEngineStep(0.25) == kFadeMaxStepSeconds);
    CHECK(fadeEngineStep(0.05) == 0.05);
    CHECK(fadeFactor(0.985, 0.0) == 1.0);
    CHECK(fadeFactor(0.985, -1.0) == 1.0);
    CHECK(fadeFactor(0.985, 1.0) == 0.985);
    CHECK(fadeFactor(0.0, 2.0) == 0.0);
    CHECK(std::fabs(fadeFactor(0.985, 2.0) - 0.985 * 0.985) < 1e-12);
    CHECK(fadeRound(33.5) == 34.0 && fadeRound(33.49) == 33.0 && fadeRound(-3.0) == 0.0 && fadeRound(300.0) == 255.0);
    CHECK(fadeStallLevel(0.985, 1.0) == 33.0);
    CHECK(fadeStallLevel(0.985, 2.0) == 16.0);
    CHECK(fadeStallLevel(1.0, 1.0) == 255.0);
    CHECK(fadeIdeal(100.0, 0.985, 0.0) == 100.0);
    CHECK(fadeIdeal(100.0, 0.0, 1.0) == 0.0);
    CHECK(std::fabs(fadeIdeal(204.0, 0.985, 1.0) - 82.3766) < 1e-3);
}

void testRealFadeByTimeIsRateIndependent() {
    double worst = 0.0;
    int cases = 0;
    for (const double base : kBases) {
        for (const FadePacing pacing : kPatterns) {
            if (pacing == FadePacing::Stall) {
                continue;
            }
            for (const int fps : kRates) {
                for (const double seconds : kSeconds) {
                    for (const std::uint32_t seed : {1u, 2u, 3u}) {
                        const FadeSchedule schedule = makeFadeSchedule(pacing, fps, seconds, seed);
                        const double model = fadeByTime(255.0, base, schedule, false);
                        const double ideal = fadeIdeal(255.0, base, seconds);
                        const double error = std::fabs(model - ideal) / std::max(ideal, 1e-300);
                        worst = std::max(worst, error);
                        CHECK(error <= kFadeToleranceReal);
                        ++cases;
                    }
                }
            }
        }
    }
    std::printf("  real valued fade by time: %d cases, largest relative error %.3g (tolerance %.3g)\n", cases, worst, kFadeToleranceReal);
    CHECK(cases > 1000);
    CHECK(worst < kFadeToleranceReal / 5.0);
}

void testFrameBasedFadeDependsOnTheRate() {
    const double at30 = fadeByFrame(204.0, 0.985, 30, false);
    const double at60 = fadeByFrame(204.0, 0.985, 60, false);
    const double at144 = fadeByFrame(204.0, 0.985, 144, false);
    CHECK(at30 > at60 * 1.5);
    CHECK(at60 > at144 * 3.0);
    CHECK(std::fabs(at60 - fadeIdeal(204.0, 0.985, 1.0)) < 1e-9);

    CHECK(fadeByFrame(204.0, 0.985, 30, true) == 131.0);
    CHECK(fadeByFrame(204.0, 0.985, 60, true) == 85.0);
    CHECK(fadeByFrame(204.0, 0.985, 120, true) == 33.0);
    CHECK(fadeByFrame(204.0, 0.985, 144, true) == 33.0);
    CHECK(fadeByFrame(255.0, 0.982, 30, true) == 149.0);
    CHECK(fadeByFrame(255.0, 0.982, 60, true) == 85.0);
    CHECK(fadeByFrame(255.0, 0.982, 144, true) == 27.0);
}

void testQuantisedFadeByTime() {
    struct Row {
        double level;
        double base;
        int fps;
        double expected;
    };
    const Row rows[] = {
        {204.0, 0.985, 30, 81.0}, {204.0, 0.985, 60, 85.0},
        {255.0, 0.982, 30, 86.0}, {255.0, 0.982, 60, 85.0},
    };
    for (const Row& row : rows) {
        const FadeSchedule schedule = makeFadeSchedule(FadePacing::Steady, row.fps, 1.0);
        CHECK(fadeByTime(row.level, row.base, schedule, true) == row.expected);
    }
    for (const int fps : {120, 144}) {
        const FadeSchedule schedule = makeFadeSchedule(FadePacing::Steady, fps, 1.0);
        CHECK(std::fabs(fadeByTime(204.0, 0.985, schedule, true) - fadeIdeal(204.0, 0.985, 1.0)) < 1e-6);
        CHECK(std::fabs(fadeByTime(255.0, 0.982, schedule, true) - fadeIdeal(255.0, 0.982, 1.0)) < 1e-6);
    }

    double worst = 0.0;
    int cases = 0;
    for (const double base : {0.985, 0.982}) {
        const double start = base == 0.985 ? 204.0 : 255.0;
        for (const FadePacing pacing : kPatterns) {
            if (pacing == FadePacing::Stall) {
                continue;
            }
            for (const int fps : kRates) {
                for (const double seconds : {0.25, 0.5, 1.0}) {
                    for (const std::uint32_t seed : {1u, 2u, 3u}) {
                        const FadeSchedule schedule = makeFadeSchedule(pacing, fps, seconds, seed);
                        const double model = fadeByTime(start, base, schedule, true);
                        const double ideal = fadeIdeal(start, base, seconds);
                        worst = std::max(worst, std::fabs(model - ideal));
                        CHECK(std::fabs(model - ideal) <= kFadeToleranceLevels);
                        ++cases;
                    }
                }
            }
        }
    }
    std::printf("  8 bit fade by time above the stall level: %d cases, largest distance from the ideal %.2f levels (tolerance %.1f)\n", cases, worst, kFadeToleranceLevels);
    CHECK(worst <= kFadeToleranceLevels);
    CHECK(cases == 360);
}

void testTailBelowTheStallLevel() {
    const double at30 = fadeByTime(204.0, 0.985, makeFadeSchedule(FadePacing::Steady, 30, 8.0), true);
    const double at60 = fadeByTime(204.0, 0.985, makeFadeSchedule(FadePacing::Steady, 60, 8.0), true);
    const double at120 = fadeByTime(204.0, 0.985, makeFadeSchedule(FadePacing::Steady, 120, 8.0), true);
    const double at144 = fadeByTime(204.0, 0.985, makeFadeSchedule(FadePacing::Steady, 144, 8.0), true);
    CHECK(at30 == fadeStallLevel(0.985, 2.0));
    CHECK(at60 == fadeStallLevel(0.985, 1.0));
    const double ideal = fadeIdeal(204.0, 0.985, 8.0);
    CHECK(ideal < 0.2);
    CHECK(std::fabs(at120 - ideal) < 0.01 && std::fabs(at144 - ideal) < 0.01);
    CHECK(at30 < at60);
    std::printf("  8 bit tail after 8 s from 204: %.1f at 30, %.1f at 60, %.4f at 120, %.4f at 144 frames per second, ideal %.4f\n", at30, at60, at120, at144, ideal);
}

void testLongFramesAreClamped() {
    for (const int fps : {60, 120, 144}) {
        const FadeSchedule schedule = makeFadeSchedule(FadePacing::Stall, fps, 1.0);
        CHECK(std::fabs(schedule.total() - 1.0) < 1e-9);
        CHECK(std::fabs(schedule.engineTotal() - 0.85) < 1e-9);
        for (const double base : {0.985, 0.9}) {
            const double model = fadeByTime(255.0, base, schedule, false);
            const double clamped = fadeIdeal(255.0, base, schedule.engineTotal());
            const double ideal = fadeIdeal(255.0, base, 1.0);
            CHECK(std::fabs(model - clamped) / clamped <= kFadeToleranceReal);
            CHECK(model > ideal * 1.01);
        }
    }
}

void testShaderMirrorsTheModel() {
    const int trails = effectIndexByName("Trails");
    const int hue = effectIndexByName("Hue Feedback");
    CHECK(trails >= 0 && hue >= 0);
    for (const int index : {trails, hue}) {
        const std::string& source = effectFragmentSource(index, true);
        CHECK(contains(source, "float r = clamp(uDelta * 60.0, 0.0, 6.0);"));
        CHECK(contains(source, "abs(r - 1.0) < 0.002 ? 1.0 : r"));
        CHECK(contains(source, "(rate >= 0.999 || rate <= 0.0) ? c : fbRound(c)"));
        CHECK(contains(source, "float fbPower(float base, float rate)"));
        CHECK(contains(source, "return base > 0.0 ? pow(base, rate) : 0.0;"));
    }
    CHECK(kFadeMaxRate == 6.0 && kFadeSnapRate == 0.002 && kFadeStochasticBelowRate == 0.999 && kFadeReferenceFps == 60.0 && kFadeMaxStepSeconds == 0.1);
    CHECK(!contains(effectFragmentSource(trails, false), "float rate = fbRate();"));
    CHECK(!contains(effectFragmentSource(hue, false), "float rate = fbRate();"));
    CHECK(contains(effectFragmentSource(trails, true), "float rate = fbRate();"));
    CHECK(contains(effectFragmentSource(hue, true), "float rate = fbRate();"));
}

void testSmoothTransformByTime() {
    double worst = 0.0;
    for (const FadePacing pacing : kPatterns) {
        for (const int fps : kRates) {
            const FadeSchedule schedule = makeFadeSchedule(pacing, fps, 2.0, 4);
            SmoothTransformState state;
            Transform goal;
            goal.x = 0.0f;
            smoothTransformStep(state, goal, 0.5f, 0.0f, 1);
            goal.x = 0.5f;
            unsigned long long frame = 1;
            for (const double dt : schedule.frameSeconds) {
                ++frame;
                smoothTransformStep(state, goal, 0.5f, static_cast<float>(dt), frame);
            }
            const double expected = 0.5 * (1.0 - std::exp2(-2.0 / smoothHalfLife(0.5f)));
            worst = std::max(worst, std::fabs(static_cast<double>(state.value.x) - expected));
        }
    }
    std::printf("  smooth transform after 2 s: largest position difference over 24 rates and pacings %.2g\n", worst);
    CHECK(worst < 1e-4);
}

void testLayerFadeByTime() {
    for (const FadePacing pacing : kPatterns) {
        for (const int fps : kRates) {
            const FadeSchedule before = makeFadeSchedule(FadePacing::Steady, 60, 0.2);
            const FadeSchedule during = makeFadeSchedule(pacing, fps, 1.5, 6);
            LayerFade fade;
            double clock = 10.0;
            for (const double dt : before.frameSeconds) {
                clock += dt;
                const LayerFadeStep step = stepLayerFade(fade, 3, 0, 1.0f, 0, clock);
                CHECK(!step.blend && !step.swapToFrom);
            }
            double start = -1.0;
            double endedAt = -1.0;
            bool exact = true;
            bool first = true;
            for (const double dt : during.frameSeconds) {
                clock += dt;
                const LayerFadeStep step = stepLayerFade(fade, 4, 1, 1.0f, 0, clock);
                if (first) {
                    CHECK(step.swapToFrom);
                    start = clock;
                    first = false;
                }
                if (step.blend) {
                    exact = exact && std::fabs(static_cast<double>(step.progress) - (clock - start)) < 1e-6;
                } else if (endedAt < 0.0 && !first && clock > start) {
                    endedAt = clock - start;
                }
            }
            CHECK(exact);
            CHECK(endedAt >= 1.0 - 1e-9);
            CHECK(endedAt < 1.0 + during.longestFrame() + 1e-9);
            CHECK(!fade.running);
        }
    }
}

}

int main() {
    testSchedules();
    testRate();
    testRealFadeByTimeIsRateIndependent();
    testFrameBasedFadeDependsOnTheRate();
    testQuantisedFadeByTime();
    testTailBelowTheStallLevel();
    testLongFramesAreClamped();
    testShaderMirrorsTheModel();
    testSmoothTransformByTime();
    testLayerFadeByTime();
    return testing::finish();
}
