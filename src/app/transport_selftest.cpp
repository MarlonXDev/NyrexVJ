#include "app/transport_selftest.hpp"

#include "app/deck_selftest.hpp"
#include "core/clip_transport.hpp"
#include "core/composition.hpp"
#include "core/launch_quantizer.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "render/clip_library.hpp"
#include "render/engine.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

constexpr double kFrame = 1.0 / 60.0;

class Report {
public:
    void check(bool ok, const std::string& name, const std::string& detail = std::string()) {
        json item;
        item["name"] = name;
        item["ok"] = ok;
        if (!detail.empty()) {
            item["detail"] = detail;
        }
        items_.push_back(item);
        if (!ok) {
            ++failed_;
            logLine("Transport self test failed: " + name + (detail.empty() ? std::string() : " (" + detail + ")"));
        }
    }
    int failed() const { return failed_; }
    const json& items() const { return items_; }

private:
    json items_ = json::array();
    int failed_ = 0;
};

std::string number(double value, int digits = 2) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", digits, value);
    return text;
}

struct Change {
    double beat = 0.0;
    int column = -1;
};

struct Rig {
    Engine& engine;
    std::array<std::uint32_t, kLayerCount> seen{};
    std::array<std::uint32_t, kLayerCount> base{};
    std::array<std::vector<Change>, kLayerCount> changes;

    explicit Rig(Engine& target) : engine(target) {}

    void reset(double bpm = 120.0) {
        Composition setup = factoryPresets().front();
        setup.bpm = static_cast<float>(bpm);
        for (Layer& layer : setup.layers) {
            layer = Layer{};
        }
        const int library = static_cast<int>(clipLibrary().size());
        for (int layer = 0; layer < kLayerCount; ++layer) {
            for (int column = 0; column < 4; ++column) {
                setup.layers[static_cast<size_t>(layer)].cells[static_cast<size_t>(column)] = (layer * 4 + column) % library;
            }
        }
        setup.layers[3].cells.fill(-1);
        engine.applyComposition(setup);
        engine.paused = false;
        engine.blackout = false;
        engine.autopilotSuspended = false;
        engine.setExactLaunch(false);
        engine.setQuantizeGrid(QuantizeGrid::Off);
        engine.quantizer().cancelAll();
        for (int l = 0; l < kLayerCount; ++l) {
            engine.clearLayer(l);
        }
        engine.update(kFrame);
        for (int l = 0; l < kLayerCount; ++l) {
            seen[static_cast<size_t>(l)] = engine.triggerCount(l);
            base[static_cast<size_t>(l)] = seen[static_cast<size_t>(l)];
            changes[static_cast<size_t>(l)].clear();
        }
    }

    Layer& layer(int index) { return engine.comp.layers[static_cast<size_t>(index)]; }
    int active(int index) { return layer(index).activeColumn; }
    std::vector<Change>& log(int index) { return changes[static_cast<size_t>(index)]; }
    void mark() {
        for (int l = 0; l < kLayerCount; ++l) {
            seen[static_cast<size_t>(l)] = engine.triggerCount(l);
            base[static_cast<size_t>(l)] = seen[static_cast<size_t>(l)];
            changes[static_cast<size_t>(l)].clear();
        }
    }
    size_t starts(int index) const { return engine.triggerCount(index) - base[static_cast<size_t>(index)]; }

    void step() {
        engine.update(kFrame);
        for (int l = 0; l < kLayerCount; ++l) {
            const std::uint32_t count = engine.triggerCount(l);
            if (count != seen[static_cast<size_t>(l)]) {
                seen[static_cast<size_t>(l)] = count;
                changes[static_cast<size_t>(l)].push_back({engine.beat(), active(l)});
            }
        }
    }

    void run(double seconds) {
        const int frames = static_cast<int>(std::lround(seconds / kFrame));
        for (int i = 0; i < frames; ++i) {
            step();
        }
    }

    void runBeats(double beats) {
        run(beats * 60.0 / static_cast<double>(engine.beatClock().bpm()));
    }
};

FollowAction follow(FollowKind kind, FollowTime time = FollowTime::Beats, int amount = 4, int repeats = 1, int target = 0) {
    FollowAction result;
    result.kind = kind;
    result.time = time;
    result.amount = amount;
    result.repeats = repeats;
    result.target = target;
    return result;
}

std::string columns(const std::vector<Change>& list) {
    std::string text;
    for (const Change& item : list) {
        text += std::to_string(item.column) + " ";
    }
    return text;
}

bool spaced(const std::vector<Change>& list, double beats, double tolerance) {
    for (size_t i = 1; i < list.size(); ++i) {
        if (std::fabs((list[i].beat - list[i - 1].beat) - beats) > tolerance) {
            return false;
        }
    }
    return true;
}

void testClock(Rig& rig, Report& report) {
    rig.reset();
    const double before = rig.engine.beat();
    rig.run(2.0);
    const double gained = rig.engine.beat() - before;
    report.check(std::fabs(gained - 4.0) < 0.2, "the free beat clock runs at the tempo of the composition", number(gained));
}

void testToggle(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).transport[0].mode = TriggerMode::Toggle;
    rig.engine.requestTrigger(0, 0);
    report.check(rig.active(0) == 0, "toggle: the first press starts the clip");
    rig.engine.requestTrigger(0, 0);
    report.check(rig.active(0) == -1, "toggle: the second press clears the layer");
    rig.engine.requestTrigger(0, 0);
    report.check(rig.active(0) == 0, "toggle: the third press starts it again");
    rig.engine.requestTrigger(0, 1);
    report.check(rig.active(0) == 1, "toggle: another clip is started, not toggled");
    rig.engine.requestTrigger(0, 0);
    report.check(rig.active(0) == 0, "toggle: a toggle clip that does not play is started");
    rig.engine.setQuantizeGrid(QuantizeGrid::Bar);
    rig.engine.requestTrigger(0, 0);
    report.check(rig.active(0) == -1, "toggle: clearing is immediate even with a grid");
}

void testPiano(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).transport[1].mode = TriggerMode::Piano;
    rig.engine.requestTrigger(0, 1);
    report.check(rig.active(0) == 1, "piano: the press starts the clip");
    rig.engine.requestRelease(0, 1);
    report.check(rig.active(0) == -1, "piano: the release clears the layer");
    rig.engine.requestTrigger(0, 0);
    rig.engine.requestRelease(0, 0);
    report.check(rig.active(0) == 0, "piano: the release of a normal clip does nothing");
    rig.engine.requestTrigger(0, 1);
    rig.engine.requestTrigger(0, 2);
    rig.engine.requestRelease(0, 1);
    report.check(rig.active(0) == 2, "piano: the release does not clear a clip that was started later");

    rig.reset();
    rig.layer(0).transport[1].mode = TriggerMode::Piano;
    rig.layer(0).transport[1].quantize = static_cast<int>(QuantizeGrid::FourBars);
    rig.run(0.25);
    rig.engine.requestTrigger(0, 1);
    report.check(rig.active(0) == -1 && rig.engine.quantizer().pending() == 1, "piano: a start on a grid waits");
    rig.engine.requestRelease(0, 1);
    report.check(rig.engine.quantizer().pending() == 0, "piano: a release before the grid cancels the waiting start");
    rig.runBeats(20.0);
    report.check(rig.active(0) == -1, "piano: the cancelled start never happens");
}

void testLooseClip(Rig& rig, Report& report) {
    rig.reset();
    const int clip = rig.layer(0).cells[0];
    const int column = rig.engine.playLooseClip(1, clip);
    const bool hidden = column >= rig.engine.comp.columnCount;
    report.check(column >= 0 && rig.active(1) == column && rig.layer(1).guestOf[static_cast<size_t>(column)] == Engine::kLooseGuest, "timeline block: a clip plays on a layer without a cell of its own", std::to_string(column));
    report.check(hidden, "timeline block: the clip uses a column outside the shown grid", std::to_string(column) + " of " + std::to_string(rig.engine.comp.columnCount));
    const std::string saved = compositionToJson(rig.engine.comp);
    Composition reloaded;
    std::string error;
    const bool loaded = compositionFromJson(saved, reloaded, error);
    report.check(loaded && reloaded.layers[1].cells[static_cast<size_t>(column)] < 0, "timeline block: the clip is not saved with the show");
    rig.step();
    rig.step();
    report.check(rig.active(1) == column, "timeline block: the clip keeps playing over frames");
    rig.engine.stopLooseClip(1, column);
    report.check(rig.active(1) == -1 && rig.layer(1).cells[static_cast<size_t>(column)] < 0 && rig.layer(1).guestOf[static_cast<size_t>(column)] == 0, "timeline block: at the end of the block the clip stops and the cell is free again");
    rig.engine.trigger(1, 0);
    rig.engine.stopLooseClip(1, 0);
    report.check(rig.active(1) == 0, "timeline block: stopping never touches a normal clip of the layer");
}

void testClipTarget(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).transport[1].mode = TriggerMode::Piano;
    rig.layer(0).transport[1].target = ClipTarget::FirstFree;
    rig.engine.requestTrigger(0, 0);
    rig.engine.requestTrigger(1, 0);
    rig.engine.requestTrigger(0, 1);
    const int guestColumn = rig.active(2);
    const bool placed = guestColumn >= 0 && rig.layer(2).guestOf[static_cast<size_t>(guestColumn)] == 2 && rig.layer(2).cells[static_cast<size_t>(guestColumn)] == rig.layer(0).cells[1];
    report.check(placed && rig.active(0) == 0, "clip target: the first free layer plays a copy and the own layer keeps playing", std::to_string(guestColumn));
    rig.engine.requestRelease(0, 1);
    report.check(rig.active(2) == -1, "clip target: the release of a piano clip stops the copy");
    rig.step();
    bool gone = true;
    for (int c = 0; c < kColumnCount; ++c) {
        gone = gone && rig.layer(2).guestOf[static_cast<size_t>(c)] == 0;
    }
    report.check(gone && rig.layer(2).cells[0] >= 0, "clip target: the copy goes away and the cells of the layer stay");

    rig.reset();
    rig.layer(0).transport[2].target = ClipTarget::Selected;
    rig.engine.selectedLayer = 3;
    rig.engine.requestTrigger(0, 2);
    report.check(rig.active(3) == 2 && rig.layer(3).guestOf[2] == 3 && rig.active(0) == -1, "clip target: the selected layer plays the clip in the same column when it is empty");
    rig.engine.requestTrigger(3, 0);
    rig.step();
    report.check(rig.layer(3).guestOf[2] == 0 && rig.layer(3).cells[2] < 0, "clip target: the copy goes away when the layer stops");
    rig.engine.selectedLayer = 0;
}

void testContinue(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).transport[2].start = StartMode::Continue;
    rig.engine.requestTrigger(0, 2);
    const std::uint32_t first = rig.engine.triggerCount(0);
    rig.run(1.0);
    rig.engine.requestTrigger(0, 2);
    report.check(rig.engine.triggerCount(0) == first, "continue: a start of the clip that plays does nothing");
    rig.engine.requestTrigger(0, 0);
    rig.engine.requestTrigger(0, 2);
    report.check(rig.engine.triggerCount(0) == first + 2 && rig.active(0) == 2, "continue: a start from another clip still starts it");
    rig.engine.requestTrigger(0, 0);
    rig.engine.requestTrigger(0, 0);
    report.check(rig.engine.triggerCount(0) == first + 4, "restart: every start counts");
}

void testIgnoreColumn(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).transport[3].ignoreColumn = true;
    rig.layer(1).transport[3].ignoreColumn = true;
    rig.engine.requestTriggerColumn(3);
    report.check(rig.active(0) == -1 && rig.active(1) == -1, "ignore column: the column start skips the clips that ignore it");
    report.check(rig.active(2) == 3, "ignore column: the other layers start");
    rig.engine.requestTrigger(0, 3);
    report.check(rig.active(0) == 3, "ignore column: the clip itself still starts");
    rig.engine.triggerColumn(2);
    report.check(rig.active(0) == 2 && rig.active(1) == 2, "ignore column: other columns are not affected");
}

void testOwnQuantize(Rig& rig, Report& report) {
    rig.reset();
    rig.engine.setQuantizeGrid(QuantizeGrid::Off);
    rig.layer(0).transport[0].quantize = static_cast<int>(QuantizeGrid::Bar);
    rig.run(0.3);
    rig.engine.requestTrigger(0, 0);
    report.check(rig.active(0) == -1, "own grid: a clip with a bar grid waits although the deck is off");
    rig.engine.requestTrigger(0, 1);
    report.check(rig.active(0) == 1, "own grid: another clip of the layer starts at once");
    rig.engine.requestTrigger(0, 0);
    rig.mark();
    rig.runBeats(5.0);
    const bool onBar = !rig.log(0).empty() && std::fmod(rig.log(0).front().beat + 0.001, 4.0) < 0.2;
    report.check(rig.active(0) == 0 && onBar, "own grid: the clip starts on the bar", rig.log(0).empty() ? "none" : number(rig.log(0).front().beat));

    rig.reset();
    rig.engine.setQuantizeGrid(QuantizeGrid::Bar);
    rig.layer(0).transport[0].quantize = static_cast<int>(QuantizeGrid::Off);
    rig.run(0.3);
    rig.engine.requestTrigger(0, 0);
    report.check(rig.active(0) == 0, "own grid: a clip with grid off starts at once although the deck has a bar grid");
}

void testFollowNext(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 4);
    rig.engine.requestTrigger(0, 0);
    rig.mark();
    rig.runBeats(18.0);
    const std::vector<Change>& list = rig.log(0);
    report.check(list.size() == 4, "layer next: four changes in 18 beats", std::to_string(list.size()));
    report.check(columns(list) == "1 2 3 0 ", "layer next: the order skips the empty cells and wraps", columns(list));
    report.check(spaced(list, 4.0, 0.1), "layer next: 4 beats between the starts");
    report.check(!list.empty() && std::fabs(list.front().beat - (rig.engine.beat() - 18.0 + 4.0)) < 0.25, "layer next: the first start is 4 beats after the click");
    report.check(rig.starts(0) == list.size(), "layer next: every change is one start, none is doubled", std::to_string(rig.starts(0)));

    rig.layer(0).transport[2].follow = follow(FollowKind::Hold);
    rig.mark();
    rig.engine.requestTrigger(0, 1);
    rig.mark();
    rig.runBeats(30.0);
    report.check(rig.active(0) == 2 && rig.log(0).size() == 1, "clip hold: a clip with Do nothing keeps the layer", columns(rig.log(0)));

    rig.layer(0).transport[2].follow = follow(FollowKind::Target, FollowTime::Beats, 2, 1, 0);
    rig.engine.requestTrigger(0, 2);
    rig.mark();
    rig.runBeats(3.0);
    report.check(rig.active(0) == 0 && rig.log(0).size() == 1, "clip target: after 2 beats the numbered clip", columns(rig.log(0)));

    rig.layer(0).transport[0].follow = follow(FollowKind::Last, FollowTime::Beats, 1, 2);
    rig.layer(0).autopilot = follow(FollowKind::Hold);
    rig.engine.requestTrigger(0, 0);
    rig.mark();
    rig.runBeats(1.5);
    report.check(rig.active(0) == 0, "repeats: not after the first beat of two");
    rig.runBeats(1.0);
    report.check(rig.active(0) == 3, "repeats: last clip after 2 repeats of 1 beat");
}

void testFollowFirstPrevious(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(1).autopilot = follow(FollowKind::Previous, FollowTime::Beats, 2);
    rig.engine.requestTrigger(1, 0);
    rig.mark();
    rig.runBeats(9.0);
    report.check(columns(rig.log(1)) == "3 2 1 0 ", "previous: counts down and wraps", columns(rig.log(1)));
    rig.layer(1).autopilot = follow(FollowKind::First, FollowTime::Beats, 2);
    rig.engine.requestTrigger(1, 2);
    rig.mark();
    rig.runBeats(2.5);
    report.check(rig.active(1) == 0, "first: goes to the first filled clip");
}

void testRandom(Rig& rig, Report& report) {
    auto sequence = [&](std::uint32_t seed) {
        rig.reset();
        rig.engine.comp.autopilotSeed = seed;
        rig.layer(0).autopilot = follow(FollowKind::Random, FollowTime::Beats, 1);
        rig.engine.requestTrigger(0, 0);
        rig.mark();
        rig.runBeats(30.0);
        return columns(rig.log(0));
    };
    const std::string a = sequence(11);
    const std::string b = sequence(11);
    const std::string c = sequence(12);
    report.check(!a.empty() && a == b, "random: the same seed gives the same order", a);
    report.check(a != c, "random: another seed gives another order");
    bool repeated = false;
    for (size_t i = 2; i < a.size(); i += 2) {
        repeated = repeated || a[i] == a[i - 2];
    }
    report.check(!repeated, "random: never the clip that plays");
}

void testFrames(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Frames, 90);
    rig.engine.requestTrigger(0, 0);
    rig.mark();
    rig.run(2.9);
    report.check(rig.active(0) == 0, "frames: not before 90 frames of 30 a second");
    rig.run(0.3);
    report.check(rig.active(0) == 1 && rig.log(0).size() == 1, "frames: next after 3 seconds of layer time", columns(rig.log(0)));
}

void testEndNeedsVideo(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::End, 1);
    rig.engine.requestTrigger(0, 0);
    rig.mark();
    rig.runBeats(40.0);
    report.check(rig.log(0).empty(), "end: a clip without a play head has no end and never follows");
}

void testIntervention(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 8);
    rig.engine.requestTrigger(0, 0);
    rig.mark();
    rig.runBeats(6.0);
    rig.engine.requestTrigger(0, 2);
    rig.mark();
    rig.runBeats(7.0);
    report.check(rig.active(0) == 2 && rig.log(0).empty(), "intervention: a start by hand restarts the interval");
    rig.runBeats(1.5);
    report.check(rig.active(0) == 3 && rig.log(0).size() == 1, "intervention: the action follows 8 beats after the hand start", columns(rig.log(0)));
    rig.engine.clearLayer(0);
    rig.mark();
    rig.runBeats(20.0);
    report.check(rig.active(0) == -1 && rig.log(0).empty(), "intervention: a cleared layer stays empty");
    rig.engine.requestTrigger(0, 0);
    rig.mark();
    rig.runBeats(1.0);
    rig.layer(0).cells[1] = -1;
    rig.layer(0).cells[2] = -1;
    rig.layer(0).cells[3] = -1;
    rig.runBeats(8.0);
    report.check(rig.active(0) == 0 && rig.log(0).size() == 1, "empty slots: the only clip follows itself", columns(rig.log(0)));
    for (int c = 0; c < kColumnCount; ++c) {
        rig.layer(0).cells[static_cast<size_t>(c)] = -1;
    }
    rig.mark();
    rig.runBeats(20.0);
    report.check(rig.log(0).empty(), "empty layer: a layer without clips follows nothing and nothing breaks");
    rig.layer(3).autopilot = follow(FollowKind::Next, FollowTime::Beats, 1);
    rig.mark();
    rig.runBeats(10.0);
    report.check(rig.log(3).empty() && rig.active(3) == -1, "empty layer: the autopilot of an empty layer starts nothing");
}

void testGridAndPending(Rig& rig, Report& report) {
    rig.reset();
    rig.engine.setQuantizeGrid(QuantizeGrid::Bar);
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 3);
    rig.run(0.3);
    rig.engine.requestTrigger(0, 0);
    rig.runBeats(8.0);
    rig.mark();
    rig.runBeats(24.0);
    bool onBars = !rig.log(0).empty();
    for (const Change& item : rig.log(0)) {
        const double fraction = std::fmod(item.beat + 0.001, 4.0);
        onBars = onBars && fraction < 0.2;
    }
    report.check(onBars, "grid: follow starts land on the bar grid", columns(rig.log(0)));
    report.check(rig.log(0).size() >= 4 && rig.log(0).size() <= 8 && rig.starts(0) == rig.log(0).size(), "grid: no start is doubled while one waits", std::to_string(rig.log(0).size()) + " changes, " + std::to_string(rig.starts(0)) + " starts");

    rig.reset();
    rig.engine.setQuantizeGrid(QuantizeGrid::FourBars);
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 1);
    rig.engine.setExactLaunch(true);
    rig.engine.requestTrigger(0, 0);
    rig.engine.setExactLaunch(false);
    rig.mark();
    rig.runBeats(1.5);
    report.check(rig.engine.quantizer().pending() == 1, "pending: the follow start waits for the grid");
    rig.engine.requestTrigger(0, 3);
    report.check(rig.engine.quantizer().pending() <= 1, "pending: a start by hand replaces it");
    rig.mark();
    rig.runBeats(40.0);
    bool noStale = true;
    for (size_t i = 1; i < rig.log(0).size(); ++i) {
        noStale = noStale && rig.log(0)[i].beat - rig.log(0)[i - 1].beat > 1.0;
    }
    report.check(noStale, "pending: no start jumps in twice", columns(rig.log(0)));

    rig.reset();
    rig.engine.setQuantizeGrid(QuantizeGrid::FourBars);
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 1);
    rig.engine.setExactLaunch(true);
    rig.engine.requestTrigger(0, 0);
    rig.engine.setExactLaunch(false);
    rig.runBeats(1.5);
    report.check(rig.engine.quantizer().pending() == 1, "clear: a follow start is waiting");
    rig.engine.clearLayer(0);
    report.check(rig.engine.quantizer().pending() == 0, "clear: clearing the layer cancels it");
    rig.mark();
    rig.runBeats(20.0);
    report.check(rig.active(0) == -1 && rig.log(0).empty(), "clear: the layer stays empty");
}

void testJumps(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 8);
    rig.engine.requestTrigger(0, 0);
    rig.runBeats(2.0);
    rig.engine.shiftBeat(5000.0);
    rig.mark();
    rig.run(0.5);
    report.check(rig.log(0).size() <= 1, "jump forward: at most one start for a jump over many intervals", std::to_string(rig.log(0).size()));
    rig.runBeats(2.0);
    report.check(rig.log(0).size() <= 1, "jump forward: and not one for every missed interval");

    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 8);
    rig.engine.requestTrigger(0, 0);
    rig.runBeats(6.0);
    rig.engine.shiftBeat(-3000.0);
    rig.mark();
    rig.runBeats(4.0);
    report.check(rig.log(0).empty(), "jump back: the interval starts again from the new position");
    rig.runBeats(5.0);
    report.check(rig.log(0).size() == 1, "jump back: and the action follows after its interval", std::to_string(rig.log(0).size()));

    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 4);
    rig.engine.requestTrigger(0, 0);
    rig.engine.paused = true;
    rig.mark();
    rig.runBeats(30.0);
    rig.run(10.0);
    report.check(rig.log(0).empty(), "paused: no beat based action while the show is paused");
    rig.engine.paused = false;
    rig.runBeats(5.0);
    report.check(rig.log(0).size() == 1, "paused: it goes on when the show goes on", std::to_string(rig.log(0).size()));

    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 4);
    rig.engine.requestTrigger(0, 0);
    rig.engine.autopilotSuspended = true;
    rig.mark();
    rig.runBeats(20.0);
    report.check(rig.log(0).empty(), "suspended: a network sync follower runs no follow actions");
    rig.engine.autopilotSuspended = false;
    rig.runBeats(3.0);
    report.check(rig.log(0).empty(), "suspended: and starts its interval fresh afterwards");
    rig.runBeats(2.0);
    report.check(rig.log(0).size() == 1, "suspended: the action follows after the interval", std::to_string(rig.log(0).size()));
}

void testDecks(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Next, FollowTime::Beats, 4);
    rig.engine.requestTrigger(0, 0);
    rig.runBeats(3.0);
    rig.engine.duplicateActiveDeckTo(1);
    rig.engine.switchDeck(1);
    rig.mark();
    rig.runBeats(3.0);
    report.check(rig.log(0).empty(), "deck switch: the interval starts again on the other deck");
    rig.runBeats(2.0);
    report.check(rig.log(0).size() == 1, "deck switch: the action follows there as well", std::to_string(rig.log(0).size()));
}

void testPersistent(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).transport[2].persistent = true;
    rig.engine.requestTrigger(0, 2);
    rig.engine.requestTrigger(1, 1);
    rig.run(1.0);
    const int clip = rig.layer(0).cells[2];
    const double clock = rig.engine.layerClock(0);
    for (Layer& layer : rig.engine.comp.decks[2].layers) {
        layer = Layer{};
    }
    rig.engine.comp.decks[2].layers[0].cells[2] = (clip + 1) % static_cast<int>(clipLibrary().size());
    rig.engine.comp.deckUsed[2] = true;
    rig.engine.switchDeck(2);
    const int column = rig.active(0);
    const bool carried = column >= 0 && column != 2 && rig.layer(0).cells[static_cast<size_t>(column)] == clip && rig.layer(0).guestOf[static_cast<size_t>(column)] == -1;
    report.check(carried, "persistent: the clip goes on in a free cell of the new deck", std::to_string(column));
    report.check(std::fabs(rig.engine.layerClock(0) - clock) < 0.1, "persistent: it goes on at the same spot", std::to_string(rig.engine.layerClock(0) - clock));
    report.check(rig.active(1) == -1, "persistent: other clips stop as before");
    rig.engine.requestTrigger(0, 2);
    rig.step();
    report.check(rig.active(0) == 2 && rig.layer(0).cells[static_cast<size_t>(column)] < 0, "persistent: the carried copy leaves when another clip starts");
}

void testPreset(Rig& rig, Report& report) {
    rig.reset();
    rig.layer(0).autopilot = follow(FollowKind::Random, FollowTime::Frames, 30, 3);
    rig.layer(0).transport[1].mode = TriggerMode::Piano;
    rig.layer(0).transport[1].follow = follow(FollowKind::Target, FollowTime::End, 1, 2, 2);
    rig.engine.comp.autopilotSeed = 99;
    const std::string text = compositionToJson(rig.engine.comp);
    Composition loaded;
    std::string error;
    const bool ok = compositionFromJson(text, loaded, error);
    report.check(ok && loaded.layers[0].transport[1] == rig.layer(0).transport[1] && loaded.layers[0].autopilot == rig.layer(0).autopilot && loaded.autopilotSeed == 99, "preset: the settings survive a save and load", error);
}

void testCost(Rig& rig, Report& report, json& out) {
    rig.reset();
    for (int l = 0; l < 3; ++l) {
        rig.layer(l).autopilot = follow(FollowKind::Next, FollowTime::Beats, 8);
        rig.engine.requestTrigger(l, 0);
    }
    const int loops = 20000;
    const auto start = Clock::now();
    for (int i = 0; i < loops; ++i) {
        rig.engine.update(kFrame);
    }
    const double withPilot = std::chrono::duration<double, std::micro>(Clock::now() - start).count() / loops;
    rig.reset();
    for (int l = 0; l < 3; ++l) {
        rig.engine.requestTrigger(l, 0);
    }
    const auto startOff = Clock::now();
    for (int i = 0; i < loops; ++i) {
        rig.engine.update(kFrame);
    }
    const double without = std::chrono::duration<double, std::micro>(Clock::now() - startOff).count() / loops;
    out["updateMicrosWithAutopilot"] = withPilot;
    out["updateMicrosWithout"] = without;
    report.check(withPilot - without < 20.0, "cost: the autopilot adds next to nothing to an update", number(withPilot, 3) + " us against " + number(without, 3) + " us");
}

}

int runTransportSelfTest(Engine& engine, const std::string& outputPath) {
    Report report;
    json out;
    Rig rig(engine);
    testClock(rig, report);
    testToggle(rig, report);
    testPiano(rig, report);
    testClipTarget(rig, report);
    testContinue(rig, report);
    testIgnoreColumn(rig, report);
    testOwnQuantize(rig, report);
    testFollowNext(rig, report);
    testFollowFirstPrevious(rig, report);
    testRandom(rig, report);
    testFrames(rig, report);
    testEndNeedsVideo(rig, report);
    testIntervention(rig, report);
    testGridAndPending(rig, report);
    testJumps(rig, report);
    testDecks(rig, report);
    testPersistent(rig, report);
    testPreset(rig, report);
    testLooseClip(rig, report);
    runDeckChecks(engine, [&report](bool ok, const std::string& name, const std::string& detail) { report.check(ok, name, detail); });
    testCost(rig, report, out);
    rig.reset();
    out["checks"] = report.items();
    out["failed"] = report.failed();
    out["passed"] = report.failed() == 0;
    const std::string text = out.dump(2);
    logLine("Transport self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream file(outputPath);
        file << text << '\n';
    }
    return report.failed() == 0 ? 0 : 1;
}

}
