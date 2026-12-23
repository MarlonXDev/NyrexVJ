#include "check.hpp"

#include "control/control_system.hpp"
#include "control/dj_show_system.hpp"
#include "core/beat_clock.hpp"
#include "core/dj_show.hpp"
#include "core/djlink.hpp"
#include "djlink_sim.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace nvj;

class FakeShowHost final : public DjShowHost {
public:
    DjTargetKind kind(const std::string& target) const override {
        const auto it = kinds.find(target);
        return it == kinds.end() ? DjTargetKind::Unknown : it->second;
    }
    bool read(const std::string& target, float& value) const override {
        const auto it = values.find(target);
        if (it == values.end()) {
            return false;
        }
        value = it->second;
        return true;
    }
    bool write(const std::string& target, float value, bool exactLaunch) override {
        if (refuse) {
            return false;
        }
        writes.push_back({target, value, exactLaunch});
        values[target] = value;
        return true;
    }
    struct Write {
        std::string target;
        float value;
        bool exact;
    };
    std::map<std::string, DjTargetKind> kinds;
    std::map<std::string, float> values;
    std::vector<Write> writes;
    bool refuse = false;
};

FakeShowHost makeHost() {
    FakeShowHost host;
    host.kinds["t.trigger"] = DjTargetKind::Trigger;
    host.kinds["t.toggle"] = DjTargetKind::Toggle;
    host.kinds["t.level"] = DjTargetKind::Continuous;
    host.kinds["t.other"] = DjTargetKind::Continuous;
    host.values["t.level"] = 0.0f;
    host.values["t.other"] = 0.0f;
    host.values["t.toggle"] = 0.0f;
    return host;
}

DjCue cue(double beat, const std::string& target, float value = 1.0f) {
    DjCue item;
    item.beat = beat;
    item.target = target;
    item.value = value;
    return item;
}

DjTrigger midiNote(int channel, int number) {
    DjTrigger trigger;
    trigger.kind = DjTriggerKind::Midi;
    trigger.midi = DjMidiKind::Note;
    trigger.channel = channel;
    trigger.number = number;
    return trigger;
}

DjTrigger oscTrigger(const std::string& address) {
    DjTrigger trigger;
    trigger.kind = DjTriggerKind::Osc;
    trigger.address = address;
    return trigger;
}

DjTrigger timecodeTrigger(double from, double to) {
    DjTrigger trigger;
    trigger.kind = DjTriggerKind::Timecode;
    trigger.from = from;
    trigger.to = to;
    return trigger;
}

DjMessage noteOn(int channel, int number, int velocity = 100) {
    DjMessage message;
    message.status = 0x90 | ((channel - 1) & 0x0F);
    message.data1 = number;
    message.data2 = velocity;
    return message;
}

DjMessage oscMessage(const std::string& address, bool withArgument = false, float argument = 1.0f) {
    DjMessage message;
    message.osc = true;
    message.address = address;
    message.hasArgument = withArgument;
    message.argument = argument;
    return message;
}

DjSet showSet() {
    DjSet set;
    set.name = "Night";
    DjCueSet a;
    a.name = "A";
    a.cues = {cue(0.0, "t.trigger"), cue(2.0, "t.level", 0.5f), cue(4.0, "t.toggle", 0.9f), cue(6.0, "t.level", 0.8f)};
    DjCueSet b;
    b.name = "B";
    b.cues = {cue(0.0, "t.level", 0.2f), cue(8.0, "t.trigger")};
    set.cueSets = {a, b};
    DjSong one;
    one.name = "One";
    one.cueSet = "A";
    one.bpm = 128.0;
    one.triggers = {midiNote(1, 36)};
    DjSong two;
    two.name = "Two";
    two.cueSet = "B";
    two.bpm = 124.0;
    two.triggers = {oscTrigger("/show/two")};
    DjSong three;
    three.name = "Three";
    three.cueSet = "A";
    three.triggers = {timecodeTrigger(100.0, 200.0)};
    set.songs = {one, two, three};
    DjCommandBinding next;
    next.command = DjCommand::Next;
    next.trigger = midiNote(1, 60);
    DjCommandBinding previous;
    previous.command = DjCommand::Previous;
    previous.trigger = midiNote(1, 59);
    set.commands = {next, previous};
    return set;
}

struct Rig {
    DjShowRunner runner;
    FakeShowHost host = makeHost();
    DjFrame frame;
    double time = 0.0;

    Rig() {
        frame.bpm = 120.0;
        frame.beat = 0.0;
        frame.lock = LockState::Free;
        frame.source = SyncSource::Manual;
    }

    void step(double dt = 1.0 / 60.0, bool advance = true) {
        time += dt;
        if (advance && frame.running) {
            frame.beat += frame.bpm * dt / 60.0;
        }
        frame.dt = dt;
        frame.time = time;
        runner.update(frame, host);
    }

    void run(double seconds) {
        const int steps = static_cast<int>(std::lround(seconds * 60.0));
        for (int i = 0; i < steps; ++i) {
            step();
        }
    }

    void runBeats(double beats) {
        run(beats * 60.0 / frame.bpm);
    }

    void jumpTo(double beat) {
        frame.beat = beat;
        ++frame.clockJumps;
    }
};

std::string tempPath(const char* name) {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "nvj_djshow_tests";
    std::filesystem::create_directories(dir);
    return (dir / name).string();
}

std::string readAll(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

void writeAll(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

void testNames() {
    for (int i = 0; i < kDjCommandCount; ++i) {
        bool known = false;
        const DjCommand command = static_cast<DjCommand>(i);
        CHECK(djCommandFromName(djCommandName(command), known) == command && known);
    }
    for (int i = 0; i < 3; ++i) {
        bool known = false;
        CHECK(djTriggerKindFromName(djTriggerKindName(static_cast<DjTriggerKind>(i)), known) == static_cast<DjTriggerKind>(i) && known);
        known = false;
        CHECK(djMidiKindFromName(djMidiKindName(static_cast<DjMidiKind>(i)), known) == static_cast<DjMidiKind>(i) && known);
    }
    for (int i = 0; i < 2; ++i) {
        bool known = false;
        CHECK(djStartFromName(djStartName(static_cast<DjStart>(i)), known) == static_cast<DjStart>(i) && known);
    }
    bool known = true;
    djCommandFromName("explode", known);
    CHECK(!known);
    known = true;
    djTriggerKindFromName("serial", known);
    CHECK(!known);
    known = true;
    djMidiKindFromName("pitchbend", known);
    CHECK(!known);
    known = true;
    djStartFromName("later", known);
    CHECK(!known);
    CHECK(djModeFromName("live") == DjMode::Live);
    CHECK(djModeFromName("dry") == DjMode::DryRun);
    CHECK(djModeFromName("off") == DjMode::Off);
    CHECK(djModeFromName("") == DjMode::Off);
    CHECK(djModeFromName("LIVE") == DjMode::Off);
    CHECK(std::string(djModeName(DjMode::DryRun)) == "dry");
    CHECK(std::string(djModeName(static_cast<DjMode>(9))) == "off");
}

void testMatching() {
    DjTrigger note = midiNote(1, 36);
    CHECK(djTriggerMatches(note, noteOn(1, 36)));
    CHECK(!djTriggerMatches(note, noteOn(2, 36)));
    CHECK(!djTriggerMatches(note, noteOn(1, 37)));
    CHECK(!djTriggerMatches(note, noteOn(1, 36, 0)));
    DjMessage off = noteOn(1, 36);
    off.status = 0x80;
    CHECK(!djTriggerMatches(note, off));
    note.channel = 0;
    CHECK(djTriggerMatches(note, noteOn(1, 36)));
    CHECK(djTriggerMatches(note, noteOn(16, 36)));

    DjTrigger program = midiNote(2, 5);
    program.midi = DjMidiKind::Program;
    DjMessage change;
    change.status = 0xC1;
    change.data1 = 5;
    CHECK(djTriggerMatches(program, change));
    change.status = 0xC0;
    CHECK(!djTriggerMatches(program, change));
    change.status = 0xC1;
    change.data1 = 6;
    CHECK(!djTriggerMatches(program, change));

    DjTrigger controller = midiNote(1, 20);
    controller.midi = DjMidiKind::Controller;
    DjMessage cc;
    cc.status = 0xB0;
    cc.data1 = 20;
    cc.data2 = 127;
    CHECK(djTriggerMatches(controller, cc));
    cc.data2 = 63;
    CHECK(!djTriggerMatches(controller, cc));
    cc.data2 = 64;
    CHECK(djTriggerMatches(controller, cc));

    const DjTrigger osc = oscTrigger("/show/two");
    CHECK(djTriggerMatches(osc, oscMessage("/show/two")));
    CHECK(djTriggerMatches(osc, oscMessage("/show/two", true, 1.0f)));
    CHECK(!djTriggerMatches(osc, oscMessage("/show/two", true, 0.0f)));
    CHECK(!djTriggerMatches(osc, oscMessage("/show/twoo")));
    CHECK(!djTriggerMatches(osc, oscMessage("/show")));
    CHECK(!djTriggerMatches(osc, noteOn(1, 36)));
    DjMessage midiLike = noteOn(1, 36);
    midiLike.osc = true;
    CHECK(!djTriggerMatches(midiNote(1, 36), midiLike));

    const DjTrigger window = timecodeTrigger(10.0, 20.0);
    CHECK(!djTriggerMatches(window, noteOn(1, 1)));
    CHECK(djTimecodeMatches(window, 10.0));
    CHECK(djTimecodeMatches(window, 19.999));
    CHECK(!djTimecodeMatches(window, 20.0));
    CHECK(!djTimecodeMatches(window, 9.999));
    CHECK(!djTimecodeMatches(window, std::numeric_limits<double>::quiet_NaN()));
    CHECK(!djTimecodeMatches(note, 5.0));

    CHECK(djTriggerUsable(midiNote(0, 0)));
    CHECK(djTriggerUsable(midiNote(16, 127)));
    CHECK(!djTriggerUsable(midiNote(17, 5)));
    CHECK(!djTriggerUsable(midiNote(1, 128)));
    CHECK(!djTriggerUsable(midiNote(-1, 5)));
    CHECK(djTriggerUsable(oscTrigger("/a")));
    CHECK(!djTriggerUsable(oscTrigger("a")));
    CHECK(!djTriggerUsable(oscTrigger("")));
    CHECK(!djTriggerUsable(oscTrigger("/" + std::string(kDjMaxAddress, 'x'))));
    CHECK(djTriggerUsable(timecodeTrigger(0.0, 1.0)));
    CHECK(!djTriggerUsable(timecodeTrigger(5.0, 5.0)));
    CHECK(!djTriggerUsable(timecodeTrigger(6.0, 5.0)));
    CHECK(!djTriggerUsable(timecodeTrigger(-1.0, 5.0)));
    CHECK(!djTriggerUsable(timecodeTrigger(0.0, kDjMaxTimecode + 1.0)));
    CHECK(!djTriggerUsable(timecodeTrigger(0.0, std::numeric_limits<double>::infinity())));
}

void testTempoHint() {
    CHECK(djTempoHint(120.0, 120.0) == DjTempoHint::Matches);
    CHECK(djTempoHint(120.0, 123.0) == DjTempoHint::Matches);
    CHECK(djTempoHint(120.0, 116.5) == DjTempoHint::Matches);
    CHECK(djTempoHint(120.0, 116.0) == DjTempoHint::Differs);
    CHECK(djTempoHint(120.0, 240.0) == DjTempoHint::MatchesHalfOrDouble);
    CHECK(djTempoHint(120.0, 60.0) == DjTempoHint::MatchesHalfOrDouble);
    CHECK(djTempoHint(120.0, 135.0) == DjTempoHint::Differs);
    CHECK(djTempoHint(120.0, 90.0) == DjTempoHint::Differs);
    CHECK(djTempoHint(0.0, 120.0) == DjTempoHint::None);
    CHECK(djTempoHint(120.0, 0.0) == DjTempoHint::None);
    CHECK(djTempoHint(std::numeric_limits<double>::quiet_NaN(), 120.0) == DjTempoHint::None);
    CHECK(djTempoHint(120.0, std::numeric_limits<double>::infinity()) == DjTempoHint::None);
    CHECK(djTempoHint(-5.0, 120.0) == DjTempoHint::None);
}

void testEditing() {
    DjLibrary library;
    CHECK(addDjSet(library, "Club"));
    CHECK(addDjSet(library, "Club"));
    CHECK(library.sets.size() == 2 && library.sets[0].name == "Club" && library.sets[1].name == "Club 2");
    CHECK(library.find("Club 2") == 1 && library.find("none") < 0);
    for (size_t i = library.sets.size(); i < kDjMaxSets; ++i) {
        CHECK(addDjSet(library, "Set"));
    }
    CHECK(!addDjSet(library, "More"));
    CHECK(library.sets.size() == kDjMaxSets);
    std::vector<std::string> names;
    for (const DjSet& set : library.sets) {
        names.push_back(set.name);
    }
    for (size_t i = 0; i < names.size(); ++i) {
        for (size_t j = i + 1; j < names.size(); ++j) {
            CHECK(names[i] != names[j]);
        }
    }

    CHECK(freeDjName({}, "").size() > 0);
    CHECK(freeDjName({"A"}, "A") == "A 2");
    CHECK(freeDjName({"A", "A 2"}, "A") == "A 3");
    const std::string longName(200, 'x');
    CHECK(freeDjName({}, longName).size() == kDjMaxName);
    CHECK(freeDjName({std::string(kDjMaxName, 'x')}, longName).size() <= kDjMaxName);

    DjSet set;
    for (size_t i = 0; i < kDjMaxSongs; ++i) {
        CHECK(addDjSong(set));
    }
    CHECK(!addDjSong(set));
    CHECK(removeDjSong(set, 0));
    CHECK(!removeDjSong(set, 500));
    CHECK(set.songs.size() == kDjMaxSongs - 1);

    DjSet cues;
    CHECK(addDjCueSet(cues, "A"));
    CHECK(addDjCueSet(cues, "B"));
    CHECK(!renameDjCueSet(cues, 1, "A"));
    CHECK(!renameDjCueSet(cues, 1, ""));
    CHECK(!renameDjCueSet(cues, 9, "Z"));
    CHECK(!renameDjCueSet(cues, 1, std::string(kDjMaxName + 1, 'q')));
    DjSong song;
    song.name = "S";
    song.cueSet = "B";
    cues.songs.push_back(song);
    CHECK(renameDjCueSet(cues, 1, "Bee"));
    CHECK(cues.songs[0].cueSet == "Bee");
    CHECK(renameDjCueSet(cues, 1, "Bee"));
    CHECK(removeDjCueSet(cues, 1));
    CHECK(cues.songs[0].cueSet.empty());
    CHECK(!removeDjCueSet(cues, 5));
    for (size_t i = cues.cueSets.size(); i < kDjMaxCueSets; ++i) {
        CHECK(addDjCueSet(cues, "C"));
    }
    CHECK(!addDjCueSet(cues, "C"));

    DjCueSet list;
    CHECK(addDjCue(list, cue(4.0, "x")) == 0);
    CHECK(addDjCue(list, cue(2.0, "y")) == 0);
    CHECK(addDjCue(list, cue(4.0, "z")) == 2);
    CHECK(list.cues[0].target == "y" && list.cues[1].target == "x" && list.cues[2].target == "z");
    CHECK(addDjCue(list, cue(-1.0, "q")) < 0);
    CHECK(addDjCue(list, cue(kDjMaxBeat + 1.0, "q")) < 0);
    CHECK(addDjCue(list, cue(std::numeric_limits<double>::quiet_NaN(), "q")) < 0);
    CHECK(addDjCue(list, cue(1.0, "")) < 0);
    CHECK(addDjCue(list, cue(1.0, std::string(kDjMaxTarget + 1, 'a'))) < 0);
    CHECK(addDjCue(list, cue(1.0, "v", 7.0f)) >= 0);
    CHECK(list.cues[0].value == 1.0f);
    CHECK(removeDjCue(list, 0));
    CHECK(!removeDjCue(list, 40));
    while (list.cues.size() < kDjMaxCues) {
        CHECK(addDjCue(list, cue(1.0, "f")) >= 0);
    }
    CHECK(addDjCue(list, cue(1.0, "f")) < 0);

    std::vector<DjCue> unsorted = {cue(3.0, "c"), cue(1.0, "a"), cue(1.0, "b"), cue(2.0, "d")};
    sortDjCues(unsorted);
    CHECK(unsorted[0].target == "a" && unsorted[1].target == "b" && unsorted[2].target == "d" && unsorted[3].target == "c");
}

bool hasIssue(const std::vector<DjIssue>& issues, DjIssueKind kind, int song = -2) {
    return std::any_of(issues.begin(), issues.end(), [&](const DjIssue& item) { return item.kind == kind && (song == -2 || item.song == song); });
}

void testChecks() {
    const FakeShowHost host = makeHost();
    const DjTargetLookup lookup = [&host](const std::string& target) { return host.kind(target); };
    CHECK(hasIssue(checkDjSet(DjSet(), lookup), DjIssueKind::NoSongs));

    DjSet good = showSet();
    {
        const auto issues = checkDjSet(good, lookup);
        CHECK(issues.empty());
    }

    DjSet missing = good;
    missing.songs[0].cueSet = "Gone";
    CHECK(hasIssue(checkDjSet(missing, lookup), DjIssueKind::MissingCueSet, 0));

    DjSet empty = good;
    empty.cueSets[0].cues.clear();
    CHECK(hasIssue(checkDjSet(empty, lookup), DjIssueKind::EmptyCueSet, 0));

    DjSet noTriggers = good;
    noTriggers.songs[1].triggers.clear();
    CHECK(hasIssue(checkDjSet(noTriggers, lookup), DjIssueKind::NoTriggers, 1));

    DjSet duplicate = good;
    duplicate.songs[1].triggers.push_back(midiNote(1, 36));
    CHECK(hasIssue(checkDjSet(duplicate, lookup), DjIssueKind::DuplicateTrigger, 1));
    DjSet anyChannel = good;
    anyChannel.songs[1].triggers.push_back(midiNote(0, 36));
    CHECK(hasIssue(checkDjSet(anyChannel, lookup), DjIssueKind::DuplicateTrigger, 1));
    DjSet otherChannel = good;
    otherChannel.songs[1].triggers.push_back(midiNote(2, 36));
    CHECK(!hasIssue(checkDjSet(otherChannel, lookup), DjIssueKind::DuplicateTrigger));
    DjSet overlap = good;
    overlap.songs[1].triggers.push_back(timecodeTrigger(150.0, 300.0));
    CHECK(hasIssue(checkDjSet(overlap, lookup), DjIssueKind::DuplicateTrigger, 2));

    DjSet clash = good;
    clash.songs[1].triggers.push_back(midiNote(1, 60));
    CHECK(hasIssue(checkDjSet(clash, lookup), DjIssueKind::CommandTriggerClash, 1));

    DjSet unknown = good;
    unknown.cueSets[0].cues.push_back(cue(9.0, "nonsense"));
    const auto unknownIssues = checkDjSet(unknown, lookup);
    CHECK(hasIssue(unknownIssues, DjIssueKind::UnknownTarget));
    CHECK(checkDjSet(unknown, nullptr).size() == 0 || !hasIssue(checkDjSet(unknown, nullptr), DjIssueKind::UnknownTarget));

    DjSet window = good;
    window.songs[2].triggers[0].to = window.songs[2].triggers[0].from;
    CHECK(hasIssue(checkDjSet(window, lookup), DjIssueKind::EmptyTimecodeWindow, 2));
}

DjLibrary bigLibrary() {
    DjLibrary library;
    library.sets.push_back(showSet());
    DjSet second = showSet();
    second.name = "Day";
    second.note = "Notes with \"quotes\" and ümlauts";
    second.options.start = DjStart::Now;
    second.options.lossSeconds = 45.0;
    second.options.exactLaunch = false;
    second.options.handUntilReleased = true;
    library.sets.push_back(second);
    return library;
}

void testJsonRoundTrip() {
    const DjLibrary library = bigLibrary();
    const std::string text = djLibraryToJson(library);
    DjLibrary back;
    CHECK(djLibraryFromJson(text, back));
    CHECK(back == library);
    CHECK(djLibraryToJson(back) == text);

    DjLibrary empty;
    DjLibrary emptyBack;
    emptyBack.sets.push_back(DjSet());
    CHECK(djLibraryFromJson(djLibraryToJson(empty), emptyBack));
    CHECK(emptyBack.sets.empty());

    const std::string one = djSetExport(library.sets[1]);
    DjSet single;
    CHECK(djSetImport(one, single));
    CHECK(single == library.sets[1]);
    CHECK(!djLibraryFromJson(one, back));
    CHECK(!djSetImport(text, single));

    DjSet shuffled = showSet();
    std::reverse(shuffled.cueSets[0].cues.begin(), shuffled.cueSets[0].cues.end());
    DjSet loaded;
    CHECK(djSetImport(djSetExport(shuffled), loaded));
    CHECK(std::is_sorted(loaded.cueSets[0].cues.begin(), loaded.cueSets[0].cues.end(), [](const DjCue& a, const DjCue& b) { return a.beat < b.beat; }));
}

bool rejects(const std::string& text) {
    DjLibrary sentinel = bigLibrary();
    const DjLibrary before = sentinel;
    const bool accepted = djLibraryFromJson(text, sentinel);
    return !accepted && sentinel == before;
}

std::string wrapSet(const std::string& body) {
    return "{\"format\":\"nyrexvj-dj-show\",\"version\":1,\"sets\":[" + body + "]}";
}

void testJsonStrict() {
    CHECK(rejects(""));
    CHECK(rejects("[]"));
    CHECK(rejects("null"));
    CHECK(rejects("{"));
    CHECK(rejects("{\"format\":\"other\",\"version\":1,\"sets\":[]}"));
    CHECK(rejects("{\"format\":\"nyrexvj-dj-show\",\"version\":2,\"sets\":[]}"));
    CHECK(rejects("{\"format\":\"nyrexvj-dj-show\",\"version\":1.5,\"sets\":[]}"));
    CHECK(rejects("{\"format\":\"nyrexvj-dj-show\",\"version\":1}"));
    CHECK(rejects("{\"format\":\"nyrexvj-dj-show\",\"version\":1,\"sets\":{}}"));
    CHECK(!rejects(wrapSet("{\"name\":\"ok\"}")));
    CHECK(rejects(wrapSet("{\"note\":\"no name\"}")));
    CHECK(rejects(wrapSet("{\"name\":\"\"}")));
    CHECK(rejects(wrapSet("{\"name\":5}")));
    CHECK(rejects(wrapSet("{\"name\":\"" + std::string(kDjMaxName + 1, 'a') + "\"}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\"},{\"name\":\"a\"}")));
    CHECK(rejects(wrapSet("5")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"note\":\"" + std::string(kDjMaxNote + 1, 'n') + "\"}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"options\":{\"start\":\"later\"}}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"options\":{\"lossSeconds\":-1}}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"options\":{\"lossSeconds\":301}}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"options\":{\"exactLaunch\":1}}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"options\":5}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"cueSets\":[{\"name\":\"x\"},{\"name\":\"x\"}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"cueSets\":[{\"cues\":[]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"cueSets\":[{\"name\":\"x\",\"cues\":[{\"beat\":-1,\"target\":\"t\"}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"cueSets\":[{\"name\":\"x\",\"cues\":[{\"beat\":99999,\"target\":\"t\"}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"cueSets\":[{\"name\":\"x\",\"cues\":[{\"beat\":1}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"cueSets\":[{\"name\":\"x\",\"cues\":[{\"beat\":1,\"target\":\"\"}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"cueSets\":[{\"name\":\"x\",\"cues\":[{\"beat\":1,\"target\":\"t\",\"value\":2}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"cueSets\":[{\"name\":\"x\",\"cues\":[{\"beat\":\"1\",\"target\":\"t\"}]}]}")));
    CHECK(!rejects(wrapSet("{\"name\":\"a\",\"cueSets\":[{\"name\":\"x\",\"cues\":[{\"beat\":1,\"target\":\"t\",\"value\":0.5}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"\"}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"bpm\":10}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"bpm\":500}]}")));
    CHECK(!rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"bpm\":0}]}")));
    CHECK(!rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"bpm\":174}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"triggers\":[{\"kind\":\"midi\",\"number\":200}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"triggers\":[{\"kind\":\"midi\",\"channel\":17}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"triggers\":[{\"kind\":\"midi\",\"midi\":\"bend\"}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"triggers\":[{\"kind\":\"osc\",\"address\":\"nope\"}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"triggers\":[{\"kind\":\"osc\"}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"triggers\":[{\"kind\":\"timecode\",\"from\":9,\"to\":3}]}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"triggers\":[{\"kind\":\"serial\"}]}]}")));
    CHECK(!rejects(wrapSet("{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"triggers\":[{\"kind\":\"timecode\",\"from\":3,\"to\":9}]}]}")));
    std::string fiveTriggers = "{\"name\":\"a\",\"songs\":[{\"name\":\"s\",\"triggers\":[";
    for (size_t i = 0; i <= kDjMaxTriggers; ++i) {
        fiveTriggers += std::string(i == 0 ? "" : ",") + "{\"kind\":\"midi\",\"number\":" + std::to_string(i) + "}";
    }
    fiveTriggers += "]}]}";
    CHECK(rejects(wrapSet(fiveTriggers)));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"commands\":[{\"command\":\"next\"}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"commands\":[{\"command\":\"jump\",\"trigger\":{\"kind\":\"midi\"}}]}")));
    CHECK(rejects(wrapSet("{\"name\":\"a\",\"commands\":[{\"command\":\"next\",\"trigger\":{\"kind\":\"timecode\",\"from\":1,\"to\":2}}]}")));
    CHECK(!rejects(wrapSet("{\"name\":\"a\",\"commands\":[{\"command\":\"hold\",\"trigger\":{\"kind\":\"osc\",\"address\":\"/hold\"}}]}")));

    std::string manySongs = "{\"name\":\"a\",\"songs\":[";
    for (size_t i = 0; i <= kDjMaxSongs; ++i) {
        manySongs += std::string(i == 0 ? "" : ",") + "{\"name\":\"s" + std::to_string(i) + "\"}";
    }
    manySongs += "]}";
    CHECK(rejects(wrapSet(manySongs)));
    std::string manyCues = "{\"name\":\"a\",\"cueSets\":[{\"name\":\"x\",\"cues\":[";
    for (size_t i = 0; i <= kDjMaxCues; ++i) {
        manyCues += std::string(i == 0 ? "" : ",") + "{\"beat\":" + std::to_string(i) + ",\"target\":\"t\"}";
    }
    manyCues += "]}]}";
    CHECK(rejects(wrapSet(manyCues)));
    std::string manySets;
    for (size_t i = 0; i <= kDjMaxSets; ++i) {
        manySets += std::string(i == 0 ? "" : ",") + "{\"name\":\"n" + std::to_string(i) + "\"}";
    }
    CHECK(rejects(wrapSet(manySets)));
    CHECK(rejects(std::string(kDjFileMax + 1, ' ')));

    DjSet sentinel = showSet();
    const DjSet before = sentinel;
    CHECK(!djSetImport("{\"format\":\"nyrexvj-dj-set\",\"version\":1,\"set\":{\"name\":\"\"}}", sentinel));
    CHECK(sentinel == before);
    CHECK(!djSetImport("{\"format\":\"nyrexvj-dj-set\",\"version\":1}", sentinel));
    CHECK(!djSetImport(std::string(kDjOneMax + 1, ' '), sentinel));
}

void testJsonFuzz() {
    const std::string valid = djLibraryToJson(bigLibrary());
    const std::string single = djSetExport(showSet());
    unsigned seed = 12345;
    const auto next = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    };
    int accepted = 0;
    for (int round = 0; round < 6000; ++round) {
        std::string text = (round & 1) ? valid : single;
        const unsigned kind = next() % 5;
        const size_t count = 1 + next() % 4;
        for (size_t i = 0; i < count && !text.empty(); ++i) {
            const size_t at = next() % text.size();
            if (kind == 0) {
                text[at] = static_cast<char>(next() & 0xFF);
            } else if (kind == 1) {
                text.erase(at, 1 + next() % 6);
            } else if (kind == 2) {
                text.insert(at, 1, "{}[]\",:0123456789-.eE"[next() % 21]);
            } else if (kind == 3) {
                text.resize(at);
            } else {
                const size_t other = next() % text.size();
                std::swap(text[at], text[other]);
            }
        }
        DjLibrary library;
        DjSet set;
        if (djLibraryFromJson(text, library)) {
            ++accepted;
            DjLibrary again;
            CHECK(djLibraryFromJson(djLibraryToJson(library), again));
            CHECK(again == library);
            CHECK(library.sets.size() <= kDjMaxSets);
        }
        if (djSetImport(text, set)) {
            ++accepted;
            DjSet again;
            CHECK(djSetImport(djSetExport(set), again));
            CHECK(again == set);
        }
    }
    std::printf("json fuzz: 6000 rounds, %d accepted\n", accepted);
}

void testStore() {
    const std::string path = tempPath("djshow.json");
    std::filesystem::remove(path);
    std::filesystem::remove(path + ".damaged");
    {
        DjShowStore store(path);
        CHECK(!store.load());
        CHECK(store.loaded() && !store.damaged());
        CHECK(store.library().sets.empty());
        store.setLibrary(bigLibrary());
        CHECK(store.dirty());
        store.update(0.2);
        CHECK(store.dirty());
        store.update(0.4);
        CHECK(!store.dirty());
        CHECK(std::filesystem::exists(path));
        CHECK(!std::filesystem::exists(path + ".tmp"));
    }
    {
        DjShowStore store(path);
        CHECK(store.load());
        CHECK(store.library() == bigLibrary());
        store.setLibrary(bigLibrary());
        CHECK(!store.dirty());
        DjLibrary changed = bigLibrary();
        changed.sets[0].note = "later";
        store.setLibrary(changed);
        CHECK(store.dirty());
    }
    {
        DjShowStore store(path);
        CHECK(store.load());
        CHECK(store.library().sets[0].note == "later");
    }
    writeAll(path, "{ this is not a show file");
    {
        DjShowStore store(path);
        CHECK(!store.load());
        CHECK(store.damaged() && store.loaded());
        CHECK(store.library().sets.empty());
        CHECK(std::filesystem::exists(path + ".damaged"));
        CHECK(readAll(path + ".damaged") == "{ this is not a show file");
    }
    const std::string exported = tempPath("one-set.json");
    std::string error;
    CHECK(DjShowStore::exportSet(exported, showSet(), error));
    DjSet imported;
    CHECK(DjShowStore::importSet(exported, imported, error));
    CHECK(imported == showSet());
    writeAll(exported, "nonsense");
    CHECK(!DjShowStore::importSet(exported, imported, error) && !error.empty());
    CHECK(!DjShowStore::importSet(tempPath("missing-file.json"), imported, error));
    writeAll(exported, std::string(kDjOneMax + 10, ' '));
    CHECK(!DjShowStore::importSet(exported, imported, error));
    CHECK(imported == showSet());
    CHECK(!DjShowStore::exportSet((std::filesystem::path(tempPath("nodir")) / "deeper" / "x.json").string(), showSet(), error));
}

DjSet beatSet(DjStart start = DjStart::Now, int count = 40, const std::string& target = "t.trigger") {
    DjSet set;
    set.name = "Beats";
    set.options.start = start;
    DjCueSet cues;
    cues.name = "Every";
    for (int i = 0; i < count; ++i) {
        cues.cues.push_back(cue(static_cast<double>(i), target));
    }
    set.cueSets = {cues};
    DjSong song;
    song.name = "S";
    song.cueSet = "Every";
    song.triggers = {midiNote(1, 36)};
    DjSong other = song;
    other.name = "T";
    other.triggers = {oscTrigger("/show/t")};
    set.songs = {song, other};
    return set;
}

void testPlayback() {
    Rig rig;
    rig.runner.setSet(showSet());
    CHECK(rig.runner.state() == DjState::Off);
    rig.runner.setMode(DjMode::Live);
    CHECK(rig.runner.state() == DjState::Idle);
    rig.frame.beat = 0.3;
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    CHECK(rig.runner.state() == DjState::Waiting && rig.host.writes.empty());
    rig.runBeats(3.0);
    CHECK(rig.host.writes.empty() && rig.runner.song() < 0);
    rig.runBeats(1.0);
    CHECK(rig.runner.song() == 0 && rig.runner.state() == DjState::Playing);
    CHECK(std::fabs(rig.runner.anchor() - 4.0) < 1.0e-9);
    CHECK(rig.host.writes.size() == 1);
    CHECK(rig.host.writes[0].target == "t.trigger" && rig.host.writes[0].value == 1.0f && rig.host.writes[0].exact);
    rig.runBeats(2.0);
    CHECK(rig.host.writes.size() == 2 && rig.host.writes[1].target == "t.level" && std::fabs(rig.host.writes[1].value - 0.5f) < 1.0e-6f);
    rig.runBeats(2.0);
    CHECK(rig.host.writes.size() == 3 && rig.host.writes[2].target == "t.toggle" && rig.host.writes[2].value == 1.0f);
    rig.runBeats(2.0);
    CHECK(rig.host.writes.size() == 4 && std::fabs(rig.host.writes[3].value - 0.8f) < 1.0e-6f);
    CHECK(rig.runner.counters().fired == 4 && rig.runner.counters().songsStarted == 1 && rig.runner.counters().songsForced == 0);
    CHECK(rig.runner.bar() == 2 && rig.runner.beatInBar() == 3);
    CHECK(rig.runner.beatsToNextCue() < 0.0);
    rig.runBeats(10.0);
    CHECK(rig.host.writes.size() == 4);

    Rig now;
    DjSet nowSet = showSet();
    nowSet.options.start = DjStart::Now;
    now.runner.setSet(nowSet);
    now.runner.setMode(DjMode::Live);
    now.frame.beat = 1.7;
    now.runner.select(0, DjReason::Manual);
    now.step();
    CHECK(now.runner.state() == DjState::Playing && now.host.writes.size() == 1);
    CHECK(std::fabs(now.runner.anchor() - 1.7) < 0.05);

    Rig barLine;
    barLine.runner.setSet(showSet());
    barLine.runner.setMode(DjMode::Live);
    barLine.frame.beat = 8.0;
    barLine.runner.select(0, DjReason::Manual);
    barLine.step(1.0 / 60.0, false);
    CHECK(barLine.runner.song() == 0 && std::fabs(barLine.runner.anchor() - 8.0) < 1.0e-9);
    CHECK(barLine.host.writes.size() == 1);

    Rig justAfter;
    justAfter.runner.setSet(showSet());
    justAfter.runner.setMode(DjMode::Live);
    justAfter.frame.beat = 8.05;
    justAfter.runner.select(0, DjReason::Manual);
    justAfter.step();
    CHECK(justAfter.runner.song() < 0);
    justAfter.runBeats(3.0);
    CHECK(justAfter.runner.song() < 0);
    justAfter.runBeats(1.0);
    CHECK(justAfter.runner.song() == 0 && std::fabs(justAfter.runner.anchor() - 12.0) < 1.0e-9);
}

void testForcedStart() {
    Rig paused;
    paused.runner.setSet(showSet());
    paused.runner.setMode(DjMode::Live);
    paused.frame.running = false;
    paused.runner.select(0, DjReason::Manual);
    paused.step();
    CHECK(paused.runner.song() == 0 && paused.runner.counters().songsForced == 1);
    CHECK(paused.host.writes.size() == 1);

    Rig stuck;
    stuck.runner.setSet(showSet());
    stuck.runner.setMode(DjMode::Live);
    stuck.frame.beat = 0.5;
    stuck.runner.select(0, DjReason::Manual);
    for (int i = 0; i < 180; ++i) {
        stuck.step(1.0 / 60.0, false);
    }
    CHECK(stuck.runner.song() < 0 && stuck.runner.state() == DjState::Waiting);
    for (int i = 0; i < 40; ++i) {
        stuck.step(1.0 / 60.0, false);
    }
    CHECK(stuck.runner.song() == 0 && stuck.runner.counters().songsForced == 1);

    Rig noTempo;
    noTempo.runner.setSet(showSet());
    noTempo.runner.setMode(DjMode::Live);
    noTempo.frame.bpm = 0.0;
    noTempo.runner.select(0, DjReason::Manual);
    noTempo.step();
    CHECK(noTempo.runner.song() == 0 && noTempo.runner.counters().songsForced == 1);

    Rig lostLock;
    lostLock.runner.setSet(showSet());
    lostLock.runner.setMode(DjMode::Live);
    lostLock.frame.source = SyncSource::DjLink;
    lostLock.frame.lock = LockState::Lost;
    lostLock.runner.select(0, DjReason::Manual);
    lostLock.step();
    CHECK(lostLock.runner.song() == 0 && lostLock.runner.counters().songsForced == 1);

    Rig nan;
    nan.runner.setSet(showSet());
    nan.runner.setMode(DjMode::Live);
    nan.frame.beat = std::numeric_limits<double>::quiet_NaN();
    nan.runner.select(0, DjReason::Manual);
    nan.step(1.0 / 60.0, false);
    CHECK(nan.runner.song() < 0 && nan.runner.pending() == 0 && nan.host.writes.empty());
    nan.frame.beat = 0.0;
    nan.frame.bpm = std::numeric_limits<double>::infinity();
    nan.step(1.0 / 60.0, false);
    CHECK(nan.runner.song() < 0 && nan.host.writes.empty());
    nan.frame.bpm = 120.0;
    nan.step(1.0 / 60.0, false);
    CHECK(nan.runner.song() == 0 && !nan.host.writes.empty());
}

void testJumps() {
    Rig rig;
    rig.runner.setSet(beatSet());
    rig.runner.setMode(DjMode::Live);
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    rig.runBeats(2.1);
    CHECK(rig.runner.counters().fired == 3);
    rig.jumpTo(20.5);
    rig.step();
    CHECK(rig.runner.counters().skippedJump == 18 && rig.runner.counters().fired == 3);
    rig.runBeats(1.0);
    CHECK(rig.runner.counters().fired == 4);
    rig.jumpTo(5.5);
    rig.step();
    CHECK(rig.runner.counters().rewinds == 1);
    rig.runBeats(1.0);
    CHECK(rig.runner.counters().fired == 5);
    CHECK(rig.host.writes.size() == 5);

    Rig hitch;
    hitch.runner.setSet(beatSet());
    hitch.runner.setMode(DjMode::Live);
    hitch.runner.select(0, DjReason::Manual);
    hitch.step();
    hitch.frame.beat += 8.0;
    hitch.step(1.0 / 60.0, false);
    CHECK(hitch.runner.counters().skippedJump >= 7);
    CHECK(hitch.runner.counters().fired == 1);
    hitch.runBeats(1.0);
    CHECK(hitch.runner.counters().fired == 2);

    Rig smooth;
    smooth.runner.setSet(beatSet());
    smooth.runner.setMode(DjMode::Live);
    smooth.runner.select(0, DjReason::Manual);
    smooth.step();
    for (int i = 0; i < 60; ++i) {
        smooth.step(0.25);
    }
    CHECK(smooth.runner.counters().skippedJump == 0);
    CHECK(smooth.runner.counters().fired >= 30);
}

void testEdgeCases() {
    Rig small;
    small.runner.setSet(beatSet());
    small.runner.setMode(DjMode::Live);
    small.runner.select(0, DjReason::Manual);
    small.step();
    small.runBeats(2.1);
    CHECK(small.runner.counters().fired == 3);
    ++small.frame.clockJumps;
    small.frame.beat += 0.95;
    small.step(1.0 / 60.0, false);
    CHECK(small.runner.counters().skippedJump == 1);
    CHECK(small.runner.counters().fired == 3);

    Rig bar;
    bar.runner.setSet(beatSet(DjStart::NextBar));
    bar.runner.setMode(DjMode::Live);
    bar.frame.beat = 4.0000001;
    bar.frame.lock = LockState::Locked;
    bar.frame.source = SyncSource::MidiClock;
    bar.runner.select(0, DjReason::Manual);
    bar.step(1.0 / 60.0, false);
    CHECK(bar.runner.song() == 0);
    CHECK(std::fabs(bar.runner.anchor() - 4.0) < 1.0e-9);
    CHECK(bar.runner.counters().songsForced == 0);

    const std::string padding(kDjFileMax, ' ');
    CHECK(rejects("{\"format\":\"nyrexvj-dj-show\",\"version\":1,\"sets\":[]}" + padding));
    DjLibrary library;
    CHECK(djLibraryFromJson("{\"format\":\"nyrexvj-dj-show\",\"version\":1,\"sets\":[]}", library));

    DjSet target = showSet();
    const std::string exported = djSetExport(showSet());
    CHECK(djSetImport(exported, target));
    CHECK(!djSetImport(exported + std::string(kDjOneMax, ' '), target));
    std::string wrongVersion = exported;
    const size_t key = wrongVersion.find("\"version\"");
    CHECK(key != std::string::npos);
    size_t digit = wrongVersion.find(':', key) + 1;
    while (digit < wrongVersion.size() && wrongVersion[digit] == ' ') {
        ++digit;
    }
    CHECK(wrongVersion[digit] == '1');
    wrongVersion[digit] = '2';
    DjSet sentinel = showSet();
    const DjSet before = sentinel;
    CHECK(!djSetImport(wrongVersion, sentinel));
    CHECK(sentinel == before);
}

void testHold() {
    Rig rig;
    rig.runner.setSet(beatSet());
    rig.runner.setMode(DjMode::Live);
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    CHECK(rig.runner.counters().fired == 1);
    rig.runner.command(DjCommand::Hold);
    CHECK(rig.runner.held());
    rig.runBeats(3.5);
    CHECK(rig.runner.state() == DjState::Held);
    CHECK(rig.runner.counters().fired == 1 && rig.runner.counters().skippedHold == 3);
    rig.runner.command(DjCommand::Resume);
    CHECK(!rig.runner.held());
    rig.runBeats(2.0);
    CHECK(rig.runner.counters().fired == 3 && rig.runner.counters().skippedHold == 3);
    CHECK(rig.runner.state() == DjState::Playing);

    Rig gate;
    gate.runner.setSet(beatSet());
    gate.runner.setMode(DjMode::Live);
    gate.runner.select(0, DjReason::Manual);
    gate.step();
    gate.frame.allowed = false;
    gate.runBeats(3.5);
    CHECK(gate.runner.state() == DjState::Held);
    CHECK(gate.runner.counters().fired == 1 && gate.runner.counters().skippedHold == 3);
    gate.frame.allowed = true;
    gate.runBeats(2.0);
    CHECK(gate.runner.counters().fired == 3 && gate.runner.state() == DjState::Playing);
}

void testHands() {
    DjSet set;
    set.name = "Hands";
    set.options.start = DjStart::Now;
    DjCueSet cues;
    cues.name = "H";
    cues.cues = {cue(0.5, "t.level", 0.5f), cue(3.0, "t.level", 0.8f), cue(4.0, "t.trigger"), cue(6.0, "t.level", 0.3f)};
    set.cueSets = {cues};
    DjSong one;
    one.name = "One";
    one.cueSet = "H";
    DjSong two = one;
    two.name = "Two";
    set.songs = {one, two};

    Rig rig;
    rig.runner.setSet(set);
    rig.runner.setMode(DjMode::Live);
    rig.host.values["t.other"] = 0.1f;
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    rig.host.values["t.other"] = 0.9f;
    rig.run(0.2);
    CHECK(rig.runner.counters().handMoves == 0);
    rig.runBeats(0.7);
    CHECK(rig.host.writes.size() == 1 && std::fabs(rig.host.values["t.level"] - 0.5f) < 1.0e-6f);
    rig.host.values["t.level"] = 0.5f + 0.003f;
    rig.step();
    CHECK(rig.runner.counters().handMoves == 0 && !rig.runner.overridden("t.level"));
    rig.host.values["t.level"] = 0.9f;
    rig.step();
    CHECK(rig.runner.counters().handMoves == 1 && rig.runner.overridden("t.level") && rig.runner.overriddenCount() == 1);
    rig.runBeats(2.7);
    CHECK(rig.runner.counters().blockedHand == 1);
    CHECK(rig.host.writes.size() == 1 && std::fabs(rig.host.values["t.level"] - 0.9f) < 1.0e-6f);
    rig.runBeats(1.0);
    CHECK(rig.host.writes.size() == 2 && rig.host.writes[1].target == "t.trigger");
    rig.runner.release("t.level");
    CHECK(!rig.runner.overridden("t.level") && rig.runner.overriddenCount() == 0);
    rig.runBeats(2.0);
    CHECK(rig.host.writes.size() == 3 && std::fabs(rig.host.writes[2].value - 0.3f) < 1.0e-6f);

    Rig segment;
    segment.runner.setSet(set);
    segment.runner.setMode(DjMode::Live);
    segment.runner.select(0, DjReason::Manual);
    segment.step();
    segment.runBeats(0.7);
    segment.host.values["t.level"] = 0.95f;
    segment.step();
    CHECK(segment.runner.overriddenCount() == 1);
    segment.runner.select(1, DjReason::Manual);
    segment.step();
    CHECK(segment.runner.song() == 1 && segment.runner.overriddenCount() == 0);

    DjSet kept = set;
    kept.options.handUntilReleased = true;
    Rig sticky;
    sticky.runner.setSet(kept);
    sticky.runner.setMode(DjMode::Live);
    sticky.runner.select(0, DjReason::Manual);
    sticky.step();
    sticky.runBeats(0.7);
    sticky.host.values["t.level"] = 0.95f;
    sticky.step();
    sticky.runner.select(1, DjReason::Manual);
    sticky.step();
    CHECK(sticky.runner.song() == 1 && sticky.runner.overriddenCount() == 1);
    sticky.runBeats(3.5);
    CHECK(sticky.runner.counters().blockedHand >= 1);
    sticky.runner.releaseAll();
    CHECK(sticky.runner.overriddenCount() == 0);
}

void testTargetKinds() {
    DjSet set;
    set.name = "Kinds";
    set.options.start = DjStart::Now;
    DjCueSet cues;
    cues.name = "K";
    cues.cues = {cue(0.0, "t.trigger", 0.2f), cue(0.5, "t.toggle", 0.7f), cue(1.0, "t.toggle", 0.3f), cue(1.5, "t.level", 0.42f), cue(2.0, "nonsense", 1.0f), cue(2.5, "t.other", 1.0f)};
    set.cueSets = {cues};
    DjSong song;
    song.name = "K";
    song.cueSet = "K";
    set.songs = {song};
    Rig rig;
    rig.runner.setSet(set);
    rig.runner.setMode(DjMode::Live);
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    rig.runBeats(2.4);
    CHECK(rig.host.writes.size() == 4);
    CHECK(rig.host.writes[0].value == 1.0f && rig.host.writes[1].value == 1.0f && rig.host.writes[2].value == 0.0f);
    CHECK(std::fabs(rig.host.writes[3].value - 0.42f) < 1.0e-6f);
    CHECK(rig.runner.counters().refused == 1);
    rig.host.refuse = true;
    rig.runBeats(1.0);
    CHECK(rig.runner.counters().refused == 2 && rig.host.writes.size() == 4);
}

void testDryRunAndOff() {
    Rig dry;
    dry.runner.setSet(beatSet());
    dry.runner.setMode(DjMode::DryRun);
    dry.runner.select(0, DjReason::Manual);
    dry.step();
    dry.runBeats(4.5);
    CHECK(dry.host.writes.empty() && dry.runner.counters().dry == 5 && dry.runner.counters().fired == 0);
    CHECK(dry.runner.overriddenCount() == 0);
    bool sawDry = false;
    for (size_t i = 0; i < dry.runner.traceCount(); ++i) {
        sawDry = sawDry || dry.runner.traceAt(i).kind == DjTraceKind::Dry;
    }
    CHECK(sawDry);
    dry.runner.setMode(DjMode::Off);
    CHECK(dry.runner.state() == DjState::Off && dry.runner.song() < 0);
    dry.runner.select(0, DjReason::Manual);
    dry.runner.push(noteOn(1, 36));
    dry.runner.command(DjCommand::Next);
    dry.step();
    CHECK(dry.runner.song() < 0 && dry.runner.pending() < 0 && dry.host.writes.empty());

    Rig off;
    off.runner.setSet(beatSet());
    off.runner.select(0, DjReason::Manual);
    off.runner.push(noteOn(1, 36));
    off.run(2.0);
    CHECK(off.host.writes.empty() && off.runner.state() == DjState::Off && off.runner.song() < 0 && off.runner.pending() < 0);

    Rig none;
    none.runner.setMode(DjMode::Live);
    CHECK(none.runner.state() == DjState::NoSet);
    none.runner.select(0, DjReason::Manual);
    none.run(1.0);
    CHECK(none.host.writes.empty() && none.runner.song() < 0);
    none.runner.setSet(DjSet());
    none.runner.select(0, DjReason::Manual);
    none.run(1.0);
    CHECK(none.runner.state() == DjState::NoSet);

    Rig switched;
    switched.runner.setSet(beatSet());
    switched.runner.setMode(DjMode::Live);
    switched.runner.select(0, DjReason::Manual);
    switched.step();
    switched.runBeats(2.5);
    switched.runner.setMode(DjMode::DryRun);
    CHECK(switched.runner.song() == 0);
    const unsigned long long firedBefore = switched.runner.counters().fired;
    switched.runBeats(2.0);
    CHECK(switched.runner.counters().fired == firedBefore && switched.runner.counters().dry >= 2);
}

void testMessages() {
    Rig rig;
    rig.runner.setSet(showSet());
    rig.runner.setMode(DjMode::Live);
    rig.step();
    rig.runner.push(noteOn(1, 99));
    rig.runner.push(noteOn(1, 36, 0));
    rig.runner.push(oscMessage("/show/nothing"));
    rig.step();
    CHECK(rig.runner.pending() < 0 && rig.runner.counters().messages == 3);
    rig.runner.push(noteOn(1, 36));
    rig.step();
    CHECK(rig.runner.pending() == 0);
    rig.runner.push(noteOn(1, 36));
    rig.step();
    CHECK(rig.runner.pending() == 0 && rig.runner.counters().repeated == 1);
    rig.runner.push(oscMessage("/show/two"));
    rig.step();
    CHECK(rig.runner.pending() == 0 && rig.runner.counters().debounced == 1);
    rig.run(0.6);
    rig.runner.push(oscMessage("/show/two", true, 0.0f));
    rig.step();
    CHECK(rig.runner.pending() == 0);
    rig.runner.push(oscMessage("/show/two", true, 1.0f));
    rig.step();
    CHECK(rig.runner.pending() == 1);
    rig.runBeats(5.0);
    CHECK(rig.runner.song() == 1 && rig.runner.pending() < 0);
    rig.runner.push(oscMessage("/show/two"));
    rig.step();
    CHECK(rig.runner.counters().repeated == 2 && rig.runner.pending() < 0);

    Rig flood;
    flood.runner.setSet(showSet());
    flood.runner.setMode(DjMode::Live);
    for (int i = 0; i < 100; ++i) {
        flood.runner.push(noteOn(1, 99));
    }
    flood.step();
    CHECK(flood.runner.counters().messages == kDjMaxMessages && flood.runner.counters().messagesDropped == 100 - kDjMaxMessages);
}

void testCommands() {
    Rig rig;
    rig.runner.setSet(showSet());
    rig.runner.setMode(DjMode::Live);
    rig.runner.command(DjCommand::Next);
    CHECK(rig.runner.pending() == 0);
    rig.runBeats(5.0);
    CHECK(rig.runner.song() == 0);
    rig.runner.push(noteOn(1, 60));
    rig.step();
    CHECK(rig.runner.pending() == 1);
    rig.runner.push(noteOn(1, 60));
    rig.step();
    CHECK(rig.runner.pending() == 1 && rig.runner.counters().debounced >= 1);
    rig.run(0.3);
    rig.runner.push(noteOn(1, 60));
    rig.step();
    CHECK(rig.runner.pending() == 2);
    rig.run(0.3);
    rig.runner.push(noteOn(1, 60));
    rig.step();
    CHECK(rig.runner.pending() == 2);
    rig.run(0.3);
    rig.runner.push(noteOn(1, 59));
    rig.step();
    CHECK(rig.runner.pending() == 1);
    rig.runBeats(6.0);
    CHECK(rig.runner.song() == 1);
    rig.run(0.3);
    rig.runner.command(DjCommand::Restart);
    CHECK(rig.runner.pending() == 1);
    rig.runBeats(5.0);
    CHECK(rig.runner.song() == 1 && rig.runner.counters().songsStarted == 3);

    Rig edge;
    edge.runner.setSet(showSet());
    edge.runner.setMode(DjMode::Live);
    edge.runner.command(DjCommand::Previous);
    CHECK(edge.runner.pending() < 0);
    edge.runner.command(DjCommand::Restart);
    CHECK(edge.runner.pending() < 0);

    Rig manual;
    manual.runner.setSet(showSet());
    manual.runner.setMode(DjMode::Live);
    manual.runner.command(DjCommand::ManualOnly);
    CHECK(manual.runner.manualOnly());
    manual.runner.push(noteOn(1, 36));
    manual.runner.push(oscMessage("/show/two"));
    manual.step();
    CHECK(manual.runner.pending() < 0);
    manual.runner.push(noteOn(1, 60));
    manual.step();
    CHECK(manual.runner.pending() == 0);
    manual.runner.command(DjCommand::Automatic);
    CHECK(!manual.runner.manualOnly());
    manual.run(0.6);
    manual.runner.push(oscMessage("/show/two"));
    manual.step();
    CHECK(manual.runner.pending() == 1);

    Rig releaseRig;
    releaseRig.runner.setSet(beatSet());
    releaseRig.runner.setMode(DjMode::Live);
    releaseRig.runner.command(DjCommand::Release);
    releaseRig.runner.command(DjCommand::Hold);
    CHECK(releaseRig.runner.held());
}

void testTimecode() {
    DjSet set;
    set.name = "Tc";
    set.options.start = DjStart::Now;
    DjCueSet cues;
    cues.name = "C";
    cues.cues = {cue(0.0, "t.trigger")};
    set.cueSets = {cues};
    DjSong a;
    a.name = "A";
    a.cueSet = "C";
    a.triggers = {timecodeTrigger(0.0, 10.0)};
    DjSong b = a;
    b.name = "B";
    b.triggers = {timecodeTrigger(10.0, 20.0)};
    set.songs = {a, b};

    Rig rig;
    rig.runner.setSet(set);
    rig.runner.setMode(DjMode::Live);
    rig.frame.timecodeValid = false;
    rig.frame.timecodeSeconds = 5.0;
    rig.run(1.0);
    CHECK(rig.runner.pending() < 0 && rig.runner.song() < 0);
    rig.frame.timecodeValid = true;
    rig.step();
    CHECK(rig.runner.song() == 0);
    rig.frame.timecodeSeconds = 15.0;
    rig.run(0.5);
    CHECK(rig.runner.song() == 0 && rig.runner.pending() < 0);
    rig.run(0.7);
    CHECK(rig.runner.pending() < 0 || rig.runner.song() == 1);
    rig.step();
    CHECK(rig.runner.song() == 1);
    rig.frame.timecodeSeconds = 500.0;
    rig.run(3.0);
    CHECK(rig.runner.song() == 1 && rig.runner.pending() < 0);

    Rig manual;
    manual.runner.setSet(set);
    manual.runner.setMode(DjMode::Live);
    manual.runner.command(DjCommand::ManualOnly);
    manual.frame.timecodeValid = true;
    manual.frame.timecodeSeconds = 5.0;
    manual.run(2.0);
    CHECK(manual.runner.song() < 0 && manual.runner.pending() < 0);
}

void testNoTrackGuessing() {
    Rig rig;
    rig.runner.setSet(showSet());
    rig.runner.setMode(DjMode::Live);
    rig.frame.lock = LockState::Locked;
    rig.frame.source = SyncSource::DjLink;
    rig.frame.bpm = 128.0;
    rig.run(20.0);
    CHECK(rig.runner.pending() < 0 && rig.runner.song() < 0 && rig.runner.state() == DjState::Idle);
    rig.frame.bpm = 124.0;
    rig.run(20.0);
    CHECK(rig.runner.pending() < 0 && rig.runner.song() < 0 && rig.host.writes.empty());
}

void testLimits() {
    DjSet set;
    set.name = "Cap";
    set.options.start = DjStart::Now;
    DjCueSet cues;
    cues.name = "C";
    for (int i = 0; i < 40; ++i) {
        cues.cues.push_back(cue(0.0, "t.trigger"));
    }
    set.cueSets = {cues};
    DjSong song;
    song.name = "S";
    song.cueSet = "C";
    set.songs = {song};
    Rig rig;
    rig.runner.setSet(set);
    rig.runner.setMode(DjMode::Live);
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    CHECK(rig.host.writes.size() == kDjMaxFiresPerFrame);
    rig.step();
    CHECK(rig.host.writes.size() == 2 * kDjMaxFiresPerFrame);
    rig.step();
    CHECK(rig.host.writes.size() == 40);
    rig.step();
    CHECK(rig.host.writes.size() == 40);

    Rig ring;
    ring.runner.setSet(beatSet());
    ring.runner.setMode(DjMode::Live);
    ring.runner.select(0, DjReason::Manual);
    ring.step();
    ring.runBeats(35.0);
    CHECK(ring.runner.traceCount() <= kDjTraceMax);
    ring.runner.clearTrace();
    CHECK(ring.runner.traceCount() == 0);
    for (int round = 0; round < 6; ++round) {
        ring.jumpTo(0.5);
        ring.runBeats(30.0);
    }
    CHECK(ring.runner.traceCount() == kDjTraceMax);

    DjSet many;
    many.name = "Many";
    many.options.start = DjStart::Now;
    DjCueSet wide;
    wide.name = "W";
    for (size_t i = 0; i < kDjMaxCues; ++i) {
        wide.cues.push_back(cue(0.0, "lv" + std::to_string(i), 0.5f));
    }
    many.cueSets = {wide};
    DjSong big;
    big.name = "B";
    big.cueSet = "W";
    many.songs = {big};
    Rig tracked;
    for (size_t i = 0; i < kDjMaxCues; ++i) {
        tracked.host.kinds["lv" + std::to_string(i)] = DjTargetKind::Continuous;
        tracked.host.values["lv" + std::to_string(i)] = 0.0f;
    }
    tracked.runner.setSet(many);
    tracked.runner.setMode(DjMode::Live);
    tracked.runner.select(0, DjReason::Manual);
    tracked.run(1.0);
    CHECK(tracked.host.writes.size() == kDjMaxCues);
    for (size_t i = 0; i < kDjMaxCues; ++i) {
        tracked.host.values["lv" + std::to_string(i)] = 0.9f;
    }
    tracked.step();
    CHECK(tracked.runner.overriddenCount() <= kDjMaxTracked && tracked.runner.counters().handMoves == kDjMaxCues);
}

void testSetReplace() {
    Rig rig;
    DjSet set = beatSet();
    rig.runner.setSet(set);
    rig.runner.setMode(DjMode::Live);
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    rig.runBeats(3.5);
    CHECK(rig.runner.counters().fired == 4);
    set.cueSets[0].cues.push_back(cue(3.2, "t.trigger"));
    set.cueSets[0].cues.push_back(cue(4.5, "t.trigger"));
    std::reverse(set.cueSets[0].cues.begin(), set.cueSets[0].cues.end());
    rig.runner.setSet(set);
    CHECK(rig.runner.song() == 0 && rig.runner.state() == DjState::Playing);
    rig.runBeats(1.2);
    CHECK(rig.runner.counters().fired == 6);
    DjSet renamed = set;
    renamed.name = "Other";
    rig.runner.setSet(renamed);
    CHECK(rig.runner.song() < 0 && rig.runner.state() == DjState::Idle);
    rig.runner.clearSet();
    CHECK(rig.runner.state() == DjState::NoSet && !rig.runner.hasSet());
    rig.runner.setSet(set);
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    CHECK(rig.runner.song() == 0);
    DjSet fewer = set;
    fewer.songs.resize(1);
    fewer.songs[0].name = "Changed";
    rig.runner.setSet(fewer);
    CHECK(rig.runner.song() < 0);
    rig.runner.select(5, DjReason::Manual);
    CHECK(rig.runner.pending() < 0);
    rig.runner.select(-1, DjReason::Manual);
    CHECK(rig.runner.pending() < 0);
}

struct LiveSim {
    DjLinkTracker tracker;
    BeatClock clock;
    DjShowRunner runner;
    FakeShowHost host = makeHost();
    double time = 0.0;
    double nextBeat = 0.0;
    long long beatIndex = 0;
    double bpm = 128.0;
    bool sending = true;
    unsigned seed = 99;
    size_t maxPerFrame = 0;
    size_t writesAtHold = 0;
    bool sawHold = false;
    size_t writesDuringHold = 0;

    double jitter() {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed >> 8) / static_cast<double>(1u << 23) - 1.0) * 0.004;
    }

    void run(double seconds) {
        const double dt = 1.0 / 60.0;
        const double end = time + seconds;
        while (time < end) {
            time += dt;
            while (sending && nextBeat + jitter() <= time) {
                const int bar = static_cast<int>(beatIndex % 4) + 1;
                const std::vector<unsigned char> packet = djtest::beatPacket(1, "CDJ-3000", bpm, 0.0, bar);
                DjBeat beat;
                parseDjBeat(packet.data(), packet.size(), beat);
                tracker.onBeat(beat);
                ++beatIndex;
                nextBeat += 60.0 / bpm;
            }
            if (!sending) {
                nextBeat = time;
            }
            tracker.advance(dt);
            SyncObservation observation;
            while (tracker.takeObservation(observation, true)) {
                clock.report(observation);
            }
            clock.advance(dt, true);
            DjFrame frame;
            frame.dt = dt;
            frame.time = time;
            frame.beat = clock.beat();
            frame.bpm = clock.bpm();
            frame.running = true;
            frame.lock = clock.state();
            frame.source = clock.active();
            frame.clockJumps = clock.jumps();
            frame.phaseError = clock.phaseError();
            const size_t before = host.writes.size();
            runner.update(frame, host);
            maxPerFrame = std::max(maxPerFrame, host.writes.size() - before);
            if (runner.state() == DjState::ClockHeld) {
                if (!sawHold) {
                    sawHold = true;
                    writesAtHold = host.writes.size();
                }
                writesDuringHold = host.writes.size() - writesAtHold;
            }
        }
    }
};

DjSet outageSet() {
    DjSet set = beatSet(DjStart::NextBar, 150);
    set.options.lossSeconds = 6.0;
    return set;
}

void testOutageAndReturn() {
    LiveSim sim;
    sim.runner.setSet(outageSet());
    sim.runner.setMode(DjMode::Live);
    sim.run(20.0);
    CHECK(sim.clock.locked() && sim.clock.active() == SyncSource::DjLink);
    sim.runner.select(0, DjReason::Manual);
    sim.run(10.0);
    CHECK(sim.runner.state() == DjState::Playing && sim.runner.song() == 0);
    const unsigned long long firedBefore = sim.runner.counters().fired;
    CHECK(firedBefore >= 15 && firedBefore <= 22);
    CHECK(!sim.runner.clockLost());
    sim.sending = false;
    sim.run(5.0);
    CHECK(sim.runner.clockLost());
    CHECK(sim.runner.counters().clockLosses == 1);
    sim.run(8.0);
    CHECK(sim.runner.state() == DjState::ClockHeld);
    CHECK(sim.runner.lostSeconds() >= 6.0);
    const unsigned long long skippedBefore = sim.runner.counters().skippedHold;
    sim.run(6.0);
    CHECK(sim.writesDuringHold == 0);
    CHECK(sim.runner.counters().skippedHold > skippedBefore);
    CHECK(sim.runner.state() == DjState::ClockHeld);
    const size_t writesAtReturn = sim.host.writes.size();
    const double positionBeforeReturn = sim.runner.position();
    sim.sending = true;
    sim.run(10.0);
    CHECK(sim.clock.locked());
    CHECK(!sim.runner.clockLost() && sim.runner.counters().clockReturns == 1);
    CHECK(sim.runner.state() == DjState::Playing);
    CHECK(sim.host.writes.size() - writesAtReturn <= 40);
    CHECK(sim.maxPerFrame <= 2);
    CHECK(sim.runner.counters().rewinds == 0 && sim.runner.counters().reanchors >= 1);
    CHECK(std::fabs(sim.runner.position() - positionBeforeReturn) < 40.0);
    std::printf("outage: fired %llu, held-skips %llu, jump-skips %llu, max per frame %zu, rewinds %llu, re-anchors %llu\n", sim.runner.counters().fired, sim.runner.counters().skippedHold, sim.runner.counters().skippedJump, sim.maxPerFrame, sim.runner.counters().rewinds, sim.runner.counters().reanchors);
}

void testOutageAccepted() {
    LiveSim sim;
    sim.runner.setSet(outageSet());
    sim.runner.setMode(DjMode::Live);
    sim.run(20.0);
    sim.runner.select(0, DjReason::Manual);
    sim.run(6.0);
    sim.sending = false;
    sim.run(14.0);
    CHECK(sim.runner.state() == DjState::ClockHeld);
    const size_t before = sim.host.writes.size();
    sim.runner.command(DjCommand::Resume);
    CHECK(sim.runner.clockAccepted());
    sim.run(4.0);
    CHECK(sim.runner.state() == DjState::Playing);
    CHECK(sim.host.writes.size() > before);
    sim.sending = true;
    sim.run(10.0);
    CHECK(!sim.runner.clockAccepted() && !sim.runner.clockLost() && sim.runner.state() == DjState::Playing);
}

void testShortOutage() {
    LiveSim sim;
    sim.runner.setSet(outageSet());
    sim.runner.setMode(DjMode::Live);
    sim.run(20.0);
    sim.runner.select(0, DjReason::Manual);
    sim.run(6.0);
    sim.sending = false;
    sim.run(3.0);
    sim.sending = true;
    sim.run(10.0);
    CHECK(sim.runner.state() == DjState::Playing);
    CHECK(!sim.sawHold);
    CHECK(sim.maxPerFrame <= 2);
}

void testDrift() {
    Rig rig;
    rig.runner.setSet(beatSet());
    rig.runner.setMode(DjMode::Live);
    rig.frame.lock = LockState::Locked;
    rig.frame.source = SyncSource::DjLink;
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    rig.frame.phaseError = 0.2;
    rig.run(1.0);
    CHECK(!rig.runner.drifting());
    rig.run(1.5);
    CHECK(rig.runner.drifting());
    const unsigned long long fired = rig.runner.counters().fired;
    rig.run(2.0);
    CHECK(rig.runner.counters().fired > fired && rig.runner.state() == DjState::Playing);
    rig.frame.phaseError = -0.01;
    rig.step();
    CHECK(!rig.runner.drifting());
    rig.frame.phaseError = -0.3;
    rig.run(2.5);
    CHECK(rig.runner.drifting());
    rig.frame.lock = LockState::Free;
    rig.frame.source = SyncSource::Manual;
    rig.step();
    CHECK(!rig.runner.drifting());
}

void testRewindAfterReturn() {
    Rig rig;
    rig.runner.setSet(beatSet());
    rig.runner.setMode(DjMode::Live);
    rig.frame.lock = LockState::Locked;
    rig.frame.source = SyncSource::DjLink;
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    rig.runBeats(10.5);
    CHECK(rig.runner.counters().fired == 11);
    rig.frame.lock = LockState::Lost;
    rig.run(1.0);
    CHECK(rig.runner.clockLost());
    rig.runBeats(1.0);
    const unsigned long long fired = rig.runner.counters().fired;
    const double before = rig.runner.position();
    rig.frame.lock = LockState::Acquiring;
    rig.jumpTo(rig.frame.beat - 103.66);
    rig.step();
    CHECK(rig.runner.counters().reanchors == 1 && rig.runner.counters().rewinds == 0);
    CHECK(std::fabs(rig.runner.position() - before) < 0.1);
    rig.frame.lock = LockState::Locked;
    rig.run(0.2);
    CHECK(!rig.runner.clockLost() && rig.runner.counters().clockReturns == 1);
    rig.jumpTo(rig.frame.beat + 17.0);
    rig.step();
    CHECK(rig.runner.counters().reanchors == 2 && std::fabs(rig.runner.position() - before) < 3.0);
    rig.runBeats(3.2);
    CHECK(rig.runner.counters().fired >= fired + 2 && rig.runner.counters().fired <= fired + 6);
    CHECK(rig.runner.counters().skippedJump <= 2);
    rig.run(11.0);
    const double position = rig.runner.position();
    rig.jumpTo(rig.frame.beat - 3.2);
    rig.step();
    CHECK(rig.runner.counters().rewinds == 1 && rig.runner.position() < position);

    Rig snapped;
    snapped.runner.setSet(showSet());
    snapped.runner.setMode(DjMode::Live);
    snapped.frame.lock = LockState::Locked;
    snapped.frame.source = SyncSource::DjLink;
    snapped.runner.select(0, DjReason::Manual);
    snapped.runBeats(4.5);
    snapped.runBeats(2.5);
    CHECK(snapped.runner.song() == 0);
    snapped.frame.lock = LockState::Lost;
    snapped.run(1.0);
    snapped.frame.lock = LockState::Locked;
    snapped.jumpTo(1234.7);
    snapped.step();
    CHECK(snapped.runner.counters().reanchors == 1);
    CHECK(std::fabs(std::fmod(snapped.runner.anchor(), 4.0)) < 1.0e-9);
    CHECK(std::fabs(snapped.runner.position() - 8.0) <= 2.0);

    Rig quiet;
    quiet.runner.setSet(beatSet());
    quiet.runner.setMode(DjMode::Live);
    quiet.runner.select(0, DjReason::Manual);
    quiet.step();
    quiet.runBeats(20.5);
    quiet.jumpTo(quiet.frame.beat - 12.0);
    quiet.step();
    CHECK(quiet.runner.counters().rewinds == 1 && quiet.runner.counters().reanchors == 0);
}

void testManualClockNeverLoses() {
    Rig rig;
    rig.runner.setSet(beatSet());
    rig.runner.setMode(DjMode::Live);
    rig.runner.select(0, DjReason::Manual);
    rig.run(120.0);
    CHECK(!rig.runner.clockLost() && rig.runner.state() == DjState::Playing && rig.runner.counters().clockLosses == 0);
}

struct ControlFakeHost final : ControlHost {
    void triggerClip(int layer, int column) override { clips.emplace_back(layer, column); exactAtClip.push_back(exact); }
    void triggerColumn(int column) override { columns.push_back(column); exactAtColumn.push_back(exact); }
    void clearLayer(int) override {}
    void switchDeck(int) override {}
    void tap() override { ++taps; }
    void resync() override {}
    bool blackout() const override { return blackoutOn; }
    void setBlackout(bool on) override { blackoutOn = on; }
    void setExactLaunch(bool on) override { exact = on; }
    std::vector<std::pair<int, int>> clips;
    std::vector<int> columns;
    std::vector<bool> exactAtColumn;
    std::vector<bool> exactAtClip;
    int taps = 0;
    bool blackoutOn = false;
    bool exact = false;
};

struct SourceListener final : ControlWriteListener {
    void controlWritten(int, float, WriteSource source) override { sources.push_back(source); }
    std::vector<WriteSource> sources;
};

DjLibrary systemLibrary() {
    DjSet set;
    set.name = "Live";
    set.options.start = DjStart::Now;
    DjCueSet cues;
    cues.name = "C";
    cues.cues = {cue(0.0, "column/3"), cue(1.0, "layer/1/opacity", 0.5f), cue(2.0, "master/blackout", 1.0f), cue(3.0, "master/bpm", 0.9f), cue(4.0, "master/tap"), cue(5.0, "nonsense/id"), cue(6.0, "layer/2/clip/4")};
    set.cueSets = {cues};
    DjSong song;
    song.name = "One";
    song.cueSet = "C";
    song.triggers = {midiNote(1, 36)};
    DjSong other;
    other.name = "Two";
    other.cueSet = "C";
    other.triggers = {oscTrigger("/show/two")};
    set.songs = {song, other};
    DjLibrary library;
    library.sets = {set};
    return library;
}

OscMessage oscNote(const std::string& address, bool withFloat, float value) {
    OscMessage message;
    message.address = address;
    if (withFloat) {
        message.arguments.push_back(OscArgument::fromFloat(value));
    }
    return message;
}

void testTargetKindTable() {
    CHECK(djTargetKindOf("column/3") == DjTargetKind::Trigger);
    CHECK(djTargetKindOf("layer/1/opacity") == DjTargetKind::Continuous);
    CHECK(djTargetKindOf("layer/1/bypass") == DjTargetKind::Toggle);
    CHECK(djTargetKindOf("master/blackout") == DjTargetKind::Toggle);
    CHECK(djTargetKindOf("deck/next") == DjTargetKind::Trigger);
    CHECK(djTargetKindOf("master/bpm") == DjTargetKind::Unknown);
    CHECK(djTargetKindOf("master/tap") == DjTargetKind::Unknown);
    CHECK(djTargetKindOf("master/resync") == DjTargetKind::Unknown);
    CHECK(djTargetKindOf("") == DjTargetKind::Unknown);
    CHECK(djTargetKindOf("nonsense") == DjTargetKind::Unknown);
    size_t unknown = 0;
    for (const ControlTarget& target : controlTargets()) {
        if (djTargetKindOf(target.id) == DjTargetKind::Unknown) {
            ++unknown;
        }
    }
    CHECK(unknown == 3);
}

void testSystemWithControl() {
    std::filesystem::remove(tempPath("system.json"));
    Composition comp;
    ControlFakeHost host;
    ControlSystem control{comp, host};
    SourceListener listener;
    control.setWriteListener(&listener);
    DjShowSystem system(control, tempPath("system.json"));
    system.load();
    system.setLibrary(systemLibrary());
    system.configure(DjMode::Live, "Live");
    CHECK(system.runner().hasSet() && system.runner().state() == DjState::Idle);

    double beat = 0.0;
    const auto frame = [&](double dt, bool advance = true) {
        if (advance) {
            beat += 2.0 * dt;
        }
        DjFrame f;
        f.dt = dt;
        f.beat = beat;
        f.bpm = 120.0;
        system.update(f);
    };
    const double dt = 1.0 / 60.0;

    MidiMessage on;
    on.status = 0x90;
    on.data1 = 36;
    on.data2 = 100;
    control.injectMidi(on);
    control.update(dt);
    CHECK(system.tapped() == 1);
    frame(dt);
    CHECK(system.runner().song() == 0);
    CHECK(host.columns.size() == 1 && host.columns[0] == 2);
    CHECK(host.exactAtColumn.size() == 1 && host.exactAtColumn[0]);
    CHECK(!host.exact);
    CHECK(!listener.sources.empty() && listener.sources.back() == WriteSource::Timeline);
    CHECK(control.writeSource() == WriteSource::Hand);

    for (int i = 0; i < 70; ++i) {
        frame(dt);
    }
    CHECK(std::fabs(comp.layers[0].opacity - 0.5f) < 0.01f);
    for (int i = 0; i < 60; ++i) {
        frame(dt);
    }
    CHECK(host.blackoutOn);
    const float bpmBefore = control.router().value(controlTargetIndex("master/bpm"));
    for (int i = 0; i < 60; ++i) {
        frame(dt);
    }
    CHECK(control.router().value(controlTargetIndex("master/bpm")) == bpmBefore);
    CHECK(host.taps == 0);
    for (int i = 0; i < 200; ++i) {
        frame(dt);
    }
    CHECK(host.taps == 0);
    CHECK(system.runner().counters().refused >= 3);
    CHECK(host.clips.size() == 1 && host.clips[0].first == 1 && host.clips[0].second == 3);
    CHECK(host.exactAtClip.size() == 1 && host.exactAtClip[0]);

    comp.layers[0].opacity = 0.8f;
    control.setTarget(controlTargetIndex("layer/1/opacity"), 0.1f);
    frame(dt);
    CHECK(system.runner().overriddenCount() >= 1 || system.runner().counters().handMoves >= 1);

    system.configure(DjMode::Off, "Live");
    CHECK(system.runner().state() == DjState::Off);
    const size_t columnsBefore = host.columns.size();
    control.injectMidi(on);
    control.update(dt);
    frame(dt);
    CHECK(host.columns.size() == columnsBefore && system.runner().song() < 0);

    system.configure(DjMode::DryRun, "Live");
    control.injectMidi(on);
    control.update(dt);
    for (int i = 0; i < 20; ++i) {
        frame(dt);
    }
    CHECK(system.runner().song() == 0 && system.runner().counters().dry >= 1);
    CHECK(host.columns.size() == columnsBefore);

    system.configure(DjMode::Live, "Missing");
    CHECK(!system.runner().hasSet() && system.runner().state() == DjState::NoSet);
    system.configure(DjMode::Live, "Live");
    CHECK(system.runner().hasSet());

    for (int i = 0; i < 60; ++i) {
        frame(dt);
    }
    OscMessage osc = oscNote("/show/two", true, 1.0f);
    control.handleOsc(osc);
    CHECK(system.tapped() >= 4);
    frame(dt);
    CHECK(system.runner().pending() == 1 || system.runner().song() == 1);
    control.setTap(nullptr);
}

void testSystemLearn() {
    Composition comp;
    ControlFakeHost host;
    ControlSystem control{comp, host};
    DjShowSystem system(control, tempPath("learn.json"));
    system.configure(DjMode::Live, "");
    system.startLearn();
    CHECK(system.learning());
    MidiMessage cc;
    cc.status = 0xB2;
    cc.data1 = 20;
    cc.data2 = 10;
    control.injectMidi(cc);
    control.update(0.016);
    DjTrigger learned;
    CHECK(!system.takeLearned(learned) && system.learning());
    MidiMessage note;
    note.status = 0x92;
    note.data1 = 50;
    note.data2 = 90;
    control.injectMidi(note);
    control.update(0.016);
    CHECK(system.takeLearned(learned));
    CHECK(learned.kind == DjTriggerKind::Midi && learned.midi == DjMidiKind::Note && learned.channel == 3 && learned.number == 50);
    CHECK(!system.learning() && !system.takeLearned(learned));

    system.startLearn();
    control.injectMidi([] { MidiMessage m; m.status = 0xC4; m.data1 = 7; return m; }());
    control.update(0.016);
    CHECK(system.takeLearned(learned) && learned.midi == DjMidiKind::Program && learned.channel == 5 && learned.number == 7);

    system.startLearn();
    control.injectMidi([] { MidiMessage m; m.status = 0xB0; m.data1 = 9; m.data2 = 127; return m; }());
    control.update(0.016);
    CHECK(system.takeLearned(learned) && learned.midi == DjMidiKind::Controller);

    system.startLearn();
    control.handleOsc(oscNote("/learn/off", true, 0.0f));
    CHECK(!system.takeLearned(learned));
    control.handleOsc(oscNote("nonsense", false, 0.0f));
    CHECK(!system.takeLearned(learned));
    control.handleOsc(oscNote("/learn/me", false, 0.0f));
    CHECK(system.takeLearned(learned) && learned.kind == DjTriggerKind::Osc && learned.address == "/learn/me");

    system.startLearn();
    system.cancelLearn();
    CHECK(!system.learning());
    control.injectMidi(note);
    control.update(0.016);
    CHECK(!system.takeLearned(learned));

    const unsigned long long tappedBefore = system.tapped();
    control.startLearn(0, "master/blackout");
    control.injectMidi(note);
    control.update(0.016);
    CHECK(system.tapped() == tappedBefore);
    control.cancelLearn();
    control.setTap(nullptr);
}

void testTimings() {
    DjSet set;
    set.name = "Big";
    set.options.start = DjStart::Now;
    DjCueSet cues;
    cues.name = "C";
    for (size_t i = 0; i < kDjMaxCues; ++i) {
        cues.cues.push_back(cue(static_cast<double>(i) * 0.5, i % 3 == 0 ? "t.trigger" : (i % 3 == 1 ? "t.level" : "t.other"), 0.5f));
    }
    set.cueSets = {cues};
    for (size_t i = 0; i < kDjMaxSongs; ++i) {
        DjSong song;
        song.name = "S" + std::to_string(i);
        song.cueSet = "C";
        song.triggers = {midiNote(1, static_cast<int>(i % 128))};
        set.songs.push_back(song);
    }
    Rig rig;
    rig.runner.setSet(set);
    rig.runner.setMode(DjMode::Live);
    rig.runner.select(0, DjReason::Manual);
    rig.step();
    const int frames = 120000;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < frames; ++i) {
        if (i % 60 == 0) {
            rig.runner.push(noteOn(1, i % 128));
        }
        if (i % 4000 == 3999) {
            rig.jumpTo(0.2);
        }
        rig.step();
    }
    const double perFrame = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / frames;
    std::printf("runner: %.3f us per frame with 64 songs and 256 cues (fake host included)\n", perFrame);
    CHECK(perFrame < 100.0);
    CHECK(rig.runner.counters().fired > 1000);
}

void testOffCostsNothing() {
    Rig rig;
    rig.runner.setSet(showSet());
    const int frames = 200000;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < frames; ++i) {
        rig.step();
    }
    const double perFrame = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / frames;
    std::printf("runner off: %.3f us per frame\n", perFrame);
    CHECK(perFrame < 10.0);
    CHECK(rig.host.writes.empty() && rig.runner.counters().fired == 0);
}

}

void testTitles() {
    CHECK(djCleanTitle("  Artist - Song  \r\nnext line") == "Artist - Song");
    CHECK(djCleanTitle("\n\nSecond") == "Second");
    CHECK(djCleanTitle("\xEF\xBB\xBFWith mark") == "With mark");
    CHECK(djCleanTitle("tab\there") == "tab here");
    CHECK(djCleanTitle("   ").empty());
    CHECK(djCleanTitle(std::string(400, 'x')).size() == kDjMaxTitle);
    CHECK(djCleanTitle(std::string(kDjMaxTitle - 1, 'a') + "\xC3\xA4") == std::string(kDjMaxTitle - 1, 'a'));
    CHECK(djTitleContains("DJ Name - Big Song (Extended Mix)", "big song"));
    CHECK(!djTitleContains("DJ Name - Big Song", "other"));
    CHECK(!djTitleContains("Short", ""));
    CHECK(!djTitleContains("ab", "abc"));

    DjTrigger title;
    title.kind = DjTriggerKind::Title;
    title.address = "Big Song";
    CHECK(djTriggerUsable(title));
    DjTrigger padded = title;
    padded.address = " Big Song";
    CHECK(!djTriggerUsable(padded));
    DjMessage message;
    message.title = true;
    message.text = "Someone - BIG SONG (Edit)";
    CHECK(djTriggerMatches(title, message));
    message.text = "Someone - Other";
    CHECK(!djTriggerMatches(title, message));
    CHECK(!djTriggerMatches(title, oscMessage("/show/two")));
    bool known = false;
    CHECK(djTriggerKindFromName("title", known) == DjTriggerKind::Title && known);
    CHECK(std::string(djTriggerKindName(DjTriggerKind::Title)) == "title");

    DjSet set = showSet();
    set.songs[2].triggers.push_back(title);
    DjLibrary library;
    library.sets.push_back(set);
    DjLibrary back;
    CHECK(djLibraryFromJson(djLibraryToJson(library), back));
    CHECK(back == library);

    Rig rig;
    rig.runner.setSet(set);
    rig.runner.setMode(DjMode::Live);
    rig.step();
    DjMessage playing;
    playing.title = true;
    playing.text = "Artist - big song";
    rig.runner.push(playing);
    rig.step();
    CHECK(rig.runner.pending() == 2);
}

void testTitleDelay() {
    std::filesystem::remove(tempPath("titles.json"));
    Composition comp;
    ControlFakeHost host;
    ControlSystem control{comp, host};
    DjShowSystem system(control, tempPath("titles.json"));
    const auto frames = [&](int count) {
        for (int i = 0; i < count; ++i) {
            DjFrame frame;
            frame.dt = 1.0 / 60.0;
            system.update(frame);
        }
    };
    CHECK(system.title("First") && system.lastTitle() == "First" && system.titles() == 1);
    system.setTitleDelay(2.0);
    CHECK(system.title("Second") && !system.title("Second"));
    frames(110);
    CHECK(system.lastTitle() == "First" && system.titles() == 1);
    CHECK(system.title("Third"));
    frames(20);
    CHECK(system.lastTitle() == "Second" && system.titles() == 2);
    frames(110);
    CHECK(system.lastTitle() == "Third" && system.titles() == 3);
    CHECK(system.title("Fourth"));
    system.setTitleDelay(0.0);
    CHECK(system.lastTitle() == "Fourth" && system.titles() == 4);
    CHECK(system.title("Fifth") && system.lastTitle() == "Fifth");
    system.clearTitle();
    CHECK(system.lastTitle().empty());
    CHECK(system.title("Fifth") && system.lastTitle() == "Fifth");
    system.setTitleDelay(1.0);
    CHECK(system.title("Sixth"));
    system.clearTitle();
    frames(120);
    CHECK(system.lastTitle().empty());
}

int main() {
    testNames();
    testMatching();
    testTempoHint();
    testEditing();
    testChecks();
    testJsonRoundTrip();
    testJsonStrict();
    testJsonFuzz();
    testStore();
    testPlayback();
    testForcedStart();
    testJumps();
    testEdgeCases();
    testHold();
    testHands();
    testTargetKinds();
    testDryRunAndOff();
    testMessages();
    testTitles();
    testTitleDelay();
    testCommands();
    testTimecode();
    testNoTrackGuessing();
    testLimits();
    testSetReplace();
    testOutageAndReturn();
    testOutageAccepted();
    testShortOutage();
    testDrift();
    testRewindAfterReturn();
    testManualClockNeverLoses();
    testTargetKindTable();
    testSystemWithControl();
    testSystemLearn();
    testTimings();
    testOffCostsNothing();
    return testing::finish();
}
