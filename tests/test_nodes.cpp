#include "check.hpp"

#include "core/node_compile.hpp"
#include "core/node_files.hpp"
#include "core/node_graph.hpp"
#include "render/effect_library.hpp"
#include "render/shader_source.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <string>

namespace {

using namespace nvj;

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

int portNamed(const std::vector<PortSpec>& ports, const char* name) {
    for (size_t i = 0; i < ports.size(); ++i) {
        if (std::string(ports[i].name) == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void testCatalogue() {
    const std::vector<NodeSpec>& catalogue = nodeCatalogue();
    CHECK(catalogue.size() >= 60);
    std::set<std::string> ids;
    int outputs = 0;
    for (const NodeSpec& spec : catalogue) {
        CHECK(ids.insert(spec.id).second);
        CHECK(std::string(spec.title).size() > 0);
        CHECK(std::string(spec.category).size() > 0);
        CHECK(std::string(spec.code).size() > 0);
        outputs += spec.isOutput ? 1 : 0;
        if (spec.isOutput || isBoundaryOutType(spec.id)) {
            CHECK(spec.outputs.empty());
        } else {
            CHECK(!spec.outputs.empty());
        }
        for (const PortSpec& port : spec.inputs) {
            CHECK(std::string(port.name).size() > 0);
            if (port.type != PortType::Float) {
                CHECK(port.expression != nullptr);
                CHECK(!port.generic);
            } else if (!port.expression) {
                CHECK(port.value >= port.minimum && port.value <= port.maximum);
            }
        }
        for (const ConstSpec& c : spec.consts) {
            CHECK(c.value >= c.minimum && c.value <= c.maximum);
            CHECK(c.minimum < c.maximum);
        }
        std::string helpers = spec.helpers;
        if (!helpers.empty()) {
            CHECK(nodeHelperSource(helpers) != nullptr);
        }
        CHECK(findNodeSpec(spec.id) == &spec);
    }
    CHECK(outputs == 1);
    CHECK(findNodeSpec("nothing") == nullptr);
    const std::vector<std::string> categories = nodeCategories();
    CHECK(categories.size() >= 8);
    CHECK(std::find(categories.begin(), categories.end(), "Output") == categories.end());
}

void testBasicCompile() {
    GraphDocument graph = newGraph("Plain");
    CHECK(graph.nodes.size() == 2);
    CHECK(graph.links.size() == 1);
    const CompiledGraph compiled = compileGraph(graph);
    CHECK(compiled.ok);
    CHECK(compiled.errors.empty());
    CHECK(compiled.textureReads == 1);
    CHECK(!compiled.usesPrevious);
    CHECK(!compiled.usesMacros);
    CHECK(contains(compiled.glsl, "vec4 effect(vec2 uv, vec4 p)"));
    CHECK(contains(compiled.glsl, "texture(uTex, uv)"));
    CHECK(contains(compiled.glsl, "return n1_0;"));
    CHECK(compiled.usedNodes.size() == 2);
    CHECK(compiled.hash != 0);
}

void testEveryCatalogueNodeCompiles() {
    int graphs = 0;
    for (const NodeSpec& spec : nodeCatalogue()) {
        for (const GraphDocument& graph : catalogueGraphs(spec)) {
            ++graphs;
            const CompiledGraph compiled = compileGraph(graph);
            if (!compiled.ok) {
                std::fprintf(stderr, "catalogue graph %s: %s\n", graph.name.c_str(), compiled.firstError().c_str());
            }
            CHECK(compiled.ok);
            if (compiled.shaderFile.empty()) {
                CHECK(contains(compiled.glsl, "vec4 effect(vec2 uv, vec4 p)"));
            } else {
                const ShaderSource prepared = prepareShaderSource(compiled.shaderFile);
                if (!prepared.ok) {
                    std::fprintf(stderr, "catalogue file %s: %s\n", graph.name.c_str(), prepared.error.c_str());
                }
                CHECK(prepared.ok && prepared.plan != nullptr);
            }
            CHECK(!compiled.usedNodes.empty());
            std::string error;
            GraphDocument again;
            CHECK(graphFromJson(graphToJson(graph), again, error));
            if (!(again == graph)) {
                std::fprintf(stderr, "roundtrip differs: %s nodes %zu/%zu links %zu/%zu sub %zu/%zu next %d/%d\n", graph.name.c_str(), graph.nodes.size(), again.nodes.size(), graph.links.size(), again.links.size(), graph.subgraphs.size(), again.subgraphs.size(), graph.nextId, again.nextId);
            }
            CHECK(again == graph);
            CHECK(compileGraph(again).hash == compiled.hash);
        }
    }
    CHECK(graphs >= 100);
}

void testExamples() {
    CHECK(exampleGraphs().size() >= 4);
    std::set<std::string> names;
    for (const ExampleGraph& example : exampleGraphs()) {
        const GraphDocument graph = example.build();
        CHECK(names.insert(graph.name).second);
        CHECK(graph.name == example.name);
        const CompiledGraph compiled = compileGraph(graph);
        if (!compiled.ok) {
            std::fprintf(stderr, "example %s: %s\n", example.name, compiled.firstError().c_str());
        }
        CHECK(compiled.ok);
        CHECK(compiled.usedNodes.size() == graph.nodes.size());
        std::string error;
        GraphDocument loaded;
        CHECK(graphFromJson(graphToJson(graph), loaded, error));
        CHECK(loaded == graph);
        CHECK(compileGraph(loaded).hash == compiled.hash);
    }
    CHECK(compileGraph(exampleGraphs()[3].build()).usesPrevious);
}

void testDeterminismAndCache() {
    GraphDocument a = exampleGraphs()[0].build();
    const CompiledGraph first = compileGraph(a);
    const CompiledGraph second = compileGraph(a);
    CHECK(first.glsl == second.glsl);
    CHECK(first.hash == second.hash);

    GraphDocument moved = a;
    for (GraphNode& node : moved.nodes) {
        node.x += 123.0f;
        node.y -= 45.0f;
    }
    moved.name = "Other name";
    moved.controls[0].label = "Changed label";
    moved.controls[0].value = 0.9f;
    CHECK(compileGraph(moved).hash == first.hash);

    GraphDocument changed = a;
    changed.setValue(1, 0, 0.0f);
    GraphNode* wave = nullptr;
    for (GraphNode& node : changed.nodes) {
        if (node.type == "lfo") {
            wave = &node;
        }
    }
    CHECK(wave != nullptr);
    if (wave) {
        changed.setValue(wave->id, 1, 8.0f);
    }
    CHECK(compileGraph(changed).hash != first.hash);

    GraphDocument reordered = a;
    std::reverse(reordered.links.begin(), reordered.links.end());
    CHECK(compileGraph(reordered).hash == first.hash);
}

void testUnusedNodesAndFlags() {
    GraphDocument graph = newGraph("Flags");
    const int stray = graph.addNode("noise", 0, 300);
    CHECK(stray > 0);
    CompiledGraph compiled = compileGraph(graph);
    CHECK(compiled.ok);
    CHECK(std::find(compiled.usedNodes.begin(), compiled.usedNodes.end(), stray) == compiled.usedNodes.end());
    CHECK(!contains(compiled.glsl, "vn("));

    const int macro = graph.addNode("macro", 0, 400);
    const int mix = graph.addNode("multiply", 100, 400);
    CHECK(graph.connect(macro, 0, mix, 0).empty());
    const GraphNode* out = nullptr;
    for (const GraphNode& node : graph.nodes) {
        if (node.type == "output") {
            out = &node;
        }
    }
    CHECK(out != nullptr);
    if (out) {
        CHECK(graph.connect(mix, 0, out->id, 0).empty());
    }
    compiled = compileGraph(graph);
    CHECK(compiled.ok);
    CHECK(!compiled.usesMacros);
    CHECK(contains(compiled.glsl, "uniform vec4 uSignals[32];"));
    CHECK(contains(compiled.glsl, "uSignals[0].x"));
    CHECK(compiled.inputs.signals.size() == 1 && compiled.inputs.signals[0].kind == NodeSignalKind::Macro && compiled.inputs.signals[0].number == 1);
}

void testLoops() {
    GraphDocument graph;
    const int a = graph.addNode("add", 0, 0);
    const int b = graph.addNode("multiply", 100, 0);
    const int c = graph.addNode("min", 200, 0);
    const int out = graph.addNode("output", 300, 0);
    CHECK(graph.connect(a, 0, b, 0).empty());
    CHECK(graph.connect(b, 0, c, 0).empty());
    CHECK(graph.connect(c, 0, out, 0).empty());
    CHECK(!graph.connect(c, 0, a, 0).empty());
    CHECK(contains(graph.connect(c, 0, a, 1), "loop"));
    CHECK(!graph.connect(a, 0, a, 0).empty());
    CHECK(graph.links.size() == 3);

    GraphDocument forced = graph;
    forced.links.push_back({c, 0, a, 0});
    const CompiledGraph compiled = compileGraph(forced);
    CHECK(!compiled.ok);
    CHECK(compiled.glsl.empty());
    CHECK(contains(compiled.firstError(), "loop"));
    CHECK(!compiled.errorFor(a).empty() || !compiled.errorFor(b).empty() || !compiled.errorFor(c).empty());

    std::string json = graphToJson(forced);
    GraphDocument loaded;
    std::string error;
    CHECK(!graphFromJson(json, loaded, error));
    CHECK(contains(error, "loop"));

    GraphDocument previous = newGraph("Feedback");
    const int prev = previous.addNode("previous", 0, 200);
    const int mix = previous.addNode("max", 100, 100);
    CHECK(previous.connect(prev, 0, mix, 0).empty());
    CHECK(previous.reaches(prev, mix));
    CHECK(!previous.reaches(mix, prev));
}

void testTypeErrors() {
    GraphDocument graph;
    const int uv = graph.addNode("uv", 0, 0);
    const int out = graph.addNode("output", 400, 0);
    const int hue = graph.addNode("hue", 200, 0);
    CHECK(contains(graph.connect(uv, 0, out, 0), "cannot be connected"));
    CHECK(contains(graph.connect(uv, 0, hue, 0), "cannot be connected"));
    CHECK(graph.links.empty());
    CHECK(!graph.connect(uv, 3, hue, 0).empty());
    CHECK(!graph.connect(uv, 0, hue, 9).empty());
    CHECK(!graph.connect(99, 0, hue, 0).empty());

    GraphDocument mixed;
    const int vec2 = mixed.addNode("vector2", 0, 0);
    const int colour = mixed.addNode("colour", 0, 100);
    const int add = mixed.addNode("add", 200, 0);
    const int result = mixed.addNode("output", 400, 0);
    CHECK(mixed.connect(vec2, 0, add, 0).empty());
    CHECK(mixed.connect(colour, 0, add, 1).empty());
    CHECK(mixed.connect(add, 0, result, 0).empty());
    const CompiledGraph compiled = compileGraph(mixed);
    CHECK(!compiled.ok);
    CHECK(contains(compiled.errorFor(add), "cannot be combined"));

    GraphDocument widened;
    const int c3 = widened.addNode("colour", 0, 0);
    const int pic = widened.addNode("picture", 0, 100);
    const int sum = widened.addNode("add", 200, 0);
    const int sink = widened.addNode("output", 400, 0);
    CHECK(widened.connect(c3, 0, sum, 0).empty());
    CHECK(widened.connect(pic, 0, sum, 1).empty());
    CHECK(widened.connect(sum, 0, sink, 0).empty());
    CHECK(compileGraph(widened).ok);

    GraphDocument floatToVec;
    const int number = floatToVec.addNode("number", 0, 0);
    const int hue2 = floatToVec.addNode("hue", 100, 0);
    const int alpha = floatToVec.addNode("makecoloura", 200, 0);
    const int sink2 = floatToVec.addNode("output", 300, 0);
    CHECK(floatToVec.connect(number, 0, hue2, 0).empty());
    CHECK(floatToVec.connect(hue2, 0, alpha, 0).empty());
    CHECK(floatToVec.connect(alpha, 0, sink2, 0).empty());
    const CompiledGraph conv = compileGraph(floatToVec);
    CHECK(conv.ok);
    CHECK(contains(conv.glsl, "vec3(n1_0)"));
}

void testOutputRules() {
    GraphDocument empty;
    CHECK(!compileGraph(empty).ok);
    CHECK(contains(compileGraph(empty).firstError(), "empty"));

    GraphDocument noOutput;
    noOutput.addNode("picture", 0, 0);
    const CompiledGraph missing = compileGraph(noOutput);
    CHECK(!missing.ok);
    CHECK(contains(missing.firstError(), "Output"));

    GraphDocument two = newGraph("Two");
    CHECK(two.addNode("output", 0, 0) < 0);
    two.nodes.push_back(GraphNode{50, "output", 0.0f, 0.0f, {}});
    fillNodeValues(*findNodeSpec("output"), two.nodes.back().values);
    const CompiledGraph several = compileGraph(two);
    CHECK(!several.ok);
    CHECK(contains(several.firstError(), "more than one"));

    GraphDocument unknown = newGraph("Unknown");
    unknown.nodes.push_back(GraphNode{60, "bogus", 0.0f, 0.0f, {}});
    const CompiledGraph bad = compileGraph(unknown);
    CHECK(!bad.ok);
    CHECK(contains(bad.errorFor(60), "Unknown node type"));
}

void testLimits() {
    GraphDocument graph;
    for (size_t i = 0; i < kMaxGraphNodes; ++i) {
        CHECK(graph.addNode("number", static_cast<float>(i), 0.0f) > 0);
    }
    CHECK(graph.addNode("number", 0, 0) < 0);
    CHECK(graph.nodes.size() == kMaxGraphNodes);

    GraphDocument chain;
    const int uv = chain.addNode("uv", 0, 100);
    const int blur = chain.addNode("blur", 100.0f, 200.0f);
    chain.setValue(blur, 2, 8.0f);
    CHECK(chain.connect(uv, 0, blur, 0).empty());
    const int sink = chain.addNode("output", 900, 0);
    CHECK(chain.connect(blur, 0, sink, 0).empty());
    const CompiledGraph limited = compileGraph(chain);
    CHECK(limited.ok);
    CHECK(limited.textureReads == 8);

    GraphDocument heavy;
    const int src = heavy.addNode("uv", 0, 0);
    const int out = heavy.addNode("output", 0, 200);
    int previousSum = -1;
    for (int i = 0; i < 9; ++i) {
        const int blur = heavy.addNode("blur", 0, 0);
        heavy.setValue(blur, 2, 8.0f);
        CHECK(heavy.connect(src, 0, blur, 0).empty());
        const int summer = heavy.addNode("add", 0, 0);
        CHECK(heavy.connect(blur, 0, summer, 0).empty());
        if (previousSum >= 0) {
            CHECK(heavy.connect(previousSum, 0, summer, 1).empty());
        }
        previousSum = summer;
    }
    CHECK(heavy.connect(previousSum, 0, out, 0).empty());
    const CompiledGraph over = compileGraph(heavy);
    CHECK(!over.ok);
    CHECK(over.textureReads == 72);
    CHECK(contains(over.firstError(), "limit"));

    GraphDocument links;
    const int number = links.addNode("number", 0, 0);
    std::vector<int> adds;
    for (int i = 0; i < 90; ++i) {
        adds.push_back(links.addNode("add", 0, 0));
    }
    size_t made = 0;
    for (size_t i = 0; i < adds.size(); ++i) {
        if (links.connect(number, 0, adds[i], 0).empty()) {
            ++made;
        }
        if (links.connect(number, 0, adds[i], 1).empty()) {
            ++made;
        }
    }
    CHECK(made == links.links.size());
    CHECK(links.links.size() <= kMaxGraphLinks);
    CHECK(links.links.size() == 180);
}

void testValues() {
    GraphDocument graph;
    const int c = graph.addNode("control", 0, 0);
    graph.setValue(c, 0, 20.0f);
    CHECK(graph.value(c, 0) == 16.0f);
    graph.setValue(c, 0, 2.4f);
    CHECK(graph.value(c, 0) == 2.0f);
    graph.setValue(c, 0, -3.0f);
    CHECK(graph.value(c, 0) == 1.0f);
    const int wave = graph.addNode("wave", 0, 0);
    graph.setValue(wave, 1, 5.0f);
    CHECK(graph.value(wave, 1) == 1.0f);
    graph.setValue(wave, 2, std::numeric_limits<float>::quiet_NaN());
    CHECK(graph.value(wave, 2) == 0.0f);
    graph.setValue(wave, 99, 1.0f);
    CHECK(graph.value(wave, 99) == 0.0f);
    graph.setValue(1234, 0, 1.0f);
    CHECK(graph.value(1234, 0) == 0.0f);

    CHECK(formatShaderFloat(1.0f) == "1.0");
    CHECK(formatShaderFloat(0.5f) == "0.5");
    CHECK(formatShaderFloat(-0.25f) == "(-0.25)");
    CHECK(contains(formatShaderFloat(0.00001f), "e"));
    CHECK(formatShaderFloat(std::numeric_limits<float>::infinity()) == "0.0");
    CHECK(formatShaderFloat(32.0f) == "32.0");
}

void testRemoveAndReplace() {
    GraphDocument graph = newGraph("Edit");
    const int out = graph.nodes[1].id;
    const int pic = graph.nodes[0].id;
    CHECK(graph.linkInto(out, 0) != nullptr);
    const int number = graph.addNode("number", 0, 0);
    CHECK(graph.connect(number, 0, out, 0).empty());
    CHECK(graph.links.size() == 1);
    CHECK(graph.linkInto(out, 0)->fromNode == number);
    CHECK(graph.disconnect(out, 0));
    CHECK(!graph.disconnect(out, 0));
    CHECK(graph.links.empty());
    CHECK(graph.connect(pic, 0, out, 0).empty());
    CHECK(graph.removeNode(pic));
    CHECK(graph.links.empty());
    CHECK(!graph.removeNode(pic));
    CHECK(graph.find(pic) == nullptr);
    const int again = graph.addNode("picture", 0, 0);
    CHECK(again != pic);
}

void testJsonErrors() {
    GraphDocument graph;
    std::string error;
    CHECK(!graphFromJson("not json", graph, error));
    CHECK(!error.empty());
    CHECK(!graphFromJson("[]", graph, error));
    CHECK(!graphFromJson("{\"format\":\"other\",\"version\":1,\"nodes\":[]}", graph, error));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"nodes\":[]}", graph, error));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":99,\"nodes\":[]}", graph, error));
    CHECK(contains(error, "newer"));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":0,\"nodes\":[]}", graph, error));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1}", graph, error));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"nothing\"}]}", graph, error));
    CHECK(contains(error, "Unknown node type"));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"picture\"},{\"id\":1,\"type\":\"uv\"}]}", graph, error));
    CHECK(contains(error, "twice"));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[{\"id\":0,\"type\":\"picture\"}]}", graph, error));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"output\"},{\"id\":2,\"type\":\"output\"}]}", graph, error));
    CHECK(contains(error, "more than one"));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"picture\"},{\"id\":2,\"type\":\"output\"}],\"links\":[{\"from\":1,\"fromPort\":0,\"to\":2,\"toPort\":0},{\"from\":1,\"fromPort\":0,\"to\":2,\"toPort\":0}]}", graph, error));
    CHECK(contains(error, "two connections"));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"picture\"},{\"id\":2,\"type\":\"output\"}],\"links\":[{\"from\":1,\"fromPort\":5,\"to\":2,\"toPort\":0}]}", graph, error));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"picture\"},{\"id\":2,\"type\":\"output\"}],\"links\":[{\"from\":9,\"fromPort\":0,\"to\":2,\"toPort\":0}]}", graph, error));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"picture\"}],\"links\":[{\"from\":\"a\"}]}", graph, error));
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":{}}", graph, error));
    CHECK(graph.nodes.empty());

    std::string nodes;
    for (size_t i = 0; i <= kMaxGraphNodes; ++i) {
        nodes += std::string(i ? "," : "") + "{\"id\":" + std::to_string(i + 1) + ",\"type\":\"number\"}";
    }
    CHECK(!graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[" + nodes + "]}", graph, error));
    CHECK(contains(error, "Too many nodes in the effect: 96"));

    std::string big = "{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[],\"pad\":\"" + std::string(kMaxGraphFileBytes, 'x') + "\"}";
    CHECK(!graphFromJson(big, graph, error));
    CHECK(contains(error, "256 KiB"));
}

void testJsonValues() {
    GraphDocument graph;
    std::string error;
    const std::string text =
        "{\"format\":\"nyrexvj-effect\",\"version\":1,\"name\":\"Test\","
        "\"controls\":[{\"label\":\"A very long label that goes past the limit\",\"value\":3},{\"label\":\"B\\u0001C\",\"value\":-1},{\"value\":\"x\"},5,{\"label\":\"ignored\"}],"
        "\"nodes\":[{\"id\":7,\"type\":\"wave\",\"x\":1e30,\"y\":\"a\",\"values\":[0,99,-99,\"x\",5,1,2,3]},{\"id\":9,\"type\":\"control\",\"values\":[7]}]}";
    CHECK(graphFromJson(text, graph, error));
    CHECK(graph.name == "Test");
    CHECK(graph.controls[0].label.size() <= kMaxGraphLabel);
    CHECK(graph.controls[0].value == 1.0f);
    CHECK(graph.controls[1].label == "BC");
    CHECK(graph.controls[1].value == 0.0f);
    CHECK(graph.controls[2].value == 0.5f);
    CHECK(graph.nodes.size() == 2);
    const GraphNode& wave = graph.nodes[0];
    CHECK(wave.id == 7);
    CHECK(wave.x == 100000.0f);
    CHECK(wave.y == 0.0f);
    CHECK(wave.values.size() == 4);
    CHECK(wave.values[1] == 1.0f);
    CHECK(wave.values[2] == 0.0f);
    CHECK(wave.values[3] == 0.0f);
    CHECK(graph.nodes[1].values.size() == 1);
    CHECK(graph.nodes[1].values[0] == 7.0f);
    CHECK(graph.nextId == 10);
    const int added = graph.addNode("number", 0, 0);
    CHECK(added == 10);

    GraphDocument shortValues;
    CHECK(graphFromJson("{\"format\":\"nyrexvj-effect\",\"version\":1,\"nodes\":[{\"id\":1,\"type\":\"blur\"}]}", shortValues, error));
    CHECK(shortValues.nodes[0].values.size() == 3);
    CHECK(shortValues.nodes[0].values[2] == 8.0f);
}

void testNames() {
    CHECK(isGraphFileName("a.nyxfx"));
    CHECK(isGraphFileName("My Effect.NYXFX"));
    CHECK(!isGraphFileName(".nyxfx"));
    CHECK(!isGraphFileName("a.glsl"));
    CHECK(!isGraphFileName("nyxfx"));
    CHECK(graphFileName("Abc") == "Abc.nyxfx");
    CHECK(graphEffectName("Abc") == "Node: Abc");
    std::string stem;
    CHECK(graphStemFromEffectName("Node: Abc", stem));
    CHECK(stem == "Abc");
    CHECK(!graphStemFromEffectName("Node: ", stem));
    CHECK(!graphStemFromEffectName("Tile", stem));
    CHECK(!graphStemFromEffectName("", stem));
    CHECK(!graphDirectory().empty());
}

void testPortNames() {
    for (const NodeSpec& spec : nodeCatalogue()) {
        std::set<std::string> inputs;
        for (const PortSpec& port : spec.inputs) {
            CHECK(inputs.insert(port.name).second);
        }
        std::set<std::string> outputs;
        for (const PortSpec& port : spec.outputs) {
            CHECK(outputs.insert(port.name).second);
        }
    }
    const NodeSpec* wave = findNodeSpec("wave");
    CHECK(wave != nullptr);
    if (wave) {
        CHECK(portNamed(wave->inputs, "Frequency") == 2);
        CHECK(portNamed(wave->outputs, "UV") == 0);
        CHECK(portNamed(wave->inputs, "Nothing") == -1);
    }
}


void testArrange() {
    for (const ExampleGraph& example : exampleGraphs()) {
        GraphDocument graph = example.build();
        const unsigned long long before = compileGraph(graph).hash;
        arrangeGraph(graph);
        CHECK(compileGraph(graph).hash == before);
        GraphDocument again = graph;
        arrangeGraph(again);
        CHECK(graph == again);
        for (size_t a = 0; a < graph.nodes.size(); ++a) {
            const NodeSpec* sa = findNodeSpec(graph.nodes[a].type);
            CHECK(sa != nullptr);
            if (!sa) {
                continue;
            }
            CHECK(graph.nodes[a].x >= 0.0f);
            CHECK(graph.nodes[a].y >= 0.0f);
            for (size_t b = a + 1; b < graph.nodes.size(); ++b) {
                const NodeSpec* sb = findNodeSpec(graph.nodes[b].type);
                if (!sb) {
                    continue;
                }
                const GraphNode& na = graph.nodes[a];
                const GraphNode& nb = graph.nodes[b];
                const bool apartX = na.x + kNodeWidth <= nb.x || nb.x + kNodeWidth <= na.x;
                const bool apartY = na.y + nodeHeight(*sa) <= nb.y || nb.y + nodeHeight(*sb) <= na.y;
                CHECK(apartX || apartY);
            }
        }
        for (const GraphLink& link : graph.links) {
            const GraphNode* from = graph.find(link.fromNode);
            const GraphNode* to = graph.find(link.toNode);
            CHECK(from != nullptr && to != nullptr);
            if (from && to) {
                CHECK(from->x < to->x);
            }
        }
    }
    GraphDocument empty;
    arrangeGraph(empty);
    CHECK(empty.nodes.empty());
    CHECK(nodeRowCount(*findNodeSpec("output")) >= 1);
    CHECK(nodeHeight(*findNodeSpec("wave")) > nodeHeight(*findNodeSpec("uv")));
}

void testFiles() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "nvj_node_files_test";
    std::error_code ec;
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);

    CHECK(scanGraphFiles(folder).empty());
    CHECK(sanitizeGraphName("A/B:C").find('/') == std::string::npos);
    CHECK(uniqueGraphName(folder, "Glow") == "Glow");
    CHECK(uniqueGraphName(folder, "") == "Effect");

    GraphDocument graph = exampleGraphs()[0].build();
    std::string error;
    CHECK(saveGraph(folder, "Glow", graph, error));
    CHECK(graphExists(folder, "Glow"));
    CHECK(!graphExists(folder, "Other"));
    CHECK(!graphExists(folder, ""));
    CHECK(uniqueGraphName(folder, "Glow") == "Glow 2");
    CHECK(saveGraph(folder, "Glow 2", graph, error));
    CHECK(uniqueGraphName(folder, "Glow") == "Glow 3");

    std::vector<GraphFileInfo> files = scanGraphFiles(folder);
    CHECK(files.size() == 2);
    if (files.size() == 2) {
        CHECK(files[0].stem == "Glow");
        CHECK(files[1].stem == "Glow 2");
        CHECK(files[0].bytes > 0);
    }

    GraphDocument loaded;
    CHECK(readGraphFile(graphPath(folder, "Glow"), loaded, error));
    CHECK(loaded.name == "Glow");
    CHECK(loaded.nodes.size() == graph.nodes.size());
    CHECK(loaded.links.size() == graph.links.size());
    CHECK(compileGraph(loaded).hash == compileGraph(graph).hash);

    CHECK(!saveGraph(folder, "", graph, error));
    CHECK(!error.empty());

    const fs::path exported = folder / "export" / "Shared.nyxfx";
    CHECK(exportGraph(folder, "Glow", exported, error));
    CHECK(fs::is_regular_file(exported));
    CHECK(!exportGraph(folder, "Missing", exported, error));
    CHECK(!exportGraph(folder, "Glow", fs::path(), error));

    std::string imported;
    CHECK(importGraph(folder, exported, imported, error));
    CHECK(imported == "Glow 3");
    CHECK(graphExists(folder, "Glow 3"));
    CHECK(scanGraphFiles(folder).size() == 3);

    {
        std::ofstream broken(folder / "Broken.nyxfx", std::ios::binary);
        broken << "{ not json";
    }
    GraphDocument rejected;
    CHECK(!readGraphFile(folder / "Broken.nyxfx", rejected, error));
    CHECK(!error.empty());
    CHECK(!importGraph(folder, folder / "Broken.nyxfx", imported, error));
    CHECK(!readGraphFile(folder / "None.nyxfx", rejected, error));

    {
        std::ofstream big(folder / "Big.nyxfx", std::ios::binary);
        big << std::string(kMaxGraphFileBytes + 10, ' ');
    }
    CHECK(!readGraphFile(folder / "Big.nyxfx", rejected, error));
    CHECK(error.find("256 KiB") != std::string::npos);

    {
        std::ofstream other(folder / "notes.txt", std::ios::binary);
        other << "x";
    }
    CHECK(scanGraphFiles(folder).size() == 5);

    CHECK(deleteGraph(folder, "Glow 3", error));
    CHECK(!graphExists(folder, "Glow 3"));
    CHECK(!deleteGraph(folder, "Glow 3", error));

    const fs::path examples = folder / "examples";
    const int written = writeExampleGraphs(examples);
    CHECK(written == static_cast<int>(exampleGraphs().size()));
    CHECK(writeExampleGraphs(examples) == 0);
    for (const GraphFileInfo& file : scanGraphFiles(examples)) {
        GraphDocument example;
        CHECK(readGraphFile(file.path, example, error));
        CHECK(compileGraph(example).ok);
    }

    fs::remove_all(folder, ec);
}

}

void testCodeNodeAndMonitor() {
    GraphDocument graph = newGraph("code test");
    int out = -1;
    int picture = -1;
    for (const GraphNode& node : graph.nodes) {
        if (node.type == "output") {
            out = node.id;
        }
        if (node.type == "picture") {
            picture = node.id;
        }
    }
    const int code = graph.addNode("code", 100.0f, 0.0f);
    CHECK(code > 0 && out > 0);
    graph.disconnect(out, 0);
    CHECK(graph.connect(code, 0, out, 0).empty());
    CompiledGraph compiled = compileGraph(graph);
    CHECK(compiled.ok);
    CHECK(contains(compiled.glsl, "vec4 nodeCode" + std::to_string(code) + "(vec2 uv, vec4 colour, float a, float b)"));
    CHECK(contains(compiled.glsl, "return colour;"));
    graph.find(code)->code = "return colour * a;";
    compiled = compileGraph(graph);
    CHECK(compiled.ok && contains(compiled.glsl, "return colour * a;"));
    graph.find(code)->code = "#define X 1\nreturn colour;";
    CHECK(!compileGraph(graph).ok);
    graph.find(code)->code = "colour.r = 1.0;";
    CHECK(!compileGraph(graph).ok);
    graph.find(code)->code = "return colour * b;";
    graph.find(code)->color = 3;
    GraphDocument back;
    std::string error;
    CHECK(graphFromJson(graphToJson(graph), back, error));
    CHECK(back.find(code) != nullptr && back.find(code)->code == "return colour * b;" && back.find(code)->color == 3);
    if (picture > 0) {
        MonitorPlace place;
        place.node = picture;
        const CompiledGraph watched = compileMonitorFile(graph, place);
        CHECK(watched.ok && watched.shown == PortType::Vec4);
        const ShaderSource prepared = prepareShaderSource(watched.shaderFile);
        CHECK(prepared.ok && prepared.plan && prepared.plan->monitor);
        place.node = 9999;
        CHECK(!compileMonitorFile(graph, place).ok);
        CHECK(nodeCost(*findNodeSpec("picture"), *graph.find(picture)) >= 1);
    }
}

int addAt(GraphDocument& graph, const char* type, float x = 0.0f) {
    return graph.addNode(type, x, 0.0f);
}

void setConst(GraphDocument& graph, int node, size_t index, float value) {
    const NodeSpec* spec = findNodeSpec(graph.find(node)->type);
    graph.setValue(node, spec->inputs.size() + index, value);
}

void testPassesAndSources() {
    GraphDocument effect;
    effect.name = "Passes";
    const int picture = addAt(effect, "picture");
    const int pass = addAt(effect, "pass", 200.0f);
    const int back = addAt(effect, "pass_read", 200.0f);
    const int mix = addAt(effect, "mix", 400.0f);
    const int out = addAt(effect, "output", 600.0f);
    CHECK(effect.connect(picture, 0, mix, 0).empty());
    CHECK(effect.connect(back, 0, mix, 1).empty());
    CHECK(effect.connect(mix, 0, pass, 0).empty());
    CHECK(effect.connect(pass, 0, out, 0).empty());
    setConst(effect, pass, 1, 0.5f);
    CHECK(graphUsesPasses(effect));
    const CompiledGraph made = compileGraph(effect);
    CHECK(made.ok);
    CHECK(made.passCount == 2);
    CHECK(contains(made.shaderFile, "#pragma nyrexvj filter"));
    CHECK(contains(made.shaderFile, "#pragma nyrexvj buffer a scale 0.5"));
    CHECK(contains(made.shaderFile, "#pragma nyrexvj channel 0 picture"));
    CHECK(contains(made.shaderFile, "#pragma nyrexvj channel 1 buffer a"));
    const ShaderSource prepared = prepareShaderSource(made.shaderFile);
    CHECK(prepared.ok && prepared.plan && prepared.plan->filter && prepared.plan->passes.size() == 2);

    GraphDocument twice = effect;
    const int second = addAt(twice, "pass", 300.0f);
    CHECK(twice.find(second) != nullptr);
    CHECK(!compileGraph(twice).ok);
    CHECK(contains(compileGraph(twice).firstError(), "its own buffer: A"));

    GraphDocument lonely = effect;
    setConst(lonely, back, 0, 2.0f);
    CHECK(!compileGraph(lonely).ok);
    CHECK(contains(compileGraph(lonely).firstError(), "into this buffer: C"));

    GraphDocument feedback = effect;
    const int previous = addAt(feedback, "previous", 100.0f);
    feedback.disconnect(mix, 0);
    CHECK(feedback.connect(previous, 0, mix, 0).empty());
    const CompiledGraph kept = compileGraph(feedback);
    CHECK(kept.ok && kept.inputs.previous && contains(kept.shaderFile, "uniform sampler2D uPrev;"));

    GraphDocument source = newSourceGraph("Rings");
    CHECK(source.mode == GraphMode::Source);
    const CompiledGraph sourced = compileGraph(source);
    CHECK(sourced.ok);
    CHECK(contains(sourced.shaderFile, "#pragma nyrexvj alpha"));
    CHECK(!contains(sourced.shaderFile, "filter"));
    const ShaderSource plain = prepareShaderSource(sourced.shaderFile);
    CHECK(plain.ok && plain.plan && !plain.plan->filter && plain.plan->passes.size() == 1);
    GraphDocument withPicture = source;
    const int needsPicture = addAt(withPicture, "picture");
    CHECK(withPicture.find(needsPicture) != nullptr);
    withPicture.disconnect(withPicture.nodes.back().id, 0);
    const int sink = withPicture.nodes[2].id;
    withPicture.disconnect(sink, 0);
    CHECK(withPicture.connect(needsPicture, 0, sink, 0).empty());
    CHECK(!compileGraph(withPicture).ok);

    GraphDocument delayed = newSourceGraph("Delay");
    const int level = addAt(delayed, "audio");
    const int delay = addAt(delayed, "delay", 100.0f);
    const int gain = addAt(delayed, "multiply", 300.0f);
    const int sinkNode = delayed.nodes[2].id;
    const int palette = delayed.nodes[1].id;
    CHECK(delayed.connect(level, 3, delay, 0).empty());
    delayed.disconnect(sinkNode, 0);
    CHECK(delayed.connect(palette, 0, gain, 0).empty());
    CHECK(delayed.connect(delay, 0, gain, 1).empty());
    CHECK(delayed.connect(gain, 0, sinkNode, 0).empty());
    const CompiledGraph slow = compileGraph(delayed);
    CHECK(slow.ok);
    CHECK(contains(slow.shaderFile, "#pragma nyrexvj buffer d scale 0.25"));
    CHECK(contains(slow.shaderFile, "texelFetch(nvjSelf"));
    CHECK(prepareShaderSource(slow.shaderFile).ok);

    GraphDocument back2;
    std::string error;
    CHECK(graphFromJson(graphToJson(source), back2, error));
    CHECK(back2.mode == GraphMode::Source);
    GraphMode mode = GraphMode::Effect;
    CHECK(graphFileModeOf(graphFileNameFor("x", GraphMode::Mixer), mode) && mode == GraphMode::Mixer);
    CHECK(graphFileModeOf("Rings.NYXSRC", mode) && mode == GraphMode::Source);
    CHECK(!graphFileModeOf("Rings.glsl", mode));
}

void testCollections() {
    GraphDocument graph;
    for (const NodeSpec& spec : nodeCatalogue()) {
        if (std::string(spec.id) == "collection") {
            graph = catalogueGraphs(spec).front();
        }
    }
    CHECK(!graph.nodes.empty());
    const CompiledGraph made = compileGraph(graph);
    CHECK(made.ok);
    CHECK(contains(made.glsl, "vec4 nvjCollect"));
    CHECK(contains(made.glsl, "const float nvjIndex = 0.0;"));
    GraphDocument again;
    std::string error;
    CHECK(graphFromJson(graphToJson(graph), again, error));
    CHECK(again == graph);
    int collection = -1;
    for (const GraphNode& node : again.nodes) {
        if (node.type == "collection") {
            collection = node.id;
        }
    }
    CHECK(collection > 0 && !again.find(collection)->ref.empty());
    CHECK(refreshGroupNodes(again) == 0 && again.find(collection)->type == "collection");
    CHECK(pruneSubgraphs(again) == 0);

    GraphDocument broken = graph;
    broken.subgraphs.front().addNode("sub_in_float", 0.0f, 300.0f);
    CHECK(!compileGraph(broken).ok);
    CHECK(contains(compileGraph(broken).firstError(), "Group Inputs"));
    GraphDocument missing = graph;
    missing.find(collection)->ref = "Nothing";
    CHECK(!compileGraph(missing).ok);
}

GraphDocument stampBody(const std::string& name, const std::string& nested, int copies) {
    GraphDocument body;
    body.name = name;
    int last = -1;
    for (int i = 0; i < copies; ++i) {
        const int node = body.addNode(nested.empty() ? "noise" : "collection", static_cast<float>(i) * 40.0f, 0.0f);
        if (!nested.empty()) {
            body.find(node)->ref = nested;
        }
        last = node;
    }
    int shown = last;
    if (nested.empty()) {
        const int colour = body.addNode("makecolour", 200.0f, 0.0f);
        shown = body.addNode("makecoloura", 400.0f, 0.0f);
        CHECK(body.connect(last, 0, colour, 0).empty() && body.connect(colour, 0, shown, 0).empty());
    }
    const int out = body.addNode("sub_out_vec4", 600.0f, 0.0f);
    CHECK(body.connect(shown, 0, out, 0).empty());
    return body;
}

void testNestedCollections() {
    GraphDocument graph;
    graph.name = "Nested";
    graph.subgraphs.push_back(stampBody("Dot", "", 1));
    graph.subgraphs.push_back(stampBody("Row", "Dot", 1));
    const int first = graph.addNode("collection", 0.0f, 0.0f);
    const int second = graph.addNode("collection", 0.0f, 200.0f);
    graph.find(first)->ref = "Row";
    graph.find(second)->ref = "Row";
    const int sum = graph.addNode("add", 200.0f, 0.0f);
    const int output = graph.addNode("output", 400.0f, 0.0f);
    CHECK(graph.connect(first, 0, sum, 0).empty() && graph.connect(second, 0, sum, 1).empty() && graph.connect(sum, 0, output, 0).empty());
    const CompiledGraph made = compileGraph(graph);
    CHECK(made.ok);
    std::set<std::string> defined;
    int calls = 0;
    const std::string mark = "nvjCollect";
    for (size_t at = made.glsl.find(mark); at != std::string::npos; at = made.glsl.find(mark, at + mark.size())) {
        const std::string name = made.glsl.substr(at, made.glsl.find('(', at) - at);
        if (at >= 5 && made.glsl.compare(at - 5, 5, "vec4 ") == 0) {
            CHECK(defined.insert(name).second);
        } else {
            CHECK(defined.count(name) == 1);
            ++calls;
        }
    }
    CHECK(defined.size() == 4 && calls == 4);
}

void testHugeCollections() {
    GraphDocument graph;
    graph.name = "Huge";
    const int copies = static_cast<int>(kMaxGraphNodes) - 4;
    graph.subgraphs.push_back(stampBody("Dot", "", copies));
    GraphDocument chain = stampBody("Dot", "", copies);
    for (int i = 1; i < copies; ++i) {
        const int add = i + 1;
        chain.find(add)->type = "add";
        chain.find(add)->values.clear();
        CHECK(chain.connect(i, 0, add, 0).empty());
    }
    graph.subgraphs.front() = chain;
    GraphDocument rows = stampBody("Row", "Dot", copies);
    for (int i = 1; i < copies; ++i) {
        CHECK(rows.connect(i, 0, i + 1, 0).empty() || true);
    }
    graph.subgraphs.push_back(rows);
    std::vector<int> stamps;
    for (int i = 0; i < copies / 2; ++i) {
        const int node = graph.addNode("collection", 0.0f, static_cast<float>(i) * 40.0f);
        graph.find(node)->ref = "Row";
        stamps.push_back(node);
    }
    int last = stamps.front();
    for (size_t i = 1; i < stamps.size(); ++i) {
        const int add = graph.addNode("add", 200.0f, static_cast<float>(i) * 40.0f);
        CHECK(graph.connect(last, 0, add, 0).empty() && graph.connect(stamps[i], 0, add, 1).empty());
        last = add;
    }
    const int output = graph.addNode("output", 400.0f, 0.0f);
    CHECK(graph.connect(last, 0, output, 0).empty());
    CHECK(graphToJson(graph).size() < 256u * 1024u);
    const auto start = std::chrono::steady_clock::now();
    const CompiledGraph made = compileGraph(graph);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("huge collections: %.2f s, %zu bytes, %s\n", seconds, made.glsl.size(), made.ok ? "ok" : made.firstError().c_str());
    CHECK(!made.ok);
    CHECK(seconds < 2.0);
}

void testLibraryKeepsUnchangedGraphs() {
    const std::filesystem::path data = std::filesystem::temp_directory_path() / "nvj_node_library";
    std::error_code ec;
    std::filesystem::remove_all(data, ec);
    std::filesystem::create_directories(data, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", data.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", data.string().c_str(), 1);
#endif
    GraphDocument plain;
    GraphDocument memory;
    for (const ExampleGraph& example : exampleGraphs()) {
        if (std::string(example.name) == "Kick Pulse") {
            plain = example.build();
        } else if (std::string(example.name) == "Colour per Beat") {
            memory = example.build();
        }
    }
    CHECK(!compileGraph(memory).shaderFile.empty() && compileGraph(plain).shaderFile.empty());
    std::string error;
    CHECK(saveGraph(graphsFolder(), "Kept plain", plain, error) && saveGraph(graphsFolder(), "Kept memory", memory, error));
    refreshNodeEffects();
    const int plainIndex = effectIndexByName(graphEffectName("Kept plain"));
    const int memoryIndex = effectIndexByName(graphEffectName("Kept memory"));
    CHECK(plainIndex >= 0 && memoryIndex >= 0);
    CHECK(refreshNodeEffects(graphEffectName("Kept plain")).changed.empty());
    CHECK(refreshNodeEffects(graphEffectName("Kept memory")).changed.empty());
    memory.nodes.front().x += 16.0f;
    CHECK(saveGraph(graphsFolder(), "Kept memory", memory, error));
    CHECK(refreshNodeEffects(graphEffectName("Kept memory")).changed.empty());
    CHECK(effectLibrary()[static_cast<size_t>(memoryIndex)].plan != nullptr);
    for (GraphNode& node : memory.nodes) {
        if (node.type == "saturation") {
            node.values[1] = 0.5f;
        }
    }
    CHECK(saveGraph(graphsFolder(), "Kept memory", memory, error));
    CHECK(refreshNodeEffects(graphEffectName("Kept memory")).changed == std::vector<size_t>{static_cast<size_t>(memoryIndex)});
    std::filesystem::remove_all(data, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", "");
#else
    unsetenv("NYREXVJ_DATA_DIR");
#endif
}

void testMixerAndCodeHeader() {
    GraphDocument mixer = newMixerGraph("Half");
    const CompiledGraph made = compileGraph(mixer);
    CHECK(made.ok && made.shaderFile.empty());
    CHECK(contains(made.glsl, "nvjMixLayer") && contains(made.glsl, "nvjMixBase"));
    GraphDocument wrong = mixer;
    wrong.mode = GraphMode::Effect;
    CHECK(!compileGraph(wrong).ok);

    std::string error;
    const std::vector<CodeInput> inputs = codeHeaderInputs("/*{ \"INPUTS\": [ {\"NAME\": \"amount\", \"TYPE\": \"float\", \"MIN\": 0, \"MAX\": 2, \"DEFAULT\": 1}, {\"NAME\": \"flip\", \"TYPE\": \"bool\", \"DEFAULT\": true} ] }*/\nreturn colour * amount;", error);
    CHECK(error.empty() && inputs.size() == 2);
    CHECK(inputs.size() == 2 && inputs[0].name == "amount" && inputs[0].maximum == 2.0f && inputs[0].value == 0.5f && inputs[1].value == 1.0f);
    codeHeaderInputs("/*{ \"INPUTS\": [ {\"NAME\": \"uv\", \"TYPE\": \"float\"} ] }*/", error);
    CHECK(!error.empty());
    codeHeaderInputs("/*{ not json }*/", error);
    CHECK(!error.empty());
    codeHeaderInputs("/*{ \"INPUTS\": [ {\"NAME\": \"a1\", \"TYPE\": \"image\"} ] }*/", error);
    CHECK(!error.empty());
    CHECK(stripCodeHeader("/*{ }*/\nreturn colour;") == "\nreturn colour;");

    GraphDocument graph = newGraph("Code");
    int out = -1;
    for (const GraphNode& node : graph.nodes) {
        if (node.type == "output") {
            out = node.id;
        }
    }
    const int code = graph.addNode("code", 0.0f, 0.0f);
    graph.disconnect(out, 0);
    CHECK(graph.connect(code, 0, out, 0).empty());
    graph.find(code)->code = "/*{ \"INPUTS\": [ {\"NAME\": \"amount\", \"TYPE\": \"float\", \"MIN\": 0, \"MAX\": 2} ] }*/\nreturn IMG_NORM_PIXEL(inputImage, isf_FragNormCoord) * amount;";
    const CompiledGraph coded = compileGraph(graph);
    CHECK(coded.ok);
    CHECK(contains(coded.glsl, "float amount = 1.0;"));
    CHECK(contains(coded.glsl, "texture(uTex, isf_FragNormCoord)"));
    graph.find(code)->code = "/*{ \"INPUTS\": 3 }*/ return colour;";
    CHECK(!compileGraph(graph).ok);

    GraphDocument path = newGraph("Path");
    int pathOut = -1;
    for (const GraphNode& node : path.nodes) {
        if (node.type == "output") {
            pathOut = node.id;
        }
    }
    const int line = path.addNode("path", 0.0f, 0.0f);
    const int stroke = path.addNode("stroke", 200.0f, 0.0f);
    path.disconnect(pathOut, 0);
    CHECK(path.connect(line, 0, stroke, 0).empty());
    CHECK(path.connect(stroke, 0, pathOut, 0).empty());
    setConst(path, line, 13, 0.75f);
    const CompiledGraph drawn = compileGraph(path);
    CHECK(drawn.ok);
    CHECK(contains(drawn.glsl, "0.75"));
    CHECK(!contains(drawn.glsl, "{c1"));
}

void testControlLookAndAbout() {
    GraphDocument graph = newGraph("Look");
    graph.controls[0] = {"Size", 0.25f, GraphControlKind::Slider, 2, 0.0f, 400.0f, "Shape"};
    graph.controls[1] = {"Strobe", 1.0f, GraphControlKind::Switch, 0, 0.0f, 1.0f, ""};
    graph.controls[2] = {"Hit", 0.0f, GraphControlKind::Trigger, 0, 0.0f, 1.0f, "Shape"};
    graph.author = "NyrexFur";
    graph.credits = "Thanks to the testers";
    graph.license = "CC BY 4.0";
    graph.locked = true;
    GraphDocument loaded;
    std::string error;
    CHECK(graphFromJson(graphToJson(graph), loaded, error));
    CHECK(loaded.controls[0] == graph.controls[0] && loaded.controls[1] == graph.controls[1] && loaded.controls[2] == graph.controls[2]);
    CHECK(loaded.author == "NyrexFur" && loaded.credits == "Thanks to the testers" && loaded.license == "CC BY 4.0" && loaded.locked);
    CHECK(formatControlValue(graph.controls[0], 0.5f) == "200 px");
    CHECK(formatControlValue(graph.controls[1], 0.7f) == "on");
    GraphControl degrees{"Turn", 0.5f, GraphControlKind::Slider, 3, -1.0f, 1.0f, ""};
    CHECK(formatControlValue(degrees, 1.0f) == "1.0\xC2\xB0");
    const std::string plain = graphToJson(newGraph("Plain"));
    CHECK(plain.find("\"author\"") == std::string::npos && plain.find("\"unit\"") == std::string::npos);
}

std::string shortNumber(float value) {
    char text[32];
    std::snprintf(text, sizeof(text), "%g", static_cast<double>(value));
    return text;
}

std::string portNames(const std::vector<PortSpec>& ports) {
    std::string text;
    for (const PortSpec& port : ports) {
        text += (text.empty() ? "" : ", ") + std::string(port.name);
    }
    return text.empty() ? "-" : text;
}

std::string optionNames(const NodeSpec& spec) {
    std::string text;
    for (const ConstSpec& option : spec.consts) {
        text += (text.empty() ? "" : "; ") + std::string(option.name) + " (" + (option.choices != nullptr ? std::string(option.choices) : shortNumber(option.minimum) + " to " + shortNumber(option.maximum) + (option.integer ? ", whole numbers" : "")) + ")";
    }
    return text.empty() ? "-" : text;
}

std::string catalogueTable() {
    std::vector<std::string> categories = nodeCategories();
    categories.push_back("Output");
    std::string text;
    for (const std::string& category : categories) {
        text += (text.empty() ? "### " : "\n### ") + category + "\n\n| Node | What it does | Inputs | Options | Outputs |\n| --- | --- | --- | --- | --- |\n";
        for (const NodeSpec& spec : nodeCatalogue()) {
            if (category == spec.category) {
                text += "| " + std::string(spec.title) + " | " + nodeDescription(spec.id) + " | " + portNames(spec.inputs) + " | " + optionNames(spec) + " | " + portNames(spec.outputs) + " |\n";
            }
        }
    }
    return text;
}

void testDocumentation() {
    if (const char* target = std::getenv("NYREXVJ_NODE_TABLE")) {
        std::ofstream(target, std::ios::binary) << catalogueTable();
    }
    std::ifstream in(std::filesystem::path(NYREXVJ_DOCS) / "NODES.md", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    for (const NodeSpec& spec : nodeCatalogue()) {
        CHECK(nodeDescription(spec.id)[0] != '\0');
        CHECK(contains(text, "| " + std::string(spec.title) + " | "));
    }
    for (const ExampleGraph& example : exampleGraphs()) {
        CHECK(contains(text, "| " + std::string(example.name) + " | "));
    }
}

void testCarriedFiles() {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "nvj_node_carry_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    const fs::path mine = root / "mine" / "nodes";
    const fs::path luts = root / "mine" / "luts";
    const fs::path pictures = root / "pictures";
    const fs::path other = root / "other" / "nodes";
    const fs::path otherLuts = root / "other" / "luts";
    for (const fs::path& folder : {mine, luts, pictures / "a", pictures / "b", other, otherLuts}) {
        fs::create_directories(folder, ec);
    }
    const auto write = [](const fs::path& file, const std::string& text) { std::ofstream(file, std::ios::binary) << text; };
    const auto read = [](const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    const auto text = [](const fs::path& path) {
        const std::u8string name = path.u8string();
        return std::string(name.begin(), name.end());
    };
    const auto place = [](const std::string& name) { return fs::path(std::u8string(name.begin(), name.end())); };
    write(pictures / "a" / "logo.png", "first");
    write(pictures / "b" / "logo.png", "second");
    write(pictures / "a" / "notes.txt", "private");
    write(luts / "warm.cube", "lut");

    GraphDocument graph = newGraph("Sign");
    const auto add = [&graph](const char* type, const std::string& code) {
        const int id = graph.addNode(type, 0.0f, 0.0f);
        graph.find(id)->code = code;
        return id;
    };
    const int first = add("image", text(pictures / "a" / "logo.png"));
    const int second = add("image", text(pictures / "b" / "logo.png"));
    const int again = add("image", text(pictures / "a" / "logo.png"));
    const int gone = add("image", "/nowhere/at/all.png");
    const int notes = add("image", text(pictures / "a" / "notes.txt"));
    add("lut", "warm.cube");
    std::string error;
    CHECK(saveGraph(mine, "Sign", graph, error));

    const fs::path parcel = root / "parcel";
    CHECK(exportGraph(mine, "Sign", parcel / "Sign.nyxfx", error, luts));
    GraphDocument sent;
    CHECK(readGraphFile(parcel / "Sign.nyxfx", sent, error));
    CHECK(sent.find(first)->code == "Sign files/logo.png");
    CHECK(sent.find(second)->code == "Sign files/logo 2.png");
    CHECK(sent.find(again)->code == sent.find(first)->code);
    CHECK(sent.find(gone)->code == "/nowhere/at/all.png");
    CHECK(sent.find(notes)->code == text(pictures / "a" / "notes.txt"));
    CHECK(read(parcel / "Sign files" / "logo.png") == "first");
    CHECK(read(parcel / "Sign files" / "logo 2.png") == "second");
    CHECK(read(parcel / "Sign files" / "warm.cube") == "lut");
    CHECK(!fs::exists(parcel / "Sign files" / "notes.txt"));
    CHECK(exportGraph(mine, "Sign", parcel / "Sign.nyxfx", error, luts));
    CHECK(!fs::exists(parcel / "Sign files" / "logo 3.png"));

    std::string name;
    CHECK(importGraph(other, parcel / "Sign.nyxfx", name, error, otherLuts));
    CHECK(name == "Sign");
    GraphDocument got;
    CHECK(readGraphFile(findGraphPath(other, name), got, error));
    CHECK(place(got.find(first)->code) == other / "Sign files" / "logo.png");
    CHECK(place(got.find(second)->code) == other / "Sign files" / "logo 2.png");
    CHECK(got.find(again)->code == got.find(first)->code);
    CHECK(read(place(got.find(first)->code)) == "first");
    CHECK(read(place(got.find(second)->code)) == "second");
    CHECK(read(otherLuts / "warm.cube") == "lut");

    write(otherLuts / "warm.cube", "own");
    CHECK(importGraph(other, parcel / "Sign.nyxfx", name, error, otherLuts));
    CHECK(name == "Sign 2");
    CHECK(read(other / "Sign 2 files" / "logo.png") == "first");
    CHECK(read(otherLuts / "warm.cube") == "own");

    CHECK(importGraph(other, mine / "Sign.nyxfx", name, error));
    CHECK(readGraphFile(findGraphPath(other, name), got, error));
    CHECK(got.find(first)->code == graph.find(first)->code);

    GraphDocument kept = graph;
    CHECK(keepGraphFiles(kept, mine, "Sign", luts) == 3);
    CHECK(place(kept.find(first)->code) == mine / "Sign files" / "logo.png");
    CHECK(place(kept.find(second)->code) == mine / "Sign files" / "logo 2.png");
    CHECK(read(mine / "Sign files" / "warm.cube") == "lut");
    const GraphDocument before = kept;
    keepGraphFiles(kept, mine, "Sign", {});
    CHECK(kept == before);

    const fs::path folder = "x";
    CHECK(pictureBeside(folder, "C:\\Users\\me\\Sign files\\logo.png") == folder / "Sign files" / "logo.png");
    CHECK(pictureBeside(folder, "/home/me/Sign files/logo.png") == folder / "Sign files" / "logo.png");
    CHECK(pictureBeside(folder, "Sign files/logo.png") == folder / "Sign files" / "logo.png");
    CHECK(pictureBeside(folder, "logo.png").empty());
    CHECK(pictureBeside(folder, "/logo.png").empty());
    CHECK(pictureBeside(folder, "../logo.png").empty());
    CHECK(pictureBeside(folder, "files/..").empty());
    CHECK(pictureBeside(folder, "C:\\logo.png").empty());
    CHECK(pictureBeside(folder, "").empty());
    fs::remove_all(root, ec);
}

int main() {
    testControlLookAndAbout();
    testPassesAndSources();
    testCollections();
    testNestedCollections();
    testHugeCollections();
    testLibraryKeepsUnchangedGraphs();
    testMixerAndCodeHeader();
    testCodeNodeAndMonitor();
    testCatalogue();
    testPortNames();
    testBasicCompile();
    testEveryCatalogueNodeCompiles();
    testExamples();
    testDeterminismAndCache();
    testUnusedNodesAndFlags();
    testLoops();
    testTypeErrors();
    testOutputRules();
    testLimits();
    testValues();
    testRemoveAndReplace();
    testJsonErrors();
    testJsonValues();
    testNames();
    testArrange();
    testFiles();
    testCarriedFiles();
    testDocumentation();
    return testing::finish();
}
