#include "control/event_graph.hpp"

#include "core/graph_workspace_json.hpp"

#include "control/control_targets.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace nvj {

namespace {

struct NameEntry {
    int value;
    const char* name;
};

template <size_t N>
const char* nameOf(const NameEntry (&table)[N], int value) {
    for (const NameEntry& entry : table) {
        if (entry.value == value) {
            return entry.name;
        }
    }
    return table[0].name;
}

template <size_t N>
int valueOf(const NameEntry (&table)[N], const std::string& name, bool& known) {
    for (const NameEntry& entry : table) {
        if (name == entry.name) {
            known = true;
            return entry.value;
        }
    }
    known = false;
    return table[0].value;
}

constexpr NameEntry kTypes[] = {
    {static_cast<int>(EventNodeType::Event), "event"},
    {static_cast<int>(EventNodeType::Condition), "condition"},
    {static_cast<int>(EventNodeType::Compare), "compare"},
    {static_cast<int>(EventNodeType::Delay), "delay"},
    {static_cast<int>(EventNodeType::Gate), "gate"},
    {static_cast<int>(EventNodeType::State), "state"},
    {static_cast<int>(EventNodeType::Action), "action"},
};

constexpr NameEntry kKinds[] = {
    {static_cast<int>(EventKind::Target), "target"},
    {static_cast<int>(EventKind::Beat), "beat"},
    {static_cast<int>(EventKind::Bar), "bar"},
    {static_cast<int>(EventKind::AudioBeat), "audio-beat"},
    {static_cast<int>(EventKind::Seek), "seek"},
    {static_cast<int>(EventKind::TimecodeFound), "timecode-found"},
    {static_cast<int>(EventKind::TimecodeLost), "timecode-lost"},
    {static_cast<int>(EventKind::Start), "start"},
    {static_cast<int>(EventKind::Snare), "snare"},
    {static_cast<int>(EventKind::HiHat), "hi-hat"},
    {static_cast<int>(EventKind::BuildUp), "build-up"},
    {static_cast<int>(EventKind::Breakdown), "breakdown"},
    {static_cast<int>(EventKind::Drop), "drop"},
    {static_cast<int>(EventKind::ClockTime), "clock-time"},
    {static_cast<int>(EventKind::Interval), "interval"},
    {static_cast<int>(EventKind::Silence), "silence"},
    {static_cast<int>(EventKind::SoundBack), "sound-back"},
    {static_cast<int>(EventKind::StreamStarted), "stream-started"},
    {static_cast<int>(EventKind::StreamStopped), "stream-stopped"},
    {static_cast<int>(EventKind::StreamFailed), "stream-failed"},
    {static_cast<int>(EventKind::RecordStarted), "record-started"},
    {static_cast<int>(EventKind::RecordStopped), "record-stopped"},
    {static_cast<int>(EventKind::RecordFailed), "record-failed"},
    {static_cast<int>(EventKind::InputLost), "input-lost"},
    {static_cast<int>(EventKind::InputBack), "input-back"},
    {static_cast<int>(EventKind::DjChange), "dj-change"},
};

constexpr NameEntry kSources[] = {
    {static_cast<int>(EventSource::Any), "any"},
    {static_cast<int>(EventSource::Hand), "hand"},
    {static_cast<int>(EventSource::Timeline), "timeline"},
};

constexpr NameEntry kCompares[] = {
    {static_cast<int>(CompareOp::Greater), "greater"},
    {static_cast<int>(CompareOp::GreaterEqual), "greater-equal"},
    {static_cast<int>(CompareOp::Less), "less"},
    {static_cast<int>(CompareOp::LessEqual), "less-equal"},
    {static_cast<int>(CompareOp::Equal), "equal"},
    {static_cast<int>(CompareOp::NotEqual), "not-equal"},
};

constexpr NameEntry kLogics[] = {
    {static_cast<int>(LogicOp::And), "and"},
    {static_cast<int>(LogicOp::Or), "or"},
    {static_cast<int>(LogicOp::Xor), "xor"},
    {static_cast<int>(LogicOp::Not), "not"},
};

constexpr NameEntry kUnits[] = {
    {static_cast<int>(DelayUnit::Seconds), "seconds"},
    {static_cast<int>(DelayUnit::Beats), "beats"},
};

constexpr NameEntry kStates[] = {
    {static_cast<int>(StateMode::Latch), "latch"},
    {static_cast<int>(StateMode::Toggle), "toggle"},
    {static_cast<int>(StateMode::Counter), "counter"},
};

constexpr NameEntry kActions[] = {
    {static_cast<int>(ActionMode::Value), "value"},
    {static_cast<int>(ActionMode::Pulse), "pulse"},
    {static_cast<int>(ActionMode::Toggle), "toggle"},
    {static_cast<int>(ActionMode::Url), "url"},
};

constexpr NameEntry kWhens[] = {
    {static_cast<int>(ActionWhen::Any), "any"},
    {static_cast<int>(ActionWhen::On), "on"},
    {static_cast<int>(ActionWhen::Off), "off"},
};

bool finite(double value) {
    return std::isfinite(value);
}

float clampFloat(double value, double low, double high) {
    return static_cast<float>(std::clamp(value, low, high));
}

std::string numberText(size_t value) {
    return std::to_string(value);
}

bool shallowEnough(const std::string& text) {
    int depth = 0;
    bool inString = false;
    bool escaped = false;
    for (const char c : text) {
        if (inString) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inString = false;
            }
            continue;
        }
        if (c == '"') {
            inString = true;
        } else if (c == '[' || c == '{') {
            if (++depth > 12) {
                return false;
            }
        } else if (c == ']' || c == '}') {
            --depth;
        }
    }
    return true;
}

enum class Need { None, Pulse, Level, OptionalPulse };

Need slotNeed(const EventNode& node, size_t slot) {
    switch (node.type) {
    case EventNodeType::Event:
        return Need::None;
    case EventNodeType::Compare:
    case EventNodeType::Delay:
    case EventNodeType::Action:
        return slot == 0 ? Need::Pulse : Need::None;
    case EventNodeType::Condition:
        if (slot == 0) {
            return Need::Level;
        }
        return node.logic == LogicOp::Not ? Need::None : Need::Level;
    case EventNodeType::Gate:
        return slot == 0 ? Need::Pulse : Need::Level;
    case EventNodeType::State:
        return slot == 0 ? Need::Pulse : Need::OptionalPulse;
    }
    return Need::None;
}

}

const char* eventNodeTypeName(EventNodeType type) { return nameOf(kTypes, static_cast<int>(type)); }
EventNodeType eventNodeTypeFromName(const std::string& name, bool& known) { return static_cast<EventNodeType>(valueOf(kTypes, name, known)); }
const char* eventKindName(EventKind kind) { return nameOf(kKinds, static_cast<int>(kind)); }
EventKind eventKindFromName(const std::string& name, bool& known) { return static_cast<EventKind>(valueOf(kKinds, name, known)); }
const char* eventSourceName(EventSource source) { return nameOf(kSources, static_cast<int>(source)); }
EventSource eventSourceFromName(const std::string& name, bool& known) { return static_cast<EventSource>(valueOf(kSources, name, known)); }
const char* compareOpName(CompareOp op) { return nameOf(kCompares, static_cast<int>(op)); }
CompareOp compareOpFromName(const std::string& name, bool& known) { return static_cast<CompareOp>(valueOf(kCompares, name, known)); }
const char* logicOpName(LogicOp op) { return nameOf(kLogics, static_cast<int>(op)); }
LogicOp logicOpFromName(const std::string& name, bool& known) { return static_cast<LogicOp>(valueOf(kLogics, name, known)); }
const char* delayUnitName(DelayUnit unit) { return nameOf(kUnits, static_cast<int>(unit)); }
DelayUnit delayUnitFromName(const std::string& name, bool& known) { return static_cast<DelayUnit>(valueOf(kUnits, name, known)); }
const char* stateModeName(StateMode mode) { return nameOf(kStates, static_cast<int>(mode)); }
StateMode stateModeFromName(const std::string& name, bool& known) { return static_cast<StateMode>(valueOf(kStates, name, known)); }
const char* actionModeName(ActionMode mode) { return nameOf(kActions, static_cast<int>(mode)); }
ActionMode actionModeFromName(const std::string& name, bool& known) { return static_cast<ActionMode>(valueOf(kActions, name, known)); }
const char* actionWhenName(ActionWhen when) { return nameOf(kWhens, static_cast<int>(when)); }
ActionWhen actionWhenFromName(const std::string& name, bool& known) { return static_cast<ActionWhen>(valueOf(kWhens, name, known)); }

bool validActionUrl(const std::string& url) {
    if (url.size() > kMaxActionUrl || url.size() < 10) {
        return false;
    }
    for (const char c : url) {
        if (static_cast<unsigned char>(c) <= 0x20 || c == 0x7F) {
            return false;
        }
    }
    return url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0;
}

bool eventKindNeedsTarget(EventKind kind) {
    return kind == EventKind::Target;
}

bool eventKindHasSpan(EventKind kind) {
    return kind == EventKind::Interval || kind == EventKind::Silence || kind == EventKind::SoundBack;
}

bool eventKindHasInput(EventKind kind) {
    return kind == EventKind::InputLost || kind == EventKind::InputBack;
}

bool eventKindIsRare(EventKind kind) {
    return kind == EventKind::Start || kind >= EventKind::ClockTime;
}

bool eventNodeWantsTarget(const EventNode& node) {
    return node.type == EventNodeType::Event ? eventKindNeedsTarget(node.kind) : node.type == EventNodeType::Action && node.action != ActionMode::Url;
}

int eventInputCount(const EventNode& node) {
    switch (node.type) {
    case EventNodeType::Event:
        return 0;
    case EventNodeType::Compare:
    case EventNodeType::Delay:
    case EventNodeType::Action:
        return 1;
    case EventNodeType::Condition:
        return node.logic == LogicOp::Not ? 1 : 2;
    case EventNodeType::Gate:
    case EventNodeType::State:
        return 2;
    }
    return 0;
}

bool eventNodeGivesPulse(const EventNode& node) {
    return node.type != EventNodeType::Action;
}

bool eventNodeGivesLevel(const EventNode& node) {
    switch (node.type) {
    case EventNodeType::Event:
        return node.kind == EventKind::Target;
    case EventNodeType::Compare:
    case EventNodeType::Condition:
    case EventNodeType::State:
        return true;
    default:
        return false;
    }
}

int eventNodeIndex(const EventGraph& graph, int id) {
    for (size_t i = 0; i < graph.nodes.size(); ++i) {
        if (graph.nodes[i].id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int nextEventNodeId(const EventGraph& graph) {
    int highest = 0;
    for (const EventNode& node : graph.nodes) {
        highest = std::max(highest, node.id);
    }
    return highest + 1;
}

EventNode defaultEventNode(EventNodeType type, int id) {
    EventNode node;
    node.id = id;
    node.type = type;
    if (type == EventNodeType::Event) {
        node.kind = EventKind::Beat;
    }
    if (type == EventNodeType::Compare) {
        node.compare = CompareOp::Greater;
        node.constant = 0.5f;
    }
    if (type == EventNodeType::Delay) {
        node.unit = DelayUnit::Beats;
        node.amount = 1.0f;
    }
    if (type == EventNodeType::State) {
        node.mode = StateMode::Toggle;
    }
    if (type == EventNodeType::Action) {
        node.action = ActionMode::Value;
        node.value = 1.0f;
    }
    return node;
}

bool addEventNode(EventGraph& graph, EventNodeType type) {
    if (graph.nodes.size() >= kEventMaxNodes) {
        return false;
    }
    graph.nodes.push_back(defaultEventNode(type, nextEventNodeId(graph)));
    return true;
}

int addEventRule(EventGraph& graph, EventKind kind) {
    if (graph.nodes.size() + 2 > kEventMaxNodes) {
        return 0;
    }
    EventNode event = defaultEventNode(EventNodeType::Event, nextEventNodeId(graph));
    event.kind = kind;
    graph.nodes.push_back(event);
    EventNode action = defaultEventNode(EventNodeType::Action, nextEventNodeId(graph));
    action.in[0] = event.id;
    graph.nodes.push_back(action);
    return event.id;
}

int simpleRuleAction(const EventGraph& graph, size_t eventNode) {
    if (eventNode >= graph.nodes.size() || graph.nodes[eventNode].type != EventNodeType::Event) {
        return -1;
    }
    int found = -1;
    for (size_t i = 0; i < graph.nodes.size(); ++i) {
        const EventNode& node = graph.nodes[i];
        for (int slot = 0; slot < eventInputCount(node); ++slot) {
            if (node.in[static_cast<size_t>(slot)] != graph.nodes[eventNode].id) {
                continue;
            }
            if (found >= 0 || node.type != EventNodeType::Action) {
                return -1;
            }
            found = static_cast<int>(i);
        }
    }
    return found;
}

bool removeEventNode(EventGraph& graph, int id) {
    const int index = eventNodeIndex(graph, id);
    if (index < 0) {
        return false;
    }
    graph.nodes.erase(graph.nodes.begin() + index);
    for (EventNode& node : graph.nodes) {
        for (int& input : node.in) {
            if (input == id) {
                input = 0;
            }
        }
    }
    return true;
}

namespace {

bool reaches(const EventGraph& graph, int from, int goal, std::unordered_set<int>& seen) {
    if (from == goal) {
        return true;
    }
    if (!seen.insert(from).second) {
        return false;
    }
    const int index = eventNodeIndex(graph, from);
    if (index < 0) {
        return false;
    }
    const EventNode& node = graph.nodes[static_cast<size_t>(index)];
    const int count = eventInputCount(node);
    for (int slot = 0; slot < count; ++slot) {
        const int input = node.in[static_cast<size_t>(slot)];
        if (input != 0 && reaches(graph, input, goal, seen)) {
            return true;
        }
    }
    return false;
}

}

bool eventInputAllowed(const EventGraph& graph, size_t node, size_t slot, int candidateId) {
    if (node >= graph.nodes.size() || slot > 1) {
        return false;
    }
    const EventNode& self = graph.nodes[node];
    if (candidateId == self.id) {
        return false;
    }
    const int candidateIndex = eventNodeIndex(graph, candidateId);
    if (candidateIndex < 0) {
        return false;
    }
    const EventNode& candidate = graph.nodes[static_cast<size_t>(candidateIndex)];
    const Need need = slotNeed(self, slot);
    if (need == Need::None) {
        return false;
    }
    if (need == Need::Level ? !eventNodeGivesLevel(candidate) : !eventNodeGivesPulse(candidate)) {
        return false;
    }
    std::unordered_set<int> seen;
    return !reaches(graph, candidateId, self.id, seen);
}

EventPlan compileEventGraph(const EventGraph& graph) {
    EventPlan plan;
    const size_t count = graph.nodes.size();
    plan.inputs.assign(count, {-1, -1});
    plan.targets.assign(count, -1);
    plan.depth.assign(count, 1);
    plan.watched.assign(controlTargets().size(), false);
    if (count > kEventMaxNodes) {
        plan.errors.push_back("Too many nodes in the event graph: " + numberText(count));
        return plan;
    }
    std::unordered_map<int, size_t> indexOf;
    for (size_t i = 0; i < count; ++i) {
        const int id = graph.nodes[i].id;
        if (id <= 0) {
            plan.errors.push_back("Invalid node number: " + std::to_string(id));
            continue;
        }
        if (!indexOf.emplace(id, i).second) {
            plan.errors.push_back("Duplicate node number: " + std::to_string(id));
        }
    }
    if (!plan.errors.empty()) {
        return plan;
    }
    for (size_t i = 0; i < count; ++i) {
        const EventNode& node = graph.nodes[i];
        const std::string id = std::to_string(node.id);
        const int inputs = eventInputCount(node);
        for (int slot = 0; slot < inputs; ++slot) {
            const Need need = slotNeed(node, static_cast<size_t>(slot));
            const int wanted = node.in[static_cast<size_t>(slot)];
            if (wanted == 0) {
                if (need != Need::OptionalPulse) {
                    plan.errors.push_back("Input missing on node: " + id);
                }
                continue;
            }
            const auto found = indexOf.find(wanted);
            if (found == indexOf.end()) {
                plan.errors.push_back("Input points to a node that does not exist: " + id + ", " + std::to_string(wanted));
                continue;
            }
            size_t at = found->second;
            for (size_t step = 0; step < count && graph.nodes[at].bypass && eventInputCount(graph.nodes[at]) > 0; ++step) {
                const auto before = indexOf.find(graph.nodes[at].in[0]);
                if (before == indexOf.end()) {
                    break;
                }
                at = before->second;
            }
            const EventNode& source = graph.nodes[at];
            const bool good = need == Need::Level ? eventNodeGivesLevel(source) : eventNodeGivesPulse(source);
            if (!good) {
                plan.errors.push_back("Input of the wrong kind on node: " + id + ", " + std::to_string(wanted));
                continue;
            }
            plan.inputs[i][static_cast<size_t>(slot)] = static_cast<int>(at);
        }
        const bool urlAction = node.type == EventNodeType::Action && node.action == ActionMode::Url;
        if (urlAction && !validActionUrl(node.target)) {
            plan.errors.push_back("The web address must start with http:// or https:// on node: " + id);
        }
        if (eventNodeWantsTarget(node) && !node.target.empty()) {
            const int target = controlTargetIndex(node.target);
            if (target < 0) {
                plan.errors.push_back("Unknown control target on node: " + id + ", " + node.target);
            } else {
                plan.targets[i] = target;
                const ControlTarget& info = controlTargets()[static_cast<size_t>(target)];
                if (node.type == EventNodeType::Event) {
                    plan.watched[static_cast<size_t>(target)] = true;
                } else {
                    if (info.item == ControlItem::Bpm) {
                        plan.errors.push_back("A script may not write this control target: " + id + ", " + node.target);
                    }
                    if (node.action == ActionMode::Toggle && info.kind != ControlKind::Toggle) {
                        plan.errors.push_back("The toggle mode needs a switch target on node: " + id + ", " + node.target);
                    }
                }
            }
        }
    }

    std::vector<int> waiting(count, 0);
    std::vector<std::vector<size_t>> dependents(count);
    for (size_t i = 0; i < count; ++i) {
        for (const int input : plan.inputs[i]) {
            if (input >= 0) {
                ++waiting[i];
                dependents[static_cast<size_t>(input)].push_back(i);
            }
        }
    }
    std::vector<size_t> queue;
    for (size_t i = 0; i < count; ++i) {
        if (waiting[i] == 0) {
            queue.push_back(i);
        }
    }
    for (size_t head = 0; head < queue.size(); ++head) {
        const size_t current = queue[head];
        plan.order.push_back(static_cast<int>(current));
        int deepest = 0;
        for (const int input : plan.inputs[current]) {
            if (input >= 0) {
                deepest = std::max(deepest, plan.depth[static_cast<size_t>(input)]);
            }
        }
        plan.depth[current] = deepest + 1;
        for (const size_t next : dependents[current]) {
            if (--waiting[next] == 0) {
                queue.push_back(next);
            }
        }
    }
    if (plan.order.size() != count) {
        int lowest = 0;
        for (size_t i = 0; i < count; ++i) {
            if (waiting[i] > 0 && (lowest == 0 || graph.nodes[i].id < lowest)) {
                lowest = graph.nodes[i].id;
            }
        }
        plan.errors.push_back("Loop in the event graph through node: " + std::to_string(lowest));
        plan.order.clear();
        return plan;
    }
    int deepest = 0;
    for (const int depth : plan.depth) {
        deepest = std::max(deepest, depth);
    }
    if (deepest > kEventMaxDepth) {
        plan.errors.push_back("Chain of nodes is too long: " + std::to_string(deepest));
    }
    if (!plan.errors.empty()) {
        plan.order.clear();
    }
    return plan;
}

bool eventGraphLogicEqual(const EventGraph& a, const EventGraph& b) {
    if (a.nodes.size() != b.nodes.size()) {
        return false;
    }
    for (size_t i = 0; i < a.nodes.size(); ++i) {
        EventNode left = a.nodes[i];
        EventNode right = b.nodes[i];
        left.x = right.x = 0.0f;
        left.y = right.y = 0.0f;
        left.placed = right.placed = false;
        if (!(left == right)) {
            return false;
        }
    }
    return true;
}

void eventAutoLayout(EventGraph& graph, bool onlyUnplaced) {
    std::vector<std::pair<int, int>> edges;
    std::vector<float> heights(graph.nodes.size(), kEventNodeHeight);
    for (size_t i = 0; i < graph.nodes.size(); ++i) {
        const int count = eventInputCount(graph.nodes[i]);
        for (int slot = 0; slot < count; ++slot) {
            const int from = eventNodeIndex(graph, graph.nodes[i].in[static_cast<size_t>(slot)]);
            if (from >= 0) {
                edges.push_back({from, static_cast<int>(i)});
            }
        }
    }
    LayoutSpec spec;
    spec.columnWidth = kEventNodeWidth + 70.0f;
    spec.rowGap = 22.0f;
    const std::vector<LayoutPoint> points = layoutLayers(graph.nodes.size(), edges, heights, spec);
    for (size_t i = 0; i < graph.nodes.size(); ++i) {
        if (onlyUnplaced && graph.nodes[i].placed) {
            continue;
        }
        graph.nodes[i].x = points[i].x;
        graph.nodes[i].y = points[i].y;
        graph.nodes[i].placed = true;
    }
}

std::vector<GraphIssue> eventGraphIssues(const EventGraph& graph) {
    std::vector<GraphIssue> issues;
    const EventPlan plan = compileEventGraph(graph);
    for (const std::string& error : plan.errors) {
        GraphIssue issue;
        issue.level = IssueLevel::Error;
        issue.message = error;
        const size_t colon = error.find(": ");
        if (colon != std::string::npos) {
            size_t end = colon + 2;
            while (end < error.size() && std::isdigit(static_cast<unsigned char>(error[end]))) {
                ++end;
            }
            if (end > colon + 2 && end - colon - 2 < 7) {
                const int id = std::stoi(error.substr(colon + 2, end - colon - 2));
                if (eventNodeIndex(graph, id) >= 0) {
                    issue.node = std::to_string(id);
                }
            }
        }
        issues.push_back(std::move(issue));
    }
    for (const EventNode& node : graph.nodes) {
        if (eventNodeWantsTarget(node) && node.target.empty()) {
            GraphIssue issue;
            issue.level = IssueLevel::Warning;
            issue.node = std::to_string(node.id);
            issue.message = "No control chosen on node: " + issue.node;
            issues.push_back(std::move(issue));
        }
    }
    return issues;
}

bool insertEventNode(EventGraph& graph, size_t node, size_t target, size_t slot) {
    if (node >= graph.nodes.size() || target >= graph.nodes.size() || slot > 1 || node == target || eventInputCount(graph.nodes[node]) == 0) {
        return false;
    }
    const EventGraph before = graph;
    const int source = graph.nodes[target].in[slot];
    graph.nodes[target].in[slot] = 0;
    if (source != 0 && eventInputAllowed(graph, node, 0, source)) {
        graph.nodes[node].in[0] = source;
        if (eventInputAllowed(graph, target, slot, graph.nodes[node].id)) {
            graph.nodes[target].in[slot] = graph.nodes[node].id;
            return true;
        }
    }
    graph = before;
    return false;
}

std::string eventGraphToJson(const EventGraph& graph) {
    nlohmann::json doc;
    doc["version"] = kEventGraphVersion;
    nlohmann::json nodes = nlohmann::json::array();
    for (const EventNode& node : graph.nodes) {
        nlohmann::json item;
        item["id"] = node.id;
        item["type"] = eventNodeTypeName(node.type);
        if (!node.label.empty()) {
            item["label"] = node.label;
        }
        if (node.placed) {
            writeCanvasPosition(item, node.x, node.y);
        }
        if (node.bypass) {
            item["bypass"] = true;
        }
        const int inputs = eventInputCount(node);
        if (inputs > 0) {
            nlohmann::json in = nlohmann::json::array();
            for (int slot = 0; slot < inputs; ++slot) {
                in.push_back(node.in[static_cast<size_t>(slot)]);
            }
            item["in"] = in;
        }
        switch (node.type) {
        case EventNodeType::Event:
            item["kind"] = eventKindName(node.kind);
            if (eventKindNeedsTarget(node.kind)) {
                item["target"] = node.target;
                item["source"] = eventSourceName(node.source);
            }
            item["interval"] = std::round(static_cast<double>(node.interval) * 1000.0) / 1000.0;
            if (node.kind == EventKind::ClockTime) {
                item["clock"] = node.clock;
            }
            if (eventKindHasSpan(node.kind)) {
                item["span"] = std::round(static_cast<double>(node.span) * 100.0) / 100.0;
            }
            if (eventKindHasInput(node.kind) && !node.input.empty()) {
                item["input"] = node.input;
            }
            break;
        case EventNodeType::Compare:
            item["op"] = compareOpName(node.compare);
            item["constant"] = std::round(static_cast<double>(node.constant) * 10000.0) / 10000.0;
            break;
        case EventNodeType::Condition:
            item["op"] = logicOpName(node.logic);
            break;
        case EventNodeType::Delay:
            item["unit"] = delayUnitName(node.unit);
            item["amount"] = std::round(static_cast<double>(node.amount) * 1000.0) / 1000.0;
            break;
        case EventNodeType::Gate:
            item["invert"] = node.invert;
            break;
        case EventNodeType::State:
            item["mode"] = stateModeName(node.mode);
            if (node.mode == StateMode::Counter) {
                item["count"] = node.count;
            }
            break;
        case EventNodeType::Action:
            item["target"] = node.target;
            item["mode"] = actionModeName(node.action);
            item["value"] = std::round(static_cast<double>(node.value) * 10000.0) / 10000.0;
            item["when"] = actionWhenName(node.when);
            break;
        }
        nodes.push_back(item);
    }
    doc["nodes"] = nodes;
    if (!graph.comments.empty()) {
        doc["comments"] = commentsToJson(graph.comments);
    }
    return doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

namespace {

void cutUtf8(std::string& text, size_t limit) {
    if (text.size() <= limit) {
        return;
    }
    size_t end = limit;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
        --end;
    }
    text.resize(end);
}

bool readText(const nlohmann::json& item, const char* key, std::string& out, size_t limit) {
    const auto found = item.find(key);
    if (found == item.end()) {
        return true;
    }
    if (!found->is_string()) {
        return false;
    }
    out = found->get<std::string>();
    cutUtf8(out, limit);
    return true;
}

bool readName(const nlohmann::json& item, const char* key, std::string& out) {
    const auto found = item.find(key);
    if (found == item.end()) {
        out.clear();
        return true;
    }
    if (!found->is_string()) {
        return false;
    }
    out = found->get<std::string>();
    return true;
}

bool readNumber(const nlohmann::json& item, const char* key, double& out) {
    const auto found = item.find(key);
    if (found == item.end()) {
        return true;
    }
    if (!found->is_number()) {
        return false;
    }
    out = found->get<double>();
    return finite(out);
}

bool readBool(const nlohmann::json& item, const char* key, bool& out) {
    const auto found = item.find(key);
    if (found == item.end()) {
        return true;
    }
    if (!found->is_boolean()) {
        return false;
    }
    out = found->get<bool>();
    return true;
}

}

bool eventGraphFromJson(const std::string& text, EventGraph& graph) {
    if (text.empty() || text.size() > kEventMaxFileBytes || !shallowEnough(text)) {
        return false;
    }
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) {
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer() || version->get<int>() < 1 || version->get<int>() > kEventGraphVersion) {
        return false;
    }
    const auto nodes = doc.find("nodes");
    if (nodes == doc.end() || !nodes->is_array() || nodes->size() > kEventMaxNodes) {
        return false;
    }
    EventGraph parsed;
    std::unordered_set<int> used;
    for (const nlohmann::json& item : *nodes) {
        if (!item.is_object()) {
            return false;
        }
        EventNode node;
        const auto id = item.find("id");
        if (id == item.end() || !id->is_number_integer()) {
            return false;
        }
        const long long idValue = id->get<long long>();
        if (idValue < 1 || idValue > 100000 || !used.insert(static_cast<int>(idValue)).second) {
            return false;
        }
        node.id = static_cast<int>(idValue);
        std::string name;
        bool known = false;
        if (!readName(item, "type", name)) {
            return false;
        }
        node.type = eventNodeTypeFromName(name, known);
        if (!known) {
            return false;
        }
        if (!readText(item, "label", node.label, kEventMaxLabel)) {
            return false;
        }
        node.placed = readCanvasPosition(item, node.x, node.y);
        const auto bypass = item.find("bypass");
        node.bypass = bypass != item.end() && bypass->is_boolean() && bypass->get<bool>();
        const auto in = item.find("in");
        if (in != item.end()) {
            if (!in->is_array() || in->size() > 2) {
                return false;
            }
            for (size_t slot = 0; slot < in->size(); ++slot) {
                const nlohmann::json& entry = (*in)[slot];
                if (!entry.is_number_integer()) {
                    return false;
                }
                const long long wanted = entry.get<long long>();
                if (wanted < 0 || wanted > 100000) {
                    return false;
                }
                node.in[slot] = static_cast<int>(wanted);
            }
        }
        double number = 0.0;
        switch (node.type) {
        case EventNodeType::Event:
            if (item.find("kind") != item.end()) {
                if (!readName(item, "kind", name)) {
                    return false;
                }
                node.kind = eventKindFromName(name, known);
                if (!known) {
                    return false;
                }
            }
            if (!readText(item, "target", node.target, kEventMaxTargetText)) {
                return false;
            }
            if (item.find("source") != item.end()) {
                if (!readName(item, "source", name)) {
                    return false;
                }
                node.source = eventSourceFromName(name, known);
                if (!known) {
                    return false;
                }
            }
            number = node.interval;
            if (!readNumber(item, "interval", number)) {
                return false;
            }
            node.interval = clampFloat(number, 0.0, static_cast<double>(kEventMaxInterval));
            number = node.clock;
            if (!readNumber(item, "clock", number)) {
                return false;
            }
            node.clock = static_cast<int>(std::clamp(number, 0.0, 1439.0));
            number = node.span;
            if (!readNumber(item, "span", number)) {
                return false;
            }
            node.span = clampFloat(number, static_cast<double>(kEventMinSpan), static_cast<double>(kEventMaxSpan));
            if (!readText(item, "input", node.input, kEventMaxInput)) {
                return false;
            }
            break;
        case EventNodeType::Compare:
            if (item.find("op") != item.end()) {
                if (!readName(item, "op", name)) {
                    return false;
                }
                node.compare = compareOpFromName(name, known);
                if (!known) {
                    return false;
                }
            }
            number = node.constant;
            if (!readNumber(item, "constant", number)) {
                return false;
            }
            node.constant = clampFloat(number, -100.0, 100.0);
            break;
        case EventNodeType::Condition:
            if (item.find("op") != item.end()) {
                if (!readName(item, "op", name)) {
                    return false;
                }
                node.logic = logicOpFromName(name, known);
                if (!known) {
                    return false;
                }
            }
            break;
        case EventNodeType::Delay:
            if (item.find("unit") != item.end()) {
                if (!readName(item, "unit", name)) {
                    return false;
                }
                node.unit = delayUnitFromName(name, known);
                if (!known) {
                    return false;
                }
            }
            number = node.amount;
            if (!readNumber(item, "amount", number)) {
                return false;
            }
            node.amount = clampFloat(number, 0.0, node.unit == DelayUnit::Seconds ? kEventMaxDelaySeconds : kEventMaxDelayBeats);
            break;
        case EventNodeType::Gate:
            if (!readBool(item, "invert", node.invert)) {
                return false;
            }
            break;
        case EventNodeType::State:
            if (item.find("mode") != item.end()) {
                if (!readName(item, "mode", name)) {
                    return false;
                }
                node.mode = stateModeFromName(name, known);
                if (!known) {
                    return false;
                }
            }
            number = node.count;
            if (!readNumber(item, "count", number)) {
                return false;
            }
            node.count = static_cast<int>(std::clamp(std::lround(number), static_cast<long>(kEventMinCount), static_cast<long>(kEventMaxCount)));
            break;
        case EventNodeType::Action:
            if (!readText(item, "target", node.target, kEventMaxTargetText)) {
                return false;
            }
            if (item.find("mode") != item.end()) {
                if (!readName(item, "mode", name)) {
                    return false;
                }
                node.action = actionModeFromName(name, known);
                if (!known) {
                    return false;
                }
            }
            number = node.value;
            if (!readNumber(item, "value", number)) {
                return false;
            }
            node.value = clampFloat(number, 0.0, 1.0);
            if (item.find("when") != item.end()) {
                if (!readName(item, "when", name)) {
                    return false;
                }
                node.when = actionWhenFromName(name, known);
                if (!known) {
                    return false;
                }
            }
            break;
        }
        parsed.nodes.push_back(std::move(node));
    }
    commentsFromJson(doc, parsed.comments);
    graph = std::move(parsed);
    return true;
}

}
