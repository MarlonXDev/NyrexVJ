#include "check.hpp"
#include "core/composition.hpp"
#include "core/frame_stats.hpp"
#include "core/growth_check.hpp"
#include "core/soak_plan.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace {

struct Lcg {
    uint64_t state = 12345;

    double next() {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<double>(state >> 11) / static_cast<double>(1ull << 53);
    }
};

std::vector<double> series(size_t count, double start, double slope, double noise, uint64_t seed) {
    Lcg random;
    random.state = seed;
    std::vector<double> values;
    for (size_t i = 0; i < count; ++i) {
        values.push_back(start + slope * static_cast<double>(i) + (random.next() - 0.5) * 2.0 * noise);
    }
    return values;
}

void testMedian() {
    CHECK(nvj::medianOf({}) == 0.0);
    CHECK(nvj::medianOf({4.0}) == 4.0);
    CHECK(nvj::medianOf({3.0, 1.0, 2.0}) == 2.0);
    CHECK(nvj::medianOf({4.0, 1.0, 3.0, 2.0}) == 2.5);
    CHECK(nvj::medianOf({1.0, 1000.0, 2.0, 3.0, 2.0}) == 2.0);
}

void testTooFewSamples() {
    const nvj::GrowthLimits limits{10.0, 0.05};
    CHECK(!nvj::assessGrowth({}, 0.25, limits).enough);
    CHECK(!nvj::assessGrowth(series(5, 100.0, 50.0, 0.0, 1), 0.0, limits).enough);
    CHECK(!nvj::assessGrowth(series(5, 100.0, 50.0, 0.0, 1), 0.0, limits).leak);
    CHECK(!nvj::assessGrowth(series(7, 100.0, 50.0, 0.0, 1), 0.5, limits).enough);
    CHECK(nvj::assessGrowth(series(6, 100.0, 0.0, 0.0, 1), 0.0, limits).enough);
}

void testFlat() {
    const nvj::GrowthLimits limits{16.0, 0.10};
    const nvj::GrowthResult exact = nvj::assessGrowth(series(40, 500.0, 0.0, 0.0, 2), 0.25, limits);
    CHECK(exact.enough && !exact.leak && exact.growth == 0.0);
    for (uint64_t seed = 1; seed <= 200; ++seed) {
        const nvj::GrowthResult noisy = nvj::assessGrowth(series(60, 500.0, 0.0, 8.0, seed), 0.25, limits);
        CHECK(noisy.enough);
        CHECK(!noisy.leak);
    }
}

void testSteadyLeak() {
    const nvj::GrowthLimits limits{16.0, 0.10};
    for (uint64_t seed = 1; seed <= 100; ++seed) {
        const nvj::GrowthResult leak = nvj::assessGrowth(series(60, 500.0, 5.0, 8.0, seed), 0.25, limits);
        CHECK(leak.leak);
        CHECK(leak.growth > leak.limit);
    }
}

void testWarmupIsIgnored() {
    const nvj::GrowthLimits limits{16.0, 0.10};
    std::vector<double> values;
    for (int i = 0; i < 15; ++i) {
        values.push_back(100.0 + 40.0 * i);
    }
    for (int i = 0; i < 45; ++i) {
        values.push_back(700.0);
    }
    CHECK(!nvj::assessGrowth(values, 0.25, limits).leak);
    CHECK(nvj::assessGrowth(values, 0.0, limits).leak);
}

void testLateStep() {
    const nvj::GrowthLimits limits{16.0, 0.10};
    std::vector<double> values(40, 500.0);
    for (int i = 0; i < 20; ++i) {
        values.push_back(700.0);
    }
    CHECK(nvj::assessGrowth(values, 0.25, limits).leak);
}

void testSingleSpikeIsNotALeak() {
    const nvj::GrowthLimits limits{16.0, 0.10};
    std::vector<double> values(60, 500.0);
    values[58] = 5000.0;
    values[59] = 5000.0;
    CHECK(!nvj::assessGrowth(values, 0.25, limits).leak);
    values[30] = 90000.0;
    CHECK(!nvj::assessGrowth(values, 0.25, limits).leak);
}

void testShrinkingIsNotALeak() {
    const nvj::GrowthLimits limits{16.0, 0.10};
    CHECK(!nvj::assessGrowth(series(60, 900.0, -4.0, 2.0, 5), 0.25, limits).leak);
}

void testLimits() {
    const std::vector<double> values = series(60, 100.0, 0.2, 0.0, 7);
    const nvj::GrowthResult strict = nvj::assessGrowth(values, 0.0, nvj::GrowthLimits{1.0, 0.0});
    CHECK(strict.leak);
    const nvj::GrowthResult absolute = nvj::assessGrowth(values, 0.0, nvj::GrowthLimits{50.0, 0.0});
    CHECK(!absolute.leak);
    CHECK(std::fabs(absolute.limit - 50.0) < 1e-9);
    const nvj::GrowthResult relative = nvj::assessGrowth(values, 0.0, nvj::GrowthLimits{0.0, 0.5});
    CHECK(!relative.leak);
    CHECK(relative.limit > 50.0);
    const nvj::GrowthResult zeroStart = nvj::assessGrowth(series(30, 0.0, 1.0, 0.0, 9), 0.0, nvj::GrowthLimits{0.0, 0.5});
    CHECK(zeroStart.leak);
}

void testBadWarmupValues() {
    const nvj::GrowthLimits limits{16.0, 0.10};
    const std::vector<double> values = series(60, 500.0, 0.0, 0.0, 3);
    CHECK(nvj::assessGrowth(values, -1.0, limits).enough);
    CHECK(nvj::assessGrowth(values, 5.0, limits).enough);
    CHECK(!nvj::assessGrowth(values, 5.0, limits).leak);
    CHECK(!nvj::assessGrowth(series(50, 500.0, 0.0, 0.0, 3), 5.0, limits).enough);
    CHECK(nvj::assessGrowth(values, std::nan(""), limits).enough);
}

void testSpecParsing() {
    nvj::SoakPlan plan;
    std::string error;
    CHECK(nvj::parseSoakSpec("60", plan, error));
    CHECK(plan.seconds == 60.0 && plan.fps == 60);
    CHECK(nvj::parseSoakSpec("3600,30", plan, error));
    CHECK(plan.seconds == 3600.0 && plan.fps == 30);
    CHECK(std::fabs(plan.sampleSeconds - 60.0) < 1e-9);
    CHECK(nvj::parseSoakSpec("5", plan, error));
    CHECK(std::fabs(plan.sampleSeconds - 0.5) < 1e-9);
    for (const char* good : {"60,30", "60,60", "60,90", "60,120", "60,144"}) {
        CHECK(nvj::parseSoakSpec(good, plan, error));
    }
    CHECK(plan.fps == 144);
    CHECK(nvj::parseSoakSpec("86400,30", plan, error));
    CHECK(nvj::parseSoakSpec("90.5,60", plan, error));
    CHECK(plan.seconds == 90.5 && plan.fps == 60);

    for (const char* bad : {"", ",", "abc", "4", "4.9", "86401", "-60", "60,", "60,abc", "60,23", "60,24", "60,45", "60,0", "60,-60", "60,145", "60,360", "60,361", "60,59.5", "60,30,1", "nan", "inf", "1e999", " 60", "60 ", "0x3C", "6 0", "60\n"}) {
        error.clear();
        CHECK(!nvj::parseSoakSpec(bad, plan, error));
        CHECK(!error.empty());
        CHECK(plan.seconds == 60.0 && plan.fps == 60);
    }
}

void testScenarioSpec() {
    nvj::SoakPlan plan;
    std::string error;
    CHECK(nvj::parseSoakSpec("60,60", plan, error));
    CHECK(plan.scenario == nvj::SoakScenario::Looks && plan.resolution == -1);
    CHECK(plan.lookEvery == 20 && plan.deckEvery == 7 && plan.qualityEvery == 11);
    CHECK(!nvj::soakScenarioIsMatrixCell(plan.scenario));

    CHECK(nvj::parseSoakSpec("60,60,looks", plan, error));
    CHECK(plan.scenario == nvj::SoakScenario::Looks && plan.resolution == -1 && plan.lookEvery == 20);

    struct Good {
        const char* text;
        nvj::SoakScenario scenario;
        int fps;
        int resolution;
    };
    const Good good[] = {
        {"30,60,baseline", nvj::SoakScenario::Baseline, 60, 2},
        {"30,120,layer-transition,1080", nvj::SoakScenario::LayerTransition, 120, 2},
        {"30,144,effects,1080p", nvj::SoakScenario::Effects, 144, 2},
        {"30,60,effect-blend,4k", nvj::SoakScenario::EffectBlend, 60, 4},
        {"30,60,feedback,2160", nvj::SoakScenario::Feedback, 60, 4},
        {"30,144,feedback-time,3840x2160", nvj::SoakScenario::FeedbackByTime, 144, 4},
        {"30,60,baseline,540", nvj::SoakScenario::Baseline, 60, 0},
        {"30,60,baseline,720P", nvj::SoakScenario::Baseline, 60, 1},
        {"30,60,baseline,1440", nvj::SoakScenario::Baseline, 60, 3},
        {"30,60,baseline,4K", nvj::SoakScenario::Baseline, 60, 4},
    };
    for (const Good& item : good) {
        error.clear();
        CHECK(nvj::parseSoakSpec(item.text, plan, error));
        CHECK(plan.scenario == item.scenario);
        CHECK(plan.fps == item.fps);
        CHECK(plan.resolution == item.resolution);
        CHECK(nvj::soakScenarioIsMatrixCell(plan.scenario));
        CHECK(plan.lookEvery == 0 && plan.deckEvery == 0 && plan.qualityEvery == 0);
        const nvj::SoakEvents events = nvj::soakEventsAt(plan, 140);
        CHECK(!events.look && !events.deck && !events.quality && !events.media && !events.clear);
    }

    for (int i = 0; i < nvj::kSoakScenarioCount; ++i) {
        nvj::SoakScenario parsed = nvj::SoakScenario::Looks;
        const nvj::SoakScenario scenario = static_cast<nvj::SoakScenario>(i);
        CHECK(nvj::parseSoakScenario(nvj::soakScenarioName(scenario), parsed));
        CHECK(parsed == scenario);
    }

    for (const char* bad : {"60,60,", "60,60,Baseline", "60,60,transition", "60,60,1", "60,60,baseline,", "60,60,baseline,1081", "60,60,baseline,0", "60,60,baseline,4k,1", "60,60,baseline,1920x1081", "60,60,baseline,4kk", "60,60,baseline,1e3", "60,60,baseline,-1080", "60,60,baseline,x", "60,60,baseline,1920x", "60,60,baseline,1920x1080p", "60,60,baseline,9999999", "60,,baseline", ",60,baseline"}) {
        error.clear();
        const bool refused = !nvj::parseSoakSpec(bad, plan, error);
        if (!refused) {
            std::fprintf(stderr, "accepted: %s\n", bad);
        }
        CHECK(refused);
        CHECK(!error.empty());
        CHECK(plan.scenario == nvj::SoakScenario::Looks && plan.seconds == 60.0 && plan.fps == 60 && plan.resolution == -1);
    }

    int index = -1;
    CHECK(nvj::parseSoakResolution("1920x1080", index) && index == 2);
    CHECK(nvj::parseSoakResolution("960x540", index) && index == 0);
    CHECK(nvj::parseSoakResolution("uhd", index) && index == 4);
    CHECK(!nvj::parseSoakResolution("1280x1080", index));
    CHECK(!nvj::parseSoakResolution("", index));
    CHECK(index == 4);

    CHECK(!nvj::soakTransitionActive(0.5, -1.0));
    CHECK(nvj::soakTransitionActive(1.0, 1.0));
    CHECK(nvj::soakTransitionActive(1.99, 1.0));
    CHECK(!nvj::soakTransitionActive(2.0, 1.0));
    CHECK(!nvj::soakTransitionActive(0.5, 1.0));
    CHECK(!nvj::soakTransitionActive(std::nan(""), 1.0));
    CHECK(!nvj::soakTransitionActive(1.0, std::nan("")));
    CHECK(nvj::kSoakTransitionEvery > nvj::kSoakTransitionSeconds);
}

void testSampleSeconds() {
    CHECK(nvj::soakSampleSeconds(5.0) == 0.5);
    CHECK(nvj::soakSampleSeconds(60.0) == 2.0);
    CHECK(nvj::soakSampleSeconds(900.0) == 30.0);
    CHECK(nvj::soakSampleSeconds(86400.0) == 60.0);
}

void testEvents() {
    const nvj::SoakPlan plan;
    const nvj::SoakEvents first = nvj::soakEventsAt(plan, 0);
    CHECK(!first.look && !first.deck && !first.quality);
    const nvj::SoakEvents negative = nvj::soakEventsAt(plan, -3);
    CHECK(!negative.look && !negative.deck && !negative.quality);
    int looks = 0;
    int decks = 0;
    int qualities = 0;
    for (int second = 0; second < 660; ++second) {
        const nvj::SoakEvents events = nvj::soakEventsAt(plan, second);
        looks += events.look ? 1 : 0;
        decks += events.deck ? 1 : 0;
        qualities += events.quality ? 1 : 0;
    }
    CHECK(looks == 32);
    CHECK(decks == 94);
    CHECK(qualities == 59);
    CHECK(nvj::soakEventsAt(plan, 140).look && nvj::soakEventsAt(plan, 140).deck);
    nvj::SoakPlan off;
    off.lookEvery = 0;
    off.deckEvery = 0;
    off.qualityEvery = 0;
    for (int second = 0; second < 100; ++second) {
        const nvj::SoakEvents events = nvj::soakEventsAt(off, second);
        CHECK(!events.look && !events.deck && !events.quality);
    }
}

void testScheduleDrift() {
    CHECK(std::fabs(nvj::soakScheduleDrift(10.0, 600, 1.0 / 60.0)) < 1e-9);
    CHECK(std::fabs(nvj::soakScheduleDrift(10.5, 600, 1.0 / 60.0) - 0.5) < 1e-9);
    CHECK(std::fabs(nvj::soakScheduleDrift(9.5, 600, 1.0 / 60.0) + 0.5) < 1e-9);
    CHECK(std::fabs(nvj::soakScheduleDrift(100.0, 14400, 1.0 / 144.0)) < 1e-9);
    CHECK(nvj::soakScheduleDrift(10.0, 0, 1.0 / 60.0) == 10.0);
    CHECK(nvj::soakScheduleDrift(10.0, -1, 1.0 / 60.0) == 0.0);
    CHECK(nvj::soakScheduleDrift(10.0, 600, 0.0) == 0.0);
    CHECK(nvj::soakScheduleDrift(10.0, 600, -1.0) == 0.0);
    CHECK(nvj::soakScheduleDrift(std::nan(""), 600, 1.0 / 60.0) == 0.0);
    CHECK(nvj::soakScheduleDrift(10.0, 600, std::nan("")) == 0.0);
    CHECK(nvj::soakScheduleDrift(HUGE_VAL, 600, 1.0 / 60.0) == 0.0);
    CHECK(std::fabs(nvj::soakDriftPerHour(0.5, 60.0) - 30.0) < 1e-9);
    CHECK(std::fabs(nvj::soakDriftPerHour(-1.0, 1800.0) + 2.0) < 1e-9);
    CHECK(nvj::soakDriftPerHour(1.0, 0.0) == 0.0);
    CHECK(nvj::soakDriftPerHour(1.0, -5.0) == 0.0);
    CHECK(nvj::soakDriftPerHour(std::nan(""), 60.0) == 0.0);
    for (const int fps : {30, 60, 90, 120, 144}) {
        const double period = 1.0 / static_cast<double>(fps);
        const long long frames = static_cast<long long>(fps) * 3600;
        CHECK(std::fabs(nvj::soakScheduleDrift(3600.0, frames, period)) < 1e-6);
        CHECK(std::fabs(nvj::soakScheduleDrift(3601.0, frames, period) - 1.0) < 1e-6);
    }
}

void testFourKResolution() {
    CHECK(nvj::kResolutionCount == 5);
    CHECK(nvj::kResolutions[nvj::kResolutionCount - 1].width == 3840);
    CHECK(nvj::kResolutions[nvj::kResolutionCount - 1].height == 2160);
    CHECK(nvj::resolutionIndexFor(3840, 2160) == nvj::kResolutionCount - 1);
    CHECK(nvj::resolutionIndexFor(1920, 1080) == 2);
    CHECK(nvj::resolutionIndexFor(2560, 1440) == 3);
    CHECK(nvj::resolutionIndexFor(3841, 2160) == nvj::kDefaultResolution);
    CHECK(nvj::resolutionIndexFor(0, 0) == nvj::kDefaultResolution);
    CHECK(nvj::kDefaultResolution == 2);
    for (int i = 1; i < nvj::kResolutionCount; ++i) {
        CHECK(nvj::kResolutions[i].width * nvj::kResolutions[i].height > nvj::kResolutions[i - 1].width * nvj::kResolutions[i - 1].height);
    }
}


double gaussian(Lcg& random) {
    const double u = std::max(random.next(), 1e-12);
    return std::sqrt(-2.0 * std::log(u)) * std::cos(6.283185307179586 * random.next());
}

double exactPick(const std::vector<double>& sorted, double fraction) {
    return sorted[static_cast<size_t>(fraction * static_cast<double>(sorted.size() - 1))];
}

bool withinHistogramError(double estimate, double exact) {
    return std::fabs(estimate - exact) <= exact * (nvj::LogHistogram::relativeError() * 1.001) + 1e-12;
}

void checkAgainstExact(const std::vector<double>& values) {
    nvj::LogHistogram histogram;
    for (const double value : values) {
        histogram.add(value);
    }
    std::vector<double> sorted = values;
    std::sort(sorted.begin(), sorted.end());
    double sum = 0.0;
    for (const double value : values) {
        sum += value;
    }
    const nvj::FrameSummary summary = histogram.summary();
    CHECK(histogram.count() == static_cast<long long>(values.size()));
    CHECK(summary.count == static_cast<int>(values.size()));
    CHECK(summary.min == sorted.front());
    CHECK(summary.max == sorted.back());
    CHECK(std::fabs(summary.avg - sum / static_cast<double>(values.size())) <= 1e-9 * summary.avg);
    CHECK(withinHistogramError(summary.p50, exactPick(sorted, 0.5)));
    CHECK(withinHistogramError(summary.p95, exactPick(sorted, 0.95)));
    CHECK(withinHistogramError(summary.p99, exactPick(sorted, 0.99)));
    CHECK(summary.min <= summary.p50 && summary.p50 <= summary.p95 && summary.p95 <= summary.p99 && summary.p99 <= summary.max);
}

void testHistogramEightHoursAt144() {
    const size_t frames = 8ull * 3600ull * 144ull;
    CHECK(frames > 10 * 400000);
    nvj::LogHistogram histogram;
    std::vector<double> values;
    values.reserve(frames);
    Lcg random;
    random.state = 77;
    for (size_t i = 0; i < frames; ++i) {
        double ms = 5.0 * std::exp(0.25 * gaussian(random));
        if (random.next() < 0.004) {
            ms = 9.0 + random.next() * 30.0;
        }
        if (i == 1000) {
            ms = 412.0;
        }
        if (i == 700000) {
            ms = 233.0;
        }
        values.push_back(ms);
        histogram.add(ms);
    }
    std::vector<double> sorted = values;
    std::sort(sorted.begin(), sorted.end());
    const nvj::FrameSummary summary = histogram.summary();
    CHECK(summary.count == static_cast<int>(frames));
    CHECK(summary.max == 412.0);
    CHECK(summary.min == sorted.front());
    CHECK(withinHistogramError(summary.p50, exactPick(sorted, 0.5)));
    CHECK(withinHistogramError(summary.p95, exactPick(sorted, 0.95)));
    CHECK(withinHistogramError(summary.p99, exactPick(sorted, 0.99)));

    nvj::FrameStats ring(400000);
    for (const double value : values) {
        ring.add(value);
    }
    CHECK(ring.summary().count == 400000);
    CHECK(ring.summary().max < 100.0);
    CHECK(summary.max > 400.0);
}

void testHistogramShapes() {
    Lcg random;
    random.state = 4242;
    std::vector<double> uniform;
    std::vector<double> bimodal;
    std::vector<double> heavy;
    std::vector<double> tiny;
    for (int i = 0; i < 600000; ++i) {
        uniform.push_back(1.0 + random.next() * 29.0);
        bimodal.push_back(random.next() < 0.7 ? 4.0 + gaussian(random) * 0.3 : 16.0 + gaussian(random) * 2.0);
        heavy.push_back(std::min(2.0 / std::pow(std::max(random.next(), 1e-9), 1.0 / 2.5), 5000.0));
        tiny.push_back(0.01 + random.next() * 0.02);
    }
    checkAgainstExact(uniform);
    checkAgainstExact(bimodal);
    checkAgainstExact(heavy);
    checkAgainstExact(tiny);
}

void testHistogramErrorBound() {
    CHECK(nvj::LogHistogram::relativeError() > 0.004 && nvj::LogHistogram::relativeError() < 0.006);
    for (double value = 0.002; value < 9.0e7; value *= 1.37) {
        nvj::LogHistogram histogram;
        for (int i = 0; i < 5; ++i) {
            histogram.add(value);
        }
        histogram.add(value * 1.0004);
        const nvj::FrameSummary summary = histogram.summary();
        CHECK(withinHistogramError(summary.p50, value));
        CHECK(summary.max == value * 1.0004);
    }
}

void testHistogramSmallAndOddInput() {
    nvj::LogHistogram empty;
    CHECK(empty.count() == 0);
    CHECK(empty.summary().count == 0);
    CHECK(empty.summary().max == 0.0 && empty.summary().p99 == 0.0);

    nvj::LogHistogram constant;
    for (int i = 0; i < 1000; ++i) {
        constant.add(6.944444);
    }
    const nvj::FrameSummary flat = constant.summary();
    CHECK(flat.p50 == 6.944444 && flat.p95 == 6.944444 && flat.p99 == 6.944444 && flat.max == 6.944444 && flat.min == 6.944444);
    CHECK(std::fabs(flat.avg - 6.944444) < 1e-9);

    nvj::LogHistogram odd;
    odd.add(std::nan(""));
    CHECK(odd.count() == 0);
    odd.add(-3.0);
    odd.add(0.0);
    odd.add(HUGE_VAL);
    CHECK(odd.count() == 3);
    const nvj::FrameSummary clamped = odd.summary();
    CHECK(clamped.min == 0.0);
    CHECK(clamped.max == nvj::LogHistogram::kMaxMs);
    CHECK(clamped.p50 == 0.0);

    nvj::LogHistogram single;
    single.add(12.5);
    CHECK(single.summary().p99 == 12.5 && single.summary().p50 == 12.5 && single.summary().count == 1);

    single.clear();
    CHECK(single.count() == 0 && single.summary().count == 0);
    single.add(3.0);
    CHECK(single.summary().max == 3.0 && single.summary().min == 3.0);
}

void testHistogramMemoryIsBounded() {
    nvj::LogHistogram histogram;
    const size_t buckets = histogram.bucketCount();
    CHECK(buckets > 1000 && buckets < 4000);
    Lcg random;
    random.state = 9;
    for (int i = 0; i < 2000000; ++i) {
        histogram.add(0.5 + random.next() * 20.0);
    }
    CHECK(histogram.bucketCount() == buckets);
    CHECK(histogram.count() == 2000000);
}

void testHistogramMatchesTheRingBelowItsCapacity() {
    Lcg random;
    random.state = 31;
    nvj::FrameStats ring(400000);
    nvj::LogHistogram histogram;
    for (int i = 0; i < 100000; ++i) {
        const double ms = 3.0 + random.next() * 12.0;
        ring.add(ms);
        histogram.add(ms);
    }
    const nvj::FrameSummary exact = ring.summary();
    const nvj::FrameSummary estimate = histogram.summary();
    CHECK(estimate.count == exact.count);
    CHECK(estimate.min == exact.min && estimate.max == exact.max);
    CHECK(withinHistogramError(estimate.p50, exact.p50));
    CHECK(withinHistogramError(estimate.p95, exact.p95));
    CHECK(withinHistogramError(estimate.p99, exact.p99));
}
}

int main() {
    testSpecParsing();
    testScenarioSpec();
    testSampleSeconds();
    testEvents();
    testMedian();
    testTooFewSamples();
    testFlat();
    testSteadyLeak();
    testWarmupIsIgnored();
    testLateStep();
    testSingleSpikeIsNotALeak();
    testShrinkingIsNotALeak();
    testLimits();
    testBadWarmupValues();
    testScheduleDrift();
    testFourKResolution();
    testHistogramEightHoursAt144();
    testHistogramShapes();
    testHistogramErrorBound();
    testHistogramSmallAndOddInput();
    testHistogramMemoryIsBounded();
    testHistogramMatchesTheRingBelowItsCapacity();
    return testing::finish();
}
