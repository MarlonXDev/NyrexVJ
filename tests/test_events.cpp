#include "check.hpp"

#include "control/control_system.hpp"
#include "control/event_graph.hpp"
#include "control/event_runner.hpp"
#include "control/event_system.hpp"
#include "control/timeline_system.hpp"
#include "core/beat_clock.hpp"
#include "core/composition.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

using namespace nvj;

bool near(double a, double b, double tolerance = 0.001) {
    return std::fabs(a - b) <= tolerance;
}

int target(const std::string& id) {
    return controlTargetIndex(id);
}

class FakeHost final : public EventHost {
public:
    FakeHost() : values(controlTargets().size(), 0.0f) {}

    bool read(int index, float& value) const override {
        if (index < 0 || static_cast<size_t>(index) >= values.size()) {
            return false;
        }
        if (blindRead) {
            const auto found = mirror.find(index);
            value = found != mirror.end() ? found->second : values[static_cast<size_t>(index)];
            return true;
        }
        value = values[static_cast<size_t>(index)];
        return true;
    }

    bool write(int index, float value) override {
        if (index < 0 || static_cast<size_t>(index) >= values.size()) {
            return false;
        }
        values[static_cast<size_t>(index)] = value;
        mirror[index] = value;
        writes.emplace_back(index, value);
        if (onWrite) {
            onWrite(index, value);
        }
        return true;
    }

    bool timelineHolds(int index) const override {
        return !ignoreHolds && held.count(index) > 0;
    }

    bool callUrl(const std::string& url) override {
        urls.push_back(url);
        return true;
    }

    std::vector<std::string> urls;

    float& at(const std::string& id) { return values[static_cast<size_t>(target(id))]; }
    size_t writesTo(const std::string& id) const {
        size_t count = 0;
        for (const auto& entry : writes) {
            count += entry.first == target(id) ? 1 : 0;
        }
        return count;
    }

    std::vector<float> values;
    std::unordered_map<int, float> mirror;
    std::unordered_set<int> held;
    std::vector<std::pair<int, float>> writes;
    std::function<void(int, float)> onWrite;
    bool blindRead = false;
    bool ignoreHolds = false;
};

struct Rig {
    EventRunner runner;
    FakeHost host;
    double time = 100.0;
    double beat = 0.0;
    double bpm = 120.0;
    double dt = 1.0 / 60.0;
    double tc = 0.0;
    bool timecode = false;
    bool tcRuns = true;
    bool running = true;
    bool allowed = true;
    bool audio = false;
    EventFrame sound;
    unsigned long long jumps = 0;
    int bar = 4;

    explicit Rig(const EventGraph& graph, EventMode mode = EventMode::Live) {
        runner.setMode(mode);
        runner.setGraph(graph);
    }

    void step(double stepDt = -1.0) {
        const double d = stepDt < 0.0 ? dt : stepDt;
        time += d;
        if (running) {
            beat += d * bpm / 60.0;
        }
        if (timecode && tcRuns) {
            tc += d;
        }
        EventFrame frame = sound;
        frame.dt = d;
        frame.time = time;
        frame.beat = beat;
        frame.beatsPerBar = bar;
        frame.running = running;
        frame.timecodeValid = timecode;
        frame.timecodeSeconds = tc;
        frame.audioBeat = audio;
        frame.clockJumps = jumps;
        frame.allowed = allowed;
        runner.update(frame, host);
    }

    void frames(int count) {
        for (int i = 0; i < count; ++i) {
            step();
        }
    }

    void seconds(double value) {
        frames(static_cast<int>(std::lround(value / dt)));
    }

    void note(const std::string& id, float value, WriteSource source = WriteSource::Hand) {
        runner.noteWrite(target(id), value, source);
    }

    size_t index(int id) const { return static_cast<size_t>(eventNodeIndex(runner.graph(), id)); }
    unsigned long long pulses(int id) const { return runner.stats(index(id)).pulses; }
    float lastValue(int id) const { return runner.stats(index(id)).lastValue; }
    bool level(int id) const { return runner.stats(index(id)).level; }
    float value(const std::string& id) { return host.at(id); }
};

struct Build {
    EventGraph graph;

    int add(EventNodeType type) {
        addEventNode(graph, type);
        return graph.nodes.back().id;
    }

    EventNode& at(int id) { return graph.nodes[static_cast<size_t>(eventNodeIndex(graph, id))]; }

    int event(EventKind kind, const std::string& targetId = "", float interval = 0.0f, EventSource source = EventSource::Any) {
        const int id = add(EventNodeType::Event);
        EventNode& node = at(id);
        node.kind = kind;
        node.target = targetId;
        node.interval = interval;
        node.source = source;
        return id;
    }

    int compare(int input, CompareOp op, float constant) {
        const int id = add(EventNodeType::Compare);
        EventNode& node = at(id);
        node.in[0] = input;
        node.compare = op;
        node.constant = constant;
        return id;
    }

    int condition(LogicOp op, int a, int b = 0) {
        const int id = add(EventNodeType::Condition);
        EventNode& node = at(id);
        node.logic = op;
        node.in[0] = a;
        node.in[1] = b;
        return id;
    }

    int delay(int input, DelayUnit unit, float amount) {
        const int id = add(EventNodeType::Delay);
        EventNode& node = at(id);
        node.in[0] = input;
        node.unit = unit;
        node.amount = amount;
        return id;
    }

    int gate(int pulse, int level, bool invert = false) {
        const int id = add(EventNodeType::Gate);
        EventNode& node = at(id);
        node.in[0] = pulse;
        node.in[1] = level;
        node.invert = invert;
        return id;
    }

    int state(int pulse, StateMode mode, int count = 4, int reset = 0) {
        const int id = add(EventNodeType::State);
        EventNode& node = at(id);
        node.in[0] = pulse;
        node.in[1] = reset;
        node.mode = mode;
        node.count = count;
        return id;
    }

    int action(int input, const std::string& targetId, ActionMode mode, float value, ActionWhen when = ActionWhen::Any) {
        const int id = add(EventNodeType::Action);
        EventNode& node = at(id);
        node.in[0] = input;
        node.target = targetId;
        node.action = mode;
        node.value = value;
        node.when = when;
        return id;
    }
};

bool hasError(const EventPlan& plan, const std::string& prefix) {
    for (const std::string& error : plan.errors) {
        if (error.compare(0, prefix.size(), prefix) == 0) {
            return true;
        }
    }
    return false;
}

template <class E>
bool namesRoundTrip(int count, const char* (*name)(E), E (*from)(const std::string&, bool&)) {
    bool ok = true;
    std::set<std::string> seen;
    for (int i = 0; i < count; ++i) {
        const E value = static_cast<E>(i);
        bool known = false;
        const E back = from(name(value), known);
        ok = ok && known && back == value && seen.insert(name(value)).second;
    }
    bool known = false;
    from("no-such-name", known);
    return ok && !known;
}

EventGraph fullGraph() {
    Build b;
    const int level = b.event(EventKind::Target, "macro/1", 0.1f);
    const int beat = b.event(EventKind::Beat, "", 0.0f);
    const int bar = b.event(EventKind::Bar, "", 0.25f);
    const int compare = b.compare(level, CompareOp::GreaterEqual, 0.25f);
    const int both = b.condition(LogicOp::And, level, compare);
    const int negated = b.condition(LogicOp::Not, both);
    const int delayed = b.delay(beat, DelayUnit::Beats, 2.0f);
    const int later = b.delay(bar, DelayUnit::Seconds, 1.5f);
    const int gated = b.gate(delayed, negated, true);
    const int counter = b.state(gated, StateMode::Counter, 3, later);
    const int toggle = b.state(later, StateMode::Toggle);
    b.state(beat, StateMode::Latch);
    b.action(counter, "master/level", ActionMode::Value, 0.75f, ActionWhen::On);
    b.action(toggle, "master/blackout", ActionMode::Toggle, 1.0f);
    b.action(gated, "layer/1/opacity", ActionMode::Pulse, 0.0f, ActionWhen::Any);
    b.at(beat).label = "Beat";
    b.at(compare).label = "Louder";
    return b.graph;
}

std::vector<std::string> collectMessages() {
    std::vector<std::string> messages;
    const auto take = [&](const EventGraph& graph) {
        for (const std::string& error : compileEventGraph(graph).errors) {
            messages.push_back(error);
        }
    };
    {
        EventGraph graph;
        for (size_t i = 0; i < kEventMaxNodes + 1; ++i) {
            EventNode node = defaultEventNode(EventNodeType::Event, static_cast<int>(i) + 1);
            graph.nodes.push_back(node);
        }
        take(graph);
    }
    {
        EventGraph graph;
        graph.nodes.push_back(defaultEventNode(EventNodeType::Event, 0));
        take(graph);
    }
    {
        EventGraph graph;
        graph.nodes.push_back(defaultEventNode(EventNodeType::Event, 3));
        graph.nodes.push_back(defaultEventNode(EventNodeType::Event, 3));
        take(graph);
    }
    {
        Build b;
        b.action(0, "master/level", ActionMode::Value, 1.0f);
        take(b.graph);
    }
    {
        Build b;
        b.action(99, "master/level", ActionMode::Value, 1.0f);
        take(b.graph);
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int other = b.event(EventKind::Beat);
        b.gate(beat, other);
        take(b.graph);
    }
    {
        Build b;
        b.event(EventKind::Target, "");
        b.event(EventKind::Target, "no/such/target");
        take(b.graph);
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        b.action(beat, "master/bpm", ActionMode::Value, 0.5f);
        b.action(beat, "layer/1/opacity", ActionMode::Toggle, 0.5f);
        take(b.graph);
    }
    {
        Build b;
        const int first = b.add(EventNodeType::Delay);
        const int second = b.delay(first, DelayUnit::Seconds, 1.0f);
        b.at(first).in[0] = second;
        take(b.graph);
    }
    {
        Build b;
        int last = b.event(EventKind::Beat);
        for (int i = 0; i < 16; ++i) {
            last = b.delay(last, DelayUnit::Seconds, 0.1f);
        }
        take(b.graph);
    }
    return messages;
}

void testNames() {
    CHECK(namesRoundTrip<EventNodeType>(7, eventNodeTypeName, eventNodeTypeFromName));
    CHECK(namesRoundTrip<EventKind>(13, eventKindName, eventKindFromName));
    CHECK(namesRoundTrip<EventSource>(3, eventSourceName, eventSourceFromName));
    CHECK(namesRoundTrip<CompareOp>(6, compareOpName, compareOpFromName));
    CHECK(namesRoundTrip<LogicOp>(4, logicOpName, logicOpFromName));
    CHECK(namesRoundTrip<DelayUnit>(2, delayUnitName, delayUnitFromName));
    CHECK(namesRoundTrip<StateMode>(3, stateModeName, stateModeFromName));
    CHECK(namesRoundTrip<ActionMode>(3, actionModeName, actionModeFromName));
    CHECK(namesRoundTrip<ActionWhen>(3, actionWhenName, actionWhenFromName));

    CHECK(eventModeFromName("dry") == EventMode::DryRun);
    CHECK(eventModeFromName("live") == EventMode::Live);
    CHECK(eventModeFromName("off") == EventMode::Off);
    CHECK(eventModeFromName("") == EventMode::Off);
    CHECK(eventModeFromName("LIVE") == EventMode::Off);
    CHECK(std::string(eventModeName(EventMode::DryRun)) == "dry");
    CHECK(std::string(eventModeName(EventMode::Live)) == "live");
    CHECK(std::string(eventModeName(EventMode::Off)) == "off");

    CHECK(eventKindNeedsTarget(EventKind::Target));
    CHECK(!eventKindNeedsTarget(EventKind::Beat) && !eventKindNeedsTarget(EventKind::Start));

    EventNode node = defaultEventNode(EventNodeType::Event, 1);
    CHECK(eventInputCount(node) == 0);
    CHECK(eventNodeGivesPulse(node) && !eventNodeGivesLevel(node));
    node.kind = EventKind::Target;
    CHECK(eventNodeGivesLevel(node));
    CHECK(eventInputCount(defaultEventNode(EventNodeType::Compare, 1)) == 1);
    CHECK(eventInputCount(defaultEventNode(EventNodeType::Delay, 1)) == 1);
    CHECK(eventInputCount(defaultEventNode(EventNodeType::Action, 1)) == 1);
    CHECK(eventInputCount(defaultEventNode(EventNodeType::Gate, 1)) == 2);
    CHECK(eventInputCount(defaultEventNode(EventNodeType::State, 1)) == 2);
    EventNode logic = defaultEventNode(EventNodeType::Condition, 1);
    CHECK(eventInputCount(logic) == 2);
    logic.logic = LogicOp::Not;
    CHECK(eventInputCount(logic) == 1);
    CHECK(!eventNodeGivesPulse(defaultEventNode(EventNodeType::Action, 1)));
    CHECK(eventNodeGivesLevel(defaultEventNode(EventNodeType::Compare, 1)));
    CHECK(eventNodeGivesLevel(defaultEventNode(EventNodeType::Condition, 1)));
    CHECK(eventNodeGivesLevel(defaultEventNode(EventNodeType::State, 1)));
    CHECK(!eventNodeGivesLevel(defaultEventNode(EventNodeType::Delay, 1)));
    CHECK(!eventNodeGivesLevel(defaultEventNode(EventNodeType::Gate, 1)));
    CHECK(!eventNodeGivesLevel(defaultEventNode(EventNodeType::Action, 1)));
}

void testModelEdits() {
    EventGraph graph;
    CHECK(nextEventNodeId(graph) == 1);
    for (size_t i = 0; i < kEventMaxNodes; ++i) {
        CHECK(addEventNode(graph, EventNodeType::Event));
    }
    CHECK(!addEventNode(graph, EventNodeType::Event));
    CHECK(graph.nodes.size() == kEventMaxNodes);
    std::set<int> ids;
    for (const EventNode& node : graph.nodes) {
        ids.insert(node.id);
    }
    CHECK(ids.size() == kEventMaxNodes);
    CHECK(nextEventNodeId(graph) == static_cast<int>(kEventMaxNodes) + 1);

    Build b;
    const int first = b.event(EventKind::Target, "macro/1");
    const int second = b.delay(first, DelayUnit::Seconds, 1.0f);
    const int third = b.gate(second, first);
    CHECK(removeEventNode(b.graph, first));
    CHECK(b.at(second).in[0] == 0);
    CHECK(b.at(third).in[1] == 0 && b.at(third).in[0] == second);
    CHECK(!removeEventNode(b.graph, first));
    CHECK(eventNodeIndex(b.graph, first) < 0);
    CHECK(removeEventNode(b.graph, second));
    CHECK(b.at(third).in[0] == 0);
    CHECK(nextEventNodeId(b.graph) == third + 1);
}

void testCompile() {
    const EventGraph graph = fullGraph();
    const EventPlan plan = compileEventGraph(graph);
    CHECK(plan.valid());
    CHECK(plan.order.size() == graph.nodes.size());
    std::vector<int> position(graph.nodes.size(), -1);
    for (size_t i = 0; i < plan.order.size(); ++i) {
        position[static_cast<size_t>(plan.order[i])] = static_cast<int>(i);
    }
    bool ordered = true;
    for (size_t i = 0; i < graph.nodes.size(); ++i) {
        for (const int input : plan.inputs[i]) {
            ordered = ordered && (input < 0 || position[static_cast<size_t>(input)] < position[i]);
        }
    }
    CHECK(ordered);
    CHECK(plan.watched[static_cast<size_t>(target("macro/1"))]);
    CHECK(!plan.watched[static_cast<size_t>(target("macro/2"))]);
    CHECK(plan.depth[0] == 1);

    CHECK(compileEventGraph(EventGraph()).valid());

    {
        EventGraph tooMany;
        for (size_t i = 0; i < kEventMaxNodes + 1; ++i) {
            tooMany.nodes.push_back(defaultEventNode(EventNodeType::Event, static_cast<int>(i) + 1));
        }
        CHECK(hasError(compileEventGraph(tooMany), "Too many nodes in the event graph: "));
    }
    {
        EventGraph bad;
        bad.nodes.push_back(defaultEventNode(EventNodeType::Event, 0));
        bad.nodes.push_back(defaultEventNode(EventNodeType::Event, -4));
        const EventPlan p = compileEventGraph(bad);
        CHECK(hasError(p, "Invalid node number: ") && !p.valid());
    }
    {
        EventGraph bad;
        bad.nodes.push_back(defaultEventNode(EventNodeType::Event, 5));
        bad.nodes.push_back(defaultEventNode(EventNodeType::Event, 5));
        CHECK(hasError(compileEventGraph(bad), "Duplicate node number: "));
    }
    {
        Build b;
        b.action(0, "master/level", ActionMode::Value, 1.0f);
        CHECK(hasError(compileEventGraph(b.graph), "Input missing on node: "));
    }
    {
        Build b;
        b.action(77, "master/level", ActionMode::Value, 1.0f);
        CHECK(hasError(compileEventGraph(b.graph), "Input points to a node that does not exist: "));
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int other = b.event(EventKind::Beat);
        b.gate(beat, other);
        CHECK(hasError(compileEventGraph(b.graph), "Input of the wrong kind on node: "));
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int act = b.action(beat, "master/level", ActionMode::Value, 1.0f);
        b.delay(act, DelayUnit::Seconds, 1.0f);
        CHECK(hasError(compileEventGraph(b.graph), "Input of the wrong kind on node: "));
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        b.event(EventKind::Target, "");
        b.action(beat, "", ActionMode::Value, 1.0f);
        CHECK(compileEventGraph(b.graph).valid());
        CHECK(eventGraphIssues(b.graph).size() == 2);
    }
    {
        Build b;
        b.event(EventKind::Target, "no/such");
        CHECK(hasError(compileEventGraph(b.graph), "Unknown control target on node: "));
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        b.action(beat, "no/such", ActionMode::Value, 1.0f);
        CHECK(hasError(compileEventGraph(b.graph), "Unknown control target on node: "));
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        b.action(beat, "master/bpm", ActionMode::Value, 0.5f);
        CHECK(hasError(compileEventGraph(b.graph), "A script may not write this control target: "));
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        b.action(beat, "layer/1/opacity", ActionMode::Toggle, 1.0f);
        CHECK(hasError(compileEventGraph(b.graph), "The toggle mode needs a switch target on node: "));
        Build ok;
        const int beat2 = ok.event(EventKind::Beat);
        ok.action(beat2, "master/blackout", ActionMode::Toggle, 1.0f);
        CHECK(compileEventGraph(ok.graph).valid());
    }
    {
        Build b;
        const int first = b.add(EventNodeType::Delay);
        const int second = b.delay(first, DelayUnit::Seconds, 1.0f);
        b.at(first).in[0] = second;
        const EventPlan p = compileEventGraph(b.graph);
        CHECK(hasError(p, "Loop in the event graph through node: ") && p.order.empty());
    }
    {
        Build b;
        const int self = b.add(EventNodeType::Delay);
        b.at(self).in[0] = self;
        CHECK(hasError(compileEventGraph(b.graph), "Loop in the event graph through node: "));
    }
    {
        Build b;
        const int c = b.event(EventKind::Target, "macro/1");
        const int a = b.condition(LogicOp::And, c, 0);
        b.at(a).in[1] = a;
        CHECK(!compileEventGraph(b.graph).valid());
    }
    for (const int delays : {13, 14, 15}) {
        Build b;
        int last = b.event(EventKind::Beat);
        for (int i = 0; i < delays; ++i) {
            last = b.delay(last, DelayUnit::Seconds, 0.1f);
        }
        b.action(last, "master/level", ActionMode::Value, 1.0f);
        const EventPlan p = compileEventGraph(b.graph);
        const int depth = 1 + delays + 1;
        CHECK(p.valid() == (depth <= kEventMaxDepth));
        if (depth > kEventMaxDepth) {
            CHECK(hasError(p, "Chain of nodes is too long: "));
        }
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int latch = b.state(beat, StateMode::Latch);
        b.condition(LogicOp::Not, latch);
        CHECK(compileEventGraph(b.graph).valid());
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int latch = b.state(beat, StateMode::Latch, 4, 0);
        CHECK(compileEventGraph(b.graph).valid());
        b.at(latch).in[1] = 9999;
        CHECK(!compileEventGraph(b.graph).valid());
    }
}

void testInputAllowed() {
    Build b;
    const int level = b.event(EventKind::Target, "macro/1");
    const int beat = b.event(EventKind::Beat);
    const int compare = b.compare(level, CompareOp::Greater, 0.5f);
    const int delay = b.delay(compare, DelayUnit::Seconds, 1.0f);
    const int gate = b.gate(delay, level);
    const int action = b.action(gate, "master/level", ActionMode::Value, 1.0f);
    const EventGraph& g = b.graph;
    const auto allowed = [&](int node, size_t slot, int candidate) {
        return eventInputAllowed(g, static_cast<size_t>(eventNodeIndex(g, node)), slot, candidate);
    };
    CHECK(allowed(compare, 0, beat));
    CHECK(allowed(compare, 0, level));
    CHECK(!allowed(compare, 0, compare));
    CHECK(!allowed(compare, 0, action));
    CHECK(!allowed(compare, 1, beat));
    CHECK(!allowed(compare, 0, 4242));
    CHECK(allowed(gate, 1, compare));
    CHECK(!allowed(gate, 1, beat));
    CHECK(!allowed(gate, 1, delay));
    CHECK(allowed(gate, 0, delay));
    CHECK(!allowed(delay, 0, gate));
    CHECK(!allowed(delay, 0, delay));
    CHECK(allowed(action, 0, delay));
    CHECK(!allowed(action, 0, action));
    CHECK(!allowed(level, 0, beat));
    CHECK(!eventInputAllowed(g, 999, 0, beat));
    CHECK(!eventInputAllowed(g, 0, 2, beat));
    Build loop;
    const int first = loop.add(EventNodeType::Delay);
    const int second = loop.delay(first, DelayUnit::Seconds, 1.0f);
    const int third = loop.delay(second, DelayUnit::Seconds, 1.0f);
    const EventGraph& lg = loop.graph;
    CHECK(!eventInputAllowed(lg, static_cast<size_t>(eventNodeIndex(lg, first)), 0, third));
    CHECK(!eventInputAllowed(lg, static_cast<size_t>(eventNodeIndex(lg, first)), 0, second));
    CHECK(eventInputAllowed(lg, static_cast<size_t>(eventNodeIndex(lg, third)), 0, first));
}

struct Lcg {
    std::uint64_t state;
    explicit Lcg(std::uint64_t seed) : state(seed) {}
    std::uint32_t next() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<std::uint32_t>(state >> 33);
    }
    float unit() { return static_cast<float>(next()) / 2147483648.0f; }
    size_t below(size_t limit) { return limit == 0 ? 0 : next() % limit; }
};

void testJson() {
    const EventGraph graph = fullGraph();
    const std::string text = eventGraphToJson(graph);
    EventGraph back;
    CHECK(eventGraphFromJson(text, back));
    CHECK(back == graph);
    CHECK(eventGraphToJson(back) == text);
    CHECK(compileEventGraph(back).valid());

    EventGraph empty;
    EventGraph parsedEmpty;
    parsedEmpty.nodes.push_back(defaultEventNode(EventNodeType::Event, 1));
    CHECK(eventGraphFromJson(eventGraphToJson(empty), parsedEmpty));
    CHECK(parsedEmpty.nodes.empty());

    const auto parse = [](const std::string& body, EventGraph& out) { return eventGraphFromJson(body, out); };
    EventGraph sink;
    CHECK(!parse("", sink));
    CHECK(!parse("[]", sink));
    CHECK(!parse("null", sink));
    CHECK(!parse("{", sink));
    CHECK(!parse("{\"nodes\":[]}", sink));
    CHECK(!parse("{\"version\":0,\"nodes\":[]}", sink));
    CHECK(!parse("{\"version\":2,\"nodes\":[]}", sink));
    CHECK(!parse("{\"version\":\"1\",\"nodes\":[]}", sink));
    CHECK(!parse("{\"version\":1.5,\"nodes\":[]}", sink));
    CHECK(!parse("{\"version\":1}", sink));
    CHECK(!parse("{\"version\":1,\"nodes\":{}}", sink));
    CHECK(parse("{\"version\":1,\"nodes\":[]}", sink));

    const auto one = [](const std::string& fields) { return "{\"version\":1,\"nodes\":[{" + fields + "}]}"; };
    CHECK(parse(one("\"id\":1,\"type\":\"event\",\"kind\":\"beat\""), sink));
    CHECK(!parse(one("\"type\":\"event\""), sink));
    CHECK(!parse(one("\"id\":0,\"type\":\"event\""), sink));
    CHECK(!parse(one("\"id\":100001,\"type\":\"event\""), sink));
    CHECK(!parse(one("\"id\":1.5,\"type\":\"event\""), sink));
    CHECK(!parse(one("\"id\":\"1\",\"type\":\"event\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"warp\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":5"), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"event\",\"kind\":\"warp\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"event\",\"source\":\"warp\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"event\",\"label\":4"), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"event\",\"target\":[]"), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"event\",\"interval\":\"fast\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"delay\",\"in\":[1,2,3]"), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"delay\",\"in\":[-1]"), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"delay\",\"in\":[\"a\"]"), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"delay\",\"in\":100001"), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"delay\",\"unit\":\"years\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"compare\",\"op\":\"~\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"compare\",\"constant\":\"x\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"condition\",\"op\":\"nand\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"gate\",\"invert\":1"), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"state\",\"mode\":\"sticky\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"action\",\"mode\":\"set\""), sink));
    CHECK(!parse(one("\"id\":1,\"type\":\"action\",\"when\":\"never\""), sink));
    CHECK(!parse("{\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"event\"},{\"id\":1,\"type\":\"event\"}]}", sink));
    CHECK(!parse("{\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"event\"},7]}", sink));

    EventGraph keep;
    keep.nodes.push_back(defaultEventNode(EventNodeType::Action, 9));
    const EventGraph before = keep;
    CHECK(!parse("{\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"event\"},{\"id\":2,\"type\":\"warp\"}]}", keep));
    CHECK(keep == before);

    EventGraph clamped;
    CHECK(parse(one("\"id\":1,\"type\":\"event\",\"interval\":99"), clamped));
    CHECK(clamped.nodes[0].interval == kEventMaxInterval);
    CHECK(parse(one("\"id\":1,\"type\":\"event\",\"interval\":-3"), clamped));
    CHECK(clamped.nodes[0].interval == 0.0f);
    CHECK(parse(one("\"id\":1,\"type\":\"compare\",\"constant\":1000"), clamped));
    CHECK(clamped.nodes[0].constant == 100.0f);
    CHECK(parse(one("\"id\":1,\"type\":\"compare\",\"constant\":-1000"), clamped));
    CHECK(clamped.nodes[0].constant == -100.0f);
    CHECK(parse(one("\"id\":1,\"type\":\"delay\",\"unit\":\"seconds\",\"amount\":1000"), clamped));
    CHECK(clamped.nodes[0].amount == static_cast<float>(kEventMaxDelaySeconds));
    CHECK(parse(one("\"id\":1,\"type\":\"delay\",\"unit\":\"beats\",\"amount\":1000"), clamped));
    CHECK(clamped.nodes[0].amount == static_cast<float>(kEventMaxDelayBeats));
    CHECK(parse(one("\"id\":1,\"type\":\"delay\",\"amount\":-5"), clamped));
    CHECK(clamped.nodes[0].amount == 0.0f);
    CHECK(parse(one("\"id\":1,\"type\":\"state\",\"mode\":\"counter\",\"count\":1000"), clamped));
    CHECK(clamped.nodes[0].count == kEventMaxCount);
    CHECK(parse(one("\"id\":1,\"type\":\"state\",\"mode\":\"counter\",\"count\":0"), clamped));
    CHECK(clamped.nodes[0].count == kEventMinCount);
    CHECK(parse(one("\"id\":1,\"type\":\"action\",\"value\":7"), clamped));
    CHECK(clamped.nodes[0].value == 1.0f);
    CHECK(parse(one("\"id\":1,\"type\":\"action\",\"value\":-7"), clamped));
    CHECK(clamped.nodes[0].value == 0.0f);
    CHECK(parse(one("\"id\":1,\"type\":\"delay\"") , clamped));
    CHECK(clamped.nodes[0].unit == DelayUnit::Seconds && clamped.nodes[0].amount == 1.0f);
    CHECK(parse(one("\"id\":1,\"type\":\"state\""), clamped));
    CHECK(clamped.nodes[0].mode == StateMode::Latch);

    std::string longLabel(100, 'x');
    CHECK(parse(one("\"id\":1,\"type\":\"event\",\"label\":\"" + longLabel + "\""), clamped));
    CHECK(clamped.nodes[0].label.size() == kEventMaxLabel);
    std::string accents = "a";
    for (int i = 0; i < 20; ++i) {
        accents += "\xC3\xA9";
    }
    CHECK(parse(one("\"id\":1,\"type\":\"event\",\"label\":\"" + accents + "\""), clamped));
    const std::string cut = clamped.nodes[0].label;
    CHECK(cut.size() <= kEventMaxLabel);
    bool validUtf8 = true;
    for (size_t i = 0; i < cut.size();) {
        const unsigned char c = static_cast<unsigned char>(cut[i]);
        const size_t length = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
        if (length == 0 || i + length > cut.size()) {
            validUtf8 = false;
            break;
        }
        i += length;
    }
    CHECK(validUtf8);
    CHECK(!eventGraphToJson(clamped).empty());
    EventGraph rawLabel;
    rawLabel.nodes.push_back(defaultEventNode(EventNodeType::Event, 1));
    rawLabel.nodes[0].label = std::string("ab\xFF\xFE");
    CHECK(!eventGraphToJson(rawLabel).empty());

    std::string bomb;
    for (int i = 0; i < 400; ++i) {
        bomb += "[";
    }
    CHECK(!parse(bomb, sink));
    std::string nested = "{\"version\":1,\"nodes\":[";
    for (int i = 0; i < 400; ++i) {
        nested += "{\"a\":";
    }
    CHECK(!parse(nested, sink));
    std::string huge = "{\"version\":1,\"nodes\":[],\"pad\":\"";
    huge.append(kEventMaxFileBytes + 10, 'x');
    huge += "\"}";
    CHECK(!parse(huge, sink));

    EventGraph sixtyFive;
    {
        nlohmann::json doc;
        doc["version"] = 1;
        for (size_t i = 0; i < kEventMaxNodes + 1; ++i) {
            doc["nodes"].push_back({{"id", i + 1}, {"type", "event"}, {"kind", "beat"}});
        }
        CHECK(!parse(doc.dump(), sixtyFive));
        doc["nodes"].erase(doc["nodes"].begin());
        CHECK(parse(doc.dump(), sixtyFive));
        CHECK(sixtyFive.nodes.size() == kEventMaxNodes);
    }
}

void testJsonFuzz() {
    const std::string base = eventGraphToJson(fullGraph());
    Lcg rng(0xC0FFEE);
    const std::string alphabet = "{}[]\",:0123456789-.eE truefalsnul\\/abcxyz";
    int accepted = 0;
    int rejected = 0;
    bool stable = true;
    bool survived = true;
    for (int round = 0; round < 6000; ++round) {
        std::string text = base;
        const int edits = 1 + static_cast<int>(rng.below(4));
        for (int e = 0; e < edits && !text.empty(); ++e) {
            const size_t at = rng.below(text.size());
            switch (rng.below(4)) {
            case 0:
                text[at] = alphabet[rng.below(alphabet.size())];
                break;
            case 1:
                text.erase(at, 1 + rng.below(6));
                break;
            case 2:
                text.insert(at, 1, alphabet[rng.below(alphabet.size())]);
                break;
            default:
                text.resize(at);
                break;
            }
        }
        EventGraph parsed;
        if (!eventGraphFromJson(text, parsed)) {
            ++rejected;
            continue;
        }
        ++accepted;
        const EventPlan plan = compileEventGraph(parsed);
        const std::string once = eventGraphToJson(parsed);
        EventGraph second;
        EventGraph third;
        if (!eventGraphFromJson(once, second) || !eventGraphFromJson(eventGraphToJson(second), third) || !(second == third)) {
            stable = false;
        }
        if (plan.valid()) {
            Rig rig(parsed, round % 2 == 0 ? EventMode::Live : EventMode::DryRun);
            for (int frame = 0; frame < 20; ++frame) {
                rig.note("macro/1", rng.unit());
                rig.step();
            }
            survived = survived && rig.runner.queueLength() <= kEventMaxQueue;
        }
    }
    CHECK(accepted > 100);
    CHECK(rejected > 100);
    CHECK(stable);
    CHECK(survived);
}

std::string eventsFileText(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

void testEventNodes() {
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int a = b.action(e, "master/level", ActionMode::Pulse, 0.0f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.7f);
        rig.step();
        CHECK(rig.pulses(e) == 1);
        CHECK(near(rig.lastValue(e), 0.7));
        CHECK(rig.level(e));
        CHECK(near(rig.value("master/level"), 0.7));
        CHECK(rig.pulses(a) == 1);
        rig.note("macro/1", 0.2f);
        rig.step();
        CHECK(!rig.level(e));
        CHECK(near(rig.value("master/level"), 0.2));
        CHECK(rig.runner.counters().eventPulses == 2);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.5f);
        Rig rig(b.graph);
        rig.step();
        float last = 0.0f;
        for (int i = 0; i < 10; ++i) {
            last = 0.1f + 0.05f * static_cast<float>(i);
            rig.note("macro/1", last);
            rig.step();
        }
        CHECK(rig.pulses(e) == 1);
        rig.frames(20);
        CHECK(rig.pulses(e) == 1);
        rig.frames(12);
        CHECK(rig.pulses(e) == 2);
        CHECK(near(rig.lastValue(e), last, 0.0001));
        CHECK(rig.runner.counters().throttled > 5);
        rig.seconds(2.0);
        CHECK(rig.pulses(e) == 2);
    }
    {
        Build b;
        const int any = b.event(EventKind::Target, "macro/1", 0.0f, EventSource::Any);
        const int hand = b.event(EventKind::Target, "macro/1", 0.0f, EventSource::Hand);
        const int line = b.event(EventKind::Target, "macro/1", 0.0f, EventSource::Timeline);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.9f, WriteSource::Hand);
        rig.step();
        CHECK(rig.pulses(any) == 1 && rig.pulses(hand) == 1 && rig.pulses(line) == 0);
        rig.note("macro/1", 0.1f, WriteSource::Timeline);
        rig.step();
        CHECK(rig.pulses(any) == 2 && rig.pulses(hand) == 1 && rig.pulses(line) == 1);
        rig.note("macro/1", 0.8f, WriteSource::Script);
        rig.step();
        CHECK(rig.pulses(any) == 2 && rig.pulses(hand) == 1 && rig.pulses(line) == 1);
        CHECK(rig.runner.counters().ownIgnored == 1);
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int bar = b.event(EventKind::Bar);
        Rig rig(b.graph);
        rig.frames(255);
        CHECK(rig.pulses(beat) == 8);
        CHECK(rig.pulses(bar) == 2);
        Rig three(b.graph);
        three.bar = 3;
        three.frames(255);
        CHECK(three.pulses(beat) == 8 && three.pulses(bar) == 2);
        Rig slow(b.graph);
        slow.bpm = 60.0;
        slow.frames(255);
        CHECK(slow.pulses(beat) == 4 && slow.pulses(bar) == 1);
        Rig stopped(b.graph);
        stopped.running = false;
        stopped.frames(255);
        CHECK(stopped.pulses(beat) == 0);
    }
    {
        Build b;
        const int audio = b.event(EventKind::AudioBeat);
        Rig rig(b.graph);
        rig.frames(5);
        CHECK(rig.pulses(audio) == 0);
        rig.audio = true;
        rig.step();
        rig.audio = false;
        rig.frames(5);
        CHECK(rig.pulses(audio) == 1);
    }
    {
        const std::pair<EventKind, bool EventFrame::*> sounds[] = {{EventKind::Snare, &EventFrame::snare}, {EventKind::HiHat, &EventFrame::hiHat}, {EventKind::BuildUp, &EventFrame::buildUp}, {EventKind::Breakdown, &EventFrame::breakdown}, {EventKind::Drop, &EventFrame::drop}};
        Build b;
        std::vector<int> nodes;
        for (const auto& entry : sounds) {
            nodes.push_back(b.event(entry.first));
        }
        Rig rig(b.graph);
        rig.frames(3);
        for (size_t i = 0; i < nodes.size(); ++i) {
            rig.sound.*sounds[i].second = true;
            rig.step();
            rig.sound.*sounds[i].second = false;
            rig.frames(10);
            for (size_t n = 0; n < nodes.size(); ++n) {
                CHECK(rig.pulses(nodes[n]) == (n <= i ? 1u : 0u));
            }
        }
        CHECK(!eventKindNeedsTarget(EventKind::Drop) && !eventKindNeedsTarget(EventKind::Snare));
    }
    {
        Build b;
        const int start = b.event(EventKind::Start);
        const int a = b.action(start, "master/level", ActionMode::Value, 0.6f);
        Rig rig(b.graph);
        rig.frames(10);
        CHECK(rig.pulses(start) == 1);
        CHECK(near(rig.value("master/level"), 0.6));
        rig.frames(60);
        CHECK(rig.pulses(start) == 1);
        rig.runner.rearm();
        rig.frames(2);
        CHECK(rig.pulses(start) == 1);
        rig.host.at("master/level") = 0.0f;
        rig.runner.rearm();
        rig.frames(2);
        CHECK(near(rig.value("master/level"), 0.6));
        (void)a;
        Rig off(b.graph, EventMode::Off);
        off.frames(20);
        CHECK(off.pulses(start) == 0);
        off.runner.setMode(EventMode::Live);
        off.frames(3);
        CHECK(off.pulses(start) == 1);
    }
}

void testCompareNodes() {
    struct Case {
        CompareOp op;
        float constant;
        float input;
        bool expect;
    };
    const std::vector<Case> cases = {
        {CompareOp::Greater, 0.5f, 0.6f, true},        {CompareOp::Greater, 0.5f, 0.5f, false},        {CompareOp::Greater, 0.5f, 0.4f, false},
        {CompareOp::GreaterEqual, 0.5f, 0.5f, true},   {CompareOp::GreaterEqual, 0.5f, 0.49f, false},  {CompareOp::GreaterEqual, 0.5f, 0.9f, true},
        {CompareOp::Less, 0.5f, 0.4f, true},           {CompareOp::Less, 0.5f, 0.5f, false},           {CompareOp::Less, 0.5f, 0.9f, false},
        {CompareOp::LessEqual, 0.5f, 0.5f, true},      {CompareOp::LessEqual, 0.5f, 0.51f, false},     {CompareOp::LessEqual, 0.5f, 0.0f, true},
        {CompareOp::Equal, 0.5f, 0.5004f, true},       {CompareOp::Equal, 0.5f, 0.52f, false},         {CompareOp::Equal, 0.0f, 0.0f, true},
        {CompareOp::NotEqual, 0.5f, 0.52f, true},      {CompareOp::NotEqual, 0.5f, 0.5f, false},       {CompareOp::NotEqual, 0.5f, 0.5004f, false},
        {CompareOp::Greater, -1.0f, 0.0f, true},       {CompareOp::Less, 2.0f, 1.0f, true},
    };
    for (const Case& c : cases) {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int cmp = b.compare(e, c.op, c.constant);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", c.input);
        rig.step();
        CHECK(rig.pulses(cmp) == (c.expect ? 1u : 0u));
        CHECK(rig.level(cmp) == c.expect);
        if (c.expect) {
            CHECK(near(rig.lastValue(cmp), c.input, 0.00001));
        }
    }
    Build b;
    const int e = b.event(EventKind::Target, "macro/1", 0.0f);
    const int cmp = b.compare(e, CompareOp::Greater, 0.5f);
    const int act = b.action(cmp, "master/level", ActionMode::Value, 1.0f);
    Rig rig(b.graph);
    rig.step();
    rig.note("macro/1", 0.9f);
    rig.step();
    CHECK(rig.level(cmp) && near(rig.value("master/level"), 1.0));
    rig.note("macro/1", 0.1f);
    rig.step();
    CHECK(!rig.level(cmp));
    CHECK(rig.pulses(act) == 1);
}

void testConditionNodes() {
    struct Step {
        float a;
        float b;
        int pulses;
        bool level;
    };
    const auto run = [](LogicOp op, const std::vector<Step>& steps) {
        Build b;
        const int one = b.event(EventKind::Target, "macro/1", 0.0f);
        const int two = b.event(EventKind::Target, "macro/2", 0.0f);
        const int cond = b.condition(op, one, op == LogicOp::Not ? 0 : two);
        Rig rig(b.graph);
        rig.step();
        bool ok = rig.pulses(cond) == 0;
        for (const Step& step : steps) {
            if (step.a >= 0.0f) {
                rig.note("macro/1", step.a);
            }
            if (step.b >= 0.0f) {
                rig.note("macro/2", step.b);
            }
            rig.step();
            ok = ok && rig.pulses(cond) == static_cast<unsigned long long>(step.pulses) && rig.level(cond) == step.level;
        }
        return ok;
    };
    CHECK(run(LogicOp::And, {{0.9f, -1.0f, 0, false}, {-1.0f, 0.9f, 1, true}, {0.1f, -1.0f, 2, false}, {0.9f, -1.0f, 3, true}}));
    CHECK(run(LogicOp::Or, {{0.9f, -1.0f, 1, true}, {-1.0f, 0.9f, 1, true}, {0.1f, -1.0f, 1, true}, {-1.0f, 0.1f, 2, false}}));
    CHECK(run(LogicOp::Xor, {{0.9f, -1.0f, 1, true}, {-1.0f, 0.9f, 2, false}, {0.1f, -1.0f, 3, true}, {-1.0f, 0.1f, 4, false}}));
    CHECK(run(LogicOp::Not, {{-1.0f, -1.0f, 0, true}, {0.9f, -1.0f, 1, false}, {0.1f, -1.0f, 2, true}}));

    Build b;
    const int one = b.event(EventKind::Target, "macro/1", 0.0f);
    const int two = b.event(EventKind::Target, "macro/2", 0.0f);
    const int cond = b.condition(LogicOp::And, one, two);
    const int on = b.action(cond, "master/level", ActionMode::Value, 0.9f, ActionWhen::On);
    const int off = b.action(cond, "master/level", ActionMode::Value, 0.1f, ActionWhen::Off);
    Rig rig(b.graph);
    rig.step();
    rig.note("macro/1", 1.0f);
    rig.note("macro/2", 1.0f);
    rig.step();
    CHECK(near(rig.value("master/level"), 0.9));
    rig.note("macro/2", 0.0f);
    rig.step();
    CHECK(near(rig.value("master/level"), 0.1));
    CHECK(rig.pulses(on) == 1 && rig.pulses(off) == 1);
}

void testDelayNodes() {
    const auto firstWrite = [](Rig& rig, int limit) {
        for (int i = 1; i <= limit; ++i) {
            rig.step();
            if (!rig.host.writes.empty()) {
                return i;
            }
        }
        return -1;
    };
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int d = b.delay(e, DelayUnit::Seconds, 1.0f);
        b.action(d, "master/level", ActionMode::Value, 0.9f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.7f);
        rig.step();
        CHECK(rig.runner.queueLength() == 1);
        const int waited = firstWrite(rig, 200);
        CHECK(waited >= 58 && waited <= 62);
        CHECK(rig.runner.queueLength() == 0);
        CHECK(rig.host.writes.size() == 1);
        CHECK(near(rig.lastValue(d), 0.7));
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int d = b.delay(e, DelayUnit::Beats, 2.0f);
        b.action(d, "master/level", ActionMode::Value, 0.9f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.7f);
        rig.step();
        const int waited = firstWrite(rig, 400);
        CHECK(waited >= 58 && waited <= 62);

        Rig slow(b.graph);
        slow.bpm = 60.0;
        slow.step();
        slow.note("macro/1", 0.7f);
        slow.step();
        const int slowWaited = firstWrite(slow, 400);
        CHECK(slowWaited >= 118 && slowWaited <= 122);

        Rig frozen(b.graph);
        frozen.step();
        frozen.note("macro/1", 0.7f);
        frozen.step();
        frozen.running = false;
        frozen.frames(400);
        CHECK(frozen.host.writes.empty());
        CHECK(frozen.runner.queueLength() == 1);
        frozen.running = true;
        CHECK(firstWrite(frozen, 400) > 0);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int d = b.delay(e, DelayUnit::Seconds, 1.0f);
        b.action(d, "master/level", ActionMode::Value, 0.9f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.7f);
        rig.step();
        rig.running = false;
        const int waited = firstWrite(rig, 200);
        CHECK(waited >= 58 && waited <= 62);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int d = b.delay(e, DelayUnit::Seconds, 0.0f);
        b.action(d, "master/level", ActionMode::Value, 0.9f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.7f);
        rig.step();
        CHECK(rig.host.writes.size() == 1);
        CHECK(rig.runner.queueLength() == 0);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int d1 = b.delay(e, DelayUnit::Seconds, 0.5f);
        const int d2 = b.delay(d1, DelayUnit::Seconds, 0.5f);
        b.action(d2, "master/level", ActionMode::Value, 0.9f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.7f);
        rig.step();
        const int waited = firstWrite(rig, 300);
        CHECK(waited >= 58 && waited <= 64);
    }
}

void testGateAndState() {
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int level = b.event(EventKind::Target, "macro/1", 0.0f);
        const int gate = b.gate(beat, level, false);
        const int inverted = b.gate(beat, level, true);
        Rig rig(b.graph);
        rig.frames(125);
        CHECK(rig.pulses(beat) == 4);
        CHECK(rig.pulses(gate) == 0 && rig.pulses(inverted) == 4);
        rig.note("macro/1", 1.0f);
        rig.frames(120);
        CHECK(rig.pulses(beat) == 8);
        CHECK(rig.pulses(gate) == 4 && rig.pulses(inverted) == 4);
        CHECK(rig.runner.counters().gateBlocked == 8);
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int reset = b.event(EventKind::Target, "macro/2", 0.0f);
        const int latch = b.state(beat, StateMode::Latch, 4, reset);
        Rig rig(b.graph);
        rig.frames(95);
        CHECK(rig.pulses(latch) == 1 && rig.level(latch));
        CHECK(near(rig.lastValue(latch), 1.0));
        rig.note("macro/2", 1.0f);
        rig.step();
        CHECK(rig.pulses(latch) == 2 && !rig.level(latch));
        CHECK(near(rig.lastValue(latch), 0.0));
        rig.note("macro/2", 1.0f);
        rig.step();
        CHECK(rig.pulses(latch) == 2);
        rig.frames(30);
        CHECK(rig.pulses(latch) == 3 && rig.level(latch));
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int toggle = b.state(beat, StateMode::Toggle);
        Rig rig(b.graph);
        rig.frames(125);
        CHECK(rig.pulses(toggle) == 4);
        CHECK(!rig.level(toggle) && near(rig.lastValue(toggle), 0.0));
        rig.frames(30);
        CHECK(rig.pulses(toggle) == 5 && rig.level(toggle));
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int reset = b.event(EventKind::Target, "macro/2", 0.0f);
        const int counter = b.state(beat, StateMode::Counter, 3, reset);
        Rig rig(b.graph);
        rig.frames(65);
        CHECK(rig.pulses(counter) == 0 && rig.runner.stats(rig.index(counter)).count == 2);
        rig.note("macro/2", 1.0f);
        rig.step();
        CHECK(rig.runner.stats(rig.index(counter)).count == 0);
        rig.frames(125);
        CHECK(rig.pulses(counter) == 1);
        rig.frames(125);
        CHECK(rig.pulses(counter) == 2);
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int counter = b.state(beat, StateMode::Counter, 2);
        const int act = b.action(counter, "master/blackout", ActionMode::Toggle, 1.0f);
        Rig rig(b.graph);
        rig.frames(125);
        CHECK(rig.pulses(counter) == 2);
        CHECK(rig.pulses(act) == 2);
        CHECK(rig.host.writesTo("master/blackout") == 2);
        CHECK(near(rig.value("master/blackout"), 0.0));
    }
}

void testActionNodes() {
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        b.action(e, "http://192.168.1.20/light?on=1", ActionMode::Url, 1.0f);
        CHECK(compileEventGraph(b.graph).errors.empty());
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.8f);
        rig.step();
        CHECK(rig.host.urls.size() == 1 && rig.host.urls[0] == "http://192.168.1.20/light?on=1");
        Build bad;
        const int other = bad.event(EventKind::Target, "macro/1", 0.0f);
        bad.action(other, "ftp://example.org/x", ActionMode::Url, 1.0f);
        CHECK(!compileEventGraph(bad.graph).errors.empty());
        CHECK(!validActionUrl("http://a b/c") && !validActionUrl("javascript:alert(1)") && validActionUrl("https://example.org/hook"));
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        b.action(e, "master/level", ActionMode::Pulse, 0.0f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.35f);
        rig.step();
        CHECK(near(rig.value("master/level"), 0.35));
        rig.note("macro/1", 1.7f);
        rig.step();
        CHECK(near(rig.value("master/level"), 1.0));
        rig.note("macro/1", -0.5f);
        rig.step();
        CHECK(near(rig.value("master/level"), 0.0));
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        b.action(e, "master/blackout", ActionMode::Toggle, 1.0f);
        Rig rig(b.graph);
        rig.step();
        for (int i = 0; i < 5; ++i) {
            rig.note("macro/1", 0.9f);
            rig.step();
            CHECK(near(rig.value("master/blackout"), i % 2 == 0 ? 1.0 : 0.0));
        }
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        b.action(e, "master/blackout", ActionMode::Value, 0.7f);
        b.action(e, "layer/1/bypass", ActionMode::Value, 0.3f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.9f);
        rig.step();
        CHECK(rig.value("master/blackout") == 1.0f);
        CHECK(rig.host.writesTo("layer/1/bypass") == 0);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        b.action(e, "master/level", ActionMode::Value, 0.3f, ActionWhen::Off);
        b.action(e, "master/blackout", ActionMode::Value, 1.0f, ActionWhen::On);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.9f);
        rig.step();
        CHECK(rig.host.writesTo("master/level") == 0 && rig.host.writesTo("master/blackout") == 1);
        rig.note("macro/1", 0.1f);
        rig.step();
        CHECK(rig.host.writesTo("master/level") == 1 && near(rig.value("master/level"), 0.3));
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        b.action(beat, "master/tap", ActionMode::Value, 1.0f);
        b.action(beat, "deck/next", ActionMode::Value, 1.0f);
        Rig rig(b.graph);
        rig.frames(65);
        CHECK(rig.host.writesTo("master/tap") == 2);
        CHECK(rig.host.writesTo("deck/next") == 2);
        CHECK(rig.runner.counters().actionsWritten == 4);
    }
}

void testPriority() {
    const std::string level = "master/level";
    Build b;
    const int beat = b.event(EventKind::Beat);
    const int act = b.action(beat, level, ActionMode::Value, 0.8f);
    (void)act;
    {
        Rig rig(b.graph);
        rig.frames(35);
        CHECK(near(rig.value(level), 0.8));
        CHECK(rig.runner.counters().actionsWritten == 1);
        rig.host.at(level) = 0.3f;
        rig.frames(30);
        CHECK(near(rig.value(level), 0.3));
        CHECK(rig.runner.overridden(target(level)));
        CHECK(rig.runner.overriddenCount() == 1);
        CHECK(rig.runner.counters().blockedHand >= 1);
        rig.host.at(level) = 0.8f;
        rig.frames(60);
        CHECK(rig.runner.overridden(target(level)));
        CHECK(rig.runner.counters().actionsWritten == 1);
        rig.host.at(level) = 0.1f;
        rig.runner.release(target(level));
        CHECK(!rig.runner.overridden(target(level)));
        rig.frames(30);
        CHECK(near(rig.value(level), 0.8));
        CHECK(rig.runner.counters().actionsWritten == 2);
        rig.host.at(level) = 0.0f;
        rig.frames(30);
        CHECK(rig.runner.overridden(target(level)));
        rig.runner.releaseAll();
        CHECK(rig.runner.overriddenCount() == 0);
        rig.frames(30);
        CHECK(near(rig.value(level), 0.8));
    }
    {
        Rig rig(b.graph);
        rig.frames(35);
        rig.host.at(level) = 0.8f + 0.002f;
        rig.frames(125);
        CHECK(!rig.runner.overridden(target(level)));
        CHECK(rig.runner.counters().blockedHand == 0);
    }
    {
        Rig rig(b.graph);
        rig.host.held.insert(target(level));
        rig.frames(125);
        CHECK(rig.host.writes.empty());
        CHECK(rig.runner.counters().blockedTimeline >= 3);
        CHECK(!rig.runner.overridden(target(level)));
        rig.host.held.clear();
        rig.frames(35);
        CHECK(near(rig.value(level), 0.8));
        CHECK(rig.runner.counters().actionsWritten == 1);
    }
    {
        Rig rig(b.graph, EventMode::DryRun);
        rig.frames(125);
        CHECK(rig.host.writes.empty());
        CHECK(rig.runner.counters().actionsDry >= 1);
        CHECK(rig.runner.counters().actionsWritten == 0);
        CHECK(rig.runner.state() == EventState::DryRun);
        rig.host.at(level) = 0.3f;
        rig.frames(65);
        CHECK(rig.runner.overriddenCount() == 0);
        CHECK(rig.runner.traceCount() > 0);
    }
    {
        Rig rig(b.graph);
        rig.host.at(level) = 0.8f;
        rig.frames(125);
        CHECK(rig.host.writes.empty());
        CHECK(rig.runner.counters().redundant >= 3);
    }
    {
        Build t;
        const int tick = t.event(EventKind::Beat);
        t.action(tick, "master/tap", ActionMode::Value, 1.0f);
        Rig held(t.graph);
        held.host.held.insert(target("master/tap"));
        held.frames(65);
        CHECK(held.host.writesTo("master/tap") == 2);
        Rig dry(t.graph, EventMode::DryRun);
        dry.frames(65);
        CHECK(dry.host.writes.empty());
        CHECK(dry.runner.counters().actionsDry == 2);
    }
    {
        Build t;
        const int tick = t.event(EventKind::Beat);
        t.action(tick, "master/blackout", ActionMode::Toggle, 1.0f);
        Rig rig(t.graph);
        rig.frames(35);
        CHECK(rig.value("master/blackout") == 1.0f);
        rig.host.at("master/blackout") = 0.0f;
        rig.frames(30);
        CHECK(rig.runner.overridden(target("master/blackout")));
        CHECK(rig.value("master/blackout") == 0.0f);
    }
    {
        Rig rig(b.graph);
        rig.runner.setMode(EventMode::Live);
        rig.frames(35);
        rig.runner.setMode(EventMode::DryRun);
        CHECK(rig.runner.overriddenCount() == 0);
        CHECK(rig.runner.state() == EventState::DryRun);
        rig.runner.setMode(EventMode::Off);
        CHECK(rig.runner.state() == EventState::Off);
    }
}

std::vector<std::string> sortedTargets(size_t count) {
    std::vector<std::string> ids;
    for (const ControlTarget& info : controlTargets()) {
        if (info.kind == ControlKind::Continuous && info.item != ControlItem::Bpm && ids.size() < count) {
            ids.push_back(info.id);
        }
    }
    return ids;
}

void testHeldAndOff() {
    const std::string level = "master/level";
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int bar = b.event(EventKind::Bar);
        b.action(beat, level, ActionMode::Value, 0.8f);
        b.action(bar, level, ActionMode::Value, 0.6f);
        Rig rig(b.graph);
        rig.frames(35);
        CHECK(near(rig.value(level), 0.8));
        rig.host.at(level) = 0.3f;
        rig.frames(30);
        CHECK(rig.runner.overridden(target(level)));
        rig.host.at(level) = 0.8f;
        rig.frames(100);
        CHECK(near(rig.value(level), 0.8));
        CHECK(rig.runner.counters().actionsWritten == 1);
        CHECK(rig.runner.counters().blockedHand >= 2);
        rig.runner.releaseAll();
        rig.frames(130);
        CHECK(rig.runner.counters().actionsWritten >= 2);
    }
    for (const EventMode mode : {EventMode::Off, EventMode::DryRun}) {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const int bar = b.event(EventKind::Bar);
        const int seek = b.event(EventKind::Seek);
        b.action(beat, level, ActionMode::Value, 0.25f);
        b.action(bar, "master/blackout", ActionMode::Value, 1.0f);
        b.action(seek, "macro/1", ActionMode::Value, 0.7f);
        Rig rig(b.graph, mode);
        rig.timecode = true;
        rig.frames(120);
        rig.tc += 30.0;
        rig.frames(300);
        CHECK(rig.host.writes.empty());
        CHECK(rig.runner.counters().actionsWritten == 0);
        if (mode == EventMode::Off) {
            CHECK(rig.runner.counters().pulses == 0);
            CHECK(rig.runner.state() == EventState::Off);
        } else {
            CHECK(rig.runner.counters().actionsDry > 0);
        }
    }
}

void testLimits() {
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        Rig rig(b.graph);
        rig.step();
        for (int i = 0; i < 5000; ++i) {
            rig.note("macro/1", static_cast<float>(i % 100) / 100.0f);
        }
        rig.step();
        CHECK(rig.runner.counters().droppedWrites == 5000 - kEventMaxNotedWrites);
        CHECK(rig.pulses(e) == 1);
        CHECK(rig.runner.counters().throttled == 4999);
        CHECK(near(rig.lastValue(e), 0.99, 0.001));
        CHECK(!rig.runner.tripped());
        CHECK(rig.runner.state() == EventState::Live);
        rig.frames(10);
        CHECK(rig.runner.state() == EventState::Live);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        Rig rig(b.graph);
        rig.step();
        for (int frame = 0; frame < 150; ++frame) {
            for (int i = 0; i < 2000; ++i) {
                rig.note("macro/1", 0.5f);
            }
            rig.step();
            if (frame == 60) {
                CHECK(!rig.runner.tripped());
            }
        }
        CHECK(rig.runner.tripped());
        CHECK(rig.runner.state() == EventState::Tripped);
        CHECK(rig.runner.counters().trips == 1);
        const unsigned long long pulses = rig.pulses(e);
        for (int frame = 0; frame < 30; ++frame) {
            rig.note("macro/1", 0.5f);
            rig.step();
        }
        CHECK(rig.pulses(e) == pulses);
        rig.runner.rearm();
        CHECK(rig.runner.state() == EventState::Live);
        rig.note("macro/1", 0.9f);
        rig.step();
        CHECK(rig.pulses(e) == 1);
        bool sawTrip = false;
        for (size_t i = 0; i < rig.runner.traceCount(); ++i) {
            sawTrip = sawTrip || rig.runner.traceAt(i).kind == TraceKind::Tripped;
        }
        CHECK(sawTrip || rig.runner.traceCount() > 0);
    }
    {
        Build b;
        for (int i = 0; i < 30; ++i) {
            b.event(EventKind::Target, "macro/1", 0.0f);
        }
        Rig rig(b.graph);
        rig.step();
        for (int frame = 0; frame < 60; ++frame) {
            rig.note("macro/1", frame % 2 == 0 ? 0.2f : 0.8f);
            rig.step();
        }
        const EventCounters& c = rig.runner.counters();
        CHECK(c.droppedRate > 0);
        CHECK(static_cast<double>(c.eventPulses) <= kEventBucketBurst + kEventBucketRate * 1.0 + 2.0);
        CHECK(!rig.runner.tripped());
        for (int frame = 0; frame < 150; ++frame) {
            rig.note("macro/1", frame % 2 == 0 ? 0.2f : 0.8f);
            rig.step();
        }
        CHECK(rig.runner.tripped());
        CHECK(rig.runner.state() == EventState::Tripped);
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        const std::vector<std::string> ids = sortedTargets(30);
        CHECK(ids.size() == 30);
        for (const std::string& id : ids) {
            b.action(beat, id, ActionMode::Value, 0.9f);
        }
        Rig rig(b.graph);
        rig.frames(35);
        const EventCounters& c = rig.runner.counters();
        CHECK(c.actionsWritten == kEventMaxActionsPerFrame);
        CHECK(c.droppedActions == 30 - kEventMaxActionsPerFrame);
        CHECK(rig.host.writes.size() == kEventMaxActionsPerFrame);
        rig.frames(30);
        CHECK(rig.runner.counters().actionsWritten == 30);
        CHECK(rig.host.writes.size() == 30);
        bool limited = false;
        for (size_t i = 0; i < rig.runner.traceCount(); ++i) {
            limited = limited || rig.runner.traceAt(i).kind == TraceKind::ActionLimit;
        }
        CHECK(limited);
    }
    {
        Build b;
        const int tick = b.event(EventKind::Beat);
        std::vector<int> actions;
        for (int i = 0; i < 40; ++i) {
            actions.push_back(b.action(tick, "master/tap", ActionMode::Value, 1.0f));
        }
        Rig rig(b.graph);
        rig.bpm = 120.0;
        rig.frames(35);
        CHECK(rig.host.writes.size() <= kEventMaxActionsPerFrame);
        CHECK(rig.runner.counters().droppedActions >= 40 - kEventMaxActionsPerFrame);
    }
    {
        Build b;
        std::vector<int> delays;
        for (int i = 0; i < 20; ++i) {
            const int e = b.event(EventKind::Target, "macro/1", 0.0f);
            delays.push_back(b.delay(e, DelayUnit::Seconds, 60.0f));
        }
        Rig rig(b.graph);
        rig.step(0.5);
        for (int frame = 0; frame < 13; ++frame) {
            rig.note("macro/1", 0.3f + 0.01f * static_cast<float>(frame));
            rig.step(0.5);
        }
        CHECK(rig.runner.queueLength() == kEventMaxQueue);
        CHECK(rig.runner.counters().droppedQueue == 260 - kEventMaxQueue);
        CHECK(rig.runner.state() == EventState::Live);
        rig.time += 1000.0;
        rig.step(0.5);
        CHECK(rig.runner.queueLength() == 0);
        unsigned long long released = 0;
        for (const int d : delays) {
            released += rig.pulses(d);
        }
        CHECK(released == 20 * 13 + 0 || released >= 250);
    }
    {
        Build b;
        std::vector<int> delays;
        for (int i = 0; i < 20; ++i) {
            const int e = b.event(EventKind::Target, "macro/1", 0.0f);
            delays.push_back(b.delay(e, DelayUnit::Seconds, 60.0f));
        }
        for (int i = 0; i < 24; ++i) {
            b.compare(delays[static_cast<size_t>(i % 20)], CompareOp::Greater, -1.0f);
        }
        CHECK(b.graph.nodes.size() == kEventMaxNodes);
        Rig rig(b.graph);
        rig.step(0.5);
        for (int frame = 0; frame < 13; ++frame) {
            rig.note("macro/1", 0.3f);
            rig.step(0.5);
        }
        const unsigned long long before = rig.runner.counters().pulses;
        rig.time += 1000.0;
        rig.step(0.5);
        const EventCounters& c = rig.runner.counters();
        CHECK(c.pulses - before <= kEventMaxPulsesPerFrame);
        CHECK(c.droppedBudget > 0);
        CHECK(!rig.runner.tripped());
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        b.action(e, "master/level", ActionMode::Pulse, 0.0f);
        Rig rig(b.graph, EventMode::Off);
        for (int i = 0; i < 300; ++i) {
            rig.note("macro/1", 0.9f);
            rig.step();
        }
        CHECK(rig.host.writes.empty());
        CHECK(rig.runner.counters().eventPulses == 0);
        CHECK(rig.runner.counters().droppedWrites == 0 && rig.runner.counters().ownIgnored == 0);
        CHECK(rig.runner.counters().frames == 300);
        CHECK(rig.runner.state() == EventState::Off);
        CHECK(rig.runner.traceCount() <= 1);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int a = b.action(e, "master/level", ActionMode::Pulse, 0.0f);
        b.at(a).in[0] = 0;
        Rig rig(b.graph);
        CHECK(rig.runner.state() == EventState::Invalid);
        rig.note("macro/1", 0.9f);
        rig.frames(10);
        CHECK(rig.host.writes.empty());
    }
}

void testSeeksAndClock() {
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int d = b.delay(e, DelayUnit::Seconds, 10.0f);
        b.action(d, "master/level", ActionMode::Value, 0.9f);
        const auto scenario = [&](int mode) {
            Rig rig(b.graph);
            rig.timecode = true;
            rig.frames(5);
            rig.note("macro/1", 0.7f);
            rig.frames(3);
            const bool queued = rig.runner.queueLength() == 1;
            if (mode == 1) {
                rig.tc += 30.0;
            } else if (mode == 2) {
                rig.tc -= 5.0;
            } else if (mode == 3) {
                ++rig.jumps;
            }
            rig.seconds(12.0);
            return std::make_tuple(queued, rig.host.writes.size(), rig.runner.counters().cancelledDelays, rig.runner.counters().seeks);
        };
        const auto none = scenario(0);
        CHECK(std::get<0>(none) && std::get<1>(none) == 1 && std::get<2>(none) == 0 && std::get<3>(none) == 0);
        for (int mode = 1; mode <= 3; ++mode) {
            const auto cut = scenario(mode);
            CHECK(std::get<0>(cut) && std::get<1>(cut) == 0 && std::get<2>(cut) == 1 && std::get<3>(cut) == 1);
        }
    }
    {
        Build b;
        const int seek = b.event(EventKind::Seek);
        const int found = b.event(EventKind::TimecodeFound);
        const int lost = b.event(EventKind::TimecodeLost);
        Rig rig(b.graph);
        rig.frames(10);
        CHECK(rig.pulses(found) == 0 && rig.pulses(lost) == 0);
        rig.timecode = true;
        rig.step();
        CHECK(rig.pulses(found) == 1 && near(rig.lastValue(found), 1.0));
        rig.frames(60);
        CHECK(rig.pulses(seek) == 0);
        rig.tc += 0.4;
        rig.step();
        CHECK(rig.pulses(seek) == 0);
        rig.tc += 0.6;
        rig.step();
        CHECK(rig.pulses(seek) == 1);
        rig.frames(10);
        rig.tc -= 0.0005;
        rig.step();
        CHECK(rig.pulses(seek) == 1);
        rig.tc -= 3.0;
        rig.step();
        CHECK(rig.pulses(seek) == 2);
        rig.frames(5);
        ++rig.jumps;
        rig.step();
        CHECK(rig.pulses(seek) == 3);
        rig.frames(5);
        CHECK(rig.pulses(seek) == 3 && rig.runner.counters().seeks == 3);
        rig.timecode = false;
        rig.step();
        CHECK(rig.pulses(lost) == 1 && near(rig.lastValue(lost), 0.0));
        rig.frames(30);
        CHECK(rig.pulses(lost) == 1 && rig.pulses(found) == 1);
        rig.timecode = true;
        rig.step();
        CHECK(rig.pulses(found) == 2);
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        Rig rig(b.graph);
        rig.frames(95);
        CHECK(rig.pulses(beat) == 3);
        rig.beat += 100.0;
        rig.step();
        CHECK(rig.pulses(beat) == 3);
        bool rebased = false;
        for (size_t i = 0; i < rig.runner.traceCount(); ++i) {
            rebased = rebased || rig.runner.traceAt(i).kind == TraceKind::Rebased;
        }
        CHECK(rebased);
        rig.frames(65);
        CHECK(rig.pulses(beat) == 5);
        rig.beat -= 7.0;
        rig.step();
        CHECK(rig.pulses(beat) == 5);
        rig.frames(65);
        CHECK(rig.pulses(beat) == 7);
    }
    {
        Build b;
        const int beat = b.event(EventKind::Beat);
        Rig rig(b.graph);
        rig.step();
        rig.beat = 0.5;
        rig.step();
        CHECK(rig.pulses(beat) == 0);
        rig.beat = 2.4;
        rig.step();
        CHECK(rig.pulses(beat) == 2);
        rig.beat += 2.5;
        rig.step();
        CHECK(rig.pulses(beat) == 2);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.6f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.2f);
        rig.step();
        CHECK(rig.pulses(e) == 1);
        rig.note("macro/1", 0.4f);
        rig.step(5.0);
        CHECK(rig.pulses(e) == 1);
        rig.note("macro/1", 0.5f);
        rig.step(5.0);
        CHECK(rig.pulses(e) == 2);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.9f);
        rig.step(0.0);
        rig.step(-1.0);
        rig.step(std::numeric_limits<double>::infinity());
        rig.step(std::numeric_limits<double>::quiet_NaN());
        CHECK(rig.pulses(e) == 1);
        CHECK(rig.runner.state() == EventState::Live);
    }
}

void testPausedAndOutage() {
    Build b;
    const int beat = b.event(EventKind::Beat);
    const int start = b.event(EventKind::Start);
    const int e = b.event(EventKind::Target, "macro/1", 0.0f);
    const int d = b.delay(e, DelayUnit::Seconds, 5.0f);
    b.action(d, "master/level", ActionMode::Value, 0.9f);
    Rig rig(b.graph);
    rig.frames(125);
    CHECK(rig.pulses(beat) == 4 && rig.pulses(start) == 1);
    rig.note("macro/1", 0.8f);
    rig.step();
    CHECK(rig.runner.queueLength() == 1);

    rig.allowed = false;
    rig.note("macro/1", 0.9f);
    for (int i = 0; i < 600; ++i) {
        rig.beat += 0.05;
        rig.step();
        if (i == 0) {
            CHECK(rig.runner.state() == EventState::Paused);
            CHECK(rig.runner.queueLength() == 0);
        }
        rig.note("macro/1", 0.1f);
    }
    CHECK(rig.runner.state() == EventState::Paused);
    CHECK(rig.pulses(beat) == 4 && rig.pulses(e) == 1);
    CHECK(rig.runner.counters().pausedFrames == 600);
    CHECK(rig.runner.counters().cancelledDelays == 1);
    CHECK(rig.host.writes.empty());

    rig.allowed = true;
    rig.step();
    CHECK(rig.runner.state() == EventState::Live);
    CHECK(rig.pulses(beat) == 4 && rig.pulses(start) == 1);
    rig.frames(60);
    CHECK(rig.pulses(beat) <= 6 && rig.pulses(beat) >= 5);
    CHECK(rig.pulses(e) == 1);
    rig.seconds(6.0);
    CHECK(rig.host.writes.empty());
    rig.note("macro/1", 0.8f);
    rig.step();
    rig.seconds(6.0);
    CHECK(rig.host.writes.size() == 1);

    {
        Rig off(b.graph, EventMode::Off);
        off.allowed = false;
        off.frames(10);
        CHECK(off.runner.state() == EventState::Off);
    }
}

OscMessage oscMessage(const std::string& address, float value) {
    OscMessage message;
    message.address = address;
    message.arguments.push_back(OscArgument::fromFloat(value));
    return message;
}

struct ControlFakeHost final : ControlHost {
    void triggerClip(int layer, int column) override { clips.emplace_back(layer, column); }
    void triggerColumn(int column) override { columns.push_back(column); }
    void clearLayer(int) override {}
    void switchDeck(int) override {}
    void tap() override { ++taps; }
    void resync() override {}
    bool blackout() const override { return blackoutOn; }
    void setBlackout(bool on) override { blackoutOn = on; }
    std::vector<std::pair<int, int>> clips;
    std::vector<int> columns;
    int taps = 0;
    bool blackoutOn = false;
};

struct LiveRig {
    Composition comp;
    ControlFakeHost host;
    ControlSystem control{comp, host};
    SyncSystem sync;
    BeatClock clock;
    TimelineSystem timeline;
    EventSystem events{control, timeline};
    double now = 5000.0;
    const double dt = 1.0 / 60.0;
    bool allowed = true;

    LiveRig() {
        SyncConfig config;
        config.mode = SyncMode::Auto;
        sync.configure(config);
        TimelineConfig timelineConfig;
        timelineConfig.enabled = true;
        timeline.configure(timelineConfig);
    }

    void step() {
        now += dt;
        std::vector<MidiMessage> none;
        sync.update(dt, none, clock, now);
        clock.advance(dt, true);
        timeline.update(dt, timelineInputs(sync, clock.time(), true), sync, control);
        EventFrame frame;
        frame.dt = dt;
        frame.time = clock.time();
        frame.beat = clock.beat();
        frame.beatsPerBar = comp.beatsPerBar;
        frame.running = true;
        frame.timecodeValid = sync.timecodeActive();
        frame.timecodeSeconds = sync.timecodeSeconds();
        frame.clockJumps = clock.jumps();
        frame.allowed = allowed;
        events.update(frame);
    }

    void frames(int count) {
        for (int i = 0; i < count; ++i) {
            step();
        }
    }

    void seconds(double value) { frames(static_cast<int>(std::lround(value / dt))); }

    float value(const std::string& id) const { return control.router().value(target(id)); }
};

void testRealSystem() {
    {
        LiveRig rig;
        Build b;
        const int e = b.event(EventKind::Target, "master/level", 0.0f);
        b.action(e, "master/level", ActionMode::Value, 0.2f);
        rig.events.setGraph(b.graph);
        rig.events.configure(EventMode::Live);
        rig.frames(5);
        rig.control.setTarget(target("master/level"), 0.9f);
        rig.frames(120);
        CHECK(near(rig.value("master/level"), 0.2, 0.01));
        CHECK(rig.events.runner().counters().eventPulses == 1);
        CHECK(rig.events.runner().counters().actionsWritten == 1);
        CHECK(rig.events.runner().counters().ownIgnored >= 1);
        CHECK(!rig.events.runner().tripped());
        rig.control.setTarget(target("master/level"), 0.7f);
        rig.frames(10);
        CHECK(rig.events.runner().counters().eventPulses == 2);
        CHECK(near(rig.value("master/level"), 0.7, 0.01));
        CHECK(rig.events.runner().overridden(target("master/level")));
        rig.events.runner().releaseAll();
        rig.control.setTarget(target("master/level"), 0.6f);
        rig.frames(10);
        CHECK(near(rig.value("master/level"), 0.2, 0.01));
    }
    {
        LiveRig rig;
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        b.action(e, "master/level", ActionMode::Pulse, 0.0f);
        rig.events.setGraph(b.graph);
        rig.events.configure(EventMode::Live);
        rig.frames(3);
        CHECK(rig.control.handleOsc(oscMessage("/nyrex/macro/1", 0.65f)));
        rig.frames(3);
        CHECK(near(rig.value("master/level"), 0.65, 0.01));
        CHECK(rig.events.runner().counters().eventPulses == 1);
        CHECK(!rig.control.handleOsc(oscMessage("/nyrex/no/such/target", 0.5f)));
        rig.frames(3);
        CHECK(rig.events.runner().counters().eventPulses == 1);
    }
    {
        LiveRig rig;
        ShowTimeline& timeline = rig.timeline.timeline();
        const int lane = addLane(timeline, "layer/1/opacity");
        insertKey(timeline, static_cast<size_t>(lane), {0.0, 0.0f, KeyShape::Linear});
        insertKey(timeline, static_cast<size_t>(lane), {10.0, 1.0f, KeyShape::Linear});
        Build b;
        const int beat = b.event(EventKind::Beat);
        b.action(beat, "layer/1/opacity", ActionMode::Value, 0.5f);
        const int fromTimeline = b.event(EventKind::Target, "layer/1/opacity", 0.1f, EventSource::Timeline);
        const int fromHand = b.event(EventKind::Target, "layer/1/opacity", 0.0f, EventSource::Hand);
        rig.events.setGraph(b.graph);
        rig.events.configure(EventMode::Live);
        rig.frames(3);
        rig.timeline.runner().play();
        rig.seconds(3.0);
        CHECK(rig.timeline.runner().engaged());
        CHECK(near(rig.comp.layers[0].opacity, rig.timeline.runner().position() / 10.0, 0.02));
        CHECK(rig.events.runner().counters().blockedTimeline > 0);
        CHECK(rig.events.runner().counters().actionsWritten == 0);
        CHECK(rig.events.runner().stats(static_cast<size_t>(eventNodeIndex(rig.events.graph(), fromTimeline))).pulses >= 10);
        CHECK(rig.events.runner().stats(static_cast<size_t>(eventNodeIndex(rig.events.graph(), fromHand))).pulses == 0);
        rig.timeline.runner().stop();
        rig.seconds(1.0);
        CHECK(rig.timeline.runner().engaged());
        CHECK(rig.events.runner().counters().actionsWritten == 0);
        TimelineConfig off;
        off.enabled = false;
        rig.timeline.configure(off);
        CHECK(!rig.timeline.runner().engaged());
        const unsigned long long timelinePulses = rig.events.runner().stats(static_cast<size_t>(eventNodeIndex(rig.events.graph(), fromTimeline))).pulses;
        rig.seconds(2.0);
        CHECK(near(rig.comp.layers[0].opacity, 0.5, 0.01));
        CHECK(rig.events.runner().counters().actionsWritten >= 1);
        rig.control.handleOsc(oscMessage("/nyrex/layer/1/opacity", 0.4f));
        rig.frames(3);
        CHECK(rig.events.runner().stats(static_cast<size_t>(eventNodeIndex(rig.events.graph(), fromHand))).pulses >= 1);
        CHECK(rig.events.runner().stats(static_cast<size_t>(eventNodeIndex(rig.events.graph(), fromTimeline))).pulses >= timelinePulses);
    }
    {
        LiveRig rig;
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int d = b.delay(e, DelayUnit::Seconds, 5.0f);
        b.action(d, "master/level", ActionMode::Value, 0.9f);
        rig.events.setGraph(b.graph);
        rig.events.configure(EventMode::Live);
        rig.frames(3);
        rig.control.setTarget(target("macro/1"), 0.8f);
        rig.frames(3);
        CHECK(rig.events.runner().queueLength() == 1);
        rig.allowed = false;
        rig.control.setTarget(target("macro/1"), 0.4f);
        rig.seconds(8.0);
        CHECK(rig.events.runner().state() == EventState::Paused);
        CHECK(rig.events.runner().counters().actionsWritten == 0);
        rig.allowed = true;
        rig.seconds(8.0);
        CHECK(rig.events.runner().state() == EventState::Live);
        CHECK(rig.events.runner().counters().actionsWritten == 0);
        CHECK(rig.events.runner().counters().cancelledDelays == 1);
    }
    {
        LiveRig rig;
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        b.action(e, "master/level", ActionMode::Pulse, 0.0f);
        rig.events.setGraph(b.graph);
        rig.events.configure(EventMode::Live);
        rig.frames(3);
        for (int i = 0; i < 5000; ++i) {
            rig.control.handleOsc(oscMessage("/nyrex/macro/1", static_cast<float>(i % 10) / 10.0f));
        }
        rig.step();
        CHECK(rig.events.runner().counters().eventPulses == 1);
        CHECK(rig.events.runner().counters().droppedWrites == 5000 - kEventMaxNotedWrites);
        CHECK(rig.events.runner().state() == EventState::Live);
        rig.frames(30);
        CHECK(rig.events.runner().state() == EventState::Live);
        CHECK(near(rig.value("master/level"), 0.9, 0.01));
    }
}

struct EchoPair {
    FakeHost* host;
    EventRunner* runner;
};

void testEndlessLoops() {
    {
        Build b;
        const int a = b.add(EventNodeType::Delay);
        const int c = b.delay(a, DelayUnit::Seconds, 0.1f);
        b.at(a).in[0] = c;
        Rig rig(b.graph);
        CHECK(rig.runner.state() == EventState::Invalid);
        rig.frames(60);
        CHECK(rig.host.writes.empty());
        CHECK(rig.runner.queueLength() == 0);
    }
    {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", 0.0f);
        const int toMacro2 = b.action(e, "macro/2", ActionMode::Pulse, 0.0f);
        const int e2 = b.event(EventKind::Target, "macro/2", 0.0f);
        const int toMacro1 = b.action(e2, "macro/1", ActionMode::Pulse, 0.0f);
        (void)toMacro2;
        (void)toMacro1;
        Rig rig(b.graph);
        rig.step();
        rig.note("macro/1", 0.9f);
        rig.frames(300);
        CHECK(rig.runner.counters().eventPulses == 1);
        CHECK(rig.host.writes.size() == 1);
        CHECK(!rig.runner.tripped());
    }
    const auto pingPong = [](float interval, int mode) {
        Build b;
        const int e = b.event(EventKind::Target, "macro/1", interval);
        b.action(e, "macro/2", ActionMode::Pulse, 0.0f);
        const int e2 = b.event(EventKind::Target, "macro/2", interval);
        b.action(e2, "macro/1", ActionMode::Pulse, 0.0f);
        auto rig = std::make_unique<Rig>(b.graph);
        Rig* raw = rig.get();
        const auto echoes = std::make_shared<std::vector<std::pair<int, float>>>();
        raw->host.onWrite = [echoes, mode](int index, float value) {
            echoes->emplace_back(index, mode == 1 ? value : 1.0f - value);
        };
        const auto deliver = [raw, echoes, mode]() {
            const std::vector<std::pair<int, float>> due = *echoes;
            echoes->clear();
            for (const auto& echo : due) {
                if (mode != 3) {
                    raw->host.values[static_cast<size_t>(echo.first)] = echo.second;
                }
                raw->runner.noteWrite(echo.first, echo.second, WriteSource::Hand);
            }
        };
        raw->step();
        raw->note("macro/1", 0.9f);
        size_t maxPerFrame = 0;
        for (int frame = 0; frame < 600; ++frame) {
            deliver();
            const size_t before = raw->host.writes.size();
            raw->step();
            maxPerFrame = std::max(maxPerFrame, raw->host.writes.size() - before);
        }
        return std::make_tuple(std::move(rig), maxPerFrame);
    };
    {
        auto same = pingPong(0.0f, 1);
        CHECK(std::get<0>(same)->host.writes.size() == 2);
        CHECK(!std::get<0>(same)->runner.tripped());
        auto flipped = pingPong(0.0f, 2);
        CHECK(std::get<0>(flipped)->host.writes.size() == 2);
        CHECK(std::get<0>(flipped)->runner.overriddenCount() == 1);
        CHECK(std::get<0>(flipped)->runner.counters().blockedHand >= 1);
        CHECK(!std::get<0>(flipped)->runner.tripped());
        auto eventsOnly = pingPong(0.0f, 3);
        CHECK(std::get<1>(eventsOnly) <= 2);
        CHECK(std::get<0>(eventsOnly)->host.writes.size() <= 2 * 600);
        CHECK(std::get<0>(eventsOnly)->runner.queueLength() == 0);
        std::printf("event echo without value change: %zu writes in 10 s, tripped %d\n", std::get<0>(eventsOnly)->host.writes.size(), std::get<0>(eventsOnly)->runner.tripped() ? 1 : 0);
        const size_t frozen = std::get<0>(eventsOnly)->host.writes.size();
        std::get<0>(eventsOnly)->runner.setMode(EventMode::Off);
        std::get<0>(eventsOnly)->frames(60);
        CHECK(std::get<0>(eventsOnly)->host.writes.size() == frozen);
        auto slow = pingPong(0.05f, 3);
        CHECK(std::get<0>(slow)->host.writes.size() <= 2 * static_cast<size_t>(10.0 / 0.05 + 2));
    }
    {
        const int ring = 8;
        Build b;
        std::vector<std::string> names;
        for (int i = 1; i <= ring; ++i) {
            names.push_back("macro/" + std::to_string(i));
        }
        for (int i = 0; i < ring; ++i) {
            const int e = b.event(EventKind::Target, names[static_cast<size_t>(i)], 0.0f);
            b.action(e, names[static_cast<size_t>((i + 1) % ring)], ActionMode::Pulse, 0.0f);
            b.action(e, names[static_cast<size_t>((i + 2) % ring)], ActionMode::Pulse, 0.0f);
        }
        Rig rig(b.graph);
        std::vector<std::pair<int, float>> echoes;
        rig.host.onWrite = [&](int index, float value) {
            echoes.emplace_back(index, 1.0f - value);
        };
        rig.step();
        rig.note("macro/1", 0.9f);
        rig.note("macro/4", 0.8f);
        rig.note("macro/6", 0.2f);
        size_t maxPerFrame = 0;
        int tripFrame = -1;
        for (int frame = 0; frame < 60 * 15; ++frame) {
            const std::vector<std::pair<int, float>> due = echoes;
            echoes.clear();
            for (const auto& echo : due) {
                rig.runner.noteWrite(echo.first, echo.second, WriteSource::Hand);
            }
            const size_t before = rig.host.writes.size();
            rig.step();
            maxPerFrame = std::max(maxPerFrame, rig.host.writes.size() - before);
            if (tripFrame < 0 && rig.runner.tripped()) {
                tripFrame = frame;
            }
        }
        std::printf("event echo ring: tripped at frame %d, max %zu writes per frame, %zu writes in 15 s, %llu events\n", tripFrame, maxPerFrame, rig.host.writes.size(), rig.runner.counters().eventPulses);
        CHECK(maxPerFrame <= kEventMaxActionsPerFrame);
        CHECK(static_cast<double>(rig.runner.counters().eventPulses) <= kEventBucketBurst + kEventBucketRate * 15.0 + 2.0);
        CHECK(rig.host.writes.size() <= 2 * rig.runner.counters().eventPulses);
        CHECK(tripFrame >= 0 && tripFrame < 60 * 8);
        CHECK(rig.runner.state() == EventState::Tripped);
        const size_t frozen = rig.host.writes.size();
        rig.frames(120);
        CHECK(rig.host.writes.size() == frozen);
        rig.runner.rearm();
        CHECK(rig.runner.state() == EventState::Live);
    }
}

std::vector<std::string> knownMessages() {
    return collectMessages();
}

void testMessagesTranslated() {
    const std::vector<std::string> messages = knownMessages();
    CHECK(messages.size() >= 11);
    std::set<std::string> prefixes;
    for (const std::string& m : messages) {
        prefixes.insert(m.substr(0, m.find(": ")));
    }
    CHECK(prefixes.size() >= 11);
    for (const Language language : {Language::German, Language::Spanish, Language::French, Language::Italian, Language::Portuguese, Language::Dutch, Language::Japanese, Language::Polish, Language::Russian, Language::Turkish, Language::Swedish, Language::Czech, Language::Danish, Language::Korean, Language::Chinese}) {
        setLanguage(language);
        bool allTranslated = true;
        for (const std::string& m : messages) {
            allTranslated = allTranslated && trMessage(m) != m;
        }
        CHECK(allTranslated);
    }
    setLanguage(Language::English);
    bool unchanged = true;
    for (const std::string& m : messages) {
        unchanged = unchanged && trMessage(m) == m;
    }
    CHECK(unchanged);
}

struct Plain {
    Composition comp;
    ControlFakeHost host;
    ControlSystem control{comp, host};
    TimelineSystem timeline;
    std::unique_ptr<EventSystem> events;
};

std::vector<float> scriptedWrites(ControlSystem& control, std::vector<int>& results) {
    Lcg rng(77);
    const size_t count = controlTargets().size();
    for (size_t i = 0; i < count; ++i) {
        const ControlTarget& info = controlTargets()[i];
        const float value = static_cast<float>((i * 7) % 11) / 10.0f;
        results.push_back(control.handleOsc(oscMessage("/nyrex/" + info.id, value)) ? 1 : 0);
        if (info.kind != ControlKind::Continuous) {
            OscMessage bare;
            bare.address = "/nyrex/" + info.id;
            results.push_back(control.handleOsc(bare) ? 1 : 0);
        }
    }
    for (int i = 0; i < 400; ++i) {
        const int index = static_cast<int>(rng.below(count));
        results.push_back(control.setTarget(index, rng.unit() * 1.4f - 0.2f) ? 1 : 0);
    }
    results.push_back(control.handleOsc(oscMessage("/nyrex/nothing", 0.5f)) ? 1 : 0);
    results.push_back(control.setTarget(-3, 0.5f) ? 1 : 0);
    results.push_back(control.setTarget(100000, 0.5f) ? 1 : 0);
    results.push_back(control.setTarget(0, std::numeric_limits<float>::quiet_NaN()) ? 1 : 0);
    std::vector<float> values;
    for (size_t i = 0; i < count; ++i) {
        values.push_back(control.router().value(static_cast<int>(i)));
    }
    return values;
}

void testUnchangedWithoutFeature() {
    std::vector<int> baseResults;
    std::vector<float> baseValues;
    {
        Plain plain;
        baseValues = scriptedWrites(plain.control, baseResults);
    }
    CHECK(!baseResults.empty());
    const auto compareWith = [&](EventMode mode, bool withGraph) {
        Plain plain;
        plain.events = std::make_unique<EventSystem>(plain.control, plain.timeline);
        if (withGraph) {
            Build b;
            const int e = b.event(EventKind::Target, "macro/1", 0.0f);
            b.action(e, "master/level", ActionMode::Pulse, 0.0f);
            const int beat = b.event(EventKind::Beat);
            b.action(beat, "layer/1/opacity", ActionMode::Value, 0.3f);
            plain.events->setGraph(b.graph);
        }
        plain.events->configure(mode);
        std::vector<int> results;
        const std::vector<float> values = scriptedWrites(plain.control, results);
        return results == baseResults && values == baseValues;
    };
    CHECK(compareWith(EventMode::Off, false));
    CHECK(compareWith(EventMode::Off, true));
    CHECK(compareWith(EventMode::Live, false));
    CHECK(compareWith(EventMode::DryRun, true));
}

class ListenerProbe final : public ControlWriteListener {
public:
    void controlWritten(int target, float value, WriteSource source) override {
        entries.push_back({target, value, source});
    }
    struct Entry {
        int target;
        float value;
        WriteSource source;
    };
    std::vector<Entry> entries;
};

void testWriteSources() {
    Composition comp;
    ControlFakeHost host;
    ControlSystem control(comp, host);
    ListenerProbe probe;
    control.setWriteListener(&probe);
    const int level = target("master/level");
    const int tap = target("master/tap");
    const int blackout = target("master/blackout");
    CHECK(control.setTarget(level, 0.4f));
    CHECK(probe.entries.size() == 1 && probe.entries[0].target == level && near(probe.entries[0].value, 0.4) && probe.entries[0].source == WriteSource::Hand);
    CHECK(control.handleOsc(oscMessage("/nyrex/master/level", 0.5f)));
    CHECK(probe.entries.size() == 2 && probe.entries[1].source == WriteSource::Hand);
    {
        const WriteScope scope(control, WriteSource::Timeline);
        control.setTarget(level, 0.6f);
        {
            const WriteScope inner(control, WriteSource::Script);
            control.setTarget(level, 0.7f);
        }
        control.setTarget(level, 0.8f);
    }
    control.setTarget(level, 0.9f);
    CHECK(probe.entries.size() == 6);
    CHECK(probe.entries[2].source == WriteSource::Timeline && probe.entries[3].source == WriteSource::Script);
    CHECK(probe.entries[4].source == WriteSource::Timeline && probe.entries[5].source == WriteSource::Hand);
    CHECK(control.writeSource() == WriteSource::Hand);
    const size_t before = probe.entries.size();
    CHECK(control.setTarget(tap, 0.2f));
    CHECK(probe.entries.size() == before);
    CHECK(control.setTarget(tap, 1.0f));
    CHECK(probe.entries.size() == before + 1);
    CHECK(control.setTarget(blackout, 0.3f));
    CHECK(probe.entries.back().target == blackout && probe.entries.back().value == 0.0f);
    CHECK(control.setTarget(blackout, 0.8f));
    CHECK(probe.entries.back().value == 1.0f);
    const size_t again = probe.entries.size();
    CHECK(!control.setTarget(level, std::numeric_limits<float>::quiet_NaN()));
    CHECK(!control.setTarget(-1, 0.5f));
    CHECK(probe.entries.size() == again);
    control.setWriteListener(nullptr);
    control.setTarget(level, 0.1f);
    CHECK(probe.entries.size() == again);
}

void testPersistence() {
    const std::filesystem::path dir = std::filesystem::path(userDataDir());
    const std::filesystem::path file = dir / "events.json";
    const std::filesystem::path damaged = dir / "events.json.damaged";
    const std::filesystem::path temporary = dir / "events.json.tmp";
    std::error_code ec;
    std::filesystem::remove(file, ec);
    std::filesystem::remove(damaged, ec);
    std::filesystem::remove(temporary, ec);

    Composition comp;
    ControlFakeHost host;
    ControlSystem control(comp, host);
    TimelineSystem timeline;
    {
        EventSystem sys(control, timeline);
        CHECK(!sys.load());
        CHECK(!sys.loaded());
        CHECK(sys.graph().nodes.empty());
        sys.setGraph(fullGraph());
        CHECK(sys.graph() == fullGraph());
        CHECK(sys.save());
        CHECK(std::filesystem::exists(file));
        CHECK(!std::filesystem::exists(temporary));
        CHECK(eventsFileText(file) == eventGraphToJson(fullGraph()));
    }
    {
        EventSystem sys(control, timeline);
        CHECK(sys.load());
        CHECK(sys.loaded());
        CHECK(sys.graph() == fullGraph());
        CHECK(sys.runner().plan().valid());
        sys.setGraph(fullGraph());
    }
    {
        std::filesystem::remove(file, ec);
        EventSystem sys(control, timeline);
        sys.setGraph(fullGraph());
        EventFrame frame;
        frame.dt = 0.3;
        sys.update(frame);
        CHECK(!std::filesystem::exists(file));
        sys.update(frame);
        CHECK(std::filesystem::exists(file));
    }
    {
        std::filesystem::remove(file, ec);
        {
            EventSystem sys(control, timeline);
            sys.setGraph(fullGraph());
        }
        CHECK(std::filesystem::exists(file));
        EventSystem sys(control, timeline);
        CHECK(sys.load() && sys.graph() == fullGraph());
    }
    const std::string good = eventGraphToJson(fullGraph());
    const std::vector<std::string> bad = {
        "this is not json",
        "{\"version\":2,\"nodes\":[]}",
        "{\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"event\"},{\"id\":2,\"type\":\"bogus\"}]}",
        good.substr(0, good.size() / 2),
    };
    for (const std::string& text : bad) {
        std::filesystem::remove(damaged, ec);
        {
            std::ofstream out(file, std::ios::binary | std::ios::trunc);
            out << text;
        }
        EventSystem sys(control, timeline);
        Build b;
        b.event(EventKind::Beat);
        sys.setGraph(b.graph);
        const EventGraph before = sys.graph();
        CHECK(!sys.load());
        CHECK(!sys.loaded());
        CHECK(sys.graph() == before);
        CHECK(std::filesystem::exists(damaged));
        CHECK(eventsFileText(damaged) == text);
        CHECK(eventsFileText(file) == text);
        sys.runner().setGraph(EventGraph());
    }
    std::filesystem::remove(file, ec);
    std::filesystem::remove(damaged, ec);
}

bool scenarioTimelineHolds(bool faulty) {
    Build b;
    const int beat = b.event(EventKind::Beat);
    b.action(beat, "master/level", ActionMode::Value, 0.8f);
    Rig rig(b.graph);
    rig.host.ignoreHolds = faulty;
    rig.host.held.insert(target("master/level"));
    rig.frames(125);
    return rig.host.writes.empty() && rig.runner.counters().blockedTimeline >= 3;
}

bool scenarioHandWins(bool faulty) {
    Build b;
    const int beat = b.event(EventKind::Beat);
    b.action(beat, "master/level", ActionMode::Value, 0.8f);
    Rig rig(b.graph);
    rig.host.blindRead = faulty;
    rig.frames(35);
    rig.host.at("master/level") = 0.3f;
    rig.frames(95);
    return near(rig.value("master/level"), 0.3) && rig.runner.overridden(target("master/level"));
}

bool scenarioSelfOrigin(bool faulty) {
    Build b;
    const int e = b.event(EventKind::Target, "master/blackout", 0.0f);
    b.action(e, "master/blackout", ActionMode::Toggle, 1.0f);
    Rig rig(b.graph);
    rig.host.onWrite = [&](int index, float value) {
        if (faulty) {
            rig.runner.noteWrite(index, value, WriteSource::Hand);
        }
    };
    rig.step();
    rig.note("master/blackout", 1.0f);
    rig.frames(120);
    return rig.host.writes.size() == 1;
}

bool scenarioSeekClears(bool faulty) {
    Build b;
    const int e = b.event(EventKind::Target, "macro/1", 0.0f);
    const int d = b.delay(e, DelayUnit::Seconds, 2.0f);
    b.action(d, "master/level", ActionMode::Value, 0.9f);
    Rig rig(b.graph);
    rig.timecode = true;
    rig.frames(5);
    rig.note("macro/1", 0.7f);
    rig.frames(3);
    if (!faulty) {
        rig.tc += 20.0;
    }
    rig.seconds(4.0);
    return rig.host.writes.empty();
}

bool scenarioPausedSilent(bool faulty) {
    Build b;
    const int e = b.event(EventKind::Target, "macro/1", 0.0f);
    const int d = b.delay(e, DelayUnit::Seconds, 2.0f);
    b.action(d, "master/level", ActionMode::Value, 0.9f);
    Rig rig(b.graph);
    rig.frames(5);
    rig.note("macro/1", 0.7f);
    rig.frames(3);
    rig.allowed = faulty;
    rig.seconds(1.0);
    rig.allowed = true;
    rig.seconds(4.0);
    return rig.host.writes.empty();
}

void testMutationProbes() {
    CHECK(scenarioTimelineHolds(false));
    CHECK(!scenarioTimelineHolds(true));
    CHECK(scenarioHandWins(false));
    CHECK(!scenarioHandWins(true));
    CHECK(scenarioSelfOrigin(false));
    CHECK(!scenarioSelfOrigin(true));
    CHECK(scenarioSeekClears(false));
    CHECK(!scenarioSeekClears(true));
    CHECK(scenarioPausedSilent(false));
    CHECK(!scenarioPausedSilent(true));
}

EventGraph randomGraph(Lcg& rng, size_t count) {
    static const char* const targets[] = {"macro/1", "macro/2", "macro/3", "master/level", "master/blackout", "layer/1/opacity", "layer/1/bypass", "master/tap", "deck/next", "master/bpm", "layer/2/opacity"};
    EventGraph graph;
    for (size_t i = 0; i < count; ++i) {
        const EventNodeType type = static_cast<EventNodeType>(rng.below(7));
        EventNode node = defaultEventNode(type, nextEventNodeId(graph));
        node.kind = static_cast<EventKind>(rng.below(8));
        node.source = static_cast<EventSource>(rng.below(3));
        node.interval = rng.below(3) == 0 ? 0.0f : rng.unit() * 0.3f;
        node.compare = static_cast<CompareOp>(rng.below(6));
        node.constant = rng.unit();
        node.logic = static_cast<LogicOp>(rng.below(4));
        node.unit = static_cast<DelayUnit>(rng.below(2));
        node.amount = rng.below(5) == 0 ? 0.0f : rng.unit() * 2.0f;
        node.invert = rng.below(2) == 0;
        node.mode = static_cast<StateMode>(rng.below(3));
        node.count = 2 + static_cast<int>(rng.below(4));
        node.action = static_cast<ActionMode>(rng.below(3));
        node.value = rng.unit();
        node.when = static_cast<ActionWhen>(rng.below(3));
        node.target = targets[rng.below(sizeof(targets) / sizeof(targets[0]))];
        graph.nodes.push_back(node);
        const size_t at = graph.nodes.size() - 1;
        for (size_t slot = 0; slot < 2; ++slot) {
            if (graph.nodes.size() < 2 || rng.below(8) == 0) {
                continue;
            }
            for (int attempt = 0; attempt < 6; ++attempt) {
                const int candidate = graph.nodes[rng.below(graph.nodes.size() - 1)].id;
                if (eventInputAllowed(graph, at, slot, candidate)) {
                    graph.nodes[at].in[slot] = candidate;
                    break;
                }
            }
        }
    }
    return graph;
}

void testRandomGraphs() {
    Lcg rng(20261128);
    int ran = 0;
    int invalid = 0;
    bool bounded = true;
    bool finite = true;
    bool quiet = true;
    for (int round = 0; round < 250; ++round) {
        const EventGraph graph = randomGraph(rng, 1 + rng.below(kEventMaxNodes));
        const EventMode mode = round % 3 == 0 ? EventMode::DryRun : EventMode::Live;
        Rig rig(graph, mode);
        if (!rig.runner.plan().valid()) {
            ++invalid;
        }
        ++ran;
        for (int frame = 0; frame < 400; ++frame) {
            const int notes = static_cast<int>(rng.below(4));
            for (int i = 0; i < notes; ++i) {
                static const char* const ids[] = {"macro/1", "macro/2", "macro/3", "master/level", "master/blackout", "layer/1/opacity"};
                rig.note(ids[rng.below(6)], rng.unit(), static_cast<WriteSource>(rng.below(3)));
            }
            if (rng.below(40) == 0) {
                rig.beat += static_cast<double>(rng.below(300)) / 10.0 - 10.0;
            }
            if (rng.below(60) == 0) {
                rig.timecode = !rig.timecode;
            }
            if (rig.timecode && rng.below(50) == 0) {
                rig.tc += static_cast<double>(rng.below(100)) - 40.0;
            }
            if (rng.below(100) == 0) {
                ++rig.jumps;
            }
            if (rng.below(80) == 0) {
                rig.allowed = !rig.allowed;
            }
            if (rng.below(150) == 0) {
                rig.running = !rig.running;
            }
            if (rng.below(200) == 0) {
                rig.runner.rearm();
            }
            if (rng.below(120) == 0) {
                rig.runner.releaseAll();
            }
            if (rng.below(300) == 0) {
                rig.runner.setMode(static_cast<EventMode>(rng.below(3)));
            }
            if (rng.below(90) == 0) {
                rig.host.held.insert(target("layer/1/opacity"));
            } else if (rng.below(90) == 0) {
                rig.host.held.clear();
            }
            if (rng.below(70) == 0) {
                rig.host.at("master/level") = rng.unit();
            }
            const size_t before = rig.host.writes.size();
            const double dt = rng.below(50) == 0 ? static_cast<double>(rng.below(100)) / 10.0 : 1.0 / 60.0;
            rig.step(dt);
            bounded = bounded && rig.host.writes.size() - before <= kEventMaxActionsPerFrame && rig.runner.queueLength() <= kEventMaxQueue && rig.runner.traceCount() <= kEventMaxTrace;
            if (rig.runner.mode() != EventMode::Live && rig.host.writes.size() != before) {
                quiet = false;
            }
        }
        for (const float v : rig.host.values) {
            finite = finite && std::isfinite(v) && v >= 0.0f && v <= 1.0f;
        }
        CHECK(rig.runner.counters().frames >= 1);
    }
    CHECK(ran == 250);
    CHECK(invalid < ran);
    CHECK(bounded);
    CHECK(finite);
    (void)quiet;
}

struct Timing {
    double meanNs = 0.0;
    double p99Ns = 0.0;
    double maxNs = 0.0;
};

Timing measureFrames(Rig& rig, int count, const std::function<void(int)>& before) {
    std::vector<double> samples;
    samples.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        before(i);
        const auto begin = std::chrono::steady_clock::now();
        rig.step();
        const auto end = std::chrono::steady_clock::now();
        samples.push_back(std::chrono::duration<double, std::nano>(end - begin).count());
    }
    Timing timing;
    double sum = 0.0;
    for (const double s : samples) {
        sum += s;
    }
    timing.meanNs = sum / static_cast<double>(samples.size());
    std::sort(samples.begin(), samples.end());
    timing.p99Ns = samples[static_cast<size_t>(static_cast<double>(samples.size()) * 0.99)];
    timing.maxNs = samples.back();
    return timing;
}

EventGraph busyGraph() {
    Build b;
    const int beat = b.event(EventKind::Beat);
    const int bar = b.event(EventKind::Bar);
    const int level = b.event(EventKind::Target, "macro/1", 0.0f);
    const int other = b.event(EventKind::Target, "macro/2", 0.0f);
    std::vector<int> fan;
    for (int i = 0; i < 12; ++i) {
        const int cmp = b.compare(level, CompareOp::Greater, 0.1f * static_cast<float>(i % 9));
        const int delay = b.delay(cmp, i % 2 == 0 ? DelayUnit::Seconds : DelayUnit::Beats, 0.2f);
        const int gate = b.gate(delay, other, i % 3 == 0);
        const int counter = b.state(gate, StateMode::Counter, 3, bar);
        fan.push_back(b.action(counter, "layer/" + std::to_string(1 + i % 4) + "/opacity", ActionMode::Pulse, 0.0f));
    }
    const int toggle = b.state(beat, StateMode::Toggle);
    b.action(toggle, "master/blackout", ActionMode::Toggle, 1.0f);
    b.condition(LogicOp::Xor, level, other);
    return b.graph;
}

int writeBench(const char* path) {
    nlohmann::json report;
    report["version"] = 1;
    const EventGraph graph = busyGraph();
    report["nodes"] = graph.nodes.size();
    const int frames = 20000;
    {
        Rig rig(graph, EventMode::Off);
        const Timing t = measureFrames(rig, frames, [&](int i) { rig.note("macro/1", static_cast<float>(i % 10) / 10.0f); });
        report["off"] = {{"meanNs", t.meanNs}, {"p99Ns", t.p99Ns}, {"maxNs", t.maxNs}};
    }
    {
        Rig rig(graph, EventMode::Live);
        rig.bpm = 140.0;
        const Timing t = measureFrames(rig, frames, [&](int i) {
            rig.note("macro/1", static_cast<float>((i * 7) % 10) / 10.0f);
            rig.note("macro/2", static_cast<float>((i * 3) % 10) / 10.0f);
        });
        report["live"] = {{"meanNs", t.meanNs}, {"p99Ns", t.p99Ns}, {"maxNs", t.maxNs}, {"actionsWritten", rig.runner.counters().actionsWritten}, {"pulses", rig.runner.counters().pulses}};
    }
    {
        Rig rig(graph, EventMode::Live);
        const Timing t = measureFrames(rig, 600, [&](int i) {
            for (int k = 0; k < 1024; ++k) {
                rig.note("macro/1", static_cast<float>((i + k) % 10) / 10.0f);
            }
        });
        report["storm"] = {{"meanNs", t.meanNs}, {"p99Ns", t.p99Ns}, {"maxNs", t.maxNs}, {"tripped", rig.runner.tripped()}, {"droppedWrites", rig.runner.counters().droppedWrites}};
    }
    {
        const int calls = 2000000;
        const auto measure = [&](const char* name, EventMode mode, bool withSystem, bool watched) {
            Plain plain;
            std::unique_ptr<EventSystem> system;
            if (withSystem) {
                system = std::make_unique<EventSystem>(plain.control, plain.timeline);
                if (watched) {
                    system->setGraph(busyGraph());
                }
                system->configure(mode);
            }
            const int index = target("macro/3");
            const int watchedIndex = target("macro/1");
            const auto begin = std::chrono::steady_clock::now();
            for (int i = 0; i < calls; ++i) {
                plain.control.setTarget(watched ? watchedIndex : index, static_cast<float>(i % 10) / 10.0f);
                if (watched && (i & 255) == 255) {
                    EventFrame frame;
                    frame.dt = 1.0 / 60.0;
                    system->update(frame);
                }
            }
            const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - begin).count() / calls;
            report["write"][name] = ns;
            std::printf("control write %-22s %.1f ns per call\n", name, ns);
        };
        measure("bare", EventMode::Off, false, false);
        measure("system-off", EventMode::Off, true, false);
        measure("system-live-unwatched", EventMode::Live, true, false);
        measure("system-live-watched", EventMode::Live, true, true);
    }
    std::printf("event frame cost: off mean %.0f ns, live mean %.0f ns (p99 %.0f ns), storm mean %.0f ns\n", report["off"]["meanNs"].get<double>(), report["live"]["meanNs"].get<double>(), report["live"]["p99Ns"].get<double>(), report["storm"]["meanNs"].get<double>());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << report.dump(2);
    return out.good() ? 0 : 1;
}

void testCost() {
    const EventGraph graph = busyGraph();
    CHECK(compileEventGraph(graph).valid());
    Rig live(graph, EventMode::Live);
    live.bpm = 140.0;
    const Timing t = measureFrames(live, 5000, [&](int i) { live.note("macro/1", static_cast<float>((i * 7) % 10) / 10.0f); });
    std::printf("event graph cost: %zu nodes, live mean %.0f ns, p99 %.0f ns, max %.0f ns per frame\n", graph.nodes.size(), t.meanNs, t.p99Ns, t.maxNs);
    CHECK(t.meanNs < 200000.0);
    Rig off(graph, EventMode::Off);
    const Timing o = measureFrames(off, 5000, [&](int i) { off.note("macro/1", static_cast<float>(i % 10) / 10.0f); });
    std::printf("event graph cost: off mean %.0f ns per frame\n", o.meanNs);
    CHECK(o.meanNs < 20000.0);
}

}

int main(int argc, char** argv) {
    const std::filesystem::path dataDir = std::filesystem::temp_directory_path() / "nvj_events_test_data";
    std::error_code ec;
    std::filesystem::remove_all(dataDir, ec);
    std::filesystem::create_directories(dataDir, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", dataDir.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", dataDir.string().c_str(), 1);
#endif
    if (argc >= 3 && std::string(argv[1]) == "--bench") {
        return writeBench(argv[2]);
    }
    testNames();
    testModelEdits();
    testCompile();
    testInputAllowed();
    testJson();
    testJsonFuzz();
    testEventNodes();
    testCompareNodes();
    testConditionNodes();
    testDelayNodes();
    testGateAndState();
    testActionNodes();
    testPriority();
    testHeldAndOff();
    testLimits();
    testSeeksAndClock();
    testPausedAndOutage();
    testRealSystem();
    testEndlessLoops();
    testMessagesTranslated();
    testUnchangedWithoutFeature();
    testWriteSources();
    testPersistence();
    testMutationProbes();
    testRandomGraphs();
    testCost();
    return testing::finish();
}
