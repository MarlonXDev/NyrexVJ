#include "check.hpp"

#include "control/event_graph.hpp"
#include "control/event_runner.hpp"
#include "scene3d/geometry_examples.hpp"
#include "scene3d/geometry_graph.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

namespace {

using namespace nvj;

struct Host final : EventHost {
    std::map<int, float> values;
    bool read(int target, float& value) const override {
        const auto found = values.find(target);
        value = found == values.end() ? 0.0f : found->second;
        return true;
    }
    bool write(int target, float value) override {
        values[target] = value;
        return true;
    }
    bool timelineHolds(int) const override { return false; }
};

EventGraph beatScript() {
    EventGraph graph;
    addEventNode(graph, EventNodeType::Event);
    addEventNode(graph, EventNodeType::State);
    addEventNode(graph, EventNodeType::Action);
    graph.nodes[0].kind = EventKind::Beat;
    graph.nodes[1].mode = StateMode::Counter;
    graph.nodes[1].count = 4;
    graph.nodes[1].in[0] = graph.nodes[0].id;
    graph.nodes[2].in[0] = graph.nodes[1].id;
    graph.nodes[2].target = "macro/1";
    graph.nodes[2].action = ActionMode::Pulse;
    return graph;
}

unsigned long long pulsesAfter(const EventGraph& graph, size_t node, int beats) {
    EventRunner runner;
    Host host;
    runner.setGraph(graph);
    runner.setMode(EventMode::DryRun);
    for (int i = 0; i <= beats * 4; ++i) {
        EventFrame frame;
        frame.beat = static_cast<double>(i) * 0.25;
        frame.time = frame.beat * 0.5;
        frame.dt = 0.125;
        frame.running = true;
        runner.update(frame, host);
    }
    return static_cast<unsigned long long>(runner.stats(node).pulses);
}

void testEvents() {
    EventGraph graph = beatScript();
    CHECK(compileEventGraph(graph).valid());
    const unsigned long long counted = pulsesAfter(graph, 2, 16);
    CHECK(counted >= 3 && counted <= 5);
    graph.nodes[1].bypass = true;
    CHECK(compileEventGraph(graph).valid());
    CHECK(compileEventGraph(graph).inputs[2][0] == 0);
    const unsigned long long direct = pulsesAfter(graph, 2, 16);
    CHECK(direct >= 15);
    graph.nodes[2].bypass = true;
    CHECK(pulsesAfter(graph, 2, 16) == 0);
    graph.nodes[2].bypass = false;
    graph.nodes[0].bypass = true;
    CHECK(pulsesAfter(graph, 2, 16) == 0);

    EventGraph again;
    CHECK(eventGraphFromJson(eventGraphToJson(graph), again) && again == graph);
    EventGraph plain = beatScript();
    CHECK(eventGraphToJson(plain).find("bypass") == std::string::npos);
    CHECK(!eventGraphLogicEqual(plain, graph));

    EventGraph gate = beatScript();
    addEventNode(gate, EventNodeType::Delay);
    const size_t delay = gate.nodes.size() - 1;
    CHECK(insertEventNode(gate, delay, 2, 0));
    CHECK(gate.nodes[2].in[0] == gate.nodes[delay].id && gate.nodes[delay].in[0] == gate.nodes[1].id);
    CHECK(compileEventGraph(gate).valid());
    CHECK(!insertEventNode(gate, delay, 2, 0));
    CHECK(!insertEventNode(gate, 0, 2, 0) && !insertEventNode(gate, 99, 2, 0) && !insertEventNode(gate, delay, 2, 1));
    const EventGraph before = gate;
    addEventNode(gate, EventNodeType::Condition);
    EventGraph refused = gate;
    CHECK(!insertEventNode(refused, gate.nodes.size() - 1, delay, 1) && refused == gate);
    CHECK(before.nodes.size() + 1 == gate.nodes.size());

    EventGraph loop = beatScript();
    for (EventNode& node : loop.nodes) {
        node.bypass = true;
    }
    loop.nodes[0].type = EventNodeType::Delay;
    loop.nodes[0].in[0] = loop.nodes[1].id;
    compileEventGraph(loop);
    CHECK(true);
}

void testGeometry() {
    GeometryGraph rock = makeDefaultGeometryGraph();
    const GeoResult whole = evaluateGeometryGraph(rock);
    CHECK(whole.ok);
    rock.nodes[1].bypass = true;
    rock.nodes[2].bypass = true;
    const GeoResult plain = evaluateGeometryGraph(rock);
    CHECK(plain.ok && plain.vertices < whole.vertices && plain.notes.empty());
    CHECK(geometryGraphHash(rock) != geometryGraphHash(makeDefaultGeometryGraph()));
    rock.nodes[0].bypass = true;
    CHECK(evaluateGeometryGraph(rock).ok);
    CHECK(geoCanBypass(GeoNodeType::Merge) && !geoCanBypass(GeoNodeType::Output) && !geoCanBypass(GeoNodeType::Primitive));

    GeometryGraph graph = makeDefaultGeometryGraph();
    graph.nodes.push_back(makeGeoNode(GeoNodeType::Twist, geoNewNodeId(graph)));
    const int twist = static_cast<int>(graph.nodes.size()) - 1;
    CHECK(geoInsertNode(graph, twist, 2, 0));
    CHECK(graph.nodes[2].inputs[0] == graph.nodes[static_cast<size_t>(twist)].id && graph.nodes[static_cast<size_t>(twist)].inputs[0] == graph.nodes[1].id);
    CHECK(evaluateGeometryGraph(graph).ok);
    CHECK(!geoInsertNode(graph, 0, 2, 0) && !geoInsertNode(graph, twist, twist, 0) && !geoInsertNode(graph, twist, 0, 0) && !geoInsertNode(graph, -1, 2, 0) && !geoInsertNode(graph, twist, 2, 1));
    CHECK(!geoInsertNode(graph, 3, 2, 0));

    for (const GeometryExample& example : geometryExamples()) {
        const GeometryGraph made = example.build();
        const GeoResult result = evaluateGeometryGraph(made);
        if (!result.ok) {
            std::fprintf(stderr, "%s: %s\n", example.name, result.errors.empty() ? "?" : result.errors.front().c_str());
        }
        CHECK(result.ok && result.notes.empty() && made.name == example.name && std::string(example.about).size() > 20);
    }
}

}

int main() {
    testEvents();
    testGeometry();
    return testing::finish();
}
