#pragma once

#include "core/beat_clock.hpp"

#include <cstddef>
#include <deque>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace nvj {

constexpr int kDjFormatVersion = 1;
constexpr size_t kDjMaxSets = 16;
constexpr size_t kDjMaxSongs = 64;
constexpr size_t kDjMaxCueSets = 32;
constexpr size_t kDjMaxCues = 256;
constexpr size_t kDjMaxTriggers = 4;
constexpr size_t kDjMaxCommands = 16;
constexpr size_t kDjMaxName = 48;
constexpr size_t kDjMaxNote = 256;
constexpr size_t kDjMaxTarget = 128;
constexpr size_t kDjMaxAddress = 128;
constexpr double kDjMaxBeat = 16384.0;
constexpr double kDjMaxTimecode = 86400.0;
constexpr double kDjMaxLossSeconds = 300.0;
constexpr double kDjDefaultLossSeconds = 20.0;
constexpr size_t kDjFileMax = 2u * 1024u * 1024u;
constexpr size_t kDjOneMax = 256u * 1024u;

constexpr size_t kDjMaxFiresPerFrame = 16;
constexpr size_t kDjMaxMessages = 64;
constexpr size_t kDjMaxTracked = 256;
constexpr size_t kDjTraceMax = 128;
constexpr double kDjMaxStepSeconds = 0.5;
constexpr double kDjDebounceSeconds = 0.5;
constexpr double kDjTimecodeGap = 1.0;
constexpr double kDjMaxStartWait = 30.0;
constexpr float kDjHandTolerance = 0.004f;
constexpr double kDjDriftWarnBeats = 0.1;
constexpr double kDjReanchorSeconds = 10.0;

enum class DjTriggerKind { Midi = 0, Osc, Timecode, Title };
enum class DjMidiKind { Note = 0, Program, Controller };
enum class DjCommand { Next = 0, Previous, Restart, Hold, Resume, Release, ManualOnly, Automatic };
enum class DjStart { Now = 0, NextBar };
enum class DjMode { Off = 0, DryRun, Live };
enum class DjTargetKind { Unknown = 0, Trigger, Toggle, Continuous };
enum class DjTempoHint { None = 0, Matches, MatchesHalfOrDouble, Differs };

constexpr int kDjCommandCount = 8;

struct DjTrigger {
    DjTriggerKind kind = DjTriggerKind::Midi;
    DjMidiKind midi = DjMidiKind::Note;
    int channel = 0;
    int number = 0;
    std::string address;
    double from = 0.0;
    double to = 0.0;
    bool operator==(const DjTrigger&) const = default;
};

struct DjCommandBinding {
    DjCommand command = DjCommand::Next;
    DjTrigger trigger;
    bool operator==(const DjCommandBinding&) const = default;
};

struct DjCue {
    double beat = 0.0;
    std::string target;
    float value = 1.0f;
    bool operator==(const DjCue&) const = default;
};

struct DjCueSet {
    std::string name;
    std::vector<DjCue> cues;
    bool operator==(const DjCueSet&) const = default;
};

struct DjSong {
    std::string name;
    std::string cueSet;
    double bpm = 0.0;
    std::vector<DjTrigger> triggers;
    bool operator==(const DjSong&) const = default;
};

struct DjOptions {
    DjStart start = DjStart::NextBar;
    double lossSeconds = kDjDefaultLossSeconds;
    bool exactLaunch = true;
    bool handUntilReleased = false;
    bool operator==(const DjOptions&) const = default;
};

struct DjSet {
    std::string name;
    std::string note;
    DjOptions options;
    std::vector<DjSong> songs;
    std::vector<DjCueSet> cueSets;
    std::vector<DjCommandBinding> commands;
    bool operator==(const DjSet&) const = default;
};

struct DjLibrary {
    std::vector<DjSet> sets;
    int find(const std::string& name) const;
    bool operator==(const DjLibrary&) const = default;
};

struct DjMessage {
    bool osc = false;
    int status = 0;
    int data1 = 0;
    int data2 = 0;
    std::string address;
    bool hasArgument = false;
    float argument = 0.0f;
    bool title = false;
    std::string text;
};

constexpr size_t kDjMaxTitle = 256;
constexpr const char* kDjTitleAddress = "/nyrexvj/dj/title";
std::string djCleanTitle(const std::string& raw);
bool djTitleContains(const std::string& title, const std::string& part);

const char* djCommandName(DjCommand command);
DjCommand djCommandFromName(const std::string& name, bool& known);
const char* djTriggerKindName(DjTriggerKind kind);
DjTriggerKind djTriggerKindFromName(const std::string& name, bool& known);
const char* djMidiKindName(DjMidiKind kind);
DjMidiKind djMidiKindFromName(const std::string& name, bool& known);
const char* djStartName(DjStart start);
DjStart djStartFromName(const std::string& name, bool& known);
const char* djModeName(DjMode mode);
DjMode djModeFromName(const std::string& name);

bool djTriggerMatches(const DjTrigger& trigger, const DjMessage& message);
bool djTimecodeMatches(const DjTrigger& trigger, double seconds);
bool djTriggerUsable(const DjTrigger& trigger);
DjTempoHint djTempoHint(double profileBpm, double clockBpm);

int findDjCueSet(const DjSet& set, const std::string& name);
void sortDjCues(std::vector<DjCue>& cues);
bool addDjSet(DjLibrary& library, const std::string& name);
bool addDjSong(DjSet& set);
bool removeDjSong(DjSet& set, size_t index);
bool addDjCueSet(DjSet& set, const std::string& name);
bool removeDjCueSet(DjSet& set, size_t index);
bool renameDjCueSet(DjSet& set, size_t index, const std::string& name);
int addDjCue(DjCueSet& cueSet, const DjCue& cue);
bool removeDjCue(DjCueSet& cueSet, size_t index);
std::string freeDjName(const std::vector<std::string>& taken, const std::string& wanted);

enum class DjIssueKind {
    NoSongs,
    MissingCueSet,
    EmptyCueSet,
    DuplicateTrigger,
    CommandTriggerClash,
    UnknownTarget,
    EmptyTimecodeWindow,
    NoTriggers
};

struct DjIssue {
    DjIssueKind kind = DjIssueKind::NoSongs;
    int song = -1;
    int cueSet = -1;
    int cue = -1;
};

using DjTargetLookup = std::function<DjTargetKind(const std::string&)>;

std::vector<DjIssue> checkDjSet(const DjSet& set, const DjTargetLookup& lookup);

std::string djLibraryToJson(const DjLibrary& library);
bool djLibraryFromJson(const std::string& text, DjLibrary& library);
std::string djSetExport(const DjSet& set);
bool djSetImport(const std::string& text, DjSet& set);

enum class DjState { Off, NoSet, Idle, Waiting, Playing, Held, ClockHeld };

enum class DjReason { Manual, Message, Timecode, Command };

enum class DjTraceKind {
    SongChosen,
    SongStarted,
    SongForced,
    Fired,
    Dry,
    SkippedJump,
    SkippedHold,
    BlockedHand,
    HandMove,
    Refused,
    Command,
    ClockLost,
    ClockBack,
    Rewind,
    Reanchor,
    Repeated
};

struct DjTrace {
    double time = 0.0;
    DjTraceKind kind = DjTraceKind::Fired;
    int song = -1;
    int cue = -1;
    double position = 0.0;
    float value = 0.0f;
};

struct DjFrame {
    double dt = 0.0;
    double time = 0.0;
    double beat = 0.0;
    double bpm = 120.0;
    int beatsPerBar = 4;
    bool running = true;
    LockState lock = LockState::Free;
    SyncSource source = SyncSource::Manual;
    unsigned long long clockJumps = 0;
    double phaseError = 0.0;
    bool timecodeValid = false;
    double timecodeSeconds = 0.0;
    bool allowed = true;
};

class DjShowHost {
public:
    virtual ~DjShowHost() = default;
    virtual DjTargetKind kind(const std::string& target) const = 0;
    virtual bool read(const std::string& target, float& value) const = 0;
    virtual bool write(const std::string& target, float value, bool exactLaunch) = 0;
};

struct DjCounters {
    unsigned long long frames = 0;
    unsigned long long messages = 0;
    unsigned long long messagesDropped = 0;
    unsigned long long songsStarted = 0;
    unsigned long long songsForced = 0;
    unsigned long long repeated = 0;
    unsigned long long debounced = 0;
    unsigned long long commands = 0;
    unsigned long long fired = 0;
    unsigned long long dry = 0;
    unsigned long long skippedJump = 0;
    unsigned long long skippedHold = 0;
    unsigned long long blockedHand = 0;
    unsigned long long handMoves = 0;
    unsigned long long refused = 0;
    unsigned long long clockLosses = 0;
    unsigned long long clockReturns = 0;
    unsigned long long rewinds = 0;
    unsigned long long reanchors = 0;
};

class DjShowRunner {
public:
    void setSet(const DjSet& set);
    void clearSet();
    const DjSet& set() const { return set_; }
    bool hasSet() const { return hasSet_; }

    void setMode(DjMode mode);
    DjMode mode() const { return mode_; }

    void select(int song, DjReason reason);
    void command(DjCommand command);
    void push(const DjMessage& message);
    void update(const DjFrame& frame, DjShowHost& host);

    void release(const std::string& target);
    void releaseAll();
    bool overridden(const std::string& target) const;
    size_t overriddenCount() const;

    DjState state() const;
    int song() const { return song_; }
    int pending() const { return pending_; }
    bool held() const { return held_; }
    bool manualOnly() const { return manualOnly_; }
    bool clockLost() const { return clockLost_; }
    bool clockAccepted() const { return clockAccepted_; }
    bool drifting() const { return drifting_; }
    double position() const { return song_ >= 0 ? lastPos_ : 0.0; }
    double anchor() const { return anchor_; }
    int bar() const;
    int beatInBar() const;
    size_t nextCue() const { return nextCue_; }
    double beatsToNextCue() const;
    double lostSeconds() const { return lostFor_; }
    const std::vector<DjCue>& cues() const;

    const DjCounters& counters() const { return counters_; }
    size_t traceCount() const { return trace_.size(); }
    const DjTrace& traceAt(size_t index) const { return trace_[index]; }
    void clearTrace() { trace_.clear(); }

private:
    struct Tracked {
        float wanted = 0.0f;
        bool overridden = false;
    };

    void resetPlayback();
    void trace(DjTraceKind kind, int song, int cue, double position, float value);
    void processMessages(const DjFrame& frame);
    void applyMessage(const DjMessage& message);
    void selectFromTrigger(int song, DjReason reason);
    void evaluateTimecode(const DjFrame& frame);
    void trackClock(const DjFrame& frame);
    void tryStart(const DjFrame& frame);
    void startSong(const DjFrame& frame, double anchor, bool forced);
    void drive(const DjFrame& frame, DjShowHost& host);
    void checkHands(DjShowHost& host);
    void fire(size_t index, DjShowHost& host);
    size_t firstAfter(double position) const;

    DjSet set_;
    bool hasSet_ = false;
    DjMode mode_ = DjMode::Off;
    int song_ = -1;
    int pending_ = -1;
    int cueSetIndex_ = -1;
    bool held_ = false;
    bool manualOnly_ = false;
    bool allowed_ = true;
    bool clockLost_ = false;
    bool clockHeld_ = false;
    bool clockAccepted_ = false;
    bool everLocked_ = false;
    bool drifting_ = false;
    double driftFor_ = 0.0;
    double lostFor_ = 0.0;
    double now_ = 0.0;
    double lastSelect_ = -1000.0;
    double lastTimecodeSelect_ = -1000.0;
    double pendingSince_ = 0.0;
    double waitTarget_ = 0.0;
    double startWait_ = 0.0;
    double reanchorUntil_ = -1.0;
    double lastCommand_ = -1000.0;
    bool waitValid_ = false;
    double anchor_ = 0.0;
    double lastPos_ = 0.0;
    double lastBeat_ = 0.0;
    double bpm_ = 120.0;
    int beatsPerBar_ = 4;
    unsigned long long lastJumps_ = 0;
    size_t nextCue_ = 0;
    size_t firedThisFrame_ = 0;
    std::vector<DjMessage> queue_;
    std::unordered_map<std::string, Tracked> tracked_;
    std::deque<DjTrace> trace_;
    DjCounters counters_;
};

}
