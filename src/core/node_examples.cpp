#include "core/node_graph.hpp"

#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

int portIndex(const std::vector<PortSpec>& ports, const char* name) {
    for (size_t i = 0; i < ports.size(); ++i) {
        if (std::string(ports[i].name) == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void wire(GraphDocument& graph, int from, const char* fromPort, int to, const char* toPort) {
    const GraphNode* a = graph.find(from);
    const GraphNode* b = graph.find(to);
    if (!a || !b) {
        return;
    }
    const NodeSpec* sa = findNodeSpec(a->type);
    const NodeSpec* sb = findNodeSpec(b->type);
    const int p = portIndex(sa->outputs, fromPort);
    const int q = portIndex(sb->inputs, toPort);
    if (p >= 0 && q >= 0) {
        graph.connect(from, p, to, q);
    }
}

void setPort(GraphDocument& graph, int node, const char* port, float value) {
    const GraphNode* n = graph.find(node);
    if (!n) {
        return;
    }
    const NodeSpec* spec = findNodeSpec(n->type);
    const int index = portIndex(spec->inputs, port);
    if (index >= 0) {
        graph.setValue(node, static_cast<size_t>(index), value);
    }
}

void setConst(GraphDocument& graph, int node, size_t index, float value) {
    const GraphNode* n = graph.find(node);
    if (!n) {
        return;
    }
    const NodeSpec* spec = findNodeSpec(n->type);
    graph.setValue(node, spec->inputs.size() + index, value);
}

GraphDocument buildWavyRainbow() {
    GraphDocument g;
    g.name = "Wavy Rainbow";
    g.controls[0] = {"Wobble", 0.4f};
    g.controls[1] = {"Density", 0.3f};
    g.controls[2] = {"Colour", 0.5f};
    const int uv = g.addNode("uv", 0, 0);
    const int c1 = g.addNode("control", 0, 120);
    const int c2 = g.addNode("control", 0, 240);
    const int c3 = g.addNode("control", 0, 360);
    setConst(g, c1, 0, 1);
    setConst(g, c2, 0, 2);
    setConst(g, c3, 0, 3);
    const int amount = g.addNode("remap", 200, 120);
    setPort(g, amount, "To high", 0.08f);
    const int density = g.addNode("remap", 200, 240);
    setPort(g, density, "To high", 32.0f);
    const int wave = g.addNode("wave", 420, 60);
    const int sample = g.addNode("sample", 640, 60);
    const int lfo = g.addNode("lfo", 200, 360);
    const int scale = g.addNode("multiply", 420, 360);
    const int hue = g.addNode("hue", 840, 60);
    const int alpha = g.addNode("makecoloura", 1040, 60);
    const int out = g.addNode("output", 1240, 60);
    wire(g, c1, "Value", amount, "Value");
    wire(g, c2, "Value", density, "Value");
    wire(g, uv, "UV", wave, "UV");
    wire(g, amount, "Result", wave, "Amount");
    wire(g, density, "Result", wave, "Frequency");
    wire(g, wave, "UV", sample, "UV");
    wire(g, sample, "Colour", hue, "Colour");
    wire(g, lfo, "Value", scale, "A");
    wire(g, c3, "Value", scale, "B");
    wire(g, scale, "Result", hue, "Amount");
    wire(g, hue, "Colour", alpha, "Colour");
    wire(g, alpha, "Colour", out, "Colour");
    return g;
}

GraphDocument buildMirrorSwirl() {
    GraphDocument g;
    g.name = "Mirror Swirl";
    g.controls[0] = {"Twist", 0.7f};
    g.controls[1] = {"Radius", 0.5f};
    const int uv = g.addNode("uv", 0, 0);
    const int mirror = g.addNode("mirror", 180, 0);
    const int c1 = g.addNode("control", 0, 160);
    const int c2 = g.addNode("control", 0, 280);
    setConst(g, c1, 0, 1);
    setConst(g, c2, 0, 2);
    const int twist = g.addNode("remap", 200, 160);
    setPort(g, twist, "To low", -1.0f);
    setPort(g, twist, "To high", 1.0f);
    const int radius = g.addNode("remap", 200, 280);
    setPort(g, radius, "To low", 0.05f);
    setPort(g, radius, "To high", 1.0f);
    const int swirl = g.addNode("swirl", 420, 0);
    const int sample = g.addNode("sample", 640, 0);
    const int out = g.addNode("output", 840, 0);
    wire(g, uv, "UV", mirror, "UV");
    wire(g, mirror, "UV", swirl, "UV");
    wire(g, c1, "Value", twist, "Value");
    wire(g, c2, "Value", radius, "Value");
    wire(g, twist, "Result", swirl, "Amount");
    wire(g, radius, "Result", swirl, "Radius");
    wire(g, swirl, "UV", sample, "UV");
    wire(g, sample, "Colour", out, "Colour");
    return g;
}

GraphDocument buildKickPulse() {
    GraphDocument g;
    g.name = "Kick Pulse";
    g.controls[0] = {"Punch", 0.5f};
    const int audio = g.addNode("audio", 0, 0);
    const int c1 = g.addNode("control", 0, 200);
    setConst(g, c1, 0, 1);
    const int product = g.addNode("multiply", 220, 80);
    const int sum = g.addNode("add", 420, 80);
    setPort(g, sum, "B", 1.0f);
    const int uv = g.addNode("uv", 420, 240);
    const int zoom = g.addNode("zoom", 620, 120);
    const int sample = g.addNode("sample", 820, 120);
    const int out = g.addNode("output", 1020, 120);
    wire(g, audio, "Kick", product, "A");
    wire(g, c1, "Value", product, "B");
    wire(g, product, "Result", sum, "A");
    wire(g, uv, "UV", zoom, "UV");
    wire(g, sum, "Result", zoom, "Amount");
    wire(g, zoom, "UV", sample, "UV");
    wire(g, sample, "Colour", out, "Colour");
    return g;
}

GraphDocument buildTrails() {
    GraphDocument g;
    g.name = "Trails";
    g.controls[0] = {"Length", 0.7f};
    const int previous = g.addNode("previous", 0, 0);
    const int picture = g.addNode("picture", 0, 160);
    const int c1 = g.addNode("control", 0, 300);
    setConst(g, c1, 0, 1);
    const int decay = g.addNode("remap", 200, 300);
    setPort(g, decay, "To low", 0.7f);
    setPort(g, decay, "To high", 0.98f);
    const int fade = g.addNode("multiply", 420, 40);
    const int keep = g.addNode("max", 620, 100);
    const int out = g.addNode("output", 820, 100);
    wire(g, c1, "Value", decay, "Value");
    wire(g, previous, "Colour", fade, "A");
    wire(g, decay, "Result", fade, "B");
    wire(g, fade, "Result", keep, "A");
    wire(g, picture, "Colour", keep, "B");
    wire(g, keep, "Result", out, "Colour");
    return g;
}

struct Maker {
    GraphDocument g;

    explicit Maker(const char* name, GraphMode mode = GraphMode::Effect) {
        g.name = name;
        g.mode = mode;
    }

    int add(const char* type, std::initializer_list<std::pair<const char*, float>> values = {}) {
        const int id = g.addNode(type, static_cast<float>(g.nodes.size()) * 40.0f, 0.0f);
        const NodeSpec* spec = findNodeSpec(type);
        for (const auto& value : values) {
            for (size_t i = 0; spec != nullptr && i < spec->valueCount(); ++i) {
                const char* name = i < spec->inputs.size() ? spec->inputs[i].name : spec->consts[i - spec->inputs.size()].name;
                if (std::string(name) == value.first) {
                    g.setValue(id, i, value.second);
                }
            }
        }
        return id;
    }

    int control(int index, const char* label, float value) {
        g.controls[static_cast<size_t>(index - 1)].label = label;
        g.controls[static_cast<size_t>(index - 1)].value = value;
        return add("control", {{"Control", static_cast<float>(index)}});
    }

    void to(int from, const char* output, int node, const char* input) { wire(g, from, output, node, input); }

    int calc(const char* type, int a, const char* aOut, int b, const char* bOut) {
        const int id = add(type);
        to(a, aOut, id, "A");
        to(b, bOut, id, "B");
        return id;
    }

    int times(int a, const char* aOut, float factor) {
        const int id = add("multiply", {{"B", factor}});
        to(a, aOut, id, "A");
        return id;
    }

    int plus(int a, const char* aOut, float offset) {
        const int id = add("add", {{"B", offset}});
        to(a, aOut, id, "A");
        return id;
    }
};

GraphDocument buildZoomEcho() {
    Maker m("Zoom Echo");
    const int length = m.control(1, "Length", 0.8f);
    const int amount = m.control(2, "Amount", 0.7f);
    const int picture = m.add("picture");
    const int bright = m.add("contrast", {{"Brightness", -0.25f}, {"Contrast", 1.5f}});
    m.to(picture, "Colour", bright, "Colour");
    const int zoom = m.add("zoom", {{"Amount", 1.03f}});
    const int turn = m.add("rotate", {{"Angle", 0.003f}});
    m.to(zoom, "UV", turn, "UV");
    const int back = m.add("pass_read");
    m.to(turn, "UV", back, "UV");
    const int keep = m.add("remap", {{"To low", 0.75f}, {"To high", 0.985f}});
    m.to(length, "Value", keep, "Value");
    const int fade = m.calc("multiply", back, "Colour", keep, "Result");
    const int join = m.calc("max", fade, "Result", bright, "Colour");
    const int pass = m.add("pass", {{"Size", 0.5f}});
    m.to(join, "Result", pass, "Colour");
    const int blend = m.add("blend", {{"Mode", 3.0f}});
    m.to(picture, "Colour", blend, "Base");
    m.to(pass, "Colour", blend, "Top");
    m.to(amount, "Value", blend, "Amount");
    const int out = m.add("output");
    m.to(blend, "Colour", out, "Colour");
    return m.g;
}

GraphDocument buildColourPerBeat() {
    Maker m("Colour per Beat");
    const int amount = m.control(1, "Step", 0.35f);
    const int beat = m.add("beat_trigger", {{"Length", 0.2f}});
    const int count = m.add("counter", {{"Steps", 0.0f}});
    m.to(beat, "Trigger", count, "Count");
    const int hue = m.calc("multiply", count, "Count", amount, "Value");
    const int soft = m.add("smooth_value", {{"Rise", 0.25f}, {"Fall", 0.25f}});
    m.to(hue, "Result", soft, "Value");
    const int picture = m.add("picture");
    const int turned = m.add("hue");
    m.to(picture, "Colour", turned, "Colour");
    m.to(soft, "Value", turned, "Amount");
    const int strong = m.add("saturation", {{"Amount", 1.25f}});
    m.to(turned, "Colour", strong, "Colour");
    const int out = m.add("output");
    m.to(strong, "Colour", out, "Colour");
    return m.g;
}

GraphDocument buildBassFollower() {
    Maker m("Bass Follower");
    const int strength = m.control(1, "Strength", 0.5f);
    const int release = m.control(2, "Release", 0.35f);
    const int audio = m.add("audio");
    const int seconds = m.add("remap", {{"To low", 0.05f}, {"To high", 2.0f}});
    m.to(release, "Value", seconds, "Value");
    const int follow = m.add("envelope", {{"Attack", 0.02f}});
    m.to(audio, "Bass", follow, "Value");
    m.to(seconds, "Result", follow, "Release");
    const int amount = m.calc("multiply", follow, "Level", strength, "Value");
    const int zoom = m.add("zoom");
    const int size = m.add("remap", {{"To low", 1.0f}, {"To high", 1.6f}});
    m.to(amount, "Result", size, "Value");
    m.to(size, "Result", zoom, "Amount");
    const int split = m.add("chroma");
    const int shift = m.times(amount, "Result", 0.03f);
    m.to(zoom, "UV", split, "UV");
    m.to(shift, "Result", split, "Amount");
    const int out = m.add("output");
    m.to(split, "Colour", out, "Colour");
    return m.g;
}

GraphDocument buildTitleWave() {
    Maker m("Title Wave");
    const int wobble = m.control(1, "Wobble", 0.3f);
    const int dim = m.control(2, "Dim the picture", 0.4f);
    const int wave = m.add("wave", {{"Frequency", 7.0f}, {"Speed", 2.0f}});
    const int amount = m.times(wobble, "Value", 0.06f);
    m.to(amount, "Result", wave, "Amount");
    const int text = m.add("text_picture", {{"Size", 0.3f}});
    if (GraphNode* node = m.g.find(text)) {
        node->code = "NyrexVJ";
    }
    m.to(wave, "UV", text, "UV");
    const int parts = m.add("split");
    m.to(text, "Colour", parts, "Colour");
    const int uv = m.add("uv");
    const int side = m.add("splitvec2");
    m.to(uv, "UV", side, "Vector");
    const int beat = m.add("beat");
    const int drift = m.times(beat, "Beats", 0.06f);
    const int along = m.times(side, "X", 0.6f);
    const int hue = m.calc("add", along, "Result", drift, "Result");
    const int colour = m.add("hsv", {{"Saturation", 0.55f}, {"Value", 1.0f}});
    m.to(hue, "Result", colour, "Hue");
    const int picture = m.add("picture");
    const int left = m.add("subtract", {{"A", 1.0f}});
    m.to(dim, "Value", left, "B");
    const int darker = m.calc("multiply", picture, "Colour", left, "Result");
    const int over = m.add("blend");
    m.to(darker, "Result", over, "Base");
    m.to(colour, "Colour", over, "Top");
    m.to(parts, "Alpha", over, "Amount");
    const int out = m.add("output");
    m.to(over, "Colour", out, "Colour");
    return m.g;
}

GraphDocument buildAurora() {
    Maker m("Aurora", GraphMode::Source);
    const int speed = m.control(1, "Speed", 0.4f);
    const int bright = m.control(2, "Brightness", 0.7f);
    const int uv = m.add("uv");
    const int side = m.add("splitvec2");
    m.to(uv, "UV", side, "Vector");
    const int stretch = m.add("vector2", {{"X", 2.0f}, {"Y", 0.35f}});
    const int wide = m.calc("multiply", uv, "UV", stretch, "Vector");
    const int pace = m.times(speed, "Value", 0.6f);
    const int cloud = m.add("fbm", {{"Scale", 2.5f}, {"Octaves", 4.0f}});
    m.to(wide, "Result", cloud, "UV");
    m.to(pace, "Result", cloud, "Speed");
    const int bend = m.add("displace", {{"Direction", 0.25f}, {"Amount", 0.9f}});
    m.to(wide, "Result", bend, "UV");
    m.to(cloud, "Value", bend, "Value");
    const int curtain = m.add("fbm", {{"Scale", 5.0f}, {"Octaves", 5.0f}});
    m.to(bend, "UV", curtain, "UV");
    m.to(pace, "Result", curtain, "Speed");
    const int rays = m.add("power", {{"Exponent", 2.6f}});
    m.to(curtain, "Value", rays, "Base");
    const int lift = m.times(rays, "Result", 3.4f);
    const int foot = m.add("smoothstep", {{"From", 0.12f}, {"To", 0.45f}});
    m.to(side, "Y", foot, "Value");
    const int head = m.add("smoothstep", {{"From", 1.05f}, {"To", 1.5f}});
    m.to(side, "Y", head, "Value");
    const int shape = m.calc("multiply", lift, "Result", foot, "Result");
    const int glow = m.calc("multiply", shape, "Result", bright, "Value");
    const int ramp = m.add("ramp", {{"Middle at", 0.55f}});
    const int low = m.add("colour", {{"Red", 0.1f}, {"Green", 1.0f}, {"Blue", 0.55f}});
    const int middle = m.add("colour", {{"Red", 0.15f}, {"Green", 0.45f}, {"Blue", 1.0f}});
    const int high = m.add("colour", {{"Red", 0.85f}, {"Green", 0.2f}, {"Blue", 0.9f}});
    m.to(side, "Y", ramp, "Position");
    m.to(low, "Colour", ramp, "First");
    m.to(middle, "Colour", ramp, "Middle");
    m.to(high, "Colour", ramp, "Last");
    const int light = m.calc("multiply", ramp, "Colour", glow, "Result");
    const int night = m.add("ramp", {{"Middle at", 0.4f}});
    const int ground = m.add("colour", {{"Red", 0.01f}, {"Green", 0.02f}, {"Blue", 0.05f}});
    const int sky = m.add("colour", {{"Red", 0.02f}, {"Green", 0.05f}, {"Blue", 0.12f}});
    const int top = m.add("colour", {{"Red", 0.01f}, {"Green", 0.01f}, {"Blue", 0.05f}});
    m.to(side, "Y", night, "Position");
    m.to(ground, "Colour", night, "First");
    m.to(sky, "Colour", night, "Middle");
    m.to(top, "Colour", night, "Last");
    const int all = m.calc("add", light, "Result", night, "Colour");
    const int faded = m.add("mix", {{"B", 0.0f}});
    m.to(all, "Result", faded, "A");
    m.to(head, "Result", faded, "Amount");
    const int solid = m.add("makecoloura");
    m.to(faded, "Result", solid, "Colour");
    const int out = m.add("output");
    m.to(solid, "Colour", out, "Colour");
    return m.g;
}

GraphDocument buildRingSwarm() {
    Maker copy("Ring");
    const int number = copy.add("copy_index");
    const int turn = copy.times(number, "Share", 6.2831853f);
    const int time = copy.add("time");
    const int slow = copy.times(time, "Seconds", 0.45f);
    const int angle = copy.calc("add", turn, "Result", slow, "Result");
    const int fast = copy.times(time, "Seconds", 0.7f);
    const int twice = copy.times(turn, "Result", 2.0f);
    const int other = copy.calc("add", twice, "Result", fast, "Result");
    const int x = copy.add("cosine");
    copy.to(angle, "Result", x, "Radians");
    const int y = copy.add("sine");
    copy.to(other, "Result", y, "Radians");
    const int wide = copy.times(x, "Result", 0.55f);
    const int high = copy.times(y, "Result", 0.26f);
    const int place = copy.add("makevec2");
    copy.to(wide, "Result", place, "X");
    copy.to(high, "Result", place, "Y");
    const int uv = copy.add("centered");
    const int local = copy.calc("subtract", uv, "UV", place, "Vector");
    const int audio = copy.add("audio");
    const int punch = copy.times(audio, "Kick", 0.08f);
    const int size = copy.plus(punch, "Result", 0.13f);
    const int ring = copy.add("ring", {{"Thickness", 0.004f}, {"Softness", 0.012f}});
    copy.to(local, "Result", ring, "Position");
    copy.to(size, "Result", ring, "Radius");
    const int colour = copy.add("palette");
    copy.to(number, "Share", colour, "Position");
    const int lit = copy.calc("multiply", colour, "Colour", ring, "Mask");
    const int alpha = copy.add("makecoloura");
    copy.to(lit, "Result", alpha, "Colour");
    copy.to(ring, "Mask", alpha, "Alpha");
    const int give = copy.add("sub_out_vec4");
    copy.to(alpha, "Colour", give, "Value");

    Maker m("Ring Swarm", GraphMode::Source);
    const int count = m.control(1, "Copies", 0.55f);
    const int copies = m.add("remap", {{"To low", 1.0f}, {"To high", 48.0f}});
    m.to(count, "Value", copies, "Value");
    std::string stored;
    addSubgraph(m.g, copy.g, stored);
    const int swarm = m.add("collection", {{"Combine", 0.0f}});
    if (GraphNode* node = m.g.find(swarm)) {
        node->ref = stored;
    }
    m.to(copies, "Result", swarm, "Copies");
    const int out = m.add("output");
    m.to(swarm, "Colour", out, "Colour");
    return m.g;
}

GraphDocument buildNeonPath() {
    Maker m("Neon Path", GraphMode::Source);
    const int length = m.control(1, "Length", 0.45f);
    const int beat = m.add("beat");
    const int turn = m.times(beat, "Beats", 0.25f);
    const int start = m.add("fract");
    m.to(turn, "Result", start, "Value");
    const int end = m.calc("add", start, "Result", length, "Value");
    const int path = m.add("path", {{"Points", 6.0f}, {"Closed", 1.0f}, {"X 1", -0.62f}, {"Y 1", -0.08f}, {"X 2", -0.2f}, {"Y 2", 0.34f}, {"X 3", 0.02f}, {"Y 3", -0.02f}, {"X 4", 0.32f}, {"Y 4", 0.36f}, {"X 5", 0.62f}, {"Y 5", -0.1f}, {"X 6", 0.0f}, {"Y 6", -0.36f}});
    m.to(start, "Result", path, "Trim From");
    m.to(end, "Result", path, "Trim To");
    const int whole = m.add("path", {{"Points", 6.0f}, {"Closed", 1.0f}, {"X 1", -0.62f}, {"Y 1", -0.08f}, {"X 2", -0.2f}, {"Y 2", 0.34f}, {"X 3", 0.02f}, {"Y 3", -0.02f}, {"X 4", 0.32f}, {"Y 4", 0.36f}, {"X 5", 0.62f}, {"Y 5", -0.1f}, {"X 6", 0.0f}, {"Y 6", -0.36f}});
    const int tube = m.add("stroke", {{"Width", 0.006f}, {"Softness", 0.004f}});
    m.to(whole, "Distance", tube, "Distance");
    const int dim = m.times(tube, "Mask", 0.18f);
    const int core = m.add("stroke", {{"Width", 0.008f}, {"Softness", 0.006f}});
    m.to(path, "Distance", core, "Distance");
    const int away = m.plus(path, "Distance", 0.012f);
    const int halo = m.add("divide", {{"A", 0.014f}});
    m.to(away, "Result", halo, "B");
    const int soft = m.add("power", {{"Exponent", 1.5f}});
    m.to(halo, "Result", soft, "Base");
    const int hue = m.calc("add", path, "Along", turn, "Result");
    const int colour = m.add("hsv", {{"Saturation", 0.85f}, {"Value", 1.0f}});
    m.to(hue, "Result", colour, "Hue");
    const int glow = m.calc("multiply", colour, "Colour", soft, "Result");
    const int white = m.calc("add", glow, "Result", core, "Mask");
    const int all = m.calc("add", white, "Result", dim, "Result");
    const int solid = m.add("makecoloura");
    m.to(all, "Result", solid, "Colour");
    const int out = m.add("output");
    m.to(solid, "Colour", out, "Colour");
    return m.g;
}

GraphDocument buildSpectrumCity() {
    Maker m("Spectrum City", GraphMode::Source);
    const int height = m.control(1, "Height", 0.6f);
    const int uv = m.add("uv");
    const int side = m.add("splitvec2");
    m.to(uv, "UV", side, "Vector");
    const int columns = m.times(side, "X", 40.0f);
    const int whole = m.add("floor");
    m.to(columns, "Result", whole, "Value");
    const int part = m.add("fract");
    m.to(columns, "Result", part, "Value");
    const int back = m.add("divide", {{"B", 40.0f}});
    m.to(whole, "Result", back, "A");
    const int level = m.add("spectrum");
    m.to(back, "Result", level, "Position");
    const int high = m.calc("multiply", level, "Value", height, "Value");
    const int bar = m.plus(high, "Result", 0.02f);
    const int above = m.add("add", {{"B", -0.16f}});
    m.to(side, "Y", above, "A");
    const int mirrored = m.add("abs");
    m.to(above, "Result", mirrored, "Value");
    const int inside = m.calc("subtract", bar, "Result", mirrored, "Result");
    const int mask = m.add("smoothstep", {{"From", 0.0f}, {"To", 0.006f}});
    m.to(inside, "Result", mask, "Value");
    const int middle = m.plus(part, "Result", -0.5f);
    const int off = m.add("abs");
    m.to(middle, "Result", off, "Value");
    const int edge = m.add("step", {{"Edge", 0.4f}});
    m.to(off, "Result", edge, "Value");
    const int open = m.add("subtract", {{"A", 1.0f}});
    m.to(edge, "Result", open, "B");
    const int bars = m.calc("multiply", mask, "Result", open, "Result");
    const int ground = m.add("smoothstep", {{"From", -0.004f}, {"To", 0.004f}});
    m.to(above, "Result", ground, "Value");
    const int shine = m.add("mix", {{"A", 0.18f}, {"B", 1.0f}});
    m.to(ground, "Result", shine, "Amount");
    const int lit = m.calc("multiply", bars, "Result", shine, "Result");
    const int position = m.times(mirrored, "Result", 1.6f);
    const int ramp = m.add("ramp", {{"Middle at", 0.4f}});
    const int low = m.add("colour", {{"Red", 0.1f}, {"Green", 0.9f}, {"Blue", 0.95f}});
    const int half = m.add("colour", {{"Red", 0.45f}, {"Green", 0.3f}, {"Blue", 1.0f}});
    const int top = m.add("colour", {{"Red", 1.0f}, {"Green", 0.25f}, {"Blue", 0.6f}});
    m.to(position, "Result", ramp, "Position");
    m.to(low, "Colour", ramp, "First");
    m.to(half, "Colour", ramp, "Middle");
    m.to(top, "Colour", ramp, "Last");
    const int colour = m.calc("multiply", ramp, "Colour", lit, "Result");
    const int solid = m.add("makecoloura");
    m.to(colour, "Result", solid, "Colour");
    const int out = m.add("output");
    m.to(solid, "Colour", out, "Colour");
    return m.g;
}

GraphDocument buildMidiKeys() {
    Maker m("MIDI Keys", GraphMode::Source);
    const int spread = m.control(1, "Spread", 0.6f);
    const int key = m.add("midi_last_note");
    const int bend = m.add("midi_bend");
    const int octave = m.add("divide", {{"B", 12.0f}});
    m.to(key, "Note", octave, "A");
    const int low = m.add("subtract", {{"B", 3.0f}});
    m.to(octave, "Result", low, "A");
    const int wide = m.times(low, "Result", 0.28f);
    const int x = m.plus(wide, "Result", -0.7f);
    const int y = m.times(bend, "Bend", 0.35f);
    const int point = m.add("makevec2");
    m.to(x, "Result", point, "X");
    m.to(y, "Result", point, "Y");
    const int uv = m.add("centered");
    const int local = m.calc("subtract", uv, "UV", point, "Vector");
    const int grow = m.calc("multiply", key, "Seconds", spread, "Value");
    const int radius = m.plus(grow, "Result", 0.06f);
    const int ring = m.add("ring", {{"Thickness", 0.012f}, {"Softness", 0.02f}});
    m.to(local, "Result", ring, "Position");
    m.to(radius, "Result", ring, "Radius");
    const int age = m.times(key, "Seconds", -2.2f);
    const int fade = m.add("exp");
    m.to(age, "Result", fade, "Value");
    const int wave = m.calc("multiply", ring, "Mask", fade, "Result");
    const int far = m.add("length");
    m.to(local, "Result", far, "Value");
    const int near = m.plus(far, "Length", 0.03f);
    const int spot = m.add("divide", {{"A", 0.035f}});
    m.to(near, "Result", spot, "B");
    const int hold = m.add("smooth_value", {{"Rise", 0.02f}, {"Fall", 0.6f}});
    const int force = m.calc("multiply", key, "Held", key, "Velocity");
    m.to(force, "Result", hold, "Value");
    const int glow = m.calc("multiply", spot, "Result", hold, "Value");
    const int light = m.calc("add", wave, "Result", glow, "Result");
    const int hue = m.add("fract");
    m.to(octave, "Result", hue, "Value");
    const int colour = m.add("hsv", {{"Saturation", 0.8f}, {"Value", 1.0f}});
    m.to(hue, "Result", colour, "Hue");
    const int shine = m.calc("multiply", colour, "Colour", light, "Result");
    const int solid = m.add("makecoloura");
    m.to(shine, "Result", solid, "Colour");
    const int out = m.add("output");
    m.to(solid, "Colour", out, "Colour");
    return m.g;
}

GraphDocument buildBurningEdge() {
    Maker m("Burning Edge", GraphMode::Transition);
    const int width = m.control(1, "Edge", 0.35f);
    const int cloud = m.add("fbm", {{"Scale", 5.0f}, {"Speed", 0.15f}, {"Octaves", 5.0f}});
    const int progress = m.add("transition_progress");
    const int band = m.add("remap", {{"To low", 0.02f}, {"To high", 0.22f}});
    m.to(width, "Value", band, "Value");
    const int reach = m.add("remap", {{"To low", -0.24f}, {"To high", 1.0f}});
    m.to(progress, "Progress", reach, "Value");
    const int ahead = m.calc("subtract", reach, "Result", cloud, "Value");
    const int share = m.calc("divide", ahead, "Result", band, "Result");
    const int gone = m.add("clamp");
    m.to(share, "Result", gone, "Value");
    const int from = m.add("transition_from");
    const int to = m.add("transition_to");
    const int blend = m.add("mix");
    m.to(from, "Colour", blend, "A");
    m.to(to, "Colour", blend, "B");
    m.to(gone, "Result", blend, "Amount");
    const int rest = m.add("subtract", {{"A", 1.0f}});
    m.to(gone, "Result", rest, "B");
    const int hot = m.calc("multiply", gone, "Result", rest, "Result");
    const int strong = m.times(hot, "Result", 4.0f);
    const int fire = m.add("colour", {{"Red", 1.0f}, {"Green", 0.42f}, {"Blue", 0.08f}});
    const int flame = m.calc("multiply", fire, "Colour", strong, "Result");
    const int all = m.calc("add", blend, "Result", flame, "Result");
    const int out = m.add("output");
    m.to(all, "Result", out, "Colour");
    return m.g;
}

GraphDocument buildGlassLayer() {
    Maker m("Glass Layer", GraphMode::Mixer);
    const int strength = m.control(1, "Strength", 0.5f);
    const int layer = m.add("mixer_layer");
    const int light = m.add("luma");
    m.to(layer, "Colour", light, "Colour");
    const int amount = m.times(strength, "Value", 0.3f);
    const int bend = m.add("displace", {{"Direction", 0.12f}});
    m.to(light, "Luminance", bend, "Value");
    m.to(amount, "Result", bend, "Amount");
    const int below = m.add("mixer_base");
    m.to(bend, "UV", below, "UV");
    const int tinted = m.times(layer, "Colour", 0.35f);
    const int glass = m.add("blend", {{"Mode", 3.0f}});
    m.to(below, "Colour", glass, "Base");
    m.to(tinted, "Result", glass, "Top");
    const int out = m.add("output");
    m.to(glass, "Colour", out, "Colour");
    return m.g;
}

}

const std::vector<ExampleGraph>& exampleGraphs() {
    static const std::vector<ExampleGraph> examples = {
        {"Wavy Rainbow", buildWavyRainbow, GraphMode::Effect, "Three sliders drive a wave and a turning hue. Shows how a Control node becomes a slider and how Map Range gives it a useful range."},
        {"Mirror Swirl", buildMirrorSwirl, GraphMode::Effect, "Two distortions one after the other. Shows that a changed UV wire can go through several nodes before Sample Picture reads the picture."},
        {"Kick Pulse", buildKickPulse, GraphMode::Effect, "Every kick zooms into the picture. Shows the Audio node."},
        {"Trails", buildTrails, GraphMode::Effect, "Bright parts leave a trail. Shows Previous Picture, the picture of the last frame."},
        {"Zoom Echo", buildZoomEcho, GraphMode::Effect, "An echo that keeps growing out of the picture. Shows passes: Pass keeps a picture of its own and Read Pass takes it back in the next frame."},
        {"Colour per Beat", buildColourPerBeat, GraphMode::Effect, "The colours turn a step further with every beat. Shows nodes with memory: Counter counts the beats and Smooth makes the change soft."},
        {"Bass Follower", buildBassFollower, GraphMode::Effect, "The picture jumps with the bass and settles slowly. Shows Envelope Follower with attack and release."},
        {"Title Wave", buildTitleWave, GraphMode::Effect, "A waving title over the picture. Shows the Text node, its transparent background and how to colour it."},
        {"Aurora", buildAurora, GraphMode::Source, "Northern lights made of two noises. Shows a source: a graph that makes its own picture and plays like a clip."},
        {"Ring Swarm", buildRingSwarm, GraphMode::Source, "Many rings from one small group. Shows a Collection and Copy Number, which gives every copy its own place and colour."},
        {"Neon Path", buildNeonPath, GraphMode::Source, "A light runs along a line in time with the beat. Shows Path with Trim and Stroke."},
        {"Spectrum City", buildSpectrumCity, GraphMode::Source, "Bars that follow the sound. Shows how Floor and Fraction make columns and how Spectrum reads one frequency for each of them."},
        {"MIDI Keys", buildMidiKeys, GraphMode::Source, "Every key you play lights up at its place. Shows MIDI Keyboard and MIDI Pitch Bend."},
        {"Burning Edge", buildBurningEdge, GraphMode::Transition, "The old picture burns away. Shows a transition: From Picture, To Picture and Progress."},
        {"Glass Layer", buildGlassLayer, GraphMode::Mixer, "The layer bends the picture below like glass. Shows a mixer, which appears in the Blend list of every layer."},
    };
    return examples;
}

}
