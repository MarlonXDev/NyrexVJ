#include "check.hpp"
#include "core/frame_watch.hpp"
#include "core/memory_watch.hpp"
#include "core/soak_plan.hpp"
#include "core/stall_watchdog.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace nvj;

ProbeFrame moving(int step) {
    ProbeFrame frame;
    for (size_t i = 0; i < kProbeCells; ++i) {
        frame.luma[i] = static_cast<std::uint8_t>(20 + (i * 7 + static_cast<size_t>(step) * 13) % 200);
    }
    return frame;
}

ProbeFrame flat(int value) {
    ProbeFrame frame;
    frame.luma.fill(static_cast<std::uint8_t>(value));
    return frame;
}

ProbeFrame scaled(int step, double factor) {
    ProbeFrame frame = moving(step);
    for (std::uint8_t& value : frame.luma) {
        value = static_cast<std::uint8_t>(std::lround(value * factor));
    }
    return frame;
}

WatchContext playing() {
    return WatchContext{};
}

struct Clocked {
    FrameWatch watch;
    double now = 0.0;
    int step = 0;
    explicit Clocked(const FrameWatchParams& params = FrameWatchParams()) : watch(params) {}

    void run(double seconds, const WatchContext& context, const ProbeFrame* fixed = nullptr, double interval = 0.1) {
        const double end = now + seconds;
        while (now < end - 1e-9) {
            watch.feed(now, fixed != nullptr ? *fixed : moving(step++), context);
            now += interval;
        }
    }

    void runScaled(double seconds, const WatchContext& context, double from, double to) {
        const double start = now;
        const double end = now + seconds;
        while (now < end - 1e-9) {
            const double factor = from + (to - from) * (now - start) / seconds;
            watch.feed(now, scaled(step++, factor), context);
            now += 0.1;
        }
    }
};

bool near(double a, double b, double tolerance) {
    return std::abs(a - b) <= tolerance;
}

void testProbeMath() {
    CHECK(probeLuma(0, 0, 0) == 0);
    CHECK(probeLuma(255, 255, 255) == 255);
    CHECK(probeLuma(255, 0, 0) == 54);
    CHECK(probeLuma(0, 255, 0) == 182);
    CHECK(probeLuma(0, 0, 255) == 19);
    const FrameWatchParams params;
    const ProbeStats black = probeStats(flat(0), params);
    CHECK(black.meanLuma == 0.0 && black.peakLuma == 0.0 && black.litFraction == 0.0);
    CHECK(probeIsBlack(black, params));
    CHECK(probeIsBlack(probeStats(flat(2), params), params));
    CHECK(!probeIsBlack(probeStats(flat(3), params), params));
    ProbeFrame spot = flat(0);
    spot.luma[100] = 200;
    const ProbeStats lit = probeStats(spot, params);
    CHECK(!probeIsBlack(lit, params));
    CHECK(near(lit.litFraction, 1.0 / static_cast<double>(kProbeCells), 1e-9));
    CHECK(probeStats(moving(1), params).hash != probeStats(moving(2), params).hash);
    CHECK(probeStats(moving(3), params).hash == probeStats(moving(3), params).hash);
    CHECK(probeDifference(moving(4), moving(4)) == 0.0);
    CHECK(probeDifference(flat(10), flat(14)) == 4.0);
    CHECK(probeDifference(moving(1), moving(2)) > 1.0);
    ProbeFrame dim = flat(1);
    CHECK(probeIsBlack(probeStats(dim, params), params));
    ProbeFrame peak = flat(0);
    peak.luma[5] = 13;
    CHECK(!probeIsBlack(probeStats(peak, params), params));
}

void testSpec() {
    FrameWatchParams params;
    bool enabled = false;
    bool strict = true;
    std::string error;
    CHECK(parseFrameWatchSpec("", params, enabled, strict, error));
    CHECK(enabled && !strict);
    CHECK(parseFrameWatchSpec("off", params, enabled, strict, error));
    CHECK(!enabled);
    CHECK(parseFrameWatchSpec("strict", params, enabled, strict, error));
    CHECK(enabled && strict);
    CHECK(parseFrameWatchSpec("black-seconds=1.5,freeze-seconds=2,stall-seconds=0.4,black-luma=4,black-peak=20,freeze-diff=0.1,grace-seconds=0.2,interval=0.05,strict", params, enabled, strict, error));
    CHECK(params.blackSeconds == 1.5 && params.freezeSeconds == 2.0 && params.stallSeconds == 0.4);
    CHECK(params.blackLuma == 4.0 && params.blackPeak == 20.0 && params.freezeDifference == 0.1);
    CHECK(params.graceSeconds == 0.2 && params.intervalSeconds == 0.05 && strict);
    CHECK(FrameWatchParams().freezeClockFraction == 0.5);
    CHECK(parseFrameWatchSpec("freeze-clock=0.25", params, enabled, strict, error));
    CHECK(params.freezeClockFraction == 0.25);
    FrameWatchParams untouched;
    CHECK(!parseFrameWatchSpec("freeze-clock=1.5", untouched, enabled, strict, error));
    CHECK(!parseFrameWatchSpec("freeze-clock=-0.1", untouched, enabled, strict, error));
    CHECK(!parseFrameWatchSpec("black-seconds=abc", untouched, enabled, strict, error));
    CHECK(!error.empty());
    CHECK(!parseFrameWatchSpec("nothing=1", untouched, enabled, strict, error));
    CHECK(!parseFrameWatchSpec("black-luma=300", untouched, enabled, strict, error));
    CHECK(!parseFrameWatchSpec("freeze-seconds=0", untouched, enabled, strict, error));
    CHECK(!parseFrameWatchSpec("interval=0.001", untouched, enabled, strict, error));
    CHECK(!parseFrameWatchSpec("black-seconds", untouched, enabled, strict, error));
    CHECK(untouched.blackSeconds == FrameWatchParams().blackSeconds);
}

void testNormalScene() {
    Clocked run;
    run.run(120.0, playing());
    run.watch.finish(run.now);
    const WatchReport& report = run.watch.report();
    CHECK(report.samples == 1200);
    CHECK(report.blackAlarms == 0 && report.freezeAlarms == 0 && report.stalls == 0);
    CHECK(report.ok());
    CHECK(report.events.empty());
    CHECK(run.watch.state() == WatchState::Ok);
    CHECK(report.intendedBlackSeconds == 0.0);
    CHECK(report.meanLumaMin > 50.0 && report.meanLumaMax < 150.0);
}

void testUnintendedBlack() {
    Clocked run;
    run.run(5.0, playing());
    const ProbeFrame black = flat(0);
    run.run(10.0, playing(), &black);
    CHECK(run.watch.state() == WatchState::Black);
    WatchState alarm = WatchState::Ok;
    CHECK(run.watch.takeAlarm(alarm) && alarm == WatchState::Black);
    CHECK(!run.watch.takeAlarm(alarm));
    CHECK(run.watch.report().blackAlarms == 1);
    run.run(5.0, playing());
    CHECK(run.watch.state() == WatchState::Ok);
    double back = 0.0;
    CHECK(run.watch.takeRecovery(back));
    CHECK(near(back, 10.0, 0.15));
    const WatchReport& report = run.watch.report();
    CHECK(report.blackAlarms == 1);
    CHECK(near(report.blackSeconds, 10.0, 0.15));
    CHECK(near(report.longestBlackSeconds, 10.0, 0.15));
    CHECK(report.recoveries == 1);
    CHECK(near(report.recoverySecondsMax, 10.0, 0.15));
    CHECK(near(report.recoverySecondsAvg(), 10.0, 0.15));
    CHECK(report.freezeAlarms == 0);
    CHECK(!report.ok());
    CHECK(report.events.size() == 1 && report.events[0].kind == WatchKind::Black && report.events[0].ended == WatchEnd::Recovered);
    CHECK(near(report.events[0].startSeconds, 5.0, 0.15));
}

void testBlackShorterThanThreshold() {
    Clocked run;
    run.run(5.0, playing());
    const ProbeFrame black = flat(0);
    run.run(2.5, playing(), &black);
    run.run(5.0, playing());
    CHECK(run.watch.report().blackAlarms == 0);
    CHECK(run.watch.report().ok());
    CHECK(run.watch.report().events.empty());
    CHECK(run.watch.report().blackSamples == 25);
}

void testBlackoutKey() {
    Clocked run;
    run.run(5.0, playing());
    WatchContext blackout;
    blackout.blackout = true;
    const ProbeFrame black = flat(0);
    run.run(30.0, blackout, &black);
    CHECK(run.watch.state() == WatchState::Ok);
    run.run(0.5, playing(), &black);
    run.run(20.0, playing());
    const WatchReport& report = run.watch.report();
    CHECK(report.blackAlarms == 0 && report.freezeAlarms == 0);
    CHECK(report.ok());
    CHECK(near(report.intendedBlackSeconds, 29.9, 0.3));
}

void testBlackoutReleaseDelayWithinGrace() {
    Clocked run;
    run.run(5.0, playing());
    WatchContext blackout;
    blackout.blackout = true;
    const ProbeFrame black = flat(0);
    run.run(5.0, blackout, &black);
    run.run(0.9, playing(), &black);
    run.run(5.0, playing());
    CHECK(run.watch.report().ok());
    Clocked longer;
    longer.run(5.0, playing());
    longer.run(5.0, blackout, &black);
    longer.run(8.0, playing(), &black);
    CHECK(longer.watch.report().blackAlarms == 1);
}

void testFadeToBlack() {
    Clocked run;
    run.run(5.0, playing());
    run.runScaled(4.0, playing(), 1.0, 0.0);
    WatchContext dark;
    dark.masterDark = true;
    const ProbeFrame black = flat(0);
    run.run(10.0, dark, &black);
    run.runScaled(3.0, playing(), 0.0, 1.0);
    run.run(5.0, playing());
    const WatchReport& report = run.watch.report();
    CHECK(report.blackAlarms == 0 && report.freezeAlarms == 0);
    CHECK(report.ok());
    CHECK(report.events.empty());
}

void testFadeWithLateContext() {
    Clocked run;
    run.run(5.0, playing());
    run.runScaled(4.0, playing(), 1.0, 0.0);
    const ProbeFrame black = flat(0);
    run.run(1.0, playing(), &black);
    WatchContext dark;
    dark.masterDark = true;
    run.run(5.0, dark, &black);
    run.run(5.0, playing());
    CHECK(run.watch.report().ok());
}

void testFadeByLayerOpacity() {
    Clocked run;
    run.run(5.0, playing());
    WatchContext empty;
    empty.nothingShows = true;
    empty.motionExpected = false;
    const ProbeFrame black = flat(0);
    run.run(10.0, empty, &black);
    run.run(5.0, playing());
    CHECK(run.watch.report().ok());
}

void testFreeze() {
    Clocked run;
    run.run(5.0, playing());
    const ProbeFrame held = moving(999);
    run.run(8.0, playing(), &held);
    CHECK(run.watch.state() == WatchState::Frozen);
    WatchState alarm = WatchState::Ok;
    CHECK(run.watch.takeAlarm(alarm) && alarm == WatchState::Frozen);
    run.run(3.0, playing());
    CHECK(run.watch.state() == WatchState::Ok);
    const WatchReport& report = run.watch.report();
    CHECK(report.freezeAlarms == 1 && report.blackAlarms == 0);
    CHECK(near(report.longestFreezeSeconds, 8.0, 0.25));
    CHECK(near(report.frozenSeconds, 8.0, 0.25));
    CHECK(report.recoveries == 1);
    CHECK(near(report.recoverySecondsMax, 8.0, 0.25));
    CHECK(report.events.size() == 1 && report.events[0].kind == WatchKind::Freeze && !report.events[0].stallCause);
    CHECK(!report.ok());
}

void testFreezeBelowThreshold() {
    Clocked run;
    run.run(5.0, playing());
    const ProbeFrame held = moving(999);
    run.run(4.0, playing(), &held);
    run.run(5.0, playing());
    CHECK(run.watch.report().ok());
}

void testStallBecomesFreezeWithStallCause() {
    Clocked run;
    run.run(5.0, playing());
    run.now += 6.0;
    run.run(2.0, playing());
    const WatchReport& report = run.watch.report();
    CHECK(report.stalls == 1);
    CHECK(near(report.longestStallSeconds, 6.1, 0.15));
    CHECK(report.freezeAlarms == 1);
    CHECK(near(report.longestFreezeSeconds, 6.1, 0.2));
    CHECK(report.recoveries == 1);
    bool found = false;
    for (const WatchEvent& event : report.events) {
        if (event.kind == WatchKind::Freeze && event.stallCause && event.ended == WatchEnd::Recovered) {
            found = true;
        }
    }
    CHECK(found);
    CHECK(!report.ok());
}

void testShortStallOnlyCounted() {
    Clocked run;
    run.run(5.0, playing());
    run.now += 1.6;
    run.run(2.0, playing());
    const WatchReport& report = run.watch.report();
    CHECK(report.stalls == 1);
    CHECK(near(report.longestStallSeconds, 1.7, 0.15));
    CHECK(report.freezeAlarms == 0);
    CHECK(report.ok());
}

void testNoStallBelowThreshold() {
    Clocked run;
    run.run(5.0, playing());
    run.now += 0.7;
    run.run(2.0, playing());
    CHECK(run.watch.report().stalls == 0);
}

void testPausedAndStill() {
    Clocked run;
    run.run(5.0, playing());
    WatchContext paused;
    paused.paused = true;
    const ProbeFrame held = moving(7);
    run.run(30.0, paused, &held);
    WatchContext still;
    still.motionExpected = false;
    run.run(30.0, still, &held);
    run.run(5.0, playing());
    const WatchReport& report = run.watch.report();
    CHECK(report.freezeAlarms == 0 && report.blackAlarms == 0);
    CHECK(report.ok());
}

void testDimSceneIsNotBlack() {
    Clocked run;
    run.run(5.0, playing());
    const ProbeFrame dim = flat(6);
    ProbeFrame varying = dim;
    for (int i = 0; i < 100; ++i) {
        varying.luma[0] = static_cast<std::uint8_t>(6 + (i % 3));
        run.watch.feed(run.now, varying, playing());
        run.now += 0.1;
    }
    run.run(5.0, playing());
    CHECK(run.watch.report().blackAlarms == 0);
}

void testSlowFadeIsNoFreeze() {
    Clocked run;
    for (int i = 0; i < 400; ++i) {
        run.watch.feed(run.now, flat(60 + i / 30), playing());
        run.now += 0.1;
    }
    CHECK(run.watch.report().freezeAlarms == 0);
    Clocked slower;
    for (int i = 0; i < 400; ++i) {
        slower.watch.feed(slower.now, flat(60 + i / 60), playing());
        slower.now += 0.1;
    }
    CHECK(slower.watch.report().freezeAlarms >= 1);
    Clocked sub;
    for (int i = 0; i < 400; ++i) {
        ProbeFrame frame = flat(60);
        frame.luma[0] = static_cast<std::uint8_t>(60 + i / 30);
        sub.watch.feed(sub.now, frame, playing());
        sub.now += 0.1;
    }
    CHECK(sub.watch.report().freezeAlarms >= 1);
}

void testFreezeIgnoredWhileBlackout() {
    Clocked run;
    run.run(5.0, playing());
    WatchContext blackout;
    blackout.blackout = true;
    const ProbeFrame black = flat(0);
    run.run(40.0, blackout, &black);
    CHECK(run.watch.report().freezeAlarms == 0);
}

void testFinishWithOpenEpisodes() {
    Clocked run;
    run.run(5.0, playing());
    const ProbeFrame black = flat(0);
    run.run(10.0, playing(), &black);
    run.watch.finish(run.now);
    const WatchReport& report = run.watch.report();
    CHECK(report.blackAlarms == 1);
    CHECK(near(report.blackSeconds, 10.0, 0.2));
    CHECK(report.events.size() == 1 && report.events[0].ended == WatchEnd::Open);
    CHECK(report.recoveries == 0);

    Clocked frozen;
    frozen.run(5.0, playing());
    const ProbeFrame held = moving(3);
    frozen.run(9.0, playing(), &held);
    frozen.watch.finish(frozen.now);
    CHECK(frozen.watch.report().freezeAlarms == 1);
    CHECK(frozen.watch.report().events.size() == 1 && frozen.watch.report().events[0].ended == WatchEnd::Open);
    CHECK(near(frozen.watch.report().longestFreezeSeconds, 9.0, 0.25));
}

void testRebase() {
    Clocked run;
    run.run(5.0, playing());
    const ProbeFrame held = moving(21);
    run.run(7.0, playing(), &held);
    CHECK(run.watch.report().freezeAlarms == 1 && run.watch.state() == WatchState::Frozen);
    run.watch.rebase(run.now);
    CHECK(run.watch.state() == WatchState::Ok);
    CHECK(run.watch.report().events.size() == 1 && run.watch.report().events[0].ended == WatchEnd::Explained);
    run.now += 120.0;
    run.run(5.0, playing());
    CHECK(run.watch.report().stalls == 0);
    CHECK(run.watch.report().freezeAlarms == 1);
    const ProbeFrame black = flat(0);
    run.run(2.0, playing(), &black);
    run.watch.rebase(run.now);
    run.run(2.5, playing(), &black);
    CHECK(run.watch.report().blackAlarms == 0);
}

WatchContext withClock(double clock) {
    WatchContext context;
    context.clockSeconds = clock;
    return context;
}

void testFreezeFollowsTheShowClock() {
    const ProbeFrame held = moving(9);

    FrameWatch slowFixedStep;
    double now = 0.0;
    double clock = 0.0;
    for (int i = 0; i < 40; ++i) {
        slowFixedStep.feed(now, held, withClock(clock));
        now += 1.5;
        clock += 1.0 / 60.0;
    }
    CHECK(slowFixedStep.report().freezeAlarms == 0);
    CHECK(slowFixedStep.report().stalls >= 39);
    CHECK(slowFixedStep.report().ok());

    FrameWatch slowRealTime;
    now = 0.0;
    clock = 0.0;
    for (int i = 0; i < 10; ++i) {
        slowRealTime.feed(now, held, withClock(clock));
        now += 1.5;
        clock += 1.5;
    }
    CHECK(slowRealTime.report().freezeAlarms == 1);
    CHECK(slowRealTime.state() == WatchState::Frozen);

    FrameWatch fastFixedStep;
    now = 0.0;
    clock = 0.0;
    for (int i = 0; i < 100; ++i) {
        fastFixedStep.feed(now, held, withClock(clock));
        now += 0.1;
        clock += 0.1;
    }
    CHECK(fastFixedStep.report().freezeAlarms == 1);

    FrameWatch withoutClock;
    now = 0.0;
    for (int i = 0; i < 100; ++i) {
        withoutClock.feed(now, held, playing());
        now += 0.1;
    }
    CHECK(withoutClock.report().freezeAlarms == 1);
}

void testOneLongGapIsAFreezeWhateverTheClockSays() {
    FrameWatch watch;
    double now = 0.0;
    double clock = 0.0;
    for (int i = 0; i < 30; ++i) {
        watch.feed(now, moving(i), withClock(clock));
        now += 0.1;
        clock += 0.1;
    }
    now += 6.0;
    clock += 1.0 / 60.0;
    watch.feed(now, moving(40), withClock(clock));
    const WatchReport& report = watch.report();
    CHECK(report.freezeAlarms == 1);
    CHECK(report.stalls == 1 && near(report.longestStallSeconds, 6.1, 0.05));
    bool found = false;
    for (const WatchEvent& event : report.events) {
        found = found || (event.kind == WatchKind::Freeze && event.stallCause && event.alarmed && event.ended == WatchEnd::Recovered);
    }
    CHECK(found);

    FrameWatch shortGap;
    now = 0.0;
    clock = 0.0;
    for (int i = 0; i < 30; ++i) {
        shortGap.feed(now, moving(i), withClock(clock));
        now += 0.1;
        clock += 0.1;
    }
    now += 3.0;
    clock += 1.0 / 60.0;
    shortGap.feed(now, moving(50), withClock(clock));
    CHECK(shortGap.report().freezeAlarms == 0 && shortGap.report().stalls == 1);
}

void testShowClockJumpingBack() {
    const ProbeFrame held = moving(14);
    FrameWatch watch;
    double now = 0.0;
    double clock = 5.0;
    for (int i = 0; i < 70; ++i) {
        watch.feed(now, held, withClock(clock));
        now += 0.1;
        clock += 0.1;
        if (i == 19) {
            clock = 0.0;
        }
    }
    CHECK(watch.report().freezeAlarms == 1);
    CHECK(watch.report().stalls == 0);
}

void testEventListKeepsAlarmsBesideManyStalls() {
    FrameWatch watch;
    double now = 0.0;
    for (int i = 0; i < 300; ++i) {
        watch.feed(now, moving(i), playing());
        now += 1.1;
    }
    const ProbeFrame held = moving(7);
    for (int i = 0; i < 80; ++i) {
        watch.feed(now, held, playing());
        now += 0.1;
    }
    watch.finish(now);
    const WatchReport& report = watch.report();
    CHECK(report.stalls == 300);
    CHECK(report.freezeAlarms == 1);
    size_t plain = 0;
    size_t alarmed = 0;
    for (const WatchEvent& event : report.events) {
        plain += event.alarmed ? 0 : 1;
        alarmed += event.alarmed ? 1 : 0;
    }
    CHECK(plain == 100);
    CHECK(alarmed == 1);
    CHECK(report.events.back().kind == WatchKind::Freeze && report.events.back().ended == WatchEnd::Open);
}

void testSecondEpisodeAfterRecovery() {
    Clocked run;
    const ProbeFrame black = flat(0);
    for (int round = 0; round < 3; ++round) {
        run.run(4.0, playing());
        run.run(6.0, playing(), &black);
    }
    run.run(4.0, playing());
    CHECK(run.watch.report().blackAlarms == 3);
    CHECK(run.watch.report().recoveries == 3);
    CHECK(run.watch.report().events.size() == 3);
}

void testTightParameters() {
    FrameWatchParams params;
    params.blackSeconds = 0.5;
    params.freezeSeconds = 0.5;
    params.stallSeconds = 0.3;
    params.graceSeconds = 0.0;
    Clocked run(params);
    run.run(2.0, playing());
    const ProbeFrame black = flat(0);
    run.run(1.0, playing(), &black);
    run.run(2.0, playing());
    CHECK(run.watch.report().blackAlarms == 1);
    const ProbeFrame held = moving(5);
    run.run(1.0, playing(), &held);
    run.run(1.0, playing());
    CHECK(run.watch.report().freezeAlarms >= 1);
}

void testMixedBlackAndFreezeOverlap() {
    Clocked run;
    run.run(3.0, playing());
    const ProbeFrame black = flat(0);
    run.run(12.0, playing(), &black);
    CHECK(run.watch.report().blackAlarms == 1);
    CHECK(run.watch.report().freezeAlarms == 0);
    run.run(3.0, playing());
    CHECK(run.watch.state() == WatchState::Ok);
    CHECK(run.watch.report().recoveries == 1);
    Clocked frozenThenBlack;
    frozenThenBlack.run(3.0, playing());
    const ProbeFrame held = moving(11);
    frozenThenBlack.run(8.0, playing(), &held);
    CHECK(frozenThenBlack.watch.report().freezeAlarms == 1);
    frozenThenBlack.run(8.0, playing(), &black);
    CHECK(frozenThenBlack.watch.report().blackAlarms == 1);
    CHECK(frozenThenBlack.watch.report().events.size() == 1);
    CHECK(frozenThenBlack.watch.report().events[0].kind == WatchKind::Freeze && frozenThenBlack.watch.report().events[0].ended == WatchEnd::Explained);
}

void testJsonFields() {
    Clocked run;
    run.run(5.0, playing());
    const ProbeFrame black = flat(0);
    run.run(6.0, playing(), &black);
    run.run(3.0, playing());
    const nlohmann::json json = frameWatchJson(run.watch.report(), run.watch.params());
    for (const char* key : {"params", "samples", "meanLuma", "blackAlarms", "blackSeconds", "longestBlackSeconds", "intendedBlackSeconds", "freezeAlarms", "frozenSeconds", "longestFreezeSeconds", "stalls", "longestStallSeconds", "recoveries", "recoverySecondsMax", "recoverySecondsAvg", "events", "ok"}) {
        CHECK(json.contains(key));
    }
    for (const char* key : {"blackLuma", "blackPeak", "blackSeconds", "freezeDifference", "freezeSeconds", "freezeClockFraction", "stallSeconds", "graceSeconds", "intervalSeconds"}) {
        CHECK(json["params"].contains(key));
    }
    for (const char* key : {"min", "avg", "max"}) {
        CHECK(json["meanLuma"].contains(key));
    }
    CHECK(json["events"].is_array() && json["events"].size() == 1);
    for (const char* key : {"kind", "startSeconds", "durationSeconds", "ended", "cause"}) {
        CHECK(json["events"][0].contains(key));
    }
    CHECK(json["events"][0]["kind"] == "black" && json["events"][0]["ended"] == "recovered" && json["events"][0]["cause"] == "picture");
    CHECK(json["ok"] == false);
    CHECK(json["blackAlarms"] == 1);
}

void testFaultSpec() {
    std::vector<SoakFault> faults;
    std::string error;
    CHECK(parseSoakFaults("", faults, error) && faults.empty());
    CHECK(parseSoakFaults("stall@10:3,black@20,freeze@30:2.5,blackout@40:1,fade@50:6,still@60", faults, error));
    CHECK(faults.size() == 6);
    CHECK(faults[0].kind == SoakFaultKind::Stall && faults[0].at == 10.0 && faults[0].seconds == 3.0);
    CHECK(faults[1].kind == SoakFaultKind::Black && faults[1].seconds == soakFaultDefaultSeconds(SoakFaultKind::Black));
    CHECK(faults[2].kind == SoakFaultKind::Freeze && faults[2].seconds == 2.5);
    CHECK(faults[5].kind == SoakFaultKind::Still && faults[5].at == 60.0);
    CHECK(!parseSoakFaults("explode@1", faults, error));
    CHECK(!error.empty());
    CHECK(faults.size() == 6);
    CHECK(!parseSoakFaults("stall", faults, error));
    CHECK(!parseSoakFaults("stall@x", faults, error));
    CHECK(!parseSoakFaults("stall@5:0", faults, error));
    CHECK(!parseSoakFaults("stall@-1", faults, error));
    CHECK(!parseSoakFaults("stall@5:601", faults, error));
    std::string many;
    for (int i = 0; i < 40; ++i) {
        many += std::string(i > 0 ? "," : "") + "black@" + std::to_string(i);
    }
    CHECK(!parseSoakFaults(many, faults, error));
    const SoakFault fault{SoakFaultKind::Fade, 10.0, 6.0};
    CHECK(!soakFaultActive(fault, 9.99) && soakFaultActive(fault, 10.0) && soakFaultActive(fault, 15.99) && !soakFaultActive(fault, 16.0));
    CHECK(soakFaultFadeLevel(fault, 9.0) == 1.0);
    CHECK(near(soakFaultFadeLevel(fault, 11.5), 0.5, 1e-9));
    CHECK(soakFaultFadeLevel(fault, 13.0) == 0.0);
    CHECK(soakFaultFadeLevel(fault, 15.0) == 0.0);
    CHECK(soakFaultFadeLevel(fault, 16.0) == 1.0);
    for (int i = 0; i < kSoakFaultKindCount; ++i) {
        CHECK(std::string(soakFaultName(static_cast<SoakFaultKind>(i))).size() > 0);
    }
}

void testMemoryWatch() {
    const MemoryWatchParams params;
    CHECK(memoryLowLimit(8192 * kMiB, params) == 512 * kMiB);
    CHECK(memoryLowLimit(32768 * kMiB, params) == static_cast<unsigned long long>(32768.0 * 1048576.0 * 0.05));
    CHECK(memoryLowLimit(131072 * kMiB, params) == 4096 * kMiB);
    CHECK(memoryLowLimit(1024 * kMiB, params) == 512 * kMiB);

    MemoryWatch unknown;
    unknown.update(0, 100 * kMiB);
    CHECK(unknown.level() == MemoryLevel::Unknown);
    unknown.update(8192 * kMiB, 0);
    CHECK(unknown.level() == MemoryLevel::Unknown);
    unknown.update(8192 * kMiB, 9000 * kMiB);
    CHECK(unknown.level() == MemoryLevel::Unknown);
    MemoryLevel change = MemoryLevel::Ok;
    CHECK(!unknown.takeChange(change));

    MemoryWatch watch;
    watch.update(8192 * kMiB, 4000 * kMiB);
    CHECK(watch.level() == MemoryLevel::Ok);
    CHECK(!watch.takeChange(change));
    watch.update(8192 * kMiB, 300 * kMiB);
    CHECK(watch.level() == MemoryLevel::Low && watch.lowEvents() == 1);
    CHECK(watch.takeChange(change) && change == MemoryLevel::Low);
    CHECK(!watch.takeChange(change));
    watch.update(8192 * kMiB, 600 * kMiB);
    watch.update(8192 * kMiB, 700 * kMiB);
    watch.update(8192 * kMiB, 400 * kMiB);
    CHECK(watch.level() == MemoryLevel::Low && watch.lowEvents() == 1);
    CHECK(!watch.takeChange(change));
    watch.update(8192 * kMiB, 800 * kMiB);
    CHECK(watch.level() == MemoryLevel::Ok);
    CHECK(watch.takeChange(change) && change == MemoryLevel::Ok);
    watch.update(8192 * kMiB, 500 * kMiB);
    CHECK(watch.level() == MemoryLevel::Low && watch.lowEvents() == 2);
    CHECK(watch.minAvailableBytes() == 300 * kMiB);
    CHECK(watch.limitBytes() == 512 * kMiB);

    MemoryWatch lowAtStart;
    lowAtStart.update(8192 * kMiB, 100 * kMiB);
    CHECK(lowAtStart.level() == MemoryLevel::Low);
    CHECK(lowAtStart.takeChange(change) && change == MemoryLevel::Low);

    MemoryWatch edge;
    edge.update(8192 * kMiB, 512 * kMiB);
    CHECK(edge.level() == MemoryLevel::Ok);
    edge.update(8192 * kMiB, 512 * kMiB - 1);
    CHECK(edge.level() == MemoryLevel::Low);
}

void testWatchdogDetectsAStall() {
    StallWatchdog dog;
    std::atomic<int> notices{0};
    std::atomic<double> noticeSeconds{0.0};
    dog.start(0.15, 0.02, [&](double silent) {
        ++notices;
        noticeSeconds.store(silent);
    });
    CHECK(dog.running());
    const auto beatFor = [&](double seconds) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (std::chrono::steady_clock::now() < end) {
            dog.beat();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    };
    beatFor(0.4);
    CHECK(notices.load() == 0 && !dog.stalled() && dog.alarms() == 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    CHECK(dog.stalled());
    CHECK(notices.load() == 1);
    CHECK(dog.alarms() == 1);
    CHECK(noticeSeconds.load() >= 0.15);
    dog.beat();
    CHECK(!dog.stalled());
    double resumed = 0.0;
    CHECK(dog.takeResume(resumed));
    CHECK(resumed >= 0.6 && resumed < 5.0);
    CHECK(!dog.takeResume(resumed));
    beatFor(0.3);
    CHECK(dog.alarms() == 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    CHECK(dog.alarms() == 2);
    dog.stop();
    CHECK(!dog.running());
    dog.stop();
}

void testWatchdogStopsQuickly() {
    const auto start = std::chrono::steady_clock::now();
    {
        StallWatchdog dog;
        dog.start(30.0, 5.0, nullptr);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    CHECK(took < 2.0);
}

}

int main() {
    testProbeMath();
    testSpec();
    testNormalScene();
    testUnintendedBlack();
    testBlackShorterThanThreshold();
    testBlackoutKey();
    testBlackoutReleaseDelayWithinGrace();
    testFadeToBlack();
    testFadeWithLateContext();
    testFadeByLayerOpacity();
    testFreeze();
    testFreezeBelowThreshold();
    testStallBecomesFreezeWithStallCause();
    testShortStallOnlyCounted();
    testNoStallBelowThreshold();
    testPausedAndStill();
    testDimSceneIsNotBlack();
    testSlowFadeIsNoFreeze();
    testFreezeIgnoredWhileBlackout();
    testFinishWithOpenEpisodes();
    testRebase();
    testFreezeFollowsTheShowClock();
    testOneLongGapIsAFreezeWhateverTheClockSays();
    testShowClockJumpingBack();
    testEventListKeepsAlarmsBesideManyStalls();
    testSecondEpisodeAfterRecovery();
    testTightParameters();
    testMixedBlackAndFreezeOverlap();
    testJsonFields();
    testFaultSpec();
    testMemoryWatch();
    testWatchdogDetectsAStall();
    testWatchdogStopsQuickly();
    return testing::finish();
}
