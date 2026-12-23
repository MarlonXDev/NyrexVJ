#include "check.hpp"
#include "control/control_targets.hpp"
#include "core/clip_autopilot.hpp"
#include "core/clip_transport.hpp"
#include "core/composition.hpp"
#include "core/cell_files.hpp"
#include "core/collab_bridge.hpp"
#include "core/composition_shape.hpp"
#include "core/edit_history.hpp"
#include "core/launch_quantizer.hpp"
#include "core/media_manager.hpp"
#include "core/plan_clock.hpp"
#include "core/playhead.hpp"
#include "core/preset.hpp"
#include "core/routing.hpp"
#include "core/shape_targets.hpp"
#include "core/show_schedule.hpp"
#include "render/clip_library.hpp"

#include <nlohmann/json.hpp>
#include <filesystem>

#ifndef _WIN32
#include <pthread.h>
#endif

#include <cmath>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace nvj;

namespace {

std::array<int, kColumnCount> cellsOf(std::initializer_list<int> filled) {
    std::array<int, kColumnCount> cells;
    cells.fill(-1);
    for (int c : filled) {
        cells[static_cast<size_t>(c)] = c + 10;
    }
    return cells;
}

FollowAction action(FollowKind kind, FollowTime time = FollowTime::Beats, int amount = 4, int repeats = 1, int target = 0) {
    FollowAction result;
    result.kind = kind;
    result.time = time;
    result.amount = amount;
    result.repeats = repeats;
    result.target = target;
    return result;
}

void testNames() {
    for (int i = 0; i < kTriggerModeCount; ++i) {
        CHECK(static_cast<int>(triggerModeFromName(triggerModeName(static_cast<TriggerMode>(i)))) == i);
    }
    for (int i = 0; i < kStartModeCount; ++i) {
        CHECK(static_cast<int>(startModeFromName(startModeName(static_cast<StartMode>(i)))) == i);
    }
    for (int i = 0; i < kFollowKindCount; ++i) {
        CHECK(static_cast<int>(followKindFromName(followKindName(static_cast<FollowKind>(i)))) == i);
    }
    for (int i = 0; i < kFollowTimeCount; ++i) {
        CHECK(static_cast<int>(followTimeFromName(followTimeName(static_cast<FollowTime>(i)))) == i);
    }
    CHECK(triggerModeFromName("nonsense") == TriggerMode::Normal);
    CHECK(followKindFromName("") == FollowKind::Inherit);
    CHECK(startModeFromName("x") == StartMode::Restart);
    CHECK(followTimeFromName("x") == FollowTime::Beats);
    CHECK(std::string(followKindName(static_cast<FollowKind>(99))) == "inherit");
}

void testClamp() {
    FollowAction wild;
    wild.kind = static_cast<FollowKind>(99);
    wild.time = static_cast<FollowTime>(-4);
    wild.amount = 100000;
    wild.repeats = -3;
    wild.target = 77;
    const FollowAction clean = clampedFollow(wild, kColumnCount);
    CHECK(clean.kind == FollowKind::Bag);
    CHECK(clean.time == FollowTime::End);
    CHECK(clean.amount == kMaxFollowAmount);
    CHECK(clean.repeats == 1);
    CHECK(clean.target == kColumnCount - 1);
    ClipTransport transport;
    transport.quantize = 40;
    transport.mode = static_cast<TriggerMode>(9);
    const ClipTransport fixed = clampedTransport(transport, kColumnCount);
    CHECK(fixed.quantize == kQuantizeGridCount - 1);
    CHECK(fixed.mode == TriggerMode::Piano);
    transport.quantize = -40;
    CHECK(clampedTransport(transport, kColumnCount).quantize == kTransportGridInherit);
    CHECK(ClipTransport{}.isDefault());
    ClipTransport changed;
    changed.ignoreColumn = true;
    CHECK(!changed.isDefault());
}

void testChoose() {
    const auto cells = cellsOf({1, 3, 4, 7});
    const int* data = cells.data();
    CHECK(chooseFollowTarget(data, kColumnCount, 1, action(FollowKind::Next), 0) == 3);
    CHECK(chooseFollowTarget(data, kColumnCount, 3, action(FollowKind::Next), 0) == 4);
    CHECK(chooseFollowTarget(data, kColumnCount, 7, action(FollowKind::Next), 0) == 1);
    CHECK(chooseFollowTarget(data, kColumnCount, 1, action(FollowKind::Previous), 0) == 7);
    CHECK(chooseFollowTarget(data, kColumnCount, 4, action(FollowKind::Previous), 0) == 3);
    CHECK(chooseFollowTarget(data, kColumnCount, 5, action(FollowKind::Next), 0) == 7);
    CHECK(chooseFollowTarget(data, kColumnCount, 0, action(FollowKind::Previous), 0) == 7);
    CHECK(chooseFollowTarget(data, kColumnCount, 4, action(FollowKind::First), 0) == 1);
    CHECK(chooseFollowTarget(data, kColumnCount, 4, action(FollowKind::Last), 0) == 7);
    CHECK(chooseFollowTarget(data, kColumnCount, 4, action(FollowKind::Target, FollowTime::Beats, 4, 1, 3), 0) == 3);
    CHECK(chooseFollowTarget(data, kColumnCount, 4, action(FollowKind::Target, FollowTime::Beats, 4, 1, 2), 0) == 3);
    CHECK(chooseFollowTarget(data, kColumnCount, 4, action(FollowKind::Target, FollowTime::Beats, 4, 1, 5), 0) == 7);
    CHECK(chooseFollowTarget(data, 8, 4, action(FollowKind::Target, FollowTime::Beats, 4, 1, 99), 0) == 7);
    CHECK(chooseFollowTarget(data, kColumnCount, 4, action(FollowKind::Hold), 0) == -1);
    CHECK(chooseFollowTarget(data, kColumnCount, 4, action(FollowKind::Inherit), 0) == -1);
    CHECK(chooseFollowTarget(nullptr, kColumnCount, 4, action(FollowKind::Next), 0) == -1);

    const auto single = cellsOf({2});
    CHECK(chooseFollowTarget(single.data(), kColumnCount, 2, action(FollowKind::Next), 0) == 2);
    CHECK(chooseFollowTarget(single.data(), kColumnCount, 2, action(FollowKind::Previous), 0) == 2);
    CHECK(chooseFollowTarget(single.data(), kColumnCount, 2, action(FollowKind::Random), 12345) == 2);
    const auto none = cellsOf({});
    CHECK(chooseFollowTarget(none.data(), kColumnCount, 2, action(FollowKind::Next), 0) == -1);
    CHECK(chooseFollowTarget(none.data(), kColumnCount, 2, action(FollowKind::Random), 7) == -1);
    CHECK(chooseFollowTarget(none.data(), kColumnCount, 0, action(FollowKind::Target), 7) == -1);

    std::set<int> seen;
    for (std::uint64_t r = 0; r < 200; ++r) {
        const int pick = chooseFollowTarget(data, kColumnCount, 3, action(FollowKind::Random), r * 2654435761ull);
        CHECK(pick == 1 || pick == 4 || pick == 7);
        seen.insert(pick);
    }
    CHECK(seen.size() == 3);
    seen.clear();
    for (std::uint64_t r = 0; r < 200; ++r) {
        seen.insert(chooseFollowTarget(data, kColumnCount, 0, action(FollowKind::Random), r * 40503ull + 1));
    }
    CHECK(seen.size() == 4);
}

void testRandom() {
    CHECK(followRandom(1, 0, 0) == followRandom(1, 0, 0));
    CHECK(followRandom(1, 0, 0) != followRandom(2, 0, 0));
    CHECK(followRandom(1, 0, 0) != followRandom(1, 1, 0));
    CHECK(followRandom(1, 0, 0) != followRandom(1, 0, 1));
    std::set<std::uint64_t> values;
    for (long long step = 0; step < 1000; ++step) {
        values.insert(followRandom(42, 2, step));
    }
    CHECK(values.size() == 1000);
    int low = 0;
    for (long long step = 0; step < 4000; ++step) {
        if (followRandom(9, 0, step) % 2 == 0) {
            ++low;
        }
    }
    CHECK(low > 1800 && low < 2200);
}

Playhead playheadFor(LoopMode loop, float speed, double duration = 4.0, double period = 0.04) {
    ClipPlayback playback;
    playback.loop = loop;
    playback.speed = speed;
    Playhead head;
    head.configure(playback, duration, period);
    head.restart();
    return head;
}

void testPlayheadPasses() {
    Playhead loop = playheadFor(LoopMode::Loop, 1.0f);
    CHECK(loop.passes() == 0);
    for (int i = 0; i < 95; ++i) {
        loop.advance(0.1, 0.0);
    }
    CHECK(loop.passes() == 2);

    Playhead jump = playheadFor(LoopMode::Loop, 1.0f);
    jump.advance(10.5, 0.0);
    CHECK(jump.passes() == 2);

    Playhead reverseLoop = playheadFor(LoopMode::Loop, -1.0f);
    for (int i = 0; i < 90; ++i) {
        reverseLoop.advance(0.1, 0.0);
    }
    CHECK(reverseLoop.passes() >= 2 && reverseLoop.passes() <= 3);

    Playhead pingpong = playheadFor(LoopMode::PingPong, 1.0f);
    for (int i = 0; i < 100; ++i) {
        pingpong.advance(0.1, 0.0);
    }
    CHECK(pingpong.passes() == 2);
    for (int i = 0; i < 100; ++i) {
        pingpong.advance(0.1, 0.0);
    }
    CHECK(pingpong.passes() == 5);

    Playhead pingpongBack = playheadFor(LoopMode::PingPong, -1.0f);
    for (int i = 0; i < 200; ++i) {
        pingpongBack.advance(0.1, 0.0);
    }
    CHECK(pingpongBack.passes() >= 4 && pingpongBack.passes() <= 6);

    Playhead hold = playheadFor(LoopMode::OnceHold, 1.0f);
    hold.advance(3.0, 0.0);
    CHECK(hold.passes() == 0);
    hold.advance(2.0, 0.0);
    CHECK(hold.finished());
    CHECK(hold.passes() == 1);
    hold.advance(5.0, 0.0);
    CHECK(hold.passes() == 1);

    Playhead stopBackwards = playheadFor(LoopMode::OnceStop, -1.0f);
    stopBackwards.advance(1.0, 0.0);
    CHECK(stopBackwards.passes() == 0);
    stopBackwards.advance(4.0, 0.0);
    CHECK(stopBackwards.finished());
    CHECK(stopBackwards.passes() == 1);
    stopBackwards.restart();
    CHECK(stopBackwards.passes() == 0);
    CHECK(!stopBackwards.finished());

    Playhead scrub = playheadFor(LoopMode::Loop, 1.0f);
    scrub.advance(5.0, 0.0);
    CHECK(scrub.passes() == 1);
    scrub.seek(0.5);
    scrub.step(3);
    CHECK(scrub.passes() == 1);

    ClipPlayback beats;
    beats.syncBeats = 4.0f;
    Playhead synced;
    synced.configure(beats, 4.0, 0.04);
    synced.restart();
    synced.advance(0.0, 9.0);
    CHECK(synced.passes() == 2);

    Playhead paused = playheadFor(LoopMode::Loop, 0.0f);
    paused.advance(100.0, 0.0);
    CHECK(paused.passes() == 0);
}

AutopilotLayer view(const std::array<int, kColumnCount>& cells, int column, std::uint32_t triggers, double clock, const FollowAction& follow, long long passes = 0, bool hasEnd = false) {
    AutopilotLayer result;
    result.playing = column >= 0;
    result.column = column;
    result.triggers = triggers;
    result.clock = clock;
    result.passes = passes;
    result.hasEnd = hasEnd;
    result.action = follow;
    result.cells = cells.data();
    return result;
}

std::vector<AutopilotDue> run(AutopilotScheduler& scheduler, double beat, double now, const std::array<AutopilotLayer, kLayerCount>& layers, bool usable = true) {
    std::vector<AutopilotDue> due;
    scheduler.update(beat, usable, now, layers, due);
    return due;
}

void testSchedulerBeats() {
    const auto cells = cellsOf({0, 1, 2, 3});
    AutopilotScheduler scheduler;
    std::array<AutopilotLayer, kLayerCount> layers{};
    const FollowAction next = action(FollowKind::Next, FollowTime::Beats, 8);
    scheduler.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, next);
    CHECK(run(scheduler, 0.0, 0.0, layers).empty());
    CHECK(run(scheduler, 7.9, 1.0, layers).empty());
    std::vector<AutopilotDue> due = run(scheduler, 8.0, 2.0, layers);
    CHECK(due.size() == 1);
    CHECK(due.size() == 1 && due[0].layer == 0 && due[0].column == 1);
    CHECK(scheduler.waiting(0));
    CHECK(run(scheduler, 8.1, 2.1, layers).empty());
    CHECK(run(scheduler, 20.0, 2.2, layers).empty());
    CHECK(scheduler.issued() == 1);

    scheduler.arm(0, 1, 2, 8.2, 0.0, 0, true);
    layers[0] = view(cells, 1, 2, 0.0, next);
    CHECK(!scheduler.waiting(0));
    CHECK(scheduler.step(0) == 1);
    CHECK(run(scheduler, 16.1, 3.0, layers).empty());
    due = run(scheduler, 16.2, 4.0, layers);
    CHECK(due.size() == 1 && due[0].column == 2);

    AutopilotScheduler repeating;
    const FollowAction twice = action(FollowKind::Next, FollowTime::Beats, 4, 2);
    repeating.arm(1, 0, 1, 10.0, 0.0, 0, false);
    layers[1] = view(cells, 0, 1, 0.0, twice);
    CHECK(run(repeating, 17.9, 0.0, layers).empty());
    CHECK(run(repeating, 18.0, 0.0, layers).size() == 1);

    AutopilotScheduler stopped;
    stopped.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, next);
    CHECK(run(stopped, 100.0, 0.0, layers, false).empty());
    CHECK(run(stopped, 100.0, 0.0, layers, true).size() == 1);
}

void testSchedulerFrames() {
    const auto cells = cellsOf({0, 1});
    AutopilotScheduler scheduler;
    std::array<AutopilotLayer, kLayerCount> layers{};
    const FollowAction frames = action(FollowKind::Next, FollowTime::Frames, 60);
    scheduler.arm(2, 0, 1, 0.0, 5.0, 0, false);
    layers[2] = view(cells, 0, 1, 5.0, frames);
    layers[2].framePeriod = 1.0 / 30.0;
    CHECK(run(scheduler, 0.0, 0.0, layers).empty());
    layers[2].clock = 6.9;
    CHECK(run(scheduler, 100.0, 1.0, layers).empty());
    layers[2].clock = 7.0;
    CHECK(run(scheduler, 100.0, 1.1, layers).size() == 1);

    AutopilotScheduler second;
    layers[2].framePeriod = 1.0 / 60.0;
    layers[2].clock = 5.0;
    second.arm(2, 0, 1, 0.0, 5.0, 0, false);
    layers[2].clock = 5.99;
    CHECK(run(second, 0.0, 0.0, layers).empty());
    layers[2].clock = 6.0;
    CHECK(run(second, 0.0, 0.0, layers).size() == 1);

    AutopilotScheduler beatsStopped;
    layers[2].framePeriod = 0.0;
    beatsStopped.arm(2, 0, 1, 0.0, 0.0, 0, false);
    layers[2].clock = 2.0;
    CHECK(run(beatsStopped, 0.0, 0.0, layers, false).size() == 1);
}

void testSchedulerEnd() {
    const auto cells = cellsOf({0, 1, 2});
    AutopilotScheduler scheduler;
    std::array<AutopilotLayer, kLayerCount> layers{};
    const FollowAction end = action(FollowKind::Next, FollowTime::End, 1, 2);
    scheduler.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, end, 0, true);
    CHECK(run(scheduler, 0.0, 0.0, layers).empty());
    layers[0].passes = 1;
    CHECK(run(scheduler, 1.0, 0.1, layers).empty());
    layers[0].passes = 2;
    const std::vector<AutopilotDue> due = run(scheduler, 2.0, 0.2, layers);
    CHECK(due.size() == 1 && due[0].column == 1);

    AutopilotScheduler image;
    image.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, end, 99, false);
    CHECK(run(image, 5000.0, 9999.0, layers).empty());

    AutopilotScheduler restarted;
    restarted.arm(0, 0, 1, 0.0, 0.0, 7, false);
    layers[0] = view(cells, 0, 1, 0.0, end, 7, true);
    CHECK(run(restarted, 0.0, 0.0, layers).empty());
    layers[0].passes = 0;
    CHECK(run(restarted, 0.0, 0.1, layers).empty());
    layers[0].passes = 1;
    CHECK(run(restarted, 0.0, 0.2, layers).empty());
    layers[0].passes = 2;
    CHECK(run(restarted, 0.0, 0.3, layers).size() == 1);
}

void testSchedulerJumpsAndIntervention() {
    const auto cells = cellsOf({0, 1, 2, 3});
    const FollowAction next = action(FollowKind::Next, FollowTime::Beats, 4);
    std::array<AutopilotLayer, kLayerCount> layers{};

    AutopilotScheduler forward;
    forward.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, next);
    const std::vector<AutopilotDue> big = run(forward, 100000.0, 0.0, layers);
    CHECK(big.size() == 1);
    CHECK(run(forward, 200000.0, 0.1, layers).empty());

    AutopilotScheduler backward;
    backward.arm(0, 0, 1, 100.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, next);
    CHECK(run(backward, 103.0, 0.0, layers).empty());
    CHECK(run(backward, 10.0, 0.1, layers).empty());
    CHECK(backward.rebased() == 1);
    CHECK(run(backward, 13.9, 0.2, layers).empty());
    CHECK(run(backward, 14.0, 0.3, layers).size() == 1);

    AutopilotScheduler clockBack;
    const FollowAction frames = action(FollowKind::Next, FollowTime::Frames, 30);
    clockBack.arm(0, 0, 1, 0.0, 50.0, 0, false);
    layers[0] = view(cells, 0, 1, 50.0, frames);
    CHECK(run(clockBack, 0.0, 0.0, layers).empty());
    layers[0].clock = 0.5;
    CHECK(run(clockBack, 0.0, 0.1, layers).empty());
    layers[0].clock = 1.4;
    CHECK(run(clockBack, 0.0, 0.2, layers).empty());
    layers[0].clock = 1.5;
    CHECK(run(clockBack, 0.0, 0.3, layers).size() == 1);

    AutopilotScheduler manual;
    manual.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, next);
    CHECK(run(manual, 3.5, 0.0, layers).empty());
    layers[0] = view(cells, 2, 2, 0.0, next);
    CHECK(run(manual, 3.6, 0.1, layers).empty());
    CHECK(run(manual, 7.5, 0.2, layers).empty());
    const std::vector<AutopilotDue> after = run(manual, 7.7, 0.3, layers);
    CHECK(after.size() == 1 && after[0].column == 3);

    AutopilotScheduler sameColumn;
    sameColumn.arm(0, 1, 5, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 1, 5, 0.0, next);
    CHECK(run(sameColumn, 3.5, 0.0, layers).empty());
    layers[0] = view(cells, 1, 6, 0.0, next);
    CHECK(run(sameColumn, 3.6, 0.1, layers).empty());
    CHECK(run(sameColumn, 7.5, 0.2, layers).empty());
    CHECK(run(sameColumn, 7.7, 0.3, layers).size() == 1);

    AutopilotScheduler cleared;
    cleared.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, next);
    CHECK(run(cleared, 2.0, 0.0, layers).empty());
    layers[0] = view(cells, -1, 1, 0.0, next);
    CHECK(run(cleared, 50.0, 0.1, layers).empty());
    CHECK(!cleared.waiting(0));
    layers[0] = view(cells, 0, 3, 0.0, next);
    CHECK(run(cleared, 51.0, 0.2, layers).empty());
    CHECK(run(cleared, 54.9, 0.3, layers).empty());
    CHECK(run(cleared, 55.0, 0.4, layers).size() == 1);

    AutopilotScheduler empty;
    const auto nothing = cellsOf({});
    layers[0] = view(nothing, 3, 1, 0.0, next);
    layers[0].playing = true;
    CHECK(run(empty, 500.0, 0.0, layers).empty());
    CHECK(run(empty, 900.0, 0.0, layers).empty());

    AutopilotScheduler vanished;
    const auto single = cellsOf({2});
    layers[0] = view(single, 2, 1, 0.0, next);
    vanished.arm(0, 2, 1, 0.0, 0.0, 0, false);
    const std::vector<AutopilotDue> self = run(vanished, 4.0, 0.0, layers);
    CHECK(self.size() == 1 && self[0].column == 2);
}

void testSchedulerRetryAndIdle() {
    const auto cells = cellsOf({0, 1});
    const FollowAction next = action(FollowKind::Next, FollowTime::Beats, 4);
    std::array<AutopilotLayer, kLayerCount> layers{};
    AutopilotScheduler scheduler;
    scheduler.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, next);
    CHECK(run(scheduler, 4.0, 10.0, layers).size() == 1);
    CHECK(run(scheduler, 9.0, 20.0, layers).empty());
    CHECK(run(scheduler, 40.0, 10.0 + kAutopilotRetrySeconds - 0.1, layers).empty());
    CHECK(run(scheduler, 40.0, 10.0 + kAutopilotRetrySeconds + 0.1, layers).empty());
    CHECK(scheduler.retried() == 1);
    CHECK(run(scheduler, 44.0, 10.0 + kAutopilotRetrySeconds + 0.2, layers).size() == 1);
    CHECK(scheduler.issued() == 2);

    AutopilotScheduler inactive;
    layers[0] = view(cells, 0, 1, 0.0, action(FollowKind::Hold));
    CHECK(run(inactive, 1000.0, 0.0, layers).empty());
    layers[0] = view(cells, 0, 1, 0.0, action(FollowKind::Inherit));
    CHECK(run(inactive, 2000.0, 0.0, layers).empty());
    layers[0] = view(cells, -1, 1, 0.0, action(FollowKind::Next));
    CHECK(run(inactive, 3000.0, 0.0, layers).empty());

    AutopilotScheduler reset;
    reset.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, next);
    CHECK(run(reset, 3.9, 0.0, layers).empty());
    reset.reset();
    CHECK(run(reset, 4.5, 0.1, layers).empty());
    CHECK(run(reset, 8.4, 0.2, layers).empty());
    CHECK(run(reset, 8.5, 0.3, layers).size() == 1);
}

std::vector<int> randomSequence(std::uint32_t seed, int layerIndex, int steps) {
    const auto cells = cellsOf({0, 1, 2, 3, 4, 5});
    const FollowAction random = action(FollowKind::Random, FollowTime::Beats, 1);
    AutopilotScheduler scheduler;
    scheduler.setSeed(seed);
    std::array<AutopilotLayer, kLayerCount> layers{};
    int column = 0;
    std::uint32_t triggers = 1;
    double beat = 0.0;
    scheduler.arm(layerIndex, column, triggers, beat, 0.0, 0, false);
    std::vector<int> sequence;
    for (int i = 0; i < steps; ++i) {
        layers[static_cast<size_t>(layerIndex)] = view(cells, column, triggers, 0.0, random);
        beat += 1.0;
        const std::vector<AutopilotDue> due = run(scheduler, beat, beat, layers);
        if (due.empty()) {
            continue;
        }
        column = due[0].column;
        sequence.push_back(column);
        ++triggers;
        scheduler.arm(layerIndex, column, triggers, beat, 0.0, 0, true);
    }
    return sequence;
}

void testSeed() {
    const std::vector<int> a = randomSequence(5, 1, 40);
    const std::vector<int> b = randomSequence(5, 1, 40);
    const std::vector<int> c = randomSequence(6, 1, 40);
    const std::vector<int> d = randomSequence(5, 2, 40);
    CHECK(a.size() == 40);
    CHECK(a == b);
    CHECK(a != c);
    CHECK(a != d);
    bool repeats = false;
    for (size_t i = 1; i < a.size(); ++i) {
        repeats = repeats || a[i] == a[i - 1];
    }
    CHECK(!repeats);
    std::set<int> seen(a.begin(), a.end());
    CHECK(seen.size() == 6);
}

void testResolve() {
    Layer layer;
    layer.cells = {0, 1, 2, -1, -1, -1, -1, -1};
    CHECK(resolveFollow(layer, 0).kind == FollowKind::Hold);
    layer.autopilot = action(FollowKind::Next);
    CHECK(resolveFollow(layer, 0).kind == FollowKind::Next);
    layer.transport[1].follow = action(FollowKind::Hold);
    CHECK(resolveFollow(layer, 1).kind == FollowKind::Hold);
    CHECK(!resolveFollow(layer, 1).active());
    layer.transport[2].follow = action(FollowKind::Last, FollowTime::Frames, 12);
    CHECK(resolveFollow(layer, 2).kind == FollowKind::Last);
    CHECK(resolveFollow(layer, 2).amount == 12);
    CHECK(resolveFollow(layer, -1).kind == FollowKind::Hold);
    CHECK(resolveFollow(layer, kColumnCount).kind == FollowKind::Hold);
}

void testQuantizerOverride() {
    LaunchQuantizer quantizer;
    QuantizeClock clock;
    clock.beat = 1.5;
    clock.bpm = 120.0;
    clock.beatsPerBar = 4;
    std::vector<LaunchRequest> now;

    quantizer.setGrid(QuantizeGrid::Off);
    CHECK(quantizer.request({LaunchKind::Clip, 0, 1}, clock, 0.0, now, static_cast<int>(QuantizeGrid::Bar)));
    CHECK(now.empty());
    CHECK(quantizer.pending() == 1);
    std::vector<LaunchRequest> due;
    clock.beat = 3.9;
    quantizer.update(clock, 1.0, due);
    CHECK(due.empty());
    clock.beat = 4.0;
    quantizer.update(clock, 2.0, due);
    CHECK(due.size() == 1);

    quantizer.setGrid(QuantizeGrid::Bar);
    now.clear();
    clock.beat = 5.0;
    CHECK(!quantizer.request({LaunchKind::Clip, 1, 0}, clock, 3.0, now, static_cast<int>(QuantizeGrid::Off)));
    CHECK(now.size() == 1);

    now.clear();
    CHECK(quantizer.request({LaunchKind::Clip, 1, 2}, clock, 3.0, now));
    CHECK(quantizer.pending() == 1);
    quantizer.setGrid(QuantizeGrid::Off);
    due.clear();
    quantizer.update(clock, 3.1, due);
    CHECK(due.size() == 1);

    quantizer.setGrid(QuantizeGrid::Off);
    now.clear();
    clock.beat = 5.0;
    CHECK(quantizer.request({LaunchKind::Clip, 1, 2}, clock, 4.0, now, static_cast<int>(QuantizeGrid::Bar)));
    quantizer.setGrid(QuantizeGrid::Beat);
    due.clear();
    quantizer.update(clock, 4.1, due);
    CHECK(due.empty());
    CHECK(quantizer.pending() == 1);
    CHECK(!quantizer.cancelClip(0));
    CHECK(!quantizer.cancelClip(1, 3));
    CHECK(quantizer.cancelClip(1, 2));
    CHECK(quantizer.pending() == 0);
    CHECK(quantizer.cancelled() == 1);

    CHECK(quantizer.request({LaunchKind::Clip, 3, 4}, clock, 5.0, now, static_cast<int>(QuantizeGrid::Bar)));
    CHECK(quantizer.request({LaunchKind::Clip, 3, 5}, clock, 5.0, now, static_cast<int>(QuantizeGrid::Bar)));
    CHECK(quantizer.pending() == 1);
    CHECK(quantizer.cancelClip(3));
    CHECK(quantizer.pending() == 0);

    clock.usable = false;
    now.clear();
    CHECK(!quantizer.request({LaunchKind::Clip, 2, 2}, clock, 6.0, now, static_cast<int>(QuantizeGrid::Bar)));
    CHECK(now.size() == 1);
    CHECK(quantizer.executedAfterClockLoss() >= 1);

    now.clear();
    clock.usable = true;
    CHECK(!quantizer.request({LaunchKind::Clip, 2, 2}, clock, 6.0, now, 77));
    CHECK(quantizer.pending() == 0 || quantizer.pending() == 1);
}

Composition busyComposition() {
    Composition comp;
    comp.autopilotSeed = 4242;
    Layer& layer = comp.layers[1];
    layer.cells[0] = 0;
    layer.cells[1] = 1;
    layer.cells[2] = 2;
    layer.autopilot = action(FollowKind::Random, FollowTime::Beats, 16, 2);
    ClipTransport a;
    a.mode = TriggerMode::Toggle;
    a.start = StartMode::Continue;
    a.quantize = static_cast<int>(QuantizeGrid::TwoBars);
    a.ignoreColumn = true;
    a.follow = action(FollowKind::Target, FollowTime::End, 1, 3, 2);
    layer.transport[0] = a;
    ClipTransport b;
    b.mode = TriggerMode::Piano;
    b.quantize = static_cast<int>(QuantizeGrid::Off);
    b.follow = action(FollowKind::Hold);
    layer.transport[1] = b;
    ClipTransport c;
    c.follow = action(FollowKind::Previous, FollowTime::Frames, 90);
    layer.transport[2] = c;
    return comp;
}

void testPreset() {
    Composition plain;
    const std::string plainText = compositionToJson(plain);
    CHECK(plainText.find("transport") == std::string::npos);
    CHECK(plainText.find("autopilot") == std::string::npos);

    const Composition comp = busyComposition();
    const std::string text = compositionToJson(comp);
    CHECK(text.find("autopilotSeed") != std::string::npos);
    Composition loaded;
    std::string error;
    CHECK(compositionFromJson(text, loaded, error));
    CHECK(loaded.autopilotSeed == 4242);
    for (int l = 0; l < kLayerCount; ++l) {
        CHECK(loaded.layers[static_cast<size_t>(l)].transport == comp.layers[static_cast<size_t>(l)].transport);
        CHECK(loaded.layers[static_cast<size_t>(l)].autopilot == comp.layers[static_cast<size_t>(l)].autopilot);
    }
    CHECK(compositionToJson(loaded) == text);

    nlohmann::json doc = nlohmann::json::parse(plainText);
    doc["autopilotSeed"] = "oops";
    doc["layers"][0]["transport"] = nlohmann::json::array({nlohmann::json::object({{"mode", "weird"}, {"start", 5}, {"quantize", "nope"}, {"follow", nlohmann::json::object({{"kind", "random"}, {"amount", 99999}, {"repeats", -4}, {"target", 400}})}}), 7, "x"});
    doc["layers"][0]["autopilot"] = nlohmann::json::array();
    Composition rough;
    CHECK(compositionFromJson(doc.dump(), rough, error));
    CHECK(rough.autopilotSeed == 1);
    CHECK(rough.layers[0].transport[0].mode == TriggerMode::Normal);
    CHECK(rough.layers[0].transport[0].start == StartMode::Restart);
    CHECK(rough.layers[0].transport[0].quantize == static_cast<int>(QuantizeGrid::Off));
    CHECK(rough.layers[0].transport[0].follow.kind == FollowKind::Random);
    CHECK(rough.layers[0].transport[0].follow.amount == kMaxFollowAmount);
    CHECK(rough.layers[0].transport[0].follow.repeats == 1);
    CHECK(rough.layers[0].transport[0].follow.target == kColumnCount - 1);
    CHECK(rough.layers[0].transport[1].isDefault());
    CHECK(rough.layers[0].transport[2].isDefault());
    CHECK(rough.layers[0].autopilot.kind == FollowKind::Hold);

    {
        Composition colours;
        colours.layers[1].color = 3;
        colours.layers[1].colorRgb = packCustomColor(18, 200, 171);
        colours.master.columnColorRgb[2] = packCustomColor(255, 0, 128);
        colours.columnCount = std::max(colours.columnCount, 3);
        const std::string colourText = compositionToJson(colours);
        CHECK(colourText.find("#12c8ab") != std::string::npos && colourText.find("#ff0080") != std::string::npos);
        Composition back;
        CHECK(compositionFromJson(colourText, back, error));
        CHECK(back.layers[1].colorRgb == colours.layers[1].colorRgb && back.layers[1].color == 3);
        CHECK(back.master.columnColorRgb[2] == colours.master.columnColorRgb[2]);
        CHECK(customColorFromHex("#zzzzzz") == 0u && customColorFromHex("12c8a") == 0u && customColorFromHex("12C8AB") == packCustomColor(18, 200, 171));
        CHECK(customColorHex(0u).empty());
        CHECK(moveColumn(back, 2, 0) && back.master.columnColorRgb[0] == colours.master.columnColorRgb[2] && back.master.columnColorRgb[2] == 0u);
    }

    Composition oldFile;
    CHECK(compositionFromJson(plainText, oldFile, error));
    CHECK(oldFile.layers[0].transport[0].isDefault());
    CHECK(oldFile.layers[0].autopilot.kind == FollowKind::Hold);
    CHECK(oldFile.autopilotSeed == 1);
}

void testComposition() {
    Composition comp = busyComposition();
    Layer& layer = comp.layers[1];
    CHECK(!layer.transport[0].isDefault());
    layer.setCell(0, 0);
    CHECK(!layer.transport[0].isDefault());
    layer.setCell(0, 5);
    CHECK(layer.transport[0].isDefault());
    layer.cells[1] = 1;
    layer.transport[1].mode = TriggerMode::Piano;
    const int changed = replaceClipEverywhere(comp, 1, 6, true);
    CHECK(changed >= 1);
    CHECK(layer.cells[1] == 6);
    CHECK(layer.transport[1].mode == TriggerMode::Piano);
    replaceClipEverywhere(comp, 6, 7, false);
    CHECK(layer.cells[1] == 7);
    CHECK(layer.transport[1].isDefault());
    const DeckData deck = captureDeck(comp);
    Composition other;
    restoreDeck(other, deck);
    CHECK(other.layers[1].transport == comp.layers[1].transport);
    CHECK(other.layers[1].autopilot == comp.layers[1].autopilot);
}

class ReleaseHost final : public ControlHost {
public:
    void triggerClip(int layer, int column) override { pressed.emplace_back(layer, column); }
    void releaseClip(int layer, int column) override { released.emplace_back(layer, column); }
    void triggerColumn(int) override {}
    void clearLayer(int) override {}
    void switchDeck(int) override {}
    void tap() override {}
    void resync() override {}
    bool blackout() const override { return false; }
    void setBlackout(bool) override {}

    std::vector<std::pair<int, int>> pressed;
    std::vector<std::pair<int, int>> released;
};

void testRelease() {
    Composition comp;
    ReleaseHost host;
    ControlRouter router(comp, host);
    const int clip = controlTargetIndex("layer/2/clip/3");
    CHECK(clip >= 0);
    router.set(clip, 1.0f, true);
    CHECK(host.pressed.size() == 1);
    CHECK(host.pressed[0] == std::make_pair(1, 2));
    CHECK(host.released.empty());
    router.set(clip, 1.0f, true);
    CHECK(host.pressed.size() == 1);
    router.set(clip, 0.0f, true);
    CHECK(host.released.size() == 1);
    CHECK(host.released[0] == std::make_pair(1, 2));
    router.set(clip, 0.0f, true);
    CHECK(host.released.size() == 1);
    router.set(clip, 0.4f, true);
    CHECK(host.released.size() == 1);
    router.set(clip, 0.9f, true);
    router.set(clip, 0.2f, true);
    CHECK(host.pressed.size() == 2);
    CHECK(host.released.size() == 2);
    const int column = controlTargetIndex("column/2/trigger");
    if (column >= 0) {
        router.set(column, 1.0f, true);
        router.set(column, 0.0f, true);
        CHECK(host.released.size() == 2);
    }
    const int tap = controlTargetIndex("master/tap");
    router.set(tap, 1.0f, true);
    router.set(tap, 0.0f, true);
    CHECK(host.released.size() == 2);
}

}

void testClipTarget() {
    CHECK(clipTargetFromName(clipTargetName(ClipTarget::FirstFree)) == ClipTarget::FirstFree);
    CHECK(clipTargetFromName("bogus") == ClipTarget::Own);
    const bool playing[4] = {true, false, true, false};
    CHECK(clipTargetLayer(ClipTarget::Own, 2, 0, playing, 4) == 2);
    CHECK(clipTargetLayer(ClipTarget::Selected, 2, 3, playing, 4) == 3);
    CHECK(clipTargetLayer(ClipTarget::Selected, 2, 9, playing, 4) == 2);
    CHECK(clipTargetLayer(ClipTarget::FirstFree, 2, 0, playing, 4) == 1);
    const bool full[4] = {true, true, true, true};
    CHECK(clipTargetLayer(ClipTarget::FirstFree, 2, 0, full, 4) == 2);
    const int cells[4] = {3, -1, 5, -1};
    CHECK(guestColumn(cells, 4, 3) == 3);
    CHECK(guestColumn(cells, 4, 0) == 1);
    const int none[2] = {1, 2};
    CHECK(guestColumn(none, 2, 0) == -1);

    Composition comp;
    comp.layers[0].setCell(1, 0);
    comp.layers[0].transport[1].target = ClipTarget::FirstFree;
    comp.layers[1].setCell(2, 0);
    comp.layers[1].guestOf[2] = 2;
    const std::string text = compositionToJson(comp);
    Composition loaded;
    std::string error;
    CHECK(compositionFromJson(text, loaded, error));
    CHECK(loaded.layers[0].transport[1].target == ClipTarget::FirstFree);
    CHECK(loaded.layers[1].cells[2] < 0);
    ClipPlayback cued;
    cued.cues[0] = 1.5;
    cued.cues[3] = -7.0;
    cued.cues[5] = std::nan("");
    const ClipPlayback clean = clampedPlayback(cued);
    CHECK(clean.cues[0] == 1.5 && clean.cues[3] == kCueUnset && clean.cues[5] == kCueUnset);
    comp.layers[2].setCell(0, 0);
    comp.layers[2].playback[0].cues[2] = 4.25;
    comp.layers[2].transport[0].persistent = true;
    Composition cuedBack;
    CHECK(compositionFromJson(compositionToJson(comp), cuedBack, error));
    CHECK(cuedBack.layers[2].playback[0].cues[2] == 4.25 && cuedBack.layers[2].playback[0].cues[1] == kCueUnset);
    CHECK(cuedBack.layers[2].transport[0].persistent);
    ClipPlayback tc;
    CHECK(timecodeClipPosition(tc, 100.0, 25.0, 10.0) == -1.0);
    tc.timecode = 1;
    tc.timecodeOffset = 3600.0;
    CHECK(timecodeClipPosition(tc, 3599.0, 25.0, 10.0) == 0.0);
    CHECK(std::fabs(timecodeClipPosition(tc, 3604.0, 25.0, 10.0) - 4.0) < 1e-9);
    CHECK(std::fabs(timecodeClipPosition(tc, 3613.0, 25.0, 10.0) - 3.0) < 1e-9);
    tc.timecodeDelay = 25;
    CHECK(std::fabs(timecodeClipPosition(tc, 3604.0, 25.0, 10.0) - 5.0) < 1e-9);
    tc.loop = LoopMode::OnceHold;
    CHECK(timecodeClipPosition(tc, 3700.0, 25.0, 10.0) == 10.0);
    tc.timecode = 9;
    tc.timecodeDelay = 9999;
    const ClipPlayback tcClean = clampedPlayback(tc);
    CHECK(tcClean.timecode == kClipTimecodeInputs && tcClean.timecodeDelay == kMaxTimecodeDelayFrames);
    comp.layers[3].setCell(1, 0);
    comp.layers[3].playback[1] = tcClean;
    Composition tcBack;
    CHECK(compositionFromJson(compositionToJson(comp), tcBack, error));
    CHECK(tcBack.layers[3].playback[1].timecode == 2 && tcBack.layers[3].playback[1].timecodeOffset == 3600.0 && tcBack.layers[3].playback[1].timecodeDelay == kMaxTimecodeDelayFrames);
    ClipTransport odd;
    odd.target = static_cast<ClipTarget>(7);
    CHECK(clampedTransport(odd, kColumnCount).target == ClipTarget::Own);
}

void testColumnPilotRules() {
    const bool filled[6] = {true, false, true, true, false, false};
    ColumnPilot pilot;
    pilot.actions[0] = static_cast<std::uint8_t>(PilotAction::Goto);
    pilot.targets[0] = 3;
    CHECK(pilotNextColumn(pilot, 0, filled, 6, 0, nullptr) == 3);
    pilot.targets[0] = 4;
    CHECK(pilotNextColumn(pilot, 0, filled, 6, 0, nullptr) == 2);
    pilot.actions[2] = static_cast<std::uint8_t>(PilotAction::Stay);
    CHECK(pilotNextColumn(pilot, 2, filled, 6, 0, nullptr) == 2);
    pilot.actions[3] = static_cast<std::uint8_t>(PilotAction::First);
    CHECK(pilotNextColumn(pilot, 3, filled, 6, 0, nullptr) == 0);
    pilot.actions[2] = static_cast<std::uint8_t>(PilotAction::Last);
    CHECK(pilotNextColumn(pilot, 2, filled, 6, 0, nullptr) == 3);
    pilot.beatsAt[2] = 4.0f;
    CHECK(std::fabs(pilotDuration(pilot, 120.0, nullptr, 0, 2) - 2.0) < 1e-6);
    CHECK(std::fabs(pilotDuration(pilot, 120.0, nullptr, 0, 3) - 8.0) < 1e-6);
    pilot.timing = PilotTiming::ClipLayer;
    pilot.masterLayer = 1;
    const double seconds[3] = {5.0, 7.5, 2.0};
    CHECK(std::fabs(pilotDuration(pilot, 120.0, seconds, 3, 3) - 7.5) < 1e-6);
    CHECK(pilotHasColumnRules(pilot));
    Composition comp;
    comp.columnPilot = pilot;
    comp.columnPilot.on = true;
    Composition back;
    std::string error;
    CHECK(compositionFromJson(compositionToJson(comp), back, error));
    CHECK(back.columnPilot.actions[0] == static_cast<std::uint8_t>(PilotAction::Goto) && back.columnPilot.targets[0] == 4 && back.columnPilot.beatsAt[2] == 4.0f && back.columnPilot.masterLayer == 1 && back.columnPilot.timing == PilotTiming::ClipLayer);
}

void testColumnPilot() {
    const bool filled[6] = {true, false, true, true, false, false};
    ColumnPilot pilot;
    CHECK(pilotNextColumn(pilot, 0, filled, 6, 0, nullptr) == 2);
    CHECK(pilotNextColumn(pilot, 3, filled, 6, 0, nullptr) == 0);
    pilot.loop = false;
    CHECK(pilotNextColumn(pilot, 3, filled, 6, 0, nullptr) == -1);
    pilot.loop = true;
    pilot.order = PilotOrder::Previous;
    CHECK(pilotNextColumn(pilot, 0, filled, 6, 0, nullptr) == 3);
    pilot.order = PilotOrder::RandomOther;
    for (std::uint64_t r = 0; r < 20; ++r) {
        const int c = pilotNextColumn(pilot, 2, filled, 6, r, nullptr);
        CHECK(c == 0 || c == 3);
    }
    pilot.order = PilotOrder::Bag;
    std::uint32_t bag = 0;
    std::set<int> seen;
    for (std::uint64_t r = 0; r < 3; ++r) {
        seen.insert(pilotNextColumn(pilot, -1, filled, 6, r * 7 + 1, &bag));
    }
    CHECK(seen == std::set<int>({0, 2, 3}));
    const int after = pilotNextColumn(pilot, 3, filled, 6, 5, &bag);
    CHECK(after == 0 || after == 2);
    const bool empty[3] = {false, false, false};
    CHECK(pilotNextColumn(pilot, 0, empty, 3, 0, nullptr) == -1);

    ColumnPilot timing;
    timing.timing = PilotTiming::Beats;
    timing.beats = 8.0f;
    CHECK(std::fabs(pilotDuration(timing, 120.0, nullptr, 0) - 4.0) < 1e-9);
    const double clips[4] = {-1.0, 6.0, 2.0, 9.0};
    timing.timing = PilotTiming::ClipLongest;
    CHECK(pilotDuration(timing, 120.0, clips, 4) == 9.0);
    timing.timing = PilotTiming::ClipShortest;
    CHECK(pilotDuration(timing, 120.0, clips, 4) == 2.0);
    timing.timing = PilotTiming::ClipBottom;
    CHECK(pilotDuration(timing, 120.0, clips, 4) == 6.0);
    timing.timing = PilotTiming::ClipTop;
    CHECK(pilotDuration(timing, 120.0, clips, 4) == 9.0);
    const double none[2] = {-1.0, 0.0};
    CHECK(std::fabs(pilotDuration(timing, 120.0, none, 2) - 4.0) < 1e-9);

    Composition comp;
    comp.columnPilot.on = true;
    comp.columnPilot.order = PilotOrder::Bag;
    comp.groups[1].pilot.on = true;
    comp.groups[1].pilot.timing = PilotTiming::Seconds;
    comp.groups[1].pilot.seconds = 3.5f;
    Composition loaded;
    std::string error;
    CHECK(compositionFromJson(compositionToJson(comp), loaded, error));
    CHECK(loaded.columnPilot == comp.columnPilot && loaded.groups[1].pilot == comp.groups[1].pilot);
    comp.animations.push_back(TargetAnimation{"layer/2/opacity", ParamAnimation{}});
    comp.animations.back().anim.source = AnimBeats;
    comp.animations.back().anim.beats = 2.0f;
    comp.animations.push_back(TargetAnimation{"", ParamAnimation{}});
    Composition animBack;
    CHECK(compositionFromJson(compositionToJson(comp), animBack, error));
    CHECK(animBack.animations.size() == 1 && animBack.animations[0].target == "layer/2/opacity" && animBack.animations[0].anim.source == AnimBeats && animBack.animations[0].anim.beats == 2.0f);
    ColumnPilot wild;
    wild.seconds = std::nanf("");
    wild.beats = 1.0e9f;
    wild.order = static_cast<PilotOrder>(40);
    const ColumnPilot tame = clampedPilot(wild);
    CHECK(tame.seconds == 8.0f && tame.beats == kMaxPilotBeats && tame.order == PilotOrder::Bag);
}

void testShape() {
    Composition comp;
    CHECK(comp.layerCount == kDefaultLayerCount && comp.columnCount == kDefaultColumnCount);
    comp.layers[0].setCell(0, 1);
    comp.layers[1].setCell(2, 2);
    comp.layers[1].name = "Two";
    comp.layers[1].activeColumn = 2;
    comp.audioMix.layers[1].gainDb = -3.0f;
    comp.modulators.knobs[0].scope = KnobScope::Layer;
    comp.modulators.knobs[0].scopeIndex = 1;
    comp.modulators.knobs[0].bindings.push_back(KnobBinding{"layer/2/opacity"});
    comp.animations.push_back(TargetAnimation{"layer/2/speed", ParamAnimation{}});

    CHECK(insertLayer(comp, 1));
    CHECK(comp.layerCount == 5 && comp.layers[2].name == "Two" && comp.layers[1].cells[2] < 0 && comp.layers[2].cells[2] == 2);
    CHECK(comp.audioMix.layers[2].gainDb == -3.0f && comp.modulators.knobs[0].scopeIndex == 2);
    CHECK(comp.modulators.knobs[0].bindings[0].target == "layer/3/opacity" && comp.animations[0].target == "layer/3/speed");
    CHECK(moveLayer(comp, 2, 0));
    CHECK(comp.layers[0].name == "Two" && comp.layers[1].cells[0] == 1 && comp.animations[0].target == "layer/1/speed");
    CHECK(duplicateLayer(comp, 0));
    CHECK(comp.layerCount == 6 && comp.layers[1].name == "Two" && comp.layers[1].activeColumn == -1 && comp.layers[0].activeColumn == 2);
    CHECK(removeLayer(comp, 1) && comp.layerCount == 5 && comp.layers[1].cells[0] == 1);
    while (comp.layerCount < kLayerCount) {
        CHECK(insertLayer(comp, comp.layerCount));
    }
    CHECK(!insertLayer(comp, 0) && !duplicateLayer(comp, 0));

    {
        Composition watched;
        watched.layerCount = 4;
        ShapeWatch watch;
        CHECK(followShape(watched, watch).empty());
        CHECK(followShape(watched, watch).empty());
        CHECK(insertLayer(watched, 0));
        std::vector<int> map = followShape(watched, watch).layers;
        CHECK(map.size() == static_cast<size_t>(kLayerCount) && map[0] == 1 && map[2] == 3);
        const std::string slice = routing::sourceName(routing::Source{routing::SourceKind::Layer, 2, false});
        CHECK(routing::renumberLayerSource(slice, map) == routing::sourceName(routing::Source{routing::SourceKind::Layer, 3, false}));
        CHECK(routing::renumberLayerSource("preview", map) == "preview");
        CHECK(routing::renumberSenderKey("layer3", map) == "layer4" && routing::renumberSenderKey("master", map) == "master");
        CHECK(followShape(watched, watch).empty());
        CHECK(moveLayer(watched, 3, 0));
        map = followShape(watched, watch).layers;
        CHECK(!map.empty() && map[3] == 0 && map[0] == 1);
        CHECK(duplicateLayer(watched, 0));
        map = followShape(watched, watch).layers;
        CHECK(!map.empty() && map[0] == 0 && map[1] == 2);
        CHECK(watched.order.layers[0] != watched.order.layers[1]);
        Composition other;
        other.layerCount = 4;
        restartShapeOrder(other.order);
        watched = other;
        CHECK(followShape(watched, watch).empty());
    }

    {
        Composition source;
        source.layers[0].setCell(2, 1);
        source.layers[0].playback[2].speed = 0.5f;
        source.layers[0].clipOpacity[2] = 0.25f;
        source.layers[0].notes[2] = "Intro";
        source.layers[2].setCell(2, 2);
        source.master.columnNames[2] = "Drop";
        source.master.columnColors[2] = 3;
        source.master.columnColorRgb[2] = packCustomColor(1, 2, 3);
        const std::string text = cellfile::columnToText(source, 2);
        CHECK(text.find("nyrexvj-column") != std::string::npos);
        Composition target;
        target.layers[1].setCell(5, 1);
        setCellLocked(target.layers[2], 5, true);
        std::string error;
        std::vector<std::string> warnings;
        CHECK(cellfile::columnFromText(text, target, 5, error, &warnings));
        CHECK(target.layers[0].cells[5] == 1 && target.layers[0].playback[5].speed == 0.5f && target.layers[0].clipOpacity[5] == 0.25f && target.layers[0].notes[5] == "Intro");
        CHECK(target.layers[1].cells[5] == 1);
        CHECK(target.layers[2].cells[5] < 0 && !warnings.empty());
        CHECK(target.master.columnNames[5] == "Drop" && target.master.columnColors[5] == 3 && target.master.columnColorRgb[5] == packCustomColor(1, 2, 3));
        CHECK(!cellfile::columnFromText("{\"format\":\"other\"}", target, 5, error));
        CHECK(!cellfile::columnFromText("{\"format\":\"nyrexvj-column\",\"version\":9,\"layers\":[]}", target, 5, error));
        CHECK(!cellfile::columnFromText(text, target, kColumnCount, error));

        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "nvj_cellfile_test";
        std::filesystem::remove_all(folder);
        CHECK(cellfile::saveCell(folder, "Kick loop", source.layers[0], 2, error));
        CHECK(!cellfile::saveCell(folder, "../evil", source.layers[0], 2, error));
        CHECK(!cellfile::saveCell(folder, "empty", source.layers[1], 2, error));
        Layer fresh;
        CHECK(cellfile::loadCell(folder, "Kick loop", fresh, 7, error));
        CHECK(fresh.cells[7] == 1 && fresh.playback[7].speed == 0.5f && fresh.notes[7] == "Intro");
        CHECK(!cellfile::loadCell(folder, "missing", fresh, 7, error));
        CHECK(cellfile::saveColumn(folder, "Drop column", source, 2, error));
        CHECK(cellfile::listSaved(folder, ".nyxcell") == std::vector<std::string>{"Kick loop"});
        CHECK(cellfile::listSaved(folder, ".nyxcolumn") == std::vector<std::string>{"Drop column"});
        Composition other;
        CHECK(cellfile::loadColumn(folder, "Drop column", other, 0, error));
        CHECK(other.layers[2].cells[0] == 2 && other.master.columnNames[0] == "Drop");
        std::filesystem::remove_all(folder);

        Composition picked;
        picked.layers[0].setCell(1, 1);
        picked.layers[0].setCell(3, 2);
        picked.layers[1].setCell(4, 2);
        const int before = picked.columnCount;
        const int built = cellfile::buildColumnFromCells(picked, {{0, 1}, {0, 3}, {1, 4}, {2, 0}});
        CHECK(built == before && picked.columnCount == before + 1);
        CHECK(picked.layers[0].cells[static_cast<size_t>(built)] == 1 && picked.layers[1].cells[static_cast<size_t>(built)] == 2 && picked.layers[2].cells[static_cast<size_t>(built)] < 0);
        CHECK(cellfile::buildColumnFromCells(picked, {}) == -1);

        Layer slides;
        slides.setCell(1, 5);
        setCellLocked(slides, 3, true);
        const cellfile::SlideshowResult made = cellfile::placeSlideshow(slides, {1, 2, 3}, 0, 4, 1.5f);
        CHECK(made.placed == 3 && made.first == 0 && made.last == 4);
        CHECK(slides.cells[0] == 1 && slides.cells[1] == 5 && slides.cells[2] == 2 && slides.cells[3] < 0 && slides.cells[4] == 3);
        CHECK(slides.transport[0].follow.kind == FollowKind::Next && slides.transport[0].follow.time == FollowTime::Beats && slides.transport[0].follow.amount == 4);
        CHECK(slides.transport[4].follow.kind == FollowKind::Target && slides.transport[4].follow.target == 0);
        CHECK(slides.transitionType == TransitionFade && slides.transitionSeconds == 1.5f);
        Layer single;
        const cellfile::SlideshowResult one = cellfile::placeSlideshow(single, {7}, 2, 8, 1.0f);
        CHECK(one.placed == 1 && !single.transport[2].follow.active());
        Layer none;
        CHECK(cellfile::placeSlideshow(none, {}, 0, 8, 1.0f).placed == 0 && none.transitionSeconds == 0.0f);
    }
    {
        Composition routed;
        const int layer2 = clipIndexOrMissing("Route: Layer 2");
        const int layer3 = clipIndexOrMissing("Route: Layer 3");
        const int feedback2 = clipIndexOrMissing("Feedback: Layer 2");
        const int feedback1 = clipIndexOrMissing("Feedback: Layer 1");
        const int master = clipIndexOrMissing("Feedback: Master");
        CHECK(layer2 >= 0 && layer3 >= 0 && master >= 0);
        routed.layers[3].setCell(0, layer2);
        routed.layers[3].setCell(1, master);
        if (feedback2 >= 0) {
            routed.layers[3].setCell(2, feedback2);
        }
        routed.layers[0].setCell(0, 1);
        CHECK(insertLayer(routed, 0));
        CHECK(routed.layers[4].cells[0] == layer3 && routed.layers[4].cells[1] == master);
        if (feedback2 >= 0) {
            CHECK(routed.layers[4].cells[2] == clipIndexOrMissing("Feedback: Layer 3"));
        }
        CHECK(removeLayer(routed, 0));
        CHECK(routed.layers[3].cells[0] == layer2);
        CHECK(moveLayer(routed, 1, 0));
        CHECK(routed.layers[3].cells[0] == clipIndexOrMissing("Route: Layer 1"));
        if (feedback1 >= 0 && feedback2 >= 0) {
            CHECK(routed.layers[3].cells[2] == feedback1);
        }
    }

    CHECK(insertColumn(comp, 0));
    CHECK(comp.columnCount == 9 && comp.layers[0].cells[3] == 2 && comp.layers[0].activeColumn == 3 && comp.layers[0].cells[0] < 0);
    CHECK(duplicateColumn(comp, 3) && comp.layers[0].cells[4] == 2 && comp.layers[0].activeColumn == 3);
    CHECK(moveColumn(comp, 3, 0) && comp.layers[0].cells[0] == 2 && comp.layers[0].activeColumn == 0);
    CHECK(removeColumn(comp, 0) && comp.layers[0].activeColumn == -1 && comp.columnCount == 9);
    CHECK(!removeColumn(comp, 50) && !moveColumn(comp, 0, 0));

    CHECK(renumberLayerTarget("layer/3/fx/1/param/2", {0, 1, 4, 2}) == "layer/5/fx/1/param/2");
    CHECK(renumberLayerTarget("master/level", {1, 0}) == "master/level");
    CHECK(renumberLayerTarget("layer/x/opacity", {1, 0}) == "layer/x/opacity");

    Composition small;
    small.layers[0].setCell(1, 0);
    const std::string text = compositionToJson(small);
    const nlohmann::json doc = nlohmann::json::parse(text);
    CHECK(doc["layers"].size() == static_cast<size_t>(kDefaultLayerCount) && doc["layers"][0]["cells"].size() == static_cast<size_t>(kDefaultColumnCount));
    CHECK(!doc.contains("layerCount") && !doc.contains("columnCount"));
    Composition wide;
    insertLayer(wide, 4);
    insertColumn(wide, 8);
    wide.layers[4].setCell(8, 0);
    wide.deckColors[0] = 3;
    Composition back;
    std::string error;
    CHECK(compositionFromJson(compositionToJson(wide), back, error));
    CHECK(back.layerCount == 5 && back.columnCount == 9 && back.layers[4].cells[8] == 0 && back.deckColors[0] == 3);

    Composition decks;
    decks.deckNames[1] = "B";
    decks.deckUsed[1] = true;
    decks.decks[1].layers[0].setCell(3, 1);
    CHECK(insertDeck(decks, 1) && decks.deckNames[2] == "B" && decks.decks[2].layers[0].cells[3] == 1 && decks.deckUsed[1]);
    CHECK(moveDeck(decks, 2, 0) && decks.deckNames[0] == "B" && decks.activeDeck == 1);
    Composition source;
    source.deckNames[0] = "Imported";
    source.layers[2].setCell(5, 1);
    CHECK(importDeck(decks, source, 0, 3) && decks.decks[3].layers[2].cells[5] == 1 && decks.deckNames[3] == "Imported");
    CHECK(!importDeck(decks, source, 0, decks.activeDeck));
    CHECK(decks.decks[3].layers[2].activeColumn == 5);
}

FollowAction toCell(int column) {
    return action(FollowKind::Target, FollowTime::Beats, 4, 1, column);
}

void testCellPropertiesMoveWithColumns() {
    Composition comp;
    Layer& layer = comp.layers[0];
    layer.setCell(1, 5);
    layer.setCell(3, 6);
    layer.notes[1] = "Intro";
    layer.labels.set(1, "Own name", "Clip");
    setCellLocked(layer, 1, true);
    layer.transport[3].follow = toCell(1);
    comp.decks[2].layers[0].setCell(1, 7);
    setCellLocked(comp.decks[2].layers[0], 1, true);
    comp.deckUsed[2] = true;
    comp.columnPilot.targets[3] = 1;
    comp.animations.push_back(TargetAnimation{"layer/1/clip/2", ParamAnimation{}});
    numberCells(comp);
    ShapeWatch watch;
    followShape(comp, watch);

    CHECK(insertColumn(comp, 0));
    CHECK(layer.cells[2] == 5 && layer.notes[2] == "Intro" && layer.notes[1].empty());
    CHECK(layer.labelFor(2, "Clip") == "Own name");
    CHECK(cellLocked(layer, 2) && !cellLocked(layer, 1));
    CHECK(layer.transport[4].follow.target == 2);
    CHECK(cellLocked(comp.decks[2].layers[0], 2) && comp.decks[2].layers[0].cells[2] == 7);
    CHECK(comp.columnPilot.targets[4] == 2);
    CHECK(comp.animations[0].target == "layer/1/clip/3");
    ShapeChange change = followShape(comp, watch);
    CHECK(change.columns.size() == static_cast<size_t>(kColumnCount) && change.columns[1] == 2 && change.layers.empty() && change.cells.empty());
    CHECK(renumberTarget("column/2", change) == "column/3" && renumberTarget("layer/1/clip/2", change) == "layer/1/clip/3");
    CHECK(renumberTarget("layer/1/opacity", change) == "layer/1/opacity" && renumberTarget("master/level", change) == "master/level");
    CHECK(renumberTarget("sound/layer/1/gain", change) == "sound/layer/1/gain");

    CHECK(moveColumn(comp, 2, 6));
    change = followShape(comp, watch);
    CHECK(cellLocked(layer, 6) && layer.notes[6] == "Intro" && layer.transport[3].follow.target == 6);
    CHECK(renumberTarget("layer/1/clip/3", change) == "layer/1/clip/7");
    CHECK(removeColumn(comp, 6));
    for (int c = 0; c < kColumnCount; ++c) {
        CHECK(!cellLocked(layer, c));
        CHECK(layer.notes[static_cast<size_t>(c)].empty());
    }
    CHECK(duplicateColumn(comp, 3) && layer.cells[3] == 6 && layer.cells[4] == 6);
    CHECK(layer.cellIds.value[3] != 0 && layer.cellIds.value[3] != layer.cellIds.value[4]);
}

void testPilotsAndTargetsFollowLayers() {
    Composition comp;
    comp.columnPilot.masterLayer = 2;
    comp.groups[0].pilot.masterLayer = 2;
    comp.decks[1].groups[0].pilot.masterLayer = 1;
    comp.deckUsed[1] = true;
    comp.layers[2].setCell(4, 3);
    numberCells(comp);
    ShapeWatch watch;
    followShape(comp, watch);
    CHECK(moveLayer(comp, 2, 0));
    CHECK(comp.columnPilot.masterLayer == 0 && comp.groups[0].pilot.masterLayer == 0 && comp.decks[1].groups[0].pilot.masterLayer == 2);
    ShapeChange change = followShape(comp, watch);
    CHECK(renumberTarget("layer/3/clip/5", change) == "layer/1/clip/5");
    CHECK(renumberTarget("sound/layer/3/gain", change) == "sound/layer/1/gain");

    media::CellSelection cells;
    cells.set(0, 4);
    CHECK(media::applyCellMove(comp.layers, cells, 1, 6, false, nullptr) == 1);
    change = followShape(comp, watch);
    CHECK(change.layers.empty() && change.columns.empty() && change.cells.size() == 1);
    CHECK(renumberTarget("layer/1/clip/5", change) == "layer/2/clip/7");
    CHECK(renumberTarget("layer/1/clip/4", change) == "layer/1/clip/4");
    CHECK(renumberTarget("column/5", change) == "column/5");
}

void testShowTargetsFollowShape() {
    ShapeChange change;
    change.layers = {1, 0, 2};
    change.columns = {2, 1, 0};
    TimelineDoc doc;
    addLane(doc.timeline, "layer/1/opacity");
    addLane(doc.timeline, "layer/2/clip/1");
    addLane(doc.timeline, "master/level");
    TimelineTrack track;
    track.target = 2;
    doc.timeline.tracks.push_back(track);
    track.kind = TrackKind::Column;
    TimelineBlock block;
    block.source = "3";
    track.blocks.push_back(block);
    doc.timeline.tracks.push_back(track);
    CHECK(renumberTimeline(doc, change));
    CHECK(findLane(doc.timeline, "layer/2/opacity") == 0 && findLane(doc.timeline, "layer/1/clip/3") == 1 && findLane(doc.timeline, "master/level") == 2);
    CHECK(doc.timeline.tracks[0].target == 1 && doc.timeline.tracks[1].target == 2 && doc.timeline.tracks[1].blocks[0].source == "1");
    CHECK(!renumberTimeline(doc, ShapeChange{}));
    EventGraph graph;
    EventNode node;
    node.type = EventNodeType::Action;
    node.target = "column/1";
    graph.nodes.push_back(node);
    CHECK(renumberEvents(graph, change) && graph.nodes[0].target == "column/3");
    DjLibrary library;
    library.sets.emplace_back();
    library.sets[0].cueSets.emplace_back();
    library.sets[0].cueSets[0].cues.emplace_back();
    library.sets[0].cueSets[0].cues[0].target = "layer/2/clip/2";
    CHECK(renumberDjLibrary(library, change) && library.sets[0].cueSets[0].cues[0].target == "layer/1/clip/2");
    CHECK(!renumberDjLibrary(library, ShapeChange{}));
}

struct ShowParts {
    TimelineDoc timeline;
    EventGraph events;
    DjLibrary library;
    LaunchQuantizer launches;
    ShapeWatch watch;

    explicit ShowParts(const std::string& target) {
        timeline.cues.push_back(Cue{1.0, target, 1.0f});
        EventNode node;
        node.type = EventNodeType::Action;
        node.target = target;
        events.nodes.push_back(node);
        library.sets.emplace_back();
        library.sets[0].cueSets.emplace_back();
        library.sets[0].cueSets[0].cues.push_back(DjCue{4.0, target, 1.0f});
        launches.setGrid(QuantizeGrid::Bar);
    }

    ShapeChange follow(const Composition& comp) {
        ShapeChange change = followShape(comp, watch);
        renumberTimeline(timeline, change);
        renumberEvents(events, change);
        renumberDjLibrary(library, change);
        launches.follow(change);
        return change;
    }

    bool names(const std::string& target) const {
        return timeline.cues[0].target == target && events.nodes[0].target == target && library.sets[0].cueSets[0].cues[0].target == target;
    }
};

QuantizeClock barClock(double beat) {
    QuantizeClock clock;
    clock.beat = beat;
    clock.bpm = 120.0;
    clock.beatsPerBar = 4;
    return clock;
}

void testMovedDecksTakeTheirNumbersAlong() {
    Composition comp;
    for (size_t d = 0; d < 4; ++d) {
        comp.deckUsed[d] = true;
        comp.deckNames[d] = std::string(1, static_cast<char>('A' + d));
    }
    KnobBinding binding;
    binding.target = "deck/3";
    comp.modulators.knobs[0].scope = KnobScope::Deck;
    comp.modulators.knobs[0].scopeIndex = 2;
    comp.modulators.knobs[1].bindings.push_back(binding);
    comp.animations.push_back(TargetAnimation{"deck/3", ParamAnimation{}});
    LineUpEntry entry;
    entry.name = "DJ C";
    entry.deck = 2;
    addLineUpEntry(comp.lineup, entry);
    ShowParts parts("deck/3");
    CHECK(parts.follow(comp).empty());
    std::vector<LaunchRequest> now;
    CHECK(parts.launches.request({LaunchKind::Deck, 2, 0}, barClock(1.5), 0.0, now));
    EditHistory history;
    history.reset(comp);
    const auto stands = [&](int deck) {
        const std::string target = "deck/" + std::to_string(deck + 1);
        return comp.deckNames[static_cast<size_t>(deck)] == "C" && parts.names(target) && parts.launches.pendingDeck() == deck && comp.lineup.entries[0].deck == deck && comp.modulators.knobs[0].scopeIndex == deck && comp.modulators.knobs[1].bindings[0].target == target && comp.animations[0].target == target;
    };
    CHECK(stands(2));

    CHECK(moveDeck(comp, 2, 0));
    ShapeChange change = parts.follow(comp);
    CHECK(change.decks.size() == static_cast<size_t>(kDeckCount) && change.decks[2] == 0 && change.decks[0] == 1 && change.decks[3] == 3 && change.layers.empty() && change.columns.empty() && change.cells.empty());
    CHECK(stands(0));
    for (const char* other : {"deck/next", "deck/take", "deck/", "deck/17", "deck/1/x", "column/3", "layer/3/opacity"}) {
        CHECK(renumberTarget(other, change) == other);
    }
    CHECK(movedPlannedNumber(plannedNumber(2, 5), change) == plannedNumber(0, 5) && movedPlannedNumber(plannedNumber(3, 31), change) == plannedNumber(3, 31) && movedPlannedNumber(0, change) == 0);
    history.checkpoint(comp);
    CHECK(insertDeck(comp, 0));
    parts.follow(comp);
    CHECK(stands(1));
    history.checkpoint(comp);

    comp.deckUsed[3] = false;
    comp.decks[3] = emptyDeck();
    CHECK(comp.activeDeck == 2 && parts.follow(comp).empty() && stands(1));
    history.checkpoint(comp);
    for (const int deck : {1, 0, 2}) {
        CHECK(history.undo(comp, 100));
        parts.follow(comp);
        CHECK(stands(deck));
    }
    for (const int deck : {0, 1, 1}) {
        CHECK(history.redo(comp, 100));
        parts.follow(comp);
        CHECK(stands(deck));
    }
}

void testAPlannedStartIsNotRepeatedAfterAMove() {
    Composition comp;
    comp.deckUsed[1] = true;
    comp.deckUsed[2] = true;
    comp.columnCount = 8;
    comp.decks[2].master.columnPlan[5] = 22 * 60 + 1;
    ShapeWatch watch;
    followShape(comp, watch);
    const auto starts = [&comp]() {
        std::vector<PlannedStart> list;
        for (const PlannedColumn& row : plannedColumns(comp)) {
            list.push_back({planKey(plannedNumber(row.deck, row.column), row.minutes), row.minutes, false});
        }
        return list;
    };
    PlanTiming timing;
    timing.mode = PlanMode::Auto;
    timing.graceSeconds = 120.0;
    const std::int64_t wall = 1766520000;
    const double evening = 22.0 * 3600.0;
    PlanClock clock;
    CHECK(starts().size() == 1 && clock.update(starts(), timing, evening + 1.0, wall) == starts()[0].key);
    const auto follow = [&]() {
        const ShapeChange change = followShape(comp, watch);
        clock.renumber([&change](std::uint32_t number) { return movedPlannedNumber(number, change); });
    };
    CHECK(moveDeck(comp, 2, 1));
    follow();
    CHECK(clock.update(starts(), timing, evening + 10.0, wall + 9) == 0);
    CHECK(insertColumn(comp, 0));
    follow();
    CHECK(clock.update(starts(), timing, evening + 20.0, wall + 19) == 0);

    timing.mode = PlanMode::Ask;
    PlanClock asking;
    CHECK(asking.update(starts(), timing, evening + 30.0, wall) == 0 && asking.notice().key == starts()[0].key);
    asking.accept();
    CHECK(moveDeck(comp, 1, 0));
    const ShapeChange change = followShape(comp, watch);
    asking.renumber([&change](std::uint32_t number) { return movedPlannedNumber(number, change); });
    CHECK(asking.notice().key == starts()[0].key && asking.update(starts(), timing, evening + 31.0, wall + 1) == starts()[0].key);
}

void testWaitingLaunchesFollowTheirPlace() {
    Composition comp;
    comp.deckUsed[1] = true;
    comp.layers[2].setCell(4, 3);
    comp.decks[1].layers[0].setCell(5, 8);
    numberCells(comp);
    ShowParts parts("layer/3/clip/5");
    parts.follow(comp);
    std::vector<LaunchRequest> now;
    CHECK(parts.launches.request({LaunchKind::Clip, 2, 4}, barClock(1.5), 0.0, now));
    CHECK(parts.launches.request({LaunchKind::Column, 4, 0}, barClock(1.5), 0.0, now));
    CHECK(moveLayer(comp, 2, 0));
    parts.follow(comp);
    CHECK(parts.launches.hasClip(0, 4) && !parts.launches.hasClip(2, 4) && parts.names("layer/1/clip/5"));
    CHECK(insertColumn(comp, 1));
    parts.follow(comp);
    CHECK(parts.launches.hasClip(0, 5) && parts.names("layer/1/clip/6"));
    comp.decks[1].layers[0].setCell(5, 8);
    media::CellSelection cells;
    cells.set(0, 5);
    CHECK(media::applyCellMove(comp.layers, cells, 1, 7, false, nullptr) == 1);
    const ShapeChange change = parts.follow(comp);
    CHECK(change.cells.size() == 1 && change.cells[0].usedElsewhere);
    CHECK(parts.launches.hasClip(1, 7) && parts.names("layer/1/clip/6"));
    std::vector<LaunchRequest> due;
    parts.launches.update(barClock(4.0), 1.0, due);
    CHECK(due.size() == 2 && due[0].kind == LaunchKind::Clip && due[0].a == 1 && due[0].b == 7 && due[1].kind == LaunchKind::Column && due[1].a == 5);
}

void testReferencesToARemovedPlaceComeBack() {
    Composition comp;
    comp.layerCount = 5;
    comp.columnCount = 8;
    comp.layers[2].setCell(3, 4);
    numberCells(comp);
    ShowParts column("column/4");
    ShowParts layer("layer/3/opacity");
    column.follow(comp);
    layer.follow(comp);
    EditHistory history;
    history.reset(comp);
    const auto edit = [&](bool done) {
        CHECK(done);
        history.checkpoint(comp);
        column.follow(comp);
        layer.follow(comp);
    };
    edit(removeColumn(comp, 3));
    edit(insertColumn(comp, 0));
    edit(duplicateColumn(comp, 2));
    edit(removeLayer(comp, 2));
    edit(insertLayer(comp, 0));
    edit(duplicateLayer(comp, 1));
    for (int i = 0; i < 6; ++i) {
        CHECK(history.undo(comp, 100));
        column.follow(comp);
        layer.follow(comp);
    }
    CHECK(comp.layers[2].cells[3] == 4 && comp.layerCount == 5 && comp.columnCount == 8);
    CHECK(column.names("column/4") && layer.names("layer/3/opacity"));
}

void testTheCopyOfAKeptLayerIsWhatYouSee() {
    Composition comp;
    comp.deckUsed[0] = true;
    comp.deckUsed[1] = true;
    comp.layers[1].setCell(0, 7);
    comp.layers[1].activeColumn = 0;
    comp.layers[1].opacity = 0.4f;
    comp.layers[1].keepOnDeckSwitch = true;
    comp.decks[1].layers[1].setCell(2, 9);
    comp.decks[1].layers[1].activeColumn = 2;
    comp.decks[1].layers[2].setCell(4, 5);
    numberCells(comp);
    CHECK(selectDeck(comp, 1) && comp.keptHome[1] == 0);
    CHECK(duplicateLayer(comp, 1));
    CHECK(comp.layers[1].cells[0] == 7 && comp.layers[1].activeColumn == 0 && comp.keptHome[1] == 0);
    CHECK(comp.layers[2].cells[0] == 7 && comp.layers[2].cells[2] < 0 && comp.layers[2].opacity == 0.4f && comp.layers[2].activeColumn == -1 && comp.keptHome[2] == 0);
    CHECK(comp.layers[3].cells[4] == 5 && comp.keptHome[3] < 0);
    const DeckData own = storedDeck(comp, 1);
    CHECK(own.layers[1].cells[2] == 9 && own.layers[1].activeColumn == 2 && own.layers[2].cells[2] == 9 && own.layers[2].activeColumn == -1);
    std::set<std::uint32_t> ids;
    const std::array<const Layer*, 4> rows = {&comp.layers[1], &comp.layers[2], &own.layers[1], &own.layers[2]};
    for (const Layer* layer : rows) {
        const size_t column = layer->cells[0] >= 0 ? 0 : 2;
        ids.insert(layer->cellIds.value[column]);
    }
    CHECK(ids.size() == 4 && ids.count(0) == 0);
    CHECK(selectDeck(comp, 0));
    CHECK(comp.layers[1].cells[0] == 7 && comp.layers[2].cells[0] == 7 && comp.keptHome[1] < 0 && comp.keptHome[2] < 0);
    CHECK(comp.decks[1].layers[1].cells[2] == 9 && comp.decks[1].layers[2].cells[2] == 9);
}

void testKeptLayersReturnHome() {
    Composition comp;
    comp.deckUsed[1] = true;
    comp.layers[3].setCell(0, 7);
    comp.layers[3].activeColumn = 0;
    comp.layers[3].keepOnDeckSwitch = true;
    comp.decks[1].layers[3].setCell(2, 9);
    comp.decks[1].layers[3].opacity = 0.7f;
    CHECK(selectDeck(comp, 1));
    CHECK(comp.layers[3].cells[0] == 7 && comp.layers[3].cells[2] < 0 && comp.keptHome[3] == 0);
    CHECK(storedDeck(comp, 1).layers[3].cells[2] == 9);
    comp.layers[3].opacity = 0.4f;
    Composition loaded;
    std::string error;
    CHECK(compositionFromJson(compositionToJson(comp), loaded, error));
    CHECK(loaded.keptHome[3] == 0 && loaded.layers[3].cells[0] == 7);
    CHECK(storedDeck(loaded, 1).layers[3].cells[2] == 9 && storedDeck(loaded, 0).layers[3].cells[0] == 7);
    {
        const auto shared = std::make_unique<Composition>(comp);
        collab::CueTable cues;
        std::vector<std::string> warnings;
        collab::Json project = collab::projectFromShow(*shared, cues);
        CHECK(collab::applyProjectToShow(*shared, cues, project, warnings, error));
        CHECK(shared->keptHome[3] == 0 && shared->layers[3].cells[0] == 7 && shared->layers[3].opacity == 0.4f);
        CHECK(storedDeck(*shared, 1).layers[3].cells[2] == 9);
    }
    CHECK(moveLayer(comp, 3, 1));
    CHECK(comp.keptHome[1] == 0 && comp.keptHome[3] < 0 && comp.layers[1].cells[0] == 7);
    CHECK(storedDeck(comp, 1).layers[1].cells[2] == 9);
    CHECK(selectDeck(comp, 0));
    CHECK(comp.layers[1].cells[0] == 7 && comp.layers[1].opacity == 0.4f && comp.keptHome[1] < 0);
    CHECK(comp.decks[1].layers[1].cells[2] == 9 && comp.decks[1].layers[1].opacity == 0.7f);
    comp.layers[1].keepOnDeckSwitch = false;
    CHECK(selectDeck(comp, 1));
    CHECK(comp.layers[1].cells[2] == 9 && comp.layers[1].cells[0] < 0);
}

#ifndef _WIN32
void testShowIsWrittenOnASmallStack() {
    struct Work {
        Composition show;
        std::string text;
    };
    const auto work = std::make_unique<Work>();
    Composition& comp = work->show;
    comp.deckUsed[1] = true;
    comp.layers[3].setCell(0, 7);
    comp.layers[3].activeColumn = 0;
    comp.layers[3].keepOnDeckSwitch = true;
    CHECK(selectDeck(comp, 1));
    pthread_attr_t attributes;
    CHECK(pthread_attr_init(&attributes) == 0);
    CHECK(pthread_attr_setstacksize(&attributes, 512u * 1024u) == 0);
    pthread_t thread;
    const auto write = [](void* data) -> void* {
        Work& own = *static_cast<Work*>(data);
        own.text = compositionToJson(own.show);
        return nullptr;
    };
    const bool started = pthread_create(&thread, &attributes, write, work.get()) == 0;
    CHECK(started);
    if (started) {
        pthread_join(thread, nullptr);
    }
    pthread_attr_destroy(&attributes);
    CHECK(!work->text.empty() && work->text == compositionToJson(comp));
}
#endif

void testImportedDeckStartsWithAPicture() {
    Composition source;
    source.layers[0].setCell(4, 1);
    source.layers[2].setCell(4, 2);
    source.layers[3].setCell(6, 2);
    source.layers[1].setCell(4, 3);
    source.layers[1].ignoreColumn = true;
    Composition target;
    CHECK(importDeck(target, source, 0, 2));
    const DeckData& deck = target.decks[2];
    CHECK(deck.layers[0].activeColumn == 4 && deck.layers[2].activeColumn == 4);
    CHECK(deck.layers[1].activeColumn == -1 && deck.layers[3].activeColumn == -1);
    source.layers[3].activeColumn = 6;
    CHECK(importDeck(target, source, 0, 3));
    CHECK(target.decks[3].layers[3].activeColumn == 6 && target.decks[3].layers[0].activeColumn == -1);
}

void testNextColumnSkipsEmptyOnes() {
    Composition comp;
    comp.columnCount = 8;
    CHECK(stepFilledColumn(comp, 0, 1) == -1);
    comp.layers[0].setCell(1, 1);
    comp.layers[2].setCell(5, 1);
    CHECK(stepFilledColumn(comp, 1, 1) == 5 && stepFilledColumn(comp, 5, 1) == 1);
    CHECK(stepFilledColumn(comp, 1, -1) == 5 && stepFilledColumn(comp, -1, 1) == 1 && stepFilledColumn(comp, -1, -1) == 5);
}

void testEarlyAutopilotLeavesShortClipsTheirTime() {
    CHECK(earlyLead(2.0, 10.0) == 2.0 && earlyLead(2.0, 3.0) == 1.0 && earlyLead(2.0, 1.0) == 0.0 && earlyLead(0.0, 5.0) == 0.0);
    const auto cells = cellsOf({0, 1});
    std::array<AutopilotLayer, kLayerCount> layers{};
    AutopilotScheduler scheduler;
    scheduler.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, action(FollowKind::Next, FollowTime::End, 1, 1), 0, true);
    layers[0].lead = 2.0;
    layers[0].passSeconds = 1.0;
    layers[0].secondsLeft = 1.0;
    CHECK(run(scheduler, 0.0, 0.0, layers).empty());
    layers[0].secondsLeft = 0.1;
    CHECK(run(scheduler, 0.0, 0.9, layers).empty());
    layers[0].passes = 1;
    CHECK(run(scheduler, 0.0, 1.0, layers).size() == 1);

    AutopilotScheduler beats;
    beats.arm(0, 0, 1, 0.0, 0.0, 0, false);
    layers[0] = view(cells, 0, 1, 0.0, action(FollowKind::Next, FollowTime::Beats, 4));
    layers[0].leadBeats = 4.0;
    CHECK(run(beats, 0.0, 0.0, layers).empty());
    CHECK(run(beats, 3.9, 0.0, layers).empty());
    CHECK(run(beats, 4.0, 0.0, layers).size() == 1);
}

void testPendingDeck() {
    LaunchQuantizer quantizer;
    QuantizeClock clock;
    clock.beat = 1.5;
    clock.bpm = 120.0;
    clock.beatsPerBar = 4;
    quantizer.setGrid(QuantizeGrid::Bar);
    std::vector<LaunchRequest> now;
    CHECK(quantizer.pendingDeck() == -1);
    CHECK(quantizer.request({LaunchKind::Deck, 3, 0}, clock, 0.0, now));
    CHECK(quantizer.pendingDeck() == 3);
    std::vector<LaunchRequest> due;
    clock.beat = 4.0;
    quantizer.update(clock, 1.0, due);
    CHECK(due.size() == 1 && quantizer.pendingDeck() == -1);
}

int main() {
    testCellPropertiesMoveWithColumns();
    testPilotsAndTargetsFollowLayers();
    testShowTargetsFollowShape();
    testMovedDecksTakeTheirNumbersAlong();
    testAPlannedStartIsNotRepeatedAfterAMove();
    testWaitingLaunchesFollowTheirPlace();
    testReferencesToARemovedPlaceComeBack();
    testTheCopyOfAKeptLayerIsWhatYouSee();
    testKeptLayersReturnHome();
#ifndef _WIN32
    testShowIsWrittenOnASmallStack();
#endif
    testImportedDeckStartsWithAPicture();
    testNextColumnSkipsEmptyOnes();
    testEarlyAutopilotLeavesShortClipsTheirTime();
    testPendingDeck();
    testNames();
    testClamp();
    testChoose();
    testRandom();
    testPlayheadPasses();
    testSchedulerBeats();
    testSchedulerFrames();
    testSchedulerEnd();
    testSchedulerJumpsAndIntervention();
    testSchedulerRetryAndIdle();
    testSeed();
    testResolve();
    testQuantizerOverride();
    testPreset();
    testComposition();
    testRelease();
    testClipTarget();
    testColumnPilot();
    testColumnPilotRules();
    testShape();
    return testing::finish();
}
