#pragma once

#include "core/graph_workspace.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace nvj {

constexpr int kEventGraphVersion = 1;
constexpr size_t kEventMaxNodes = 64;
constexpr size_t kEventMaxLabel = 24;
constexpr size_t kEventMaxTargetText = 128;
constexpr int kEventMaxDepth = 16;
constexpr size_t kEventMaxFileBytes = 256u * 1024u;
constexpr double kEventMaxDelaySeconds = 60.0;
constexpr double kEventMaxDelayBeats = 64.0;
constexpr int kEventMinCount = 2;
constexpr int kEventMaxCount = 64;
constexpr float kEventMaxInterval = 5.0f;
constexpr float kEventDefaultInterval = 0.05f;
constexpr size_t kEventMaxInput = 240;
constexpr float kEventMinSpan = 0.5f;
constexpr float kEventMaxSpan = 1440.0f;
constexpr double kEventClockGap = 120.0;

enum class EventNodeType { Event = 0, Condition, Compare, Delay, Gate, State, Action };
enum class EventKind {
    Target = 0,
    Beat,
    Bar,
    AudioBeat,
    Seek,
    TimecodeFound,
    TimecodeLost,
    Start,
    Snare,
    HiHat,
    BuildUp,
    Breakdown,
    Drop,
    ClockTime,
    Interval,
    Silence,
    SoundBack,
    StreamStarted,
    StreamStopped,
    StreamFailed,
    RecordStarted,
    RecordStopped,
    RecordFailed,
    InputLost,
    InputBack,
    DjChange
};
constexpr int kEventKindCount = static_cast<int>(EventKind::DjChange) + 1;
enum class EventSource { Any = 0, Hand, Timeline };
enum class CompareOp { Greater = 0, GreaterEqual, Less, LessEqual, Equal, NotEqual };
enum class LogicOp { And = 0, Or, Xor, Not };
enum class DelayUnit { Seconds = 0, Beats };
enum class StateMode { Latch = 0, Toggle, Counter };
enum class ActionMode { Value = 0, Pulse, Toggle, Url };
constexpr int kActionModeCount = 4;
constexpr size_t kMaxActionUrl = kEventMaxTargetText;
bool validActionUrl(const std::string& url);
enum class ActionWhen { Any = 0, On, Off };

struct EventNode {
    int id = 0;
    EventNodeType type = EventNodeType::Event;
    std::string label;
    std::array<int, 2> in{0, 0};

    EventKind kind = EventKind::Target;
    EventSource source = EventSource::Any;
    float interval = kEventDefaultInterval;
    int clock = 22 * 60;
    float span = 10.0f;
    std::string input;

    CompareOp compare = CompareOp::Greater;
    float constant = 0.5f;

    LogicOp logic = LogicOp::And;

    DelayUnit unit = DelayUnit::Seconds;
    float amount = 1.0f;

    bool invert = false;

    StateMode mode = StateMode::Latch;
    int count = 4;

    ActionMode action = ActionMode::Value;
    float value = 1.0f;
    ActionWhen when = ActionWhen::Any;

    std::string target;

    float x = 0.0f;
    float y = 0.0f;
    bool placed = false;
    bool bypass = false;

    bool operator==(const EventNode&) const = default;
};

struct EventGraph {
    std::vector<EventNode> nodes;
    std::vector<GraphComment> comments;
    bool operator==(const EventGraph&) const = default;
};

constexpr float kEventNodeWidth = 190.0f;
constexpr float kEventNodeHeight = 88.0f;

bool eventGraphLogicEqual(const EventGraph& a, const EventGraph& b);
void eventAutoLayout(EventGraph& graph, bool onlyUnplaced);
std::vector<GraphIssue> eventGraphIssues(const EventGraph& graph);

const char* eventNodeTypeName(EventNodeType type);
EventNodeType eventNodeTypeFromName(const std::string& name, bool& known);
const char* eventKindName(EventKind kind);
EventKind eventKindFromName(const std::string& name, bool& known);
const char* eventSourceName(EventSource source);
EventSource eventSourceFromName(const std::string& name, bool& known);
const char* compareOpName(CompareOp op);
CompareOp compareOpFromName(const std::string& name, bool& known);
const char* logicOpName(LogicOp op);
LogicOp logicOpFromName(const std::string& name, bool& known);
const char* delayUnitName(DelayUnit unit);
DelayUnit delayUnitFromName(const std::string& name, bool& known);
const char* stateModeName(StateMode mode);
StateMode stateModeFromName(const std::string& name, bool& known);
const char* actionModeName(ActionMode mode);
ActionMode actionModeFromName(const std::string& name, bool& known);
const char* actionWhenName(ActionWhen when);
ActionWhen actionWhenFromName(const std::string& name, bool& known);

bool eventKindNeedsTarget(EventKind kind);
bool eventKindHasSpan(EventKind kind);
bool eventKindHasInput(EventKind kind);
bool eventKindIsRare(EventKind kind);
bool eventNodeWantsTarget(const EventNode& node);
int eventInputCount(const EventNode& node);
bool eventNodeGivesPulse(const EventNode& node);
bool eventNodeGivesLevel(const EventNode& node);

int eventNodeIndex(const EventGraph& graph, int id);
int nextEventNodeId(const EventGraph& graph);
EventNode defaultEventNode(EventNodeType type, int id);
bool addEventNode(EventGraph& graph, EventNodeType type);
bool removeEventNode(EventGraph& graph, int id);
bool insertEventNode(EventGraph& graph, size_t node, size_t target, size_t slot);
int addEventRule(EventGraph& graph, EventKind kind);
int simpleRuleAction(const EventGraph& graph, size_t eventNode);

struct EventPlan {
    std::vector<int> order;
    std::vector<std::array<int, 2>> inputs;
    std::vector<int> targets;
    std::vector<int> depth;
    std::vector<bool> watched;
    std::vector<std::string> errors;
    bool valid() const { return errors.empty(); }
};

EventPlan compileEventGraph(const EventGraph& graph);
bool eventInputAllowed(const EventGraph& graph, size_t node, size_t slot, int candidateId);

std::string eventGraphToJson(const EventGraph& graph);
bool eventGraphFromJson(const std::string& text, EventGraph& graph);

}
