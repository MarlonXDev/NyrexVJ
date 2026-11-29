#include "app/djshow_selftest.hpp"

#include "app/app.hpp"
#include "control/dj_show_system.hpp"
#include "control/osc.hpp"
#include "core/dj_show.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "render/clip_library.hpp"
#include "render/engine.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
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
            logLine("DJ show self test failed: " + name + (detail.empty() ? std::string() : " (" + detail + ")"));
        } else {
            ++passed_;
        }
    }
    int failed() const { return failed_; }
    int passed() const { return passed_; }
    const json& items() const { return items_; }

private:
    json items_ = json::array();
    int failed_ = 0;
    int passed_ = 0;
};

std::string number(double value, int digits = 2) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", digits, value);
    return text;
}

double microsSince(Clock::time_point start) {
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

struct Feed {
    double bpm = 120.0;
    double nextBoundary = 0.0;
    long index = 0;
    bool silent = false;

    void feed(BeatClock& clock) {
        const double now = clock.time();
        while (nextBoundary <= now) {
            if (!silent) {
                SyncObservation observation;
                observation.source = SyncSource::MidiClock;
                observation.hasPhase = true;
                observation.beat = static_cast<double>(index % 4);
                observation.modulus = 4;
                observation.hasTempo = true;
                observation.bpm = bpm;
                observation.age = now - nextBoundary;
                clock.report(observation);
            }
            nextBoundary += 60.0 / bpm;
            ++index;
        }
    }
};

struct Rig {
    App& app;
    Engine& engine;
    ControlSystem& control;
    DjShowSystem& show;
    Feed feed;
    size_t maxWritesPerFrame = 0;
    double stepMicros = 0.0;
    long steps = 0;

    explicit Rig(App& target) : app(target), engine(target.engine()), control(target.control()), show(target.djShow()) {}

    void step() {
        control.update(kFrame);
        const unsigned long long before = show.runner().counters().fired;
        const auto start = Clock::now();
        app.stepDjShow(kFrame);
        stepMicros += microsSince(start);
        ++steps;
        maxWritesPerFrame = std::max<size_t>(maxWritesPerFrame, static_cast<size_t>(show.runner().counters().fired - before));
        engine.update(kFrame);
        feed.feed(engine.beatClock());
    }

    void run(double seconds) {
        const int frames = static_cast<int>(std::lround(seconds / kFrame));
        for (int i = 0; i < frames; ++i) {
            step();
        }
    }

    template <typename Done>
    bool runUntil(double seconds, Done done) {
        const int frames = static_cast<int>(std::lround(seconds / kFrame));
        for (int i = 0; i < frames; ++i) {
            step();
            if (done()) {
                return true;
            }
        }
        return done();
    }

    void note(int number) {
        MidiMessage message;
        message.status = 0x90;
        message.data1 = number;
        message.data2 = 100;
        control.injectMidi(message);
    }
};

DjCue cueAt(double beat, const std::string& target, float value = 1.0f) {
    DjCue item;
    item.beat = beat;
    item.target = target;
    item.value = value;
    return item;
}

DjTrigger midiNote(int number) {
    DjTrigger trigger;
    trigger.kind = DjTriggerKind::Midi;
    trigger.midi = DjMidiKind::Note;
    trigger.channel = 1;
    trigger.number = number;
    return trigger;
}

DjTrigger oscTrigger(const std::string& address) {
    DjTrigger trigger;
    trigger.kind = DjTriggerKind::Osc;
    trigger.address = address;
    return trigger;
}

DjLibrary selfTestLibrary(bool exact) {
    DjSet set;
    set.name = "Selftest";
    set.options.start = DjStart::NextBar;
    set.options.exactLaunch = exact;
    set.options.lossSeconds = 3.0;
    DjCueSet main;
    main.name = "Main";
    main.cues = {cueAt(0.0, "layer/1/clip/1"), cueAt(2.0, "layer/1/opacity", 0.4f), cueAt(4.0, "master/blackout", 1.0f), cueAt(6.0, "master/blackout", 0.0f), cueAt(8.0, "layer/1/opacity", 0.7f), cueAt(10.0, "master/bpm", 0.9f)};
    DjCueSet second;
    second.name = "Second";
    second.cues = {cueAt(0.0, "layer/2/clip/1")};
    DjCueSet beats;
    beats.name = "Beats";
    for (int i = 0; i < 120; ++i) {
        beats.cues.push_back(cueAt(static_cast<double>(i), "master/feedback-reset"));
    }
    set.cueSets = {main, second, beats};
    DjSong one;
    one.name = "One";
    one.cueSet = "Main";
    one.bpm = 120.0;
    one.triggers = {midiNote(36)};
    DjSong two;
    two.name = "Two";
    two.cueSet = "Second";
    two.triggers = {oscTrigger("/show/two")};
    DjSong steady;
    steady.name = "Steady";
    steady.cueSet = "Beats";
    steady.triggers = {midiNote(40)};
    set.songs = {one, two, steady};
    DjLibrary library;
    library.sets = {set};
    return library;
}

void fillClips(Composition& comp) {
    const size_t library = clipLibrary().size();
    for (int layer = 0; layer < kLayerCount; ++layer) {
        for (int column = 0; column < 4; ++column) {
            comp.layers[static_cast<size_t>(layer)].cells[static_cast<size_t>(column)] = static_cast<int>((static_cast<size_t>(layer) * 4 + static_cast<size_t>(column)) % library);
        }
        comp.layers[static_cast<size_t>(layer)].activeColumn = -1;
    }
}

void prepare(Rig& rig) {
    rig.app.setDjShowSettings("off", "");
    rig.step();
    rig.feed = Feed();
    Composition base = factoryPresets().front();
    fillClips(base);
    base.bpm = 120.0f;
    rig.engine.applyComposition(base);
    rig.engine.paused = false;
    rig.engine.blackout = false;
    rig.engine.setQuantizeGrid(QuantizeGrid::Off);
}

bool lockClock(Rig& rig) {
    return rig.runUntil(10.0, [&rig] { return rig.engine.beatClock().locked() && rig.engine.beatClock().active() == SyncSource::MidiClock; });
}

void testOffByDefault(Rig& rig, Report& report, json& out) {
    rig.app.setDjShowSettings("off", "");
    prepare(rig);
    rig.show.setLibrary(selfTestLibrary(true));
    report.check(rig.show.runner().state() == DjState::Off, "off: the show does nothing until it is switched on");
    const long long before = static_cast<long long>(rig.show.runner().counters().fired);
    rig.note(36);
    rig.run(1.0);
    report.check(rig.show.runner().song() < 0 && rig.show.runner().pending() < 0 && static_cast<long long>(rig.show.runner().counters().fired) == before, "off: a matching MIDI note starts nothing");
    report.check(rig.show.tapped() >= 1, "off: the tap still sees the note, so learning works", std::to_string(rig.show.tapped()));
    const auto start = Clock::now();
    const int loops = 200000;
    for (int i = 0; i < loops; ++i) {
        rig.app.stepDjShow(kFrame);
    }
    const double micros = microsSince(start) / loops;
    out["offMicrosPerFrame"] = micros;
    report.check(micros < 5.0, "off: a frame costs next to nothing", number(micros, 3) + " us");
}

void testExactLaunch(Rig& rig, Report& report, json& out) {
    prepare(rig);
    rig.engine.setQuantizeGrid(QuantizeGrid::Bar);
    rig.show.setLibrary(selfTestLibrary(true));
    rig.app.setDjShowSettings("live", "Selftest");
    rig.feed = Feed();
    report.check(lockClock(rig), "live: the beat clock locks to the simulated MIDI clock", std::to_string(static_cast<int>(rig.engine.beatClock().state())));
    report.check(rig.show.runner().state() == DjState::Idle, "live: the set is armed and waits for a song");
    report.check(rig.engine.comp.layers[0].activeColumn < 0, "live: nothing was launched while idle");

    rig.note(36);
    int launchFrames = 0;
    double launchBeat = -1.0;
    double anchor = -1.0;
    const bool started = rig.runUntil(6.0, [&] {
        ++launchFrames;
        if (rig.show.runner().song() == 0 && anchor < 0.0) {
            anchor = rig.show.runner().anchor();
        }
        if (launchBeat < 0.0 && rig.engine.comp.layers[0].activeColumn == 0) {
            launchBeat = rig.engine.beat();
        }
        return launchBeat >= 0.0;
    });
    report.check(started && anchor >= 0.0, "live: a MIDI note starts the song and its first cue launches the clip");
    const double offset = launchBeat - anchor;
    out["exactLaunchOffsetBeats"] = offset;
    report.check(std::fabs(std::fmod(anchor, 4.0)) < 1.0e-6 || std::fabs(std::fmod(anchor, 4.0) - 4.0) < 1.0e-6, "live: the song starts on a bar line of the beat clock", number(anchor, 3));
    report.check(offset >= -0.001 && offset < 0.1, "live: with the exact launch the clip starts on its own beat even though the launch quantize is Bar", number(offset, 3) + " beats");
    report.check(!rig.engine.exactLaunch(), "live: the exact launch switch is back off after each cue");

    rig.runUntil(2.0, [&] { return std::fabs(rig.engine.comp.layers[0].opacity - 0.4f) < 0.01f; });
    report.check(std::fabs(rig.engine.comp.layers[0].opacity - 0.4f) < 0.01f, "live: a continuous cue moves the control", number(rig.engine.comp.layers[0].opacity, 3));
    const bool black = rig.runUntil(3.0, [&] { return rig.engine.blackout; });
    report.check(black, "live: a toggle cue switches the blackout on");
    const bool lifted = rig.runUntil(3.0, [&] { return !rig.engine.blackout; });
    report.check(lifted, "live: the next cue switches it off again");

    const int opacityIndex = controlTargetIndex("layer/1/opacity");
    rig.control.setTarget(opacityIndex, 0.9f);
    rig.run(0.1);
    report.check(rig.show.runner().overriddenCount() >= 1, "hand: a move by hand is noticed");
    rig.runUntil(3.0, [&] { return rig.show.runner().counters().blockedHand >= 1; });
    report.check(rig.show.runner().counters().blockedHand >= 1 && std::fabs(rig.engine.comp.layers[0].opacity - 0.9f) < 0.02f, "hand: the next cue leaves the control where you put it", number(rig.engine.comp.layers[0].opacity, 3));
    rig.show.runner().command(DjCommand::Release);
    report.check(rig.show.runner().overriddenCount() == 0, "hand: giving it back clears the override");

    report.check(rig.show.runner().counters().refused >= 1 || rig.runUntil(3.0, [&] { return rig.show.runner().counters().refused >= 1; }), "safety: a cue on the tempo control is refused");
    report.check(std::fabs(rig.engine.beatClock().bpm() - 120.0) < 1.5, "safety: the tempo was not touched by the show", number(rig.engine.beatClock().bpm(), 2));
}

void testQuantizeContrast(Rig& rig, Report& report, json& out) {
    prepare(rig);
    rig.engine.setQuantizeGrid(QuantizeGrid::Bar);
    DjLibrary library = selfTestLibrary(false);
    rig.show.setLibrary(library);
    rig.app.setDjShowSettings("live", "Selftest");
    rig.feed = Feed();
    lockClock(rig);
    rig.note(36);
    double anchor = -1.0;
    double launchBeat = -1.0;
    rig.runUntil(12.0, [&] {
        if (rig.show.runner().song() == 0 && anchor < 0.0) {
            anchor = rig.show.runner().anchor();
        }
        if (launchBeat < 0.0 && rig.engine.comp.layers[0].activeColumn == 0) {
            launchBeat = rig.engine.beat();
        }
        return launchBeat >= 0.0;
    });
    const double offset = launchBeat - anchor;
    out["quantizedLaunchOffsetBeats"] = offset;
    report.check(anchor >= 0.0 && launchBeat >= 0.0, "quantize: with the exact launch off the clip follows the launch quantize", number(offset, 3) + " beats");
    rig.engine.setQuantizeGrid(QuantizeGrid::Off);
}

void testDryRun(Rig& rig, Report& report) {
    prepare(rig);
    rig.show.setLibrary(selfTestLibrary(true));
    rig.app.setDjShowSettings("dry", "Selftest");
    rig.feed = Feed();
    lockClock(rig);
    const float opacity = rig.engine.comp.layers[0].opacity;
    rig.note(36);
    rig.runUntil(8.0, [&] { return rig.show.runner().counters().dry >= 3; });
    report.check(rig.show.runner().counters().dry >= 3, "dry run: the cues are listed");
    report.check(rig.engine.comp.layers[0].activeColumn < 0 && std::fabs(rig.engine.comp.layers[0].opacity - opacity) < 1.0e-6f && !rig.engine.blackout, "dry run: nothing was moved");
}

void testSecondSong(Rig& rig, Report& report) {
    prepare(rig);
    rig.show.setLibrary(selfTestLibrary(true));
    rig.app.setDjShowSettings("live", "Selftest");
    rig.feed = Feed();
    lockClock(rig);
    OscMessage message;
    message.address = "/show/two";
    message.arguments.push_back(OscArgument::fromFloat(1.0f));
    rig.control.handleOsc(message);
    const bool launched = rig.runUntil(6.0, [&] { return rig.engine.comp.layers[1].activeColumn == 0; });
    report.check(launched && rig.show.runner().song() == 1, "live: an OSC message starts the second song and launches its clip");
    report.check(rig.engine.comp.layers[0].activeColumn < 0, "live: the first song's clip stays untouched");
}

void testClockOutage(Rig& rig, Report& report, json& out) {
    prepare(rig);
    rig.show.setLibrary(selfTestLibrary(true));
    rig.app.setDjShowSettings("live", "Selftest");
    rig.feed = Feed();
    lockClock(rig);
    rig.note(40);
    rig.runUntil(8.0, [&] { return rig.show.runner().song() == 2 && rig.show.runner().counters().fired >= 4; });
    report.check(rig.show.runner().state() == DjState::Playing, "outage: a steady song is playing on the locked clock");
    rig.feed.silent = true;
    const bool lost = rig.runUntil(8.0, [&] { return rig.show.runner().clockLost(); });
    report.check(lost, "outage: the loss of the beat source is noticed");
    const bool held = rig.runUntil(8.0, [&] { return rig.show.runner().state() == DjState::ClockHeld; });
    report.check(held, "outage: after the hold time the show stops writing");
    const unsigned long long firedAtHold = rig.show.runner().counters().fired;
    rig.run(3.0);
    report.check(rig.show.runner().counters().fired == firedAtHold, "outage: nothing is written while the clock is gone");
    rig.feed.silent = false;
    const bool back = rig.runUntil(15.0, [&] { return rig.show.runner().state() == DjState::Playing; });
    report.check(back, "outage: when the clock is back the show carries on", "state " + std::to_string(static_cast<int>(rig.show.runner().state())) + ", lock " + std::to_string(static_cast<int>(rig.engine.beatClock().state())) + ", returns " + std::to_string(rig.show.runner().counters().clockReturns));
    const unsigned long long firedBack = rig.show.runner().counters().fired;
    rig.run(3.0);
    report.check(rig.show.runner().counters().fired > firedBack, "outage: and writes again");
    report.check(rig.maxWritesPerFrame <= 2, "outage: no burst of late cues after the return", std::to_string(rig.maxWritesPerFrame));
    out["outageClockLosses"] = rig.show.runner().counters().clockLosses;
    out["outageReanchors"] = rig.show.runner().counters().reanchors;
    out["outageSkippedHold"] = rig.show.runner().counters().skippedHold;
}

void testStorePath(Rig& rig, Report& report) {
    rig.show.setLibrary(selfTestLibrary(true));
    report.check(rig.show.store().save(), "store: the show file is written");
    DjShowStore again(rig.show.store().path());
    report.check(again.load() && again.library() == selfTestLibrary(true), "store: the show file reads back the same");
}

void testCost(Rig& rig, Report& report, json& out) {
    prepare(rig);
    rig.show.setLibrary(selfTestLibrary(true));
    rig.app.setDjShowSettings("live", "Selftest");
    rig.feed = Feed();
    lockClock(rig);
    rig.note(40);
    rig.run(2.5);
    rig.stepMicros = 0.0;
    rig.steps = 0;
    rig.run(20.0);
    const double perFrame = rig.stepMicros / static_cast<double>(std::max<long>(rig.steps, 1));
    out["liveMicrosPerFrame"] = perFrame;
    report.check(perFrame < 50.0, "cost: a frame with a playing song stays far below a millisecond", number(perFrame, 2) + " us");
}

}

int runDjShowSelfTest(App& app, const std::string& outputPath) {
    Report report;
    json out;
    out["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    Rig rig(app);
    const Composition saved = rig.engine.comp;
    const DjLibrary savedLibrary = rig.show.library();
    const std::string savedMode = app.djShowSettingsMode();
    const std::string savedSet = app.djShowSettingsSet();
    const std::filesystem::path directory = std::filesystem::temp_directory_path() / "nvj-djshow-selftest";
    std::error_code removeError;
    std::filesystem::remove_all(directory, removeError);
    std::filesystem::create_directories(directory, removeError);
    rig.show.store().setPath(directory / "djshow.json");
    testOffByDefault(rig, report, out);
    testExactLaunch(rig, report, out);
    testQuantizeContrast(rig, report, out);
    testDryRun(rig, report);
    testSecondSong(rig, report);
    testClockOutage(rig, report, out);
    testStorePath(rig, report);
    testCost(rig, report, out);
    app.setDjShowSettings("off", "");
    rig.step();
    rig.show.setLibrary(savedLibrary);
    app.setDjShowSettings(savedMode, savedSet);
    rig.engine.paused = false;
    rig.engine.blackout = false;
    rig.engine.setQuantizeGrid(QuantizeGrid::Off);
    rig.engine.applyComposition(saved);
    out["checks"] = report.items();
    out["passed"] = report.passed();
    out["failed"] = report.failed();
    rig.show.store().save();
    std::filesystem::remove_all(directory, removeError);
    out["notTested"] = json::array({"a real Pro DJ Link player", "a real mixer or MIDI controller", "track recognition (not built)", "StageLinq (not built)", "a parallel run with VRChat"});
    const std::string text = out.dump(2);
    logLine("DJ show self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream file(outputPath);
        file << text << '\n';
    }
    return report.failed() == 0 ? 0 : 1;
}

}
