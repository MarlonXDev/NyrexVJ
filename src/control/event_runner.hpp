#pragma once

#include "control/control_targets.hpp"
#include "control/event_graph.hpp"

#include <array>
#include <cstddef>
#include <deque>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace nvj {

constexpr size_t kEventMaxQueue = 256;
constexpr size_t kEventMaxPulsesPerFrame = 512;
constexpr size_t kEventMaxActionsPerFrame = 16;
constexpr size_t kEventMaxActionRequests = 128;
constexpr size_t kEventMaxNotedWrites = 1024;
constexpr size_t kEventMaxTrace = 128;
constexpr double kEventBucketRate = 400.0;
constexpr double kEventBucketBurst = 64.0;
constexpr double kEventStormSeconds = 2.0;
constexpr double kEventStormDecay = 0.25;
constexpr double kEventMaxBeatStep = 2.0;
constexpr double kEventSeekStep = 0.5;
constexpr float kEventHandTolerance = 0.004f;
constexpr float kEventWriteTolerance = 0.0001f;

enum class EventMode { Off = 0, DryRun, Live };

const char* eventModeName(EventMode mode);
EventMode eventModeFromName(const std::string& name);

enum class EventState { Off, Invalid, Paused, Tripped, DryRun, Live };

struct EventSignal {
    EventKind kind = EventKind::StreamStarted;
    std::string input;
};

struct EventFrame {
    double dt = 0.0;
    double time = 0.0;
    double beat = 0.0;
    int beatsPerBar = 4;
    bool running = true;
    bool timecodeValid = false;
    double timecodeSeconds = 0.0;
    bool audioBeat = false;
    bool snare = false;
    bool hiHat = false;
    bool buildUp = false;
    bool breakdown = false;
    bool drop = false;
    unsigned long long clockJumps = 0;
    double daySeconds = -1.0;
    double silentSeconds = 0.0;
    std::vector<EventSignal> signals;
    bool allowed = true;
};

class EventHost {
public:
    virtual ~EventHost() = default;
    virtual bool read(int target, float& value) const = 0;
    virtual bool write(int target, float value) = 0;
    virtual bool timelineHolds(int target) const = 0;
    virtual bool callUrl(const std::string&) { return false; }
};

enum class TraceKind {
    Armed,
    Stopped,
    Tripped,
    Pulse,
    ActionWritten,
    ActionDry,
    BlockedTimeline,
    BlockedHand,
    ActionLimit,
    Redundant,
    EventsDropped,
    QueueFull,
    QueueCleared,
    Seek,
    Rebased
};

struct TraceEntry {
    double time = 0.0;
    TraceKind kind = TraceKind::Pulse;
    int node = 0;
    float value = 0.0f;
};

struct EventNodeStats {
    unsigned long long pulses = 0;
    float lastValue = 0.0f;
    double lastTime = -1.0;
    bool level = false;
    int count = 0;
};

struct EventCounters {
    unsigned long long frames = 0;
    unsigned long long pausedFrames = 0;
    unsigned long long pulses = 0;
    unsigned long long eventPulses = 0;
    unsigned long long actionsWritten = 0;
    unsigned long long actionsDry = 0;
    unsigned long long blockedTimeline = 0;
    unsigned long long blockedHand = 0;
    unsigned long long redundant = 0;
    unsigned long long throttled = 0;
    unsigned long long droppedRate = 0;
    unsigned long long droppedBudget = 0;
    unsigned long long droppedActions = 0;
    unsigned long long droppedQueue = 0;
    unsigned long long droppedWrites = 0;
    unsigned long long gateBlocked = 0;
    unsigned long long ownIgnored = 0;
    unsigned long long seeks = 0;
    unsigned long long cancelledDelays = 0;
    unsigned long long trips = 0;
};

class EventRunner {
public:
    void setGraph(const EventGraph& graph);
    void applyLayout(const EventGraph& graph);
    const EventGraph& graph() const { return graph_; }
    const EventPlan& plan() const { return plan_; }

    void setMode(EventMode mode);
    EventMode mode() const { return mode_; }
    EventState state() const;

    void noteWrite(int target, float value, WriteSource source);
    void update(const EventFrame& frame, EventHost& host);

    void rearm();
    void release(int target);
    void releaseAll();
    bool overridden(int target) const { return overridden_.count(target) > 0; }
    size_t overriddenCount() const { return overridden_.size(); }
    bool tripped() const { return tripped_; }
    double wallTime() const { return wall_; }
    size_t queueLength() const { return queue_.size(); }

    const EventCounters& counters() const { return counters_; }
    const EventNodeStats& stats(size_t node) const;
    size_t traceCount() const { return trace_.size(); }
    const TraceEntry& traceAt(size_t index) const { return trace_[index]; }
    void clearTrace() { trace_.clear(); }

private:
    struct NodeRuntime {
        bool pendingValid = false;
        float pendingValue = 0.0f;
        double lastEmit = -1000.0;
        bool level = false;
        bool initialized = false;
        int count = 0;
        bool quiet = false;
        double since = 0.0;
    };

    struct Pulse {
        float value = 0.0f;
    };

    struct Queued {
        size_t node = 0;
        double due = 0.0;
        float value = 0.0f;
    };

    struct NotedWrite {
        int target = 0;
        float value = 0.0f;
        WriteSource source = WriteSource::Hand;
    };

    struct ActionRequest {
        size_t node = 0;
        float value = 0.0f;
    };

    void resetRuntime();
    void discardInput();
    void trace(TraceKind kind, int node, float value);
    void bump(size_t node, float value);
    void push(size_t node, float value);
    void emitEvent(size_t node, float value);
    void fireKind(EventKind kind, float value);
    void detectClock(const EventFrame& frame);
    void detectSound(const EventFrame& frame);
    void detectClockTime(const EventFrame& frame);
    void detectTimers(const EventFrame& frame);
    void detectSignals(const EventFrame& frame);
    void releaseDelays(const EventFrame& frame);
    void propagate(const EventFrame& frame);
    void runActions(EventHost& host);
    void apply(const ActionRequest& request, EventHost& host);
    void clearQueue(TraceKind reason);
    void clearWrites();
    bool takeToken();

    EventGraph graph_;
    EventPlan plan_;
    EventMode mode_ = EventMode::Off;
    bool tripped_ = false;
    bool paused_ = false;
    bool startPending_ = false;
    bool haveClock_ = false;
    double wall_ = 0.0;
    double bucket_ = kEventBucketBurst;
    double stormTime_ = 0.0;
    bool stormFlag_ = false;
    double lastBeat_ = 0.0;
    double lastTimecode_ = 0.0;
    bool lastTimecodeValid_ = false;
    double lastDay_ = -1.0;
    unsigned long long lastJumps_ = 0;
    double frameTime_ = 0.0;
    double frameBeat_ = 0.0;
    size_t pulsesThisFrame_ = 0;
    EventCounters counters_;
    std::vector<NodeRuntime> runtime_;
    std::vector<EventNodeStats> stats_;
    std::vector<std::vector<Pulse>> out_;
    std::vector<std::vector<size_t>> watchers_;
    std::vector<Queued> queue_;
    std::vector<NotedWrite> writes_;
    std::vector<int> slot_;
    size_t notesThisFrame_ = 0;
    std::vector<ActionRequest> actions_;
    std::unordered_map<int, float> lastWritten_;
    std::unordered_set<int> overridden_;
    std::deque<TraceEntry> trace_;
    int beatsPerBar_ = 4;
};

}
