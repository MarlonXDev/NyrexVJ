#include "check.hpp"

#include "control/node_signals.hpp"
#include "core/node_compile.hpp"
#include "core/node_edit.hpp"
#include "core/node_graph.hpp"
#include "core/node_inputs.hpp"
#include "core/node_transition.hpp"
#include "core/node_values.hpp"
#include "render/shader_source.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace nvj;

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

bool close(float a, float b, float slack = 1.0e-4f) {
    return std::fabs(a - b) <= slack;
}

int outputOf(GraphDocument& graph) {
    for (const GraphNode& node : graph.nodes) {
        if (node.type == "output") {
            return node.id;
        }
    }
    return graph.addNode("output", 900.0f, 0.0f);
}

void constant(GraphDocument& graph, int node, size_t index, float value) {
    const NodeSpec* spec = findNodeSpec(graph.find(node)->type);
    graph.setValue(node, spec->inputs.size() + index, value);
}

GraphDocument kindOf(GraphMode mode) {
    switch (mode) {
    case GraphMode::Transition:
        return newTransitionGraph("Kind");
    case GraphMode::Mixer:
        return newMixerGraph("Kind");
    case GraphMode::Source:
        return newSourceGraph("Kind");
    default:
        return newGraph("Kind");
    }
}

void joinIn(GraphDocument& graph, int node, int port) {
    const int out = outputOf(graph);
    const GraphLink before = *graph.linkInto(out, 0);
    const int add = graph.addNode("add", 700.0f, 0.0f);
    CHECK(graph.connect(before.fromNode, before.fromPort, add, 0).empty());
    CHECK(graph.connect(node, port, add, 1).empty());
    CHECK(graph.connect(add, 0, out, 0).empty());
}

void testSignalsEverywhere() {
    for (GraphMode mode : {GraphMode::Effect, GraphMode::Source, GraphMode::Transition, GraphMode::Mixer}) {
        GraphDocument graph = kindOf(mode);
        const int macro = graph.addNode("macro", 0.0f, 0.0f);
        constant(graph, macro, 0, 7.0f);
        const int note = graph.addNode("midi_note", 0.0f, 0.0f);
        constant(graph, note, 0, 64.0f);
        constant(graph, note, 1, 3.0f);
        const int osc = graph.addNode("osc_address", 0.0f, 0.0f);
        graph.find(osc)->code = "track/1/level";
        const int text = graph.addNode("text_picture", 0.0f, 0.0f);
        graph.find(text)->code = "Hallo \xC3\xA4 // /* \"x\" */";
        joinIn(graph, macro, 0);
        joinIn(graph, note, 1);
        joinIn(graph, osc, 0);
        joinIn(graph, text, 0);
        const CompiledGraph made = compileGraph(graph);
        if (!made.ok) {
            std::fprintf(stderr, "mode %d: %s\n", static_cast<int>(mode), made.firstError().c_str());
        }
        CHECK(made.ok);
        CHECK(made.inputs.signals.size() == 3 && made.inputs.pictures.size() == 1);
        std::string file = made.shaderFile;
        if (mode == GraphMode::Transition) {
            const CompiledTransition transition = compileTransitionGraph(graph, "Kind");
            CHECK(transition.ok);
            file = transition.source;
        }
        if (file.empty()) {
            CHECK(contains(made.glsl, "uSignals[") && contains(made.glsl, "uNodePicture0"));
            continue;
        }
        const ShaderSource prepared = prepareShaderSource(file);
        if (!prepared.ok) {
            std::fprintf(stderr, "mode %d: %s\n", static_cast<int>(mode), prepared.error.c_str());
        }
        CHECK(prepared.ok && prepared.plan);
        if (prepared.plan) {
            CHECK(prepared.plan->node == made.inputs);
            CHECK(prepared.plan->node.pictures[0].name == graph.find(text)->code);
            bool heard = false;
            for (const NodeSignal& signal : prepared.plan->node.signals) {
                heard = heard || (signal.kind == NodeSignalKind::OscAddress && signal.name == "/track/1/level" && signal.number == 1);
            }
            CHECK(heard);
        }
    }
}

void testPassesTakeLivePictures() {
    GraphDocument graph = newGraph("Passes");
    const int out = outputOf(graph);
    const int camera = graph.addNode("camera_picture", 0.0f, 0.0f);
    constant(graph, camera, 0, 2.0f);
    const int file = graph.addNode("image", 0.0f, 0.0f);
    graph.find(file)->code = "/tmp/some picture.png";
    const int lut = graph.addNode("lut", 0.0f, 0.0f);
    graph.find(lut)->code = "film.cube";
    const int person = graph.addNode("person", 0.0f, 0.0f);
    const int depth = graph.addNode("depth", 0.0f, 0.0f);
    const int back = graph.addNode("pass_read", 0.0f, 0.0f);
    const int pass = graph.addNode("pass", 0.0f, 0.0f);
    const int a = graph.addNode("mix", 0.0f, 0.0f);
    const int b = graph.addNode("mix", 0.0f, 0.0f);
    CHECK(graph.connect(camera, 0, a, 0).empty() && graph.connect(file, 0, a, 1).empty() && graph.connect(person, 0, a, 2).empty());
    CHECK(graph.connect(a, 0, b, 0).empty() && graph.connect(back, 0, b, 1).empty() && graph.connect(depth, 0, b, 2).empty());
    CHECK(graph.connect(b, 0, pass, 0).empty() && graph.connect(pass, 0, lut, 0).empty() && graph.connect(lut, 0, out, 0).empty());
    const CompiledGraph made = compileGraph(graph);
    if (!made.ok) {
        std::fprintf(stderr, "%s\n", made.firstError().c_str());
    }
    CHECK(made.ok && made.passCount == 2);
    CHECK(made.inputs.pictures.size() == 2 && made.inputs.luts.size() == 1 && made.inputs.depth);
    CHECK(contains(made.shaderFile, "float personMask(vec2 uv)") && contains(made.shaderFile, "uniform sampler2D uDepth;"));
    CHECK(prepareShaderSource(made.shaderFile).ok);

    GraphDocument body;
    body.name = "Camera group";
    const int inner = body.addNode("camera_picture", 0.0f, 0.0f);
    const int give = body.addNode("sub_out_vec4", 300.0f, 0.0f);
    CHECK(body.connect(inner, 0, give, 0).empty());
    GraphDocument grouped = newGraph("Grouped");
    std::string stored;
    CHECK(addSubgraph(grouped, body, stored).empty());
    int group = -1;
    CHECK(addGroupNode(grouped, stored, 100.0f, 0.0f, group).empty());
    const int store = grouped.addNode("pass", 300.0f, 0.0f);
    CHECK(grouped.connect(group, 0, store, 0).empty() && grouped.connect(store, 0, outputOf(grouped), 0).empty());
    const CompiledGraph inGroup = compileGraph(grouped);
    CHECK(inGroup.ok && inGroup.inputs.pictures.size() == 1 && inGroup.inputs.pictures[0].kind == NodePictureKind::Camera);
}

void testRefusals() {
    for (GraphMode mode : {GraphMode::Source, GraphMode::Transition, GraphMode::Mixer}) {
        GraphDocument graph = kindOf(mode);
        const int depth = graph.addNode("depth", 0.0f, 0.0f);
        joinIn(graph, depth, 0);
        const CompiledGraph made = compileGraph(graph);
        CHECK(!made.ok && contains(made.firstError(), "needs the picture of an effect") && made.errors.front().node == depth);
    }
    for (GraphMode mode : {GraphMode::Source, GraphMode::Transition}) {
        GraphDocument graph = kindOf(mode);
        const int code = graph.addNode("code", 0.0f, 0.0f);
        graph.find(code)->code = "return texture(uTex, uv);";
        joinIn(graph, code, 0);
        CHECK(!compileGraph(graph).ok && contains(compileGraph(graph).firstError(), "uTex is the picture of an effect"));
        graph.find(code)->code = "float uTexture = 1.0; return vec4(uTexture);";
        CHECK(compileGraph(graph).ok);
    }
    for (GraphMode mode : {GraphMode::Transition, GraphMode::Mixer}) {
        GraphDocument graph = kindOf(mode);
        const int smooth = graph.addNode("smooth_value", 0.0f, 0.0f);
        joinIn(graph, smooth, 0);
        CHECK(!compileGraph(graph).ok && contains(compileGraph(graph).firstError(), "transition or a mixer"));
    }
    GraphDocument many = newGraph("Many");
    for (int i = 0; i < 4; ++i) {
        const int camera = many.addNode("camera_picture", 0.0f, 0.0f);
        constant(many, camera, 0, static_cast<float>(i + 1));
        joinIn(many, camera, 0);
    }
    for (int i = 0; i < 2; ++i) {
        const int ndi = many.addNode("ndi_picture", 0.0f, 0.0f);
        constant(many, ndi, 0, static_cast<float>(i + 1));
        joinIn(many, ndi, 0);
    }
    CHECK(compileGraph(many).ok);
    const int same = many.addNode("camera_picture", 0.0f, 0.0f);
    constant(many, same, 0, 2.0f);
    joinIn(many, same, 0);
    CHECK(compileGraph(many).ok && compileGraph(many).inputs.pictures.size() == kMaxNodePictures);
    const int more = many.addNode("spout_picture", 0.0f, 0.0f);
    joinIn(many, more, 0);
    const CompiledGraph full = compileGraph(many);
    CHECK(!full.ok && contains(full.firstError(), "the limit is: 6") && full.errors.front().node == more);

    GraphDocument signals = newGraph("Signals");
    for (int i = 0; i < 33; ++i) {
        const int cc = signals.addNode("midi_cc", 0.0f, 0.0f);
        constant(signals, cc, 0, static_cast<float>(i));
        joinIn(signals, cc, 0);
    }
    CHECK(!compileGraph(signals).ok && contains(compileGraph(signals).firstError(), "the limit is: 32"));
}

GraphDocument memoryGraph(GraphMode mode) {
    GraphDocument graph = kindOf(mode);
    const int audio = graph.addNode("audio", 0.0f, 0.0f);
    const int trigger = graph.addNode("trigger", 0.0f, 0.0f);
    const int counter = graph.addNode("counter", 0.0f, 0.0f);
    const int hold = graph.addNode("sample_hold", 0.0f, 0.0f);
    const int smooth = graph.addNode("smooth_value", 0.0f, 0.0f);
    CHECK(graph.connect(audio, 4, trigger, 0).empty());
    CHECK(graph.connect(trigger, 0, counter, 0).empty());
    CHECK(graph.connect(counter, 1, hold, 0).empty() && graph.connect(trigger, 0, hold, 1).empty());
    CHECK(graph.connect(hold, 0, smooth, 0).empty());
    joinIn(graph, smooth, 0);
    return graph;
}

void testMemoryNodes() {
    for (GraphMode mode : {GraphMode::Effect, GraphMode::Source}) {
        GraphDocument graph = memoryGraph(mode);
        CHECK(graphUsesPasses(graph));
        const CompiledGraph made = compileGraph(graph);
        if (!made.ok) {
            std::fprintf(stderr, "memory: %s\n", made.firstError().c_str());
        }
        CHECK(made.ok && made.inputs.memory == 4);
        CHECK(made.usedNodes.size() == graph.nodes.size());
        CHECK(contains(made.shaderFile, "#pragma nyrexvj memory\n") && contains(made.shaderFile, "vec4 nvjRemember(vec2 uv, vec4 p, int slot)"));
        const ShaderSource prepared = prepareShaderSource(made.shaderFile);
        if (!prepared.ok) {
            std::fprintf(stderr, "memory: %s\n", prepared.error.c_str());
        }
        CHECK(prepared.ok && prepared.plan && prepared.plan->passes.size() == 2);
        if (prepared.plan) {
            CHECK(prepared.plan->passes[0].memory && !prepared.plan->passes[0].image && prepared.plan->passes[1].image);
            CHECK(prepared.plan->bufferCount() == 0 && prepared.plan->keepsState());
        }
        for (GraphNode& node : graph.nodes) {
            node.bypass = findNodeSpec(node.type)->memory;
        }
        CHECK(!graphUsesPasses(graph));
        const CompiledGraph plain = compileGraph(graph);
        CHECK(plain.ok && plain.inputs.memory == 0);
    }
    GraphDocument inside;
    inside.name = "Copies";
    const int index = inside.addNode("copy_index", 0.0f, 0.0f);
    const int smooth = inside.addNode("smooth_value", 0.0f, 0.0f);
    const int give = inside.addNode("sub_out_vec4", 0.0f, 0.0f);
    CHECK(inside.connect(index, 0, smooth, 0).empty() && inside.connect(smooth, 0, give, 0).empty());
    GraphDocument outer = newGraph("Outer");
    std::string stored;
    CHECK(addSubgraph(outer, inside, stored).empty());
    const int collection = outer.addNode("collection", 0.0f, 0.0f);
    outer.find(collection)->ref = stored;
    CHECK(outer.connect(collection, 0, outputOf(outer), 0).empty());
    CHECK(!compileGraph(outer).ok && contains(compileGraph(outer).firstError(), "cannot be used inside a collection"));

    GraphDocument grouped = newGraph("Twice");
    GraphDocument body;
    body.name = "Soft";
    const int in = body.addNode("sub_in_float", 0.0f, 0.0f);
    const int soft = body.addNode("smooth_value", 0.0f, 0.0f);
    const int back = body.addNode("sub_out_float", 0.0f, 0.0f);
    CHECK(body.connect(in, 0, soft, 0).empty() && body.connect(soft, 0, back, 0).empty());
    CHECK(addSubgraph(grouped, body, stored).empty());
    for (int i = 0; i < 2; ++i) {
        int group = -1;
        CHECK(addGroupNode(grouped, stored, 0.0f, static_cast<float>(i) * 100.0f, group).empty());
        joinIn(grouped, group, 0);
    }
    const CompiledGraph both = compileGraph(grouped);
    CHECK(both.ok && both.inputs.memory == 2);
}

void testMonitorFiles() {
    for (GraphMode mode : {GraphMode::Effect, GraphMode::Source, GraphMode::Transition, GraphMode::Mixer}) {
        const GraphDocument graph = kindOf(mode);
        for (const GraphNode& node : graph.nodes) {
            MonitorPlace place;
            place.node = node.id;
            const CompiledGraph made = compileMonitorFile(graph, place);
            if (!made.ok) {
                std::fprintf(stderr, "monitor %d %s: %s\n", static_cast<int>(mode), node.type.c_str(), made.firstError().c_str());
            }
            CHECK(made.ok);
            const ShaderSource prepared = prepareShaderSource(made.shaderFile);
            if (!prepared.ok) {
                std::fprintf(stderr, "monitor %d %s: %s\n", static_cast<int>(mode), node.type.c_str(), prepared.error.c_str());
            }
            CHECK(prepared.ok && prepared.plan && prepared.plan->filter && prepared.plan->monitor);
        }
    }
    GraphDocument vector = newGraph("Vector");
    const int uv = vector.addNode("uv", 0.0f, 0.0f);
    MonitorPlace place;
    place.node = uv;
    const CompiledGraph two = compileMonitorFile(vector, place);
    CHECK(two.ok && two.shown == PortType::Vec2);
    const int level = vector.addNode("audio", 0.0f, 0.0f);
    place.node = level;
    place.port = 3;
    const CompiledGraph number = compileMonitorFile(vector, place);
    CHECK(number.ok && number.shown == PortType::Float && contains(number.shaderFile, "uAudio.w"));
    place.node = 4711;
    CHECK(!compileMonitorFile(vector, place).ok);

    GraphDocument body;
    body.name = "Inner";
    const int in = body.addNode("sub_in_float", 0.0f, 0.0f);
    const int twice = body.addNode("multiply", 0.0f, 0.0f);
    body.setValue(twice, 1, 2.0f);
    const int out = body.addNode("sub_out_float", 0.0f, 0.0f);
    CHECK(body.connect(in, 0, twice, 0).empty() && body.connect(twice, 0, out, 0).empty());
    GraphDocument outer = newGraph("Outer");
    std::string stored;
    CHECK(addSubgraph(outer, body, stored).empty());
    int group = -1;
    CHECK(addGroupNode(outer, stored, 0.0f, 0.0f, group).empty());
    const int source = outer.addNode("audio", 0.0f, 0.0f);
    CHECK(outer.connect(source, 1, group, 0).empty());
    joinIn(outer, group, 0);
    for (const int inner : {in, twice, out}) {
        MonitorPlace within;
        within.body = stored;
        within.node = inner;
        const CompiledGraph made = compileMonitorFile(outer, within);
        if (!made.ok) {
            std::fprintf(stderr, "inside: %s\n", made.firstError().c_str());
        }
        CHECK(made.ok && made.shown == PortType::Float && contains(made.shaderFile, "uAudio.y"));
        CHECK((inner == in) != contains(made.shaderFile, "* 2.0"));
    }
    MonitorPlace whole;
    whole.node = group;
    CHECK(compileMonitorFile(outer, whole).ok);
    GraphDocument unused = newGraph("Unused");
    CHECK(addSubgraph(unused, body, stored).empty());
    MonitorPlace alone;
    alone.body = stored;
    alone.node = twice;
    CHECK(compileMonitorFile(unused, alone).ok);

    GraphDocument memory = memoryGraph(GraphMode::Effect);
    for (const GraphNode& node : memory.nodes) {
        MonitorPlace at;
        at.node = node.id;
        const CompiledGraph made = compileMonitorFile(memory, at);
        CHECK(made.ok && prepareShaderSource(made.shaderFile).ok);
        CHECK((made.inputs.memory > 0) == (findNodeSpec(node.type)->memory || node.type == "output" || node.type == "add"));
    }
}

void testInputLines() {
    NodeInputs inputs;
    NodeSignal osc;
    osc.kind = NodeSignalKind::OscAddress;
    osc.number = 2;
    osc.name = "/a//b/*c";
    CHECK(inputs.addSignal(osc) == 0 && inputs.addSignal(osc) == 0);
    NodePicture text;
    text.kind = NodePictureKind::Text;
    text.name = "Zeile 1\nZeile \xF0\x9F\x8E\xB5 \"2\" \\ // */";
    text.font = "Sans";
    text.size = 0.4f;
    text.align = 2;
    text.colour = {0.25f, 0.5f, 1.0f};
    CHECK(inputs.addPicture(text) == 0);
    CHECK(inputs.addLut("b.cube") == 0 && inputs.addLut("c.cube") == 1 && inputs.addLut("d.cube") == -1);
    inputs.memory = 3;
    inputs.previous = true;
    const std::string line = nodeInputsToLine(inputs);
    CHECK(!contains(line, "\n") && !contains(line, "//") && !contains(line, "/*"));
    for (const char c : line) {
        CHECK(static_cast<unsigned char>(c) < 0x80);
    }
    NodeInputs again;
    std::string error;
    CHECK(nodeInputsFromLine(line, again, error) && again == inputs);

    for (const char* bad : {"", "[]", "{", "{\"signals\":[{\"kind\":\"rocket\"}]}", "{\"pictures\":[1]}", "{\"luts\":[1]}"}) {
        CHECK(!nodeInputsFromLine(bad, again, error) && !error.empty());
    }
    std::string crowd = "{\"signals\":[";
    for (int i = 0; i < 40; ++i) {
        crowd += std::string(i ? "," : "") + "{\"kind\":\"macro\",\"number\":" + std::to_string(i) + "}";
    }
    CHECK(!nodeInputsFromLine(crowd + "]}", again, error));
    CHECK(nodeInputsFromLine("{\"signals\":[{\"kind\":\"midi-note\",\"number\":1e99,\"channel\":-5}],\"memory\":9999}", again, error));
    CHECK(again.signals[0].number == 127 && again.signals[0].channel == 0 && again.memory == static_cast<int>(kMaxNodeMemory));
    CHECK(!prepareShaderSource("#pragma nyrexvj node {\"memory\":4}\nvoid main() { fragColor = vec4(1.0); }\n").ok);
    CHECK(!prepareShaderSource("#pragma nyrexvj node\nvoid main() { fragColor = vec4(1.0); }\n").ok);
    CHECK(cleanOscAddress(" a b/c#,") == "/ab/c");
}

void testSignalSource() {
    NodeSignals hub;
    hub.advance(10.0);
    const auto ask = [&hub](NodeSignalKind kind, int channel, int number, const char* name = "") {
        NodeSignal signal;
        signal.kind = kind;
        signal.channel = channel;
        signal.number = number;
        signal.name = name;
        return hub.nodeSignal(signal);
    };
    CHECK(ask(NodeSignalKind::MidiNote, 0, 60)[2] == kSignalNever);
    hub.midi(MidiMessage{0x92, 60, 127, 0.0});
    hub.midi(MidiMessage{0x90, 64, 64, 0.0});
    hub.advance(10.5);
    CHECK(ask(NodeSignalKind::MidiNote, 0, 60)[0] == 1.0f && ask(NodeSignalKind::MidiNote, 3, 60)[0] == 1.0f && ask(NodeSignalKind::MidiNote, 1, 60)[0] == 0.0f);
    CHECK(close(ask(NodeSignalKind::MidiNote, 3, 60)[2], 0.5f) && ask(NodeSignalKind::MidiNote, 3, 60)[3] == 1.0f);
    CHECK(ask(NodeSignalKind::MidiLastNote, 0, 0)[0] == 64.0f && ask(NodeSignalKind::MidiLastNote, 3, 0)[0] == 60.0f && ask(NodeSignalKind::MidiLastNote, 0, 0)[2] == 1.0f);
    hub.midi(MidiMessage{0x90, 64, 0, 0.0});
    CHECK(ask(NodeSignalKind::MidiLastNote, 0, 0)[2] == 1.0f);
    hub.midi(MidiMessage{0x82, 60, 0, 0.0});
    hub.midi(MidiMessage{0x82, 60, 0, 0.0});
    CHECK(ask(NodeSignalKind::MidiLastNote, 0, 0)[2] == 0.0f && ask(NodeSignalKind::MidiNote, 0, 60)[0] == 0.0f);
    hub.midi(MidiMessage{0x91, 61, 100, 0.0});
    hub.midi(MidiMessage{0x93, 61, 100, 0.0});
    hub.midi(MidiMessage{0xB1, 123, 0, 0.0});
    CHECK(ask(NodeSignalKind::MidiNote, 0, 61)[0] == 1.0f && ask(NodeSignalKind::MidiNote, 2, 61)[0] == 0.0f);
    hub.midi(MidiMessage{0xB4, 74, 127, 0.0});
    CHECK(ask(NodeSignalKind::MidiController, 0, 74)[0] == 1.0f && ask(NodeSignalKind::MidiController, 5, 74)[0] == 1.0f && ask(NodeSignalKind::MidiController, 6, 74)[0] == 0.0f);
    CHECK(hub.lastController().number == 74 && hub.lastController().channel == 5);
    hub.midi(MidiMessage{0xE0, 0, 0, 0.0});
    CHECK(ask(NodeSignalKind::MidiBend, 1, 0)[0] == -1.0f);
    hub.midi(MidiMessage{0xE0, 0x7F, 0x7F, 0.0});
    CHECK(ask(NodeSignalKind::MidiBend, 0, 0)[0] == 1.0f);
    hub.midi(MidiMessage{0xE0, 0, 0x40, 0.0});
    CHECK(ask(NodeSignalKind::MidiBend, 0, 0)[0] == 0.0f);
    hub.midi(MidiMessage{0xF8, 0, 0, 0.0});

    OscMessage message;
    message.address = "/track/1/level";
    message.arguments = {OscArgument::fromFloat(-6.5f), OscArgument::fromInt(3), OscArgument::fromBool(true)};
    hub.osc(message);
    CHECK(close(ask(NodeSignalKind::OscAddress, 0, 1, "/track/1/level")[0], -6.5f) && ask(NodeSignalKind::OscAddress, 0, 1, "/track/1/level")[1] == 1.0f);
    CHECK(ask(NodeSignalKind::OscAddress, 0, 2, "/track/1/level")[0] == 3.0f && ask(NodeSignalKind::OscAddress, 0, 3, "/track/1/level")[0] == 1.0f);
    CHECK(ask(NodeSignalKind::OscAddress, 0, 4, "/track/1/level")[1] == 0.0f && ask(NodeSignalKind::OscAddress, 0, 1, "/nothing")[1] == 0.0f);
    for (int i = 0; i < 2000; ++i) {
        OscMessage flood;
        flood.address = "/flood/" + std::to_string(i);
        flood.arguments = {OscArgument::fromFloat(static_cast<float>(i))};
        hub.advance(10.5 + static_cast<double>(i) * 0.01);
        hub.osc(flood);
        ask(NodeSignalKind::OscAddress, 0, 1, "/track/1/level");
    }
    CHECK(hub.addresses().size() == kMaxSignalAddresses);
    CHECK(ask(NodeSignalKind::OscAddress, 0, 1, "/track/1/level")[1] == 1.0f);
    message.address = "/nyrex/node/4";
    message.arguments = {OscArgument::fromFloat(0.25f)};
    hub.osc(message);
    CHECK(close(ask(NodeSignalKind::OscSlot, 0, 4)[0], 0.25f));
}

struct FixedSignals final : NodeSignalSource {
    NodeSignalValue value{};
    NodeSignalValue nodeSignal(const NodeSignal&) override { return value; }
};

void testLiveValues() {
    GraphDocument graph = newGraph("Live");
    const int out = outputOf(graph);
    const int audio = graph.addNode("audio", 0.0f, 0.0f);
    const int scale = graph.addNode("multiply", 0.0f, 0.0f);
    graph.setValue(scale, 1, 3.0f);
    const int colour = graph.addNode("hsv", 0.0f, 0.0f);
    const int noise = graph.addNode("noise", 0.0f, 0.0f);
    const int picture = graph.addNode("multiply", 0.0f, 0.0f);
    CHECK(graph.connect(audio, 0, scale, 0).empty() && graph.connect(scale, 0, colour, 0).empty());
    CHECK(graph.connect(noise, 0, picture, 0).empty() && graph.connect(colour, 0, picture, 1).empty() && graph.connect(picture, 0, out, 0).empty());
    AudioFeatures sound;
    sound.bass = 0.2f;
    NodeValueInput input;
    input.audio = &sound;
    input.beat = 5.25;
    NodeValues values;
    values.prepare(graph, "");
    values.step(input);
    CHECK(values.output(scale, 0) != nullptr && close(values.output(scale, 0)->v[0], 0.6f));
    CHECK(values.output(colour, 0) != nullptr && values.output(colour, 0)->components == 3);
    CHECK(values.output(noise, 0) == nullptr && values.output(picture, 0) == nullptr);
    CHECK(formatNodeValue(*values.output(scale, 0)) == "0.60");

    GraphDocument body;
    body.name = "Half";
    const int in = body.addNode("sub_in_float", 0.0f, 0.0f);
    const int half = body.addNode("multiply", 0.0f, 0.0f);
    body.setValue(half, 1, 0.5f);
    const int give = body.addNode("sub_out_float", 0.0f, 0.0f);
    CHECK(body.connect(in, 0, half, 0).empty() && body.connect(half, 0, give, 0).empty());
    std::string stored;
    CHECK(addSubgraph(graph, body, stored).empty());
    int group = -1;
    CHECK(addGroupNode(graph, stored, 0.0f, 0.0f, group).empty());
    CHECK(graph.connect(scale, 0, group, 0).empty());
    values.prepare(graph, "");
    values.step(input);
    CHECK(values.output(group, 0) != nullptr && close(values.output(group, 0)->v[0], 0.3f));
    values.prepare(graph, stored);
    values.step(input);
    CHECK(values.output(in, 0) != nullptr && close(values.output(in, 0)->v[0], 0.6f));
    CHECK(values.output(half, 0) != nullptr && close(values.output(half, 0)->v[0], 0.3f));

    GraphDocument memory;
    const int note = memory.addNode("midi_note", 0.0f, 0.0f);
    const int counter = memory.addNode("counter", 0.0f, 0.0f);
    constant(memory, counter, 0, 3.0f);
    const int smooth = memory.addNode("smooth_value", 0.0f, 0.0f);
    memory.setValue(smooth, 1, 1.0f);
    memory.setValue(smooth, 2, 0.0f);
    const int hold = memory.addNode("sample_hold", 0.0f, 0.0f);
    const int follow = memory.addNode("envelope", 0.0f, 0.0f);
    memory.setValue(follow, 1, 0.0f);
    memory.setValue(follow, 2, 1.0f);
    const int trigger = memory.addNode("trigger", 0.0f, 0.0f);
    CHECK(memory.connect(note, 0, counter, 0).empty() && memory.connect(note, 0, smooth, 0).empty() && memory.connect(note, 0, follow, 0).empty() && memory.connect(note, 0, trigger, 0).empty());
    CHECK(memory.connect(note, 1, hold, 0).empty() && memory.connect(note, 0, hold, 1).empty());
    FixedSignals signals;
    input.signals = &signals;
    input.delta = 0.1f;
    values.forget();
    values.prepare(memory, "");
    signals.value = {0.0f, 0.1f, 0.0f, 0.0f};
    values.step(input);
    CHECK(close(values.output(counter, 0)->v[0], 0.0f) && close(values.output(hold, 0)->v[0], 0.1f) && close(values.output(smooth, 0)->v[0], 0.0f));
    signals.value = {1.0f, 0.8f, 0.0f, 0.0f};
    values.step(input);
    CHECK(close(values.output(counter, 0)->v[0], 1.0f) && close(values.output(hold, 0)->v[0], 0.8f) && close(values.output(trigger, 0)->v[0], 1.0f) && close(values.output(trigger, 1)->v[0], 1.0f));
    CHECK(close(values.output(smooth, 0)->v[0], 1.0f - std::exp(-0.3f)) && close(values.output(follow, 0)->v[0], 1.0f));
    signals.value = {1.0f, 0.3f, 0.0f, 0.0f};
    values.step(input);
    CHECK(close(values.output(counter, 0)->v[0], 1.0f) && close(values.output(hold, 0)->v[0], 0.8f) && close(values.output(trigger, 0)->v[0], 0.0f) && close(values.output(trigger, 2)->v[0], 0.1f));
    signals.value = {0.0f, 0.3f, 0.0f, 0.0f};
    values.step(input);
    CHECK(close(values.output(smooth, 0)->v[0], 0.0f) && close(values.output(follow, 0)->v[0], std::exp(-0.3f)));
    for (int i = 0; i < 2; ++i) {
        signals.value[0] = 1.0f;
        values.step(input);
        signals.value[0] = 0.0f;
        values.step(input);
    }
    CHECK(close(values.output(counter, 0)->v[0], 0.0f) && close(values.output(counter, 1)->v[0], 0.0f));

    for (const NodeSpec& spec : nodeCatalogue()) {
        for (const GraphDocument& sample : catalogueGraphs(spec)) {
            NodeValues any;
            any.prepare(sample, "");
            any.step(input);
            any.step(input);
            for (const GraphNode& node : sample.nodes) {
                const NodeSpec* own = findNodeSpec(node.type);
                for (size_t o = 0; own != nullptr && o < own->outputs.size(); ++o) {
                    const NodeValue* value = any.output(node.id, static_cast<int>(o));
                    CHECK(value == nullptr || value->components == portComponents(outputPortType(sample, node.id, static_cast<int>(o))));
                }
            }
        }
    }
}

void testChangeKind() {
    GraphDocument graph = newGraph("Kinds");
    const int uv = graph.addNode("uv", 0.0f, 0.0f);
    const int audio = graph.addNode("audio", 0.0f, 0.0f);
    const int wave = graph.addNode("wave", 0.0f, 0.0f);
    graph.setValue(wave, 2, 12.0f);
    const int sample = graph.addNode("sample", 0.0f, 0.0f);
    graph.find(wave)->label = "Mine";
    graph.find(wave)->color = 3;
    CHECK(graph.connect(uv, 0, wave, 0).empty() && graph.connect(audio, 0, wave, 1).empty() && graph.connect(wave, 0, sample, 0).empty());
    NodeChange change = changeNodeKind(graph, wave, "ripple");
    CHECK(change.ok && change.lostLinks == 0 && change.keptLinks == 3);
    CHECK(graph.find(wave)->type == "ripple" && graph.find(wave)->label == "Mine" && graph.find(wave)->color == 3);
    CHECK(graph.linkInto(wave, 1) != nullptr && graph.linkInto(wave, 1)->fromNode == audio && graph.linkInto(sample, 0)->fromNode == wave);
    CHECK(close(graph.value(wave, 2), 12.0f));
    change = changeNodeKind(graph, wave, "circle");
    CHECK(change.ok && change.lostLinks == 0 && graph.linkInto(sample, 0) != nullptr);
    change = changeNodeKind(graph, wave, "time");
    CHECK(change.ok && change.lostLinks == 2 && graph.linkInto(wave, 0) == nullptr);
    CHECK(!changeNodeKind(graph, outputOf(graph), "time").ok && !changeNodeKind(graph, wave, "output").ok && !changeNodeKind(graph, wave, "nothing").ok && !changeNodeKind(graph, wave, "transition_to").ok);

    GraphNode from;
    from.type = "text_picture";
    from.values = {0.0f, 0.5f, 2.0f, 0.1f, 0.2f, 0.3f};
    from.code = "Text";
    from.font = "Serif";
    GraphNode to;
    to.type = "text_picture";
    CHECK(copyNodeValues(from, to) > 0 && to.code == "Text" && to.font == "Serif" && close(to.values[1], 0.5f) && close(to.values[5], 0.3f));
    GraphNode other;
    other.type = "colour";
    CHECK(copyNodeValues(from, other) == 3 && close(other.values[0], 0.1f) && other.code.empty());

    float value = 0.0f;
    CHECK(readNumberInput("1/4", 9.0f, value) && close(value, 0.25f));
    CHECK(readNumberInput("*2", 9.0f, value) && close(value, 18.0f));
    CHECK(readNumberInput("+0.5", -1.0f, value) && close(value, -0.5f));
    CHECK(readNumberInput("/ 4", 9.0f, value) && close(value, 2.25f));
    CHECK(readNumberInput("-3", 9.0f, value) && close(value, -3.0f));
    CHECK(readNumberInput("0,75", 9.0f, value) && close(value, 0.75f));
    CHECK(readNumberInput("max(1, 2)", 9.0f, value) && close(value, 2.0f));
    CHECK(!readNumberInput("", 9.0f, value) && !readNumberInput("abc", 9.0f, value) && !readNumberInput("1/0", 9.0f, value));

    GraphDocument menu = newGraph("Menu");
    const int vec = menu.addNode("uv", 0.0f, 0.0f);
    CHECK(nodeTakesWire(menu, *findNodeSpec("sample"), vec, 0, true) && !nodeTakesWire(menu, *findNodeSpec("spectrum"), vec, 0, true) && nodeTakesWire(menu, *findNodeSpec("add"), vec, 0, true) && !nodeTakesWire(menu, *findNodeSpec("time"), vec, 0, true));
    const int target = menu.addNode("sample", 0.0f, 0.0f);
    CHECK(nodeTakesWire(menu, *findNodeSpec("rotate"), target, 0, false) && !nodeTakesWire(menu, *findNodeSpec("picture"), target, 0, false) && nodeTakesWire(menu, *findNodeSpec("time"), target, 0, false));
    CHECK(menu.connect(vec, 0, target, 0).empty());
    CHECK(nodeFitsInto(menu, *findNodeSpec("rotate"), menu.links.back()) && !nodeFitsInto(menu, *findNodeSpec("circle"), GraphLink{vec, 0, outputOf(menu), 0}) == false);
}

void testOldFiles() {
    const std::string old = "{\"format\":\"nyrexvj-effect\",\"version\":1,\"name\":\"Old\",\"controls\":[],\"nodes\":["
                            "{\"id\":1,\"type\":\"text_picture\",\"x\":0,\"y\":0,\"values\":[0.0],\"code\":\"Hi\"},"
                            "{\"id\":2,\"type\":\"midi_cc\",\"x\":0,\"y\":0,\"values\":[7]},"
                            "{\"id\":3,\"type\":\"multiply\",\"x\":0,\"y\":0,\"values\":[1,1]},"
                            "{\"id\":4,\"type\":\"output\",\"x\":0,\"y\":0,\"values\":[0]}],"
                            "\"links\":[{\"from\":1,\"fromPort\":0,\"to\":3,\"toPort\":0},{\"from\":2,\"fromPort\":0,\"to\":3,\"toPort\":1},{\"from\":3,\"fromPort\":0,\"to\":4,\"toPort\":0}]}";
    GraphDocument graph;
    std::string error;
    CHECK(graphFromJson(old, graph, error));
    const CompiledGraph made = compileGraph(graph);
    CHECK(made.ok && made.inputs.pictures.size() == 1 && made.inputs.signals.size() == 1);
    NodePicture text;
    text.kind = NodePictureKind::Text;
    text.name = "Hi";
    CHECK(made.inputs.pictures[0] == text);
    CHECK(made.inputs.signals[0].number == 7 && made.inputs.signals[0].channel == 0);
    graph.find(1)->font = "Serif";
    GraphDocument again;
    CHECK(graphFromJson(graphToJson(graph), again, error) && again == graph && again.find(1)->font == "Serif");
}

}

int main() {
    testSignalsEverywhere();
    testPassesTakeLivePictures();
    testRefusals();
    testMemoryNodes();
    testMonitorFiles();
    testInputLines();
    testSignalSource();
    testLiveValues();
    testChangeKind();
    testOldFiles();
    return testing::finish();
}
