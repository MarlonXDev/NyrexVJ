#include "check.hpp"
#include "core/frame_lock.hpp"
#include "core/output_map.hpp"
#include "core/output_map_json.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <vector>

namespace {

void testClamp() {
    CHECK(nvj::clampDelay(-5) == 0);
    CHECK(nvj::clampDelay(0) == 0);
    CHECK(nvj::clampDelay(3) == 3);
    CHECK(nvj::clampDelay(nvj::kMaxDelayFrames) == nvj::kMaxDelayFrames);
    CHECK(nvj::clampDelay(1000) == nvj::kMaxDelayFrames);
}

void testSyncBars() {
    CHECK(nvj::syncBarValue(0, 0) == 0);
    CHECK(nvj::syncBarValue(5, 0) == 5);
    CHECK(nvj::syncBarValue(5, 2) == 3);
    CHECK(nvj::syncBarValue(1, 5) == 0);
    CHECK(nvj::syncBarValue(4096, 0) == 0);
    CHECK(nvj::syncBarValue(4097 + 3, 3) == 1);
    CHECK(nvj::syncBarValue(10, 100) == 2);

    for (int value : {0, 1, 2, 5, 64, 1000, 2048, 4095}) {
        int decoded = 0;
        for (int column = 0; column < nvj::kSyncBarBits; ++column) {
            decoded = (decoded << 1) | (nvj::syncBarBit(value, column) ? 1 : 0);
        }
        CHECK(decoded == value);
    }
    CHECK(!nvj::syncBarBit(4095, -1));
    CHECK(!nvj::syncBarBit(4095, nvj::kSyncBarBits));
    CHECK(nvj::syncBarBit(2048, 0));
    CHECK(!nvj::syncBarBit(2048, 1));
    CHECK(nvj::syncBarBit(1, nvj::kSyncBarBits - 1));

    std::set<int> seen;
    for (long long frame = 100; frame < 100 + 4096; ++frame) {
        seen.insert(nvj::syncBarValue(frame, 0));
    }
    CHECK(seen.size() == 4096);
}

void testHistoryDisabled() {
    nvj::FrameHistory history;
    CHECK(history.slots() == 0);
    CHECK(history.push() == -1);
    CHECK(history.slotFor(0) == -1);
    history.configure(0);
    CHECK(history.slots() == 0);
    CHECK(history.slotFor(2) == -1);
}

void testHistoryRing() {
    nvj::FrameHistory history;
    history.configure(2);
    CHECK(history.slots() == 3);
    CHECK(history.maxDelay() == 2);
    CHECK(history.slotFor(0) == -1);

    std::vector<int> slotOfFrame;
    for (int frame = 0; frame < 10; ++frame) {
        const int slot = history.push();
        CHECK(slot >= 0 && slot < 3);
        slotOfFrame.push_back(slot);
        CHECK(history.slotFor(0) == slot);
        for (int delay = 1; delay <= 2; ++delay) {
            const int available = std::min(delay, frame);
            CHECK(history.slotFor(delay) == slotOfFrame[static_cast<size_t>(frame - available)]);
        }
        CHECK(history.filled() == std::min(frame + 1, 3));
    }
    CHECK(history.slotFor(2) != history.slotFor(0));
    CHECK(history.slotFor(1) != history.slotFor(0));
    CHECK(history.slotFor(1) != history.slotFor(2));
    CHECK(history.slotFor(50) == history.slotFor(2));
    CHECK(history.slotFor(-3) == history.slotFor(0));
}

void testHistoryReconfigure() {
    nvj::FrameHistory history;
    history.configure(4);
    for (int i = 0; i < 6; ++i) {
        history.push();
    }
    CHECK(history.filled() == 5);
    history.configure(4);
    CHECK(history.filled() == 5);
    history.configure(1);
    CHECK(history.slots() == 2);
    CHECK(history.filled() == 0);
    CHECK(history.slotFor(0) == -1);
    history.push();
    CHECK(history.slotFor(1) == history.slotFor(0));
    history.push();
    CHECK(history.slotFor(1) != history.slotFor(0));
    history.configure(100);
    CHECK(history.maxDelay() == nvj::kMaxDelayFrames);
    CHECK(history.slots() == nvj::kMaxDelayFrames + 1);
    history.clear();
    CHECK(history.filled() == 0);
    history.configure(0);
    CHECK(history.slots() == 0);
    CHECK(history.push() == -1);
}

void testSkew() {
    nvj::SkewTracker skew;
    CHECK(skew.count() == 0);
    CHECK(skew.average() == 0.0 && skew.minimum() == 0.0 && skew.maximum() == 0.0);
    skew.add(1.0);
    skew.add(3.0);
    skew.add(2.0);
    CHECK(skew.count() == 3);
    CHECK(std::abs(skew.average() - 2.0) < 1e-9);
    CHECK(skew.minimum() == 1.0 && skew.maximum() == 3.0);
    CHECK(skew.last() == 2.0);
    skew.add(-4.0);
    CHECK(skew.last() == 0.0 && skew.minimum() == 0.0);
    CHECK(skew.total() == 4);

    skew.reset();
    CHECK(skew.count() == 0 && skew.total() == 0 && skew.last() == 0.0);

    skew.add(50.0);
    for (int i = 0; i < nvj::kSkewWindow; ++i) {
        skew.add(0.5);
    }
    CHECK(skew.count() == nvj::kSkewWindow);
    CHECK(skew.maximum() == 0.5);
    CHECK(std::abs(skew.average() - 0.5) < 1e-9);
    CHECK(skew.total() == static_cast<unsigned long long>(nvj::kSkewWindow) + 1);
}

void testOutputDelayJson() {
    nvj::OutputSpec spec = nvj::defaultOutputSpec(1);
    CHECK(spec.delayFrames == 0);
    spec.delayFrames = 5;
    nlohmann::json doc = nvj::outputToJson(spec);
    CHECK(doc["delayFrames"] == 5);
    nvj::OutputSpec back = nvj::defaultOutputSpec(1);
    CHECK(nvj::outputFromJson(doc, back));
    CHECK(back.delayFrames == 5);
    CHECK(back == spec);

    doc["delayFrames"] = 99;
    CHECK(nvj::outputFromJson(doc, back));
    CHECK(back.delayFrames == nvj::kMaxDelayFrames);
    doc["delayFrames"] = -3;
    CHECK(nvj::outputFromJson(doc, back));
    CHECK(back.delayFrames == 0);
    doc["delayFrames"] = "many";
    back.delayFrames = 4;
    CHECK(nvj::outputFromJson(doc, back));
    CHECK(back.delayFrames == 0);
    doc.erase("delayFrames");
    back.delayFrames = 4;
    CHECK(nvj::outputFromJson(doc, back));
    CHECK(back.delayFrames == 0);

    nvj::OutputSpec loose;
    loose.delayFrames = 400;
    nvj::normalizeSpec(loose);
    CHECK(loose.delayFrames == nvj::kMaxDelayFrames);
    loose.delayFrames = -1;
    nvj::normalizeSpec(loose);
    CHECK(loose.delayFrames == 0);

    nvj::OutputSpec a = nvj::defaultOutputSpec(0);
    nvj::OutputSpec b = a;
    b.delayFrames = 1;
    CHECK(!(a == b));
}

struct Line {
    bool on = false;
    double origin = 1.0;
    double period = 1.0 / 60.0;
    double offset = 0.0;
    double jitter = 0.0;
};

double noise(unsigned& seed) {
    seed = seed * 1664525u + 1013904223u;
    return static_cast<double>(seed >> 8) / static_cast<double>(1u << 24) * 2.0 - 1.0;
}

void feed(nvj::SwapTimingTracker& tracker, const std::array<Line, nvj::kTimingOutputs>& lines, int from, int to, unsigned& seed) {
    for (int frame = from; frame < to; ++frame) {
        std::array<double, nvj::kTimingOutputs> seconds{};
        unsigned mask = 0;
        for (int k = 0; k < nvj::kTimingOutputs; ++k) {
            const Line& line = lines[static_cast<size_t>(k)];
            if (!line.on) {
                continue;
            }
            seconds[static_cast<size_t>(k)] = line.origin + frame * line.period + line.offset + line.jitter * noise(seed);
            mask |= 1u << k;
        }
        tracker.addFrame(seconds, mask);
    }
}

std::array<Line, nvj::kTimingOutputs> twoOutputs(double offset, double secondPeriod, double jitter) {
    std::array<Line, nvj::kTimingOutputs> lines{};
    lines[0].on = true;
    lines[0].jitter = jitter;
    lines[1].on = true;
    lines[1].offset = offset;
    lines[1].period = secondPeriod;
    lines[1].jitter = jitter;
    return lines;
}

bool near(double a, double b, double tolerance) {
    return std::abs(a - b) <= tolerance;
}

void testTimingEmpty() {
    nvj::SwapTimingTracker tracker;
    const nvj::TimingSnapshot snapshot = tracker.snapshot();
    CHECK(snapshot.active == 0);
    CHECK(snapshot.reference == -1);
    CHECK(snapshot.warning == nvj::TimingWarning::None);
    CHECK(snapshot.warningOutput == -1);
    CHECK(!tracker.timing(0).active);
    CHECK(tracker.frames() == 0 && tracker.rejected() == 0);
    tracker.addFrame({}, 0u);
    CHECK(tracker.frames() == 0);
    CHECK(tracker.referenceOutput() == -1);
}

void testTimingSteadyOutput() {
    nvj::SwapTimingTracker tracker;
    std::array<Line, nvj::kTimingOutputs> lines{};
    lines[0].on = true;
    unsigned seed = 1;

    feed(tracker, lines, 0, 1, seed);
    nvj::OutputTiming one = tracker.timing(0);
    CHECK(one.active && one.samples == 1 && one.reference);
    CHECK(one.intervalMs == 0.0 && !one.rateKnown && one.outliers == 0);

    feed(tracker, lines, 1, 10, seed);
    nvj::OutputTiming few = tracker.timing(0);
    CHECK(few.samples == 10);
    CHECK(near(few.intervalMs, 1000.0 / 60.0, 1e-6));
    CHECK(!few.rateKnown && few.measuredHz == 0.0);

    feed(tracker, lines, 10, nvj::kTimingWindow, seed);
    nvj::OutputTiming full = tracker.timing(0);
    CHECK(full.samples == nvj::kTimingWindow);
    CHECK(full.rateKnown);
    CHECK(near(full.measuredHz, 60.0, 1e-4));
    CHECK(near(full.intervalMs, 1000.0 / 60.0, 1e-6));
    CHECK(full.jitterMs < 1e-6);
    CHECK(near(full.longestMs, 1000.0 / 60.0, 1e-6));
    CHECK(full.outliers == 0);
    CHECK(full.reference && !full.phaseKnown && !full.driftKnown);

    feed(tracker, lines, nvj::kTimingWindow, 3 * nvj::kTimingWindow, seed);
    CHECK(tracker.timing(0).samples == nvj::kTimingWindow);
    CHECK(near(tracker.timing(0).measuredHz, 60.0, 1e-4));
    CHECK(tracker.snapshot().warning == nvj::TimingWarning::None);
    CHECK(tracker.frames() == static_cast<unsigned long long>(3 * nvj::kTimingWindow));
}

void testTimingPhaseAndDrift() {
    unsigned seed = 7;
    {
        nvj::SwapTimingTracker tracker;
        feed(tracker, twoOutputs(0.0004, 1.0 / 60.0, 0.0), 0, nvj::kTimingWindow, seed);
        const nvj::TimingSnapshot snapshot = tracker.snapshot();
        CHECK(snapshot.active == 2 && snapshot.reference == 0);
        CHECK(snapshot.outputs[0].reference && !snapshot.outputs[1].reference);
        CHECK(snapshot.outputs[1].phaseKnown && near(snapshot.outputs[1].phaseMs, 0.4, 1e-6));
        CHECK(snapshot.outputs[1].driftKnown && near(snapshot.outputs[1].driftPpm, 0.0, 1e-3));
        CHECK(snapshot.warning == nvj::TimingWarning::None);
    }
    {
        nvj::SwapTimingTracker tracker;
        feed(tracker, twoOutputs(-0.0005, 1.0 / 60.0, 0.0), 0, nvj::kTimingWindow, seed);
        CHECK(near(tracker.timing(1).phaseMs, -0.5, 1e-6));
    }
    {
        nvj::SwapTimingTracker tracker;
        feed(tracker, twoOutputs(0.0, 1.0 / 60.0 * (1.0 + 600e-6), 0.0), 0, nvj::kTimingWindow, seed);
        const nvj::TimingSnapshot snapshot = tracker.snapshot();
        CHECK(near(snapshot.outputs[1].driftPpm, 600.0, 1.0));
        CHECK(near(snapshot.outputs[0].measuredHz, 60.0, 1e-4));
        CHECK(near(snapshot.outputs[1].measuredHz, 60.0 / (1.0 + 600e-6), 1e-3));
        CHECK(snapshot.warning == nvj::TimingWarning::SwapTimesDrift);
        CHECK(snapshot.warningOutput == 1);
    }
    {
        nvj::SwapTimingTracker tracker;
        feed(tracker, twoOutputs(0.0, 1.0 / 60.0 * (1.0 - 600e-6), 0.0), 0, nvj::kTimingWindow, seed);
        const nvj::TimingSnapshot snapshot = tracker.snapshot();
        CHECK(near(snapshot.outputs[1].driftPpm, -600.0, 1.0));
        CHECK(snapshot.warning == nvj::TimingWarning::SwapTimesDrift && snapshot.warningOutput == 1);
    }
    {
        nvj::SwapTimingTracker tracker;
        feed(tracker, twoOutputs(0.0, 1.0 / 60.0 * (1.0 + 100e-6), 0.0), 0, nvj::kTimingWindow, seed);
        const nvj::TimingSnapshot snapshot = tracker.snapshot();
        CHECK(snapshot.outputs[1].driftKnown && near(snapshot.outputs[1].driftPpm, 100.0, 1.0));
        CHECK(snapshot.warning == nvj::TimingWarning::None);
    }
}

void testTimingNoise() {
    unsigned seed = 99;
    {
        nvj::SwapTimingTracker tracker;
        feed(tracker, twoOutputs(0.0003, 1.0 / 60.0, 0.001), 0, nvj::kTimingWindow, seed);
        const nvj::TimingSnapshot snapshot = tracker.snapshot();
        CHECK(snapshot.outputs[1].driftKnown);
        CHECK(snapshot.outputs[1].driftErrorPpm > 1.0);
        CHECK(snapshot.outputs[0].jitterMs > 0.1);
        CHECK(near(snapshot.outputs[0].measuredHz, 60.0, 0.2));
        CHECK(snapshot.warning == nvj::TimingWarning::None);
    }
    {
        nvj::SwapTimingTracker tracker;
        feed(tracker, twoOutputs(0.0, 1.0 / 60.0 * (1.0 + 600e-6), 0.001), 0, nvj::kTimingWindow, seed);
        const nvj::TimingSnapshot snapshot = tracker.snapshot();
        CHECK(near(snapshot.outputs[1].driftPpm, 600.0, 200.0));
        CHECK(snapshot.warning == nvj::TimingWarning::SwapTimesDrift);
    }
    {
        nvj::SwapTimingTracker tracker;
        feed(tracker, twoOutputs(0.0, 1.0 / 60.0, 0.008), 0, nvj::kTimingWindow, seed);
        const nvj::TimingSnapshot snapshot = tracker.snapshot();
        CHECK(snapshot.outputs[1].driftErrorPpm > 100.0);
        CHECK(snapshot.warning == nvj::TimingWarning::None);
    }
    {
        nvj::SwapTimingTracker tracker;
        unsigned fixed = 123;
        feed(tracker, twoOutputs(0.0, 1.0 / 60.0 * (1.0 + 600e-6), 0.008), 0, nvj::kTimingWindow, fixed);
        const nvj::TimingSnapshot snapshot = tracker.snapshot();
        CHECK(std::abs(snapshot.outputs[1].driftPpm) > nvj::kDriftWarningPpm);
        CHECK(std::abs(snapshot.outputs[1].driftPpm) < nvj::kDriftSignificance * snapshot.outputs[1].driftErrorPpm);
        CHECK(snapshot.warning == nvj::TimingWarning::None);
    }
    {
        nvj::SwapTimingTracker tracker;
        unsigned fixed = 1;
        feed(tracker, twoOutputs(0.0, 1.0 / 60.0 * (1.0 + 600e-6), 0.008), 0, nvj::kTimingWindow, fixed);
        const nvj::TimingSnapshot snapshot = tracker.snapshot();
        CHECK(std::abs(snapshot.outputs[1].driftPpm) > nvj::kDriftSignificance * snapshot.outputs[1].driftErrorPpm);
        CHECK(snapshot.warning == nvj::TimingWarning::SwapTimesDrift && snapshot.warningOutput == 1);
    }
}

void testTimingNominalRates() {
    unsigned seed = 3;
    nvj::SwapTimingTracker tracker;
    feed(tracker, twoOutputs(0.0002, 1.0 / 60.0, 0.0), 0, 60, seed);
    CHECK(tracker.snapshot().warning == nvj::TimingWarning::None);

    tracker.setNominalHz(0, 60);
    CHECK(tracker.snapshot().warning == nvj::TimingWarning::None);
    CHECK(tracker.timing(0).nominalHz == 60);
    tracker.setNominalHz(1, 60);
    CHECK(tracker.snapshot().warning == nvj::TimingWarning::None);
    tracker.setNominalHz(1, 144);
    nvj::TimingSnapshot snapshot = tracker.snapshot();
    CHECK(snapshot.warning == nvj::TimingWarning::RefreshRatesDiffer);
    CHECK(snapshot.outputs[0].nominalHz == 60 && snapshot.outputs[1].nominalHz == 144);
    tracker.setNominalHz(1, 59);
    CHECK(tracker.snapshot().warning == nvj::TimingWarning::RefreshRatesDiffer);
    tracker.setNominalHz(1, 0);
    CHECK(tracker.snapshot().warning == nvj::TimingWarning::None);
    tracker.setNominalHz(1, 144);
    tracker.setNominalHz(2, 30);
    CHECK(tracker.snapshot().outputs[2].nominalHz == 30);
    snapshot = tracker.snapshot();
    CHECK(snapshot.active == 2 && snapshot.warning == nvj::TimingWarning::RefreshRatesDiffer);
    tracker.clear(1);
    CHECK(tracker.timing(1).nominalHz == 0);
    CHECK(tracker.snapshot().warning == nvj::TimingWarning::None);

    nvj::SwapTimingTracker both;
    feed(both, twoOutputs(0.0, 1.0 / 60.0 * (1.0 + 600e-6), 0.0), 0, nvj::kTimingWindow, seed);
    CHECK(both.snapshot().warning == nvj::TimingWarning::SwapTimesDrift);
    both.setNominalHz(0, 60);
    both.setNominalHz(1, 75);
    CHECK(both.snapshot().warning == nvj::TimingWarning::RefreshRatesDiffer);
    CHECK(both.snapshot().warningOutput == -1);

    both.setNominalHz(0, 5000);
    CHECK(both.timing(0).nominalHz == nvj::kMaxRefreshHz);
    both.setNominalHz(0, -5);
    CHECK(both.timing(0).nominalHz == 0);
}

void testTimingOutliers() {
    {
        nvj::SwapTimingTracker tracker;
        for (int frame = 0; frame < 120; ++frame) {
            const double late = frame == 50 ? 0.9 / 60.0 : 0.0;
            std::array<double, nvj::kTimingOutputs> seconds{};
            seconds[0] = 1.0 + frame / 60.0 + late;
            tracker.addFrame(seconds, 1u);
        }
        const nvj::OutputTiming timing = tracker.timing(0);
        CHECK(timing.samples == 120);
        CHECK(timing.outliers == 2);
        CHECK(near(timing.longestMs, 1.9 * 1000.0 / 60.0, 1e-6));
        CHECK(near(timing.intervalMs, 1000.0 / 60.0, 1e-6));
        CHECK(timing.jitterMs > 0.5);
    }
    {
        nvj::SwapTimingTracker tracker;
        for (int frame = 0; frame < 120; ++frame) {
            std::array<double, nvj::kTimingOutputs> seconds{};
            seconds[0] = 1.0 + (frame >= 50 ? frame + 1 : frame) / 60.0;
            tracker.addFrame(seconds, 1u);
        }
        const nvj::OutputTiming timing = tracker.timing(0);
        CHECK(timing.outliers == 1);
        CHECK(near(timing.longestMs, 2.0 * 1000.0 / 60.0, 1e-6));
        CHECK(timing.measuredHz < 60.0);
    }
    {
        nvj::SwapTimingTracker tracker;
        std::array<Line, nvj::kTimingOutputs> lines{};
        lines[0].on = true;
        unsigned seed = 5;
        feed(tracker, lines, 0, nvj::kTimingWindow, seed);
        CHECK(tracker.timing(0).outliers == 0);
    }
}

void testTimingBadInput() {
    nvj::SwapTimingTracker tracker;
    std::array<double, nvj::kTimingOutputs> seconds{};
    seconds[0] = 2.0;
    tracker.addFrame(seconds, 1u);
    CHECK(tracker.timing(0).samples == 1 && tracker.rejected() == 0);

    tracker.addFrame(seconds, 1u);
    CHECK(tracker.timing(0).samples == 1 && tracker.rejected() == 1);
    seconds[0] = 1.0;
    tracker.addFrame(seconds, 1u);
    CHECK(tracker.timing(0).samples == 1 && tracker.rejected() == 2);
    seconds[0] = std::numeric_limits<double>::quiet_NaN();
    tracker.addFrame(seconds, 1u);
    CHECK(tracker.timing(0).samples == 1 && tracker.rejected() == 3);
    seconds[0] = std::numeric_limits<double>::infinity();
    tracker.addFrame(seconds, 1u);
    CHECK(tracker.timing(0).samples == 1 && tracker.rejected() == 4);

    seconds[0] = 2.5;
    tracker.addFrame(seconds, 1u);
    CHECK(tracker.timing(0).samples == 2 && near(tracker.timing(0).intervalMs, 500.0, 1e-9));

    seconds[1] = 9.0;
    tracker.addFrame(seconds, 1u << 7);
    tracker.addFrame(seconds, 0x80000000u);
    CHECK(tracker.rejected() == 4);
    CHECK(tracker.timing(0).samples == 2 && !tracker.timing(1).active);

    CHECK(!tracker.timing(-1).active);
    CHECK(!tracker.timing(nvj::kTimingOutputs).active);
    CHECK(!tracker.timing(1000).active);
    tracker.setNominalHz(-1, 60);
    tracker.setNominalHz(nvj::kTimingOutputs, 60);
    tracker.clear(-1);
    tracker.clear(nvj::kTimingOutputs);
    CHECK(tracker.timing(0).samples == 2);
    CHECK(tracker.snapshot().active == 1);

    seconds[0] = 3.0;
    seconds[1] = 3.0;
    tracker.addFrame(seconds, 3u);
    CHECK(tracker.timing(0).samples == 3 && tracker.timing(1).samples == 1);
    seconds[0] = 3.5;
    seconds[1] = 3.0;
    tracker.addFrame(seconds, 3u);
    CHECK(tracker.timing(0).samples == 4 && tracker.timing(1).samples == 1);
    CHECK(tracker.rejected() == 5);
}

void testTimingRecovery() {
    unsigned seed = 11;
    nvj::SwapTimingTracker tracker;
    tracker.setNominalHz(0, 60);
    tracker.setNominalHz(1, 60);
    feed(tracker, twoOutputs(0.0004, 1.0 / 60.0, 0.0), 0, nvj::kTimingWindow, seed);
    CHECK(tracker.timing(1).driftKnown);

    tracker.clear(1);
    CHECK(!tracker.timing(1).active && tracker.timing(1).samples == 0 && tracker.timing(1).nominalHz == 0);
    CHECK(tracker.timing(0).samples == nvj::kTimingWindow && tracker.referenceOutput() == 0);
    CHECK(tracker.snapshot().active == 1);

    feed(tracker, twoOutputs(0.0004, 1.0 / 60.0, 0.0), nvj::kTimingWindow, nvj::kTimingWindow + 10, seed);
    CHECK(tracker.timing(1).samples == 10 && !tracker.timing(1).driftKnown && tracker.timing(1).phaseKnown);
    feed(tracker, twoOutputs(0.0004, 1.0 / 60.0, 0.0), nvj::kTimingWindow + 10, nvj::kTimingWindow + 60, seed);
    CHECK(tracker.timing(1).samples == 60 && tracker.timing(1).driftKnown);
    CHECK(near(tracker.timing(1).phaseMs, 0.4, 1e-6));

    tracker.clear(0);
    CHECK(tracker.referenceOutput() == -1);
    CHECK(!tracker.timing(0).active);
    CHECK(!tracker.timing(1).phaseKnown && !tracker.timing(1).driftKnown && !tracker.timing(1).reference);
    CHECK(tracker.timing(1).samples == 60);

    std::array<Line, nvj::kTimingOutputs> onlySecond = twoOutputs(0.0004, 1.0 / 60.0, 0.0);
    onlySecond[0].on = false;
    feed(tracker, onlySecond, nvj::kTimingWindow + 60, nvj::kTimingWindow + 100, seed);
    CHECK(tracker.referenceOutput() == 1 && tracker.timing(1).reference);

    feed(tracker, twoOutputs(0.0004, 1.0 / 60.0, 0.0), nvj::kTimingWindow + 100, nvj::kTimingWindow + 160, seed);
    CHECK(tracker.referenceOutput() == 1);
    CHECK(tracker.timing(0).samples == 60 && !tracker.timing(0).reference);
    CHECK(tracker.timing(0).phaseKnown && near(tracker.timing(0).phaseMs, -0.4, 1e-6));
    CHECK(tracker.timing(0).driftKnown && near(tracker.timing(0).driftPpm, 0.0, 1e-3));
    CHECK(tracker.snapshot().warning == nvj::TimingWarning::None);

    tracker.setNominalHz(1, 60);
    tracker.reset();
    CHECK(tracker.referenceOutput() == -1 && tracker.frames() == 0 && tracker.rejected() == 0);
    CHECK(tracker.snapshot().active == 0);
    CHECK(tracker.timing(1).nominalHz == 60);
    CHECK(tracker.timing(0).nominalHz == 0);
}

void testTimingReferenceMissingFrames() {
    unsigned seed = 21;
    nvj::SwapTimingTracker tracker;
    const std::array<Line, nvj::kTimingOutputs> both = twoOutputs(0.0004, 1.0 / 60.0, 0.0);
    std::array<Line, nvj::kTimingOutputs> onlySecond = both;
    onlySecond[0].on = false;
    feed(tracker, both, 0, 100, seed);
    feed(tracker, onlySecond, 100, 200, seed);
    feed(tracker, both, 200, nvj::kTimingWindow, seed);
    CHECK(tracker.referenceOutput() == 0);
    const nvj::OutputTiming second = tracker.timing(1);
    CHECK(second.samples == nvj::kTimingWindow);
    CHECK(second.phaseKnown && near(second.phaseMs, 0.4, 1e-6));
    CHECK(second.driftKnown && near(second.driftPpm, 0.0, 1e-3));
    const nvj::OutputTiming first = tracker.timing(0);
    CHECK(first.samples == nvj::kTimingWindow - 100);
    CHECK(first.outliers == 1);
    CHECK(near(first.longestMs, 101.0 * 1000.0 / 60.0, 1e-6));
}

void testTimingWindowSlides() {
    nvj::SwapTimingTracker tracker;
    double time = 1.0;
    for (int frame = 0; frame < nvj::kTimingWindow; ++frame) {
        std::array<double, nvj::kTimingOutputs> seconds{};
        seconds[0] = time;
        tracker.addFrame(seconds, 1u);
        time += 1.0 / 30.0;
    }
    CHECK(near(tracker.timing(0).measuredHz, 30.0, 1e-4));
    for (int frame = 0; frame < nvj::kTimingWindow; ++frame) {
        std::array<double, nvj::kTimingOutputs> seconds{};
        seconds[0] = time;
        tracker.addFrame(seconds, 1u);
        time += 1.0 / 60.0;
    }
    const nvj::OutputTiming timing = tracker.timing(0);
    CHECK(timing.samples == nvj::kTimingWindow);
    CHECK(near(timing.measuredHz, 60.0, 1e-4));
    CHECK(near(timing.intervalMs, 1000.0 / 60.0, 1e-6));
    CHECK(timing.outliers == 0);
}

void testTimingDeterministic() {
    unsigned first = 77;
    unsigned second = 77;
    nvj::SwapTimingTracker a;
    nvj::SwapTimingTracker b;
    feed(a, twoOutputs(0.0003, 1.0 / 60.0 * (1.0 + 300e-6), 0.002), 0, 500, first);
    feed(b, twoOutputs(0.0003, 1.0 / 60.0 * (1.0 + 300e-6), 0.002), 0, 500, second);
    const nvj::OutputTiming x = a.timing(1);
    const nvj::OutputTiming y = b.timing(1);
    CHECK(x.measuredHz == y.measuredHz && x.driftPpm == y.driftPpm && x.phaseMs == y.phaseMs && x.outliers == y.outliers);
    CHECK(a.snapshot().warning == b.snapshot().warning);
}

void testTimingFourOutputs() {
    unsigned seed = 31;
    std::array<Line, nvj::kTimingOutputs> lines{};
    for (int k = 0; k < nvj::kTimingOutputs; ++k) {
        lines[static_cast<size_t>(k)].on = true;
        lines[static_cast<size_t>(k)].offset = 0.0002 * k;
    }
    nvj::SwapTimingTracker tracker;
    feed(tracker, lines, 0, nvj::kTimingWindow, seed);
    const nvj::TimingSnapshot snapshot = tracker.snapshot();
    CHECK(snapshot.active == nvj::kTimingOutputs && snapshot.reference == 0);
    for (int k = 1; k < nvj::kTimingOutputs; ++k) {
        CHECK(near(snapshot.outputs[static_cast<size_t>(k)].phaseMs, 0.2 * k, 1e-6));
        CHECK(near(snapshot.outputs[static_cast<size_t>(k)].driftPpm, 0.0, 1e-3));
    }
    CHECK(snapshot.warning == nvj::TimingWarning::None);
}

}

int main() {
    testClamp();
    testSyncBars();
    testHistoryDisabled();
    testHistoryRing();
    testHistoryReconfigure();
    testSkew();
    testOutputDelayJson();
    testTimingEmpty();
    testTimingSteadyOutput();
    testTimingPhaseAndDrift();
    testTimingNoise();
    testTimingNominalRates();
    testTimingOutliers();
    testTimingBadInput();
    testTimingRecovery();
    testTimingReferenceMissingFrames();
    testTimingWindowSlides();
    testTimingDeterministic();
    testTimingFourOutputs();
    return testing::finish();
}
