#include "core/node_compile.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>

namespace nvj {

namespace {

constexpr int kMaxPassSamplers = 16;

bool writesBuffer(const std::string& type) {
    return type == "pass" || type == "delay";
}

bool needsFile(const GraphNode& node) {
    const NodeSpec* spec = findNodeSpec(node.type);
    return isPassNode(node.type) || (spec != nullptr && spec->memory && !node.bypass);
}

std::string cleanLabel(const std::string& text, int index) {
    std::string out;
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7F || c == '"' || c == '\\') {
            continue;
        }
        out.push_back(c);
    }
    if (out.empty()) {
        out = "Control " + std::to_string(index + 1);
    }
    return utf::cut(out, 40);
}

int bufferOf(const GraphNode& node) {
    const NodeSpec* spec = findNodeSpec(node.type);
    if (spec == nullptr) {
        return 0;
    }
    std::vector<float> values = node.values;
    fillNodeValues(*spec, values);
    const size_t at = spec->inputs.size();
    return at < values.size() ? std::clamp(static_cast<int>(std::lround(values[at])), 0, 3) : 0;
}

float constOf(const GraphNode& node, size_t index, float fallback) {
    const NodeSpec* spec = findNodeSpec(node.type);
    if (spec == nullptr) {
        return fallback;
    }
    std::vector<float> values = node.values;
    fillNodeValues(*spec, values);
    const size_t at = spec->inputs.size() + index;
    return at < values.size() ? values[at] : fallback;
}

char letter(int buffer) {
    return static_cast<char>('a' + buffer);
}

}

bool isPassNode(const std::string& type) {
    return type == "pass" || type == "pass_read" || type == "delay";
}

bool graphUsesPasses(const GraphDocument& graph) {
    if (std::any_of(graph.nodes.begin(), graph.nodes.end(), needsFile)) {
        return true;
    }
    return std::any_of(graph.subgraphs.begin(), graph.subgraphs.end(), [](const GraphDocument& body) { return std::any_of(body.nodes.begin(), body.nodes.end(), needsFile); });
}

namespace {

const char* kMonitorTransition = R"glsl(uniform float uProgress;
#define uFrom uChannel0
#define uTo uChannel1
vec4 colFrom(vec2 uv) {
    return texture(uChannel0, uv);
}
vec4 colTo(vec2 uv) {
    return texture(uChannel1, uv);
}
)glsl";

const char* kMonitorMixer = R"glsl(uniform float uProgress;
#define uTex uChannel1
#define nvjMixOpacity uProgress
vec4 nvjMixLayer(vec2 uv) {
    vec4 t = texture(uChannel1, uv);
    return vec4(t.a > 0.001 ? t.rgb / t.a : t.rgb, t.a);
}
vec4 nvjMixBase(vec2 uv) {
    return vec4(texture(uChannel0, uv).rgb, 1.0);
}
)glsl";

int samplerCount(const std::string& code, size_t channels, bool image, bool memory) {
    int count = static_cast<int>(channels);
    count += image ? 1 : 0;
    count += memory ? 1 : 0;
    count += code.find("spec(") != std::string::npos || code.find("wave(") != std::string::npos || code.find("uAudioTex") != std::string::npos ? 1 : 0;
    for (const char* name : {"personMask(", "uDepth,", "uPrev,"}) {
        count += code.find(name) != std::string::npos ? 1 : 0;
    }
    for (size_t i = 0; i < kMaxNodePictures; ++i) {
        count += code.find("texture(uNodePicture" + std::to_string(i) + ",") != std::string::npos ? 1 : 0;
    }
    for (size_t i = 0; i < kMaxNodeLuts; ++i) {
        count += code.find("texture(uNodeLut" + std::to_string(i) + ",") != std::string::npos ? 1 : 0;
    }
    return count;
}

CompiledGraph buildFile(const GraphDocument& flat, const std::map<int, int>& origin, const GraphDocument& table, bool monitor) {
    CompiledGraph result;
    const auto fail = [&result](int node, const std::string& message) {
        result.errors.push_back({node, message});
    };
    const auto shown = [&origin](int id) {
        const auto it = origin.find(id);
        return it == origin.end() ? id : it->second;
    };
    const GraphMode mode = flat.mode;

    std::array<int, 4> writer{-1, -1, -1, -1};
    int outputNode = -1;
    std::array<bool, kGraphControls> controlUsed{};
    for (const GraphNode& node : flat.nodes) {
        const NodeSpec* spec = findNodeSpec(node.type);
        if (spec == nullptr) {
            fail(shown(node.id), "Unknown node type '" + utf::cut(node.type, 40) + "'");
            return result;
        }
        if (spec->isOutput) {
            outputNode = node.id;
        }
        if (writesBuffer(node.type)) {
            const int buffer = bufferOf(node);
            if (writer[static_cast<size_t>(buffer)] >= 0) {
                fail(shown(node.id), std::string("Two nodes write buffer ") + static_cast<char>('A' + buffer) + ". Give each Pass and Delay Value its own buffer");
                return result;
            }
            writer[static_cast<size_t>(buffer)] = node.id;
        }
        if (node.type == "control") {
            const int index = static_cast<int>(std::lround(constOf(node, 0, 1.0f))) - 1;
            if (index >= 0 && index < kGraphControls) {
                controlUsed[static_cast<size_t>(index)] = true;
            }
        }
    }
    for (const GraphNode& node : flat.nodes) {
        if (node.type == "pass_read" && writer[static_cast<size_t>(bufferOf(node))] < 0) {
            fail(shown(node.id), std::string("No Pass node writes buffer ") + static_cast<char>('A' + bufferOf(node)));
            return result;
        }
    }
    if (outputNode < 0) {
        fail(-1, mode == GraphMode::Source ? "The source needs an Output node" : "The effect needs an Output node");
        return result;
    }
    int highest = 0;
    for (int i = 0; i < kGraphControls; ++i) {
        if (controlUsed[static_cast<size_t>(i)]) {
            highest = i + 1;
        }
    }

    std::string params;
    std::string paramAt = "float paramAt(int i) {\n";
    std::string packed = "vec4(";
    for (int i = 0; i < highest; ++i) {
        const GraphControl& control = table.controls[static_cast<size_t>(i)];
        params += "#pragma nyrexvj param ctl" + std::to_string(i + 1) + " float \"" + cleanLabel(control.label, i) + "\" 0 1 " + formatShaderFloat(std::clamp(control.value, 0.0f, 1.0f)) + "\n";
        paramAt += "    if (i == " + std::to_string(i) + ") {\n        return ctl" + std::to_string(i + 1) + ";\n    }\n";
    }
    paramAt += "    return 0.0;\n}\n";
    for (int i = 0; i < 4; ++i) {
        packed += i < highest ? "ctl" + std::to_string(i + 1) : std::string("0.0");
        packed += i < 3 ? ", " : ")";
    }

    const bool filter = mode == GraphMode::Effect;
    const bool pair = mode == GraphMode::Transition || mode == GraphMode::Mixer;
    std::set<int> used;
    std::string sections;
    std::string remembering;
    int passes = 0;
    NodeInputs inputs;
    std::vector<int> memory;

    const auto buildSection = [&](int root, int buffer, bool step) -> bool {
        GraphDocument copy = flat;
        copy.linkLimit = kMaxFlatLinks;
        bool delayRoot = false;
        if (root >= 0) {
            const GraphNode* rootNode = copy.find(root);
            delayRoot = rootNode != nullptr && rootNode->type == "delay";
            const GraphLink* feeding = copy.linkInto(root, 0);
            const GraphLink moved = feeding != nullptr ? *feeding : GraphLink{};
            copy.disconnect(outputNode, 0);
            if (feeding != nullptr) {
                copy.links.push_back({moved.fromNode, moved.fromPort, outputNode, 0});
            }
        }
        copy.links.erase(std::remove_if(copy.links.begin(), copy.links.end(), [&copy](const GraphLink& link) {
                             const GraphNode* to = copy.find(link.toNode);
                             return to != nullptr && writesBuffer(to->type);
                         }),
                         copy.links.end());
        CompileOptions options;
        options.limit = kMaxFlatNodes;
        options.passes = true;
        options.table = &table;
        options.inputs = &inputs;
        options.memory = &memory;
        options.step = step;
        const CompiledGraph made = compileGraphWith(copy, options);
        const std::string where = step ? std::string("Memory: ") : (root < 0 ? std::string("Picture: ") : std::string("Buffer ") + static_cast<char>('A' + buffer) + ": ");
        if (!made.ok) {
            for (const GraphError& error : made.errors) {
                result.errors.push_back({error.node < 0 ? error.node : shown(error.node), where + error.message});
            }
            return false;
        }
        result.textureReads += made.textureReads;
        std::set<int> reads;
        for (int id : made.usedNodes) {
            used.insert(shown(id));
            const GraphNode* node = copy.find(id);
            if (node != nullptr && isPassNode(node->type)) {
                reads.insert(bufferOf(*node));
            }
        }
        if (delayRoot) {
            reads.insert(buffer);
        }
        const int place = step ? -1 : (root < 0 ? -1 : shown(root));
        const bool picture = filter && made.glsl.find("uTex") != std::string::npos;
        if (static_cast<int>(reads.size()) + (picture ? 1 : 0) > 4) {
            fail(place, where + "a pass can read four pictures at most");
            return false;
        }
        if (samplerCount(made.glsl, reads.size() + (picture ? 1u : 0u) + (pair ? 2u : 0u), root < 0 && !step, !memory.empty()) > kMaxPassSamplers) {
            fail(place, where + "too many pictures are read at once, the limit is: " + std::to_string(kMaxPassSamplers));
            return false;
        }
        std::string text;
        if (step) {
            text += "#pragma nyrexvj memory\n";
        } else if (root < 0) {
            text += "#pragma nyrexvj image\n";
        } else {
            const GraphNode* rootNode = copy.find(root);
            const float size = delayRoot ? 0.25f : std::clamp(rootNode != nullptr ? constOf(*rootNode, 1, 1.0f) : 1.0f, 0.25f, 1.0f);
            text += std::string("#pragma nyrexvj buffer ") + letter(buffer);
            if (size < 0.999f) {
                text += " scale " + formatShaderFloat(size);
            }
            text += "\n";
        }
        int channel = 0;
        std::string defines;
        std::string readPass = "vec4 nvjReadPass(int b, vec2 q) {\n";
        std::string readDelay = "float nvjReadDelay(int b, int f) {\n";
        if (pair) {
            text += "#pragma nyrexvj channel 0 from\n#pragma nyrexvj channel 1 to\n";
            defines += mode == GraphMode::Mixer ? kMonitorMixer : kMonitorTransition;
            channel = 2;
        }
        if (picture) {
            text += "#pragma nyrexvj channel 0 picture\n";
            defines += "#define uTex uChannel0\n";
            channel = 1;
        }
        for (int b : reads) {
            const std::string sampler = "uChannel" + std::to_string(channel);
            text += "#pragma nyrexvj channel " + std::to_string(channel) + " buffer " + letter(b) + "\n";
            readPass += "    if (b == " + std::to_string(b) + ") {\n        return texture(" + sampler + ", q);\n    }\n";
            readDelay += "    if (b == " + std::to_string(b) + ") {\n        int w = textureSize(" + sampler + ", 0).x;\n        return texelFetch(" + sampler + ", ivec2(clamp(f, 0, min(w - 1, 127)), 0), 0).r;\n    }\n";
            if (delayRoot && b == buffer) {
                defines += "#define nvjSelf " + sampler + "\n";
            }
            ++channel;
        }
        readPass += "    return vec4(0.0);\n}\n";
        readDelay += "    return 0.0;\n}\n";
        if (made.glsl.find("uPrev") != std::string::npos) {
            defines += "uniform sampler2D uPrev;\n";
        }
        text += defines;
        text += paramAt;
        text += nodeFilePrelude();
        if (made.glsl.find("personMask") != std::string::npos || made.glsl.find("uPerson") != std::string::npos) {
            text += nodePersonHelper();
        }
        if (!reads.empty()) {
            text += readPass;
            text += readDelay;
        }
        text += made.glsl;
        if (step) {
            text += "\nvoid main() {\n    fragColor = nvjRemember(vec2(0.5), " + packed + ", int(gl_FragCoord.x));\n}\n";
        } else if (delayRoot) {
            text += "\nvoid main() {\n    ivec2 px = ivec2(gl_FragCoord.xy);\n    if (px.y > 0 || px.x > 127) {\n        fragColor = vec4(0.0);\n        return;\n    }\n    if (px.x == 0) {\n        fragColor = vec4(effect(vec2(0.5), " + packed + ").r, 0.0, 0.0, 1.0);\n        return;\n    }\n    fragColor = texelFetch(nvjSelf, ivec2(px.x - 1, 0), 0);\n}\n";
        } else {
            text += "\nvoid main() {\n    fragColor = effect(vUv, " + packed + ");\n}\n";
        }
        if (step) {
            remembering = text;
        } else {
            sections += text;
        }
        ++passes;
        return true;
    };

    for (int b = 0; b < 4; ++b) {
        if (writer[static_cast<size_t>(b)] >= 0 && !buildSection(writer[static_cast<size_t>(b)], b, false)) {
            return result;
        }
    }
    if (!buildSection(-1, 0, false)) {
        return result;
    }
    if (!memory.empty() && !buildSection(-1, 0, true)) {
        return result;
    }
    inputs.memory = static_cast<int>(memory.size());
    std::string file;
    if (monitor) {
        file += "#pragma nyrexvj filter\n#pragma nyrexvj monitor\n";
    } else if (filter) {
        file += "#pragma nyrexvj filter\n";
    } else {
        file += "#pragma nyrexvj alpha\n";
    }
    if (!inputs.empty()) {
        file += "#pragma nyrexvj node " + nodeInputsToLine(inputs) + "\n";
    }
    file += params;
    file += remembering;
    file += sections;
    result.ok = true;
    result.shaderFile = file;
    result.passCount = passes;
    result.inputs = inputs;
    result.usedNodes.assign(used.begin(), used.end());
    result.hash = hashText(file);
    return result;
}

bool flattenFor(const GraphDocument& input, FlatGraph& flat, CompiledGraph& result) {
    flat = flattenGraph(input);
    if (flat.error.empty()) {
        return true;
    }
    result.errors.push_back({flat.errorNode, flat.error});
    return false;
}

GraphDocument standaloneBody(const GraphDocument& graph, const GraphDocument& body) {
    GraphDocument alone = body;
    alone.mode = graph.mode;
    alone.controls = graph.controls;
    alone.subgraphs = graph.subgraphs;
    for (GraphNode& node : alone.nodes) {
        if (!isBoundaryInType(node.type)) {
            continue;
        }
        const float given = node.values.empty() ? 0.0f : node.values[0];
        const PortType type = boundaryPortType(node.type);
        node.type = type == PortType::Float ? "number" : (type == PortType::Vec2 ? "vector2" : "colour");
        node.values.clear();
        if (type == PortType::Float) {
            node.values.push_back(given);
        } else {
            node.values.assign(type == PortType::Vec2 ? 2u : 3u, 0.0f);
        }
    }
    return alone;
}

int placeInFlat(const FlatGraph& flat, const MonitorPlace& place) {
    if (place.body.empty() || !place.path.empty()) {
        std::vector<int> wanted = place.path;
        wanted.push_back(place.node);
        for (const auto& entry : flat.place) {
            if (entry.second == wanted) {
                return entry.first;
            }
        }
    }
    if (!place.body.empty()) {
        for (const auto& entry : flat.place) {
            const auto body = flat.bodyOf.find(entry.first);
            if (body != flat.bodyOf.end() && body->second == place.body && !entry.second.empty() && entry.second.back() == place.node) {
                return entry.first;
            }
        }
    }
    return -1;
}

}

CompiledGraph compileGraphFile(const GraphDocument& input) {
    CompiledGraph result;
    if (input.mode != GraphMode::Effect && input.mode != GraphMode::Source) {
        for (const GraphNode& node : input.nodes) {
            const NodeSpec* spec = findNodeSpec(node.type);
            if (spec != nullptr && (spec->memory || isPassNode(node.type))) {
                result.errors.push_back({node.id, std::string(spec->title) + " remembers something from frame to frame and cannot be used in a " + graphModeName(input.mode) + ". It works in an effect or a source"});
                return result;
            }
        }
        result.errors.push_back({-1, "Passes and nodes with memory work in an effect or a source"});
        return result;
    }
    if (!hasGroupNodes(input)) {
        return buildFile(input, {}, input, false);
    }
    FlatGraph flat;
    if (!flattenFor(input, flat, result)) {
        return result;
    }
    return buildFile(flat.graph, flat.origin, input, false);
}

CompiledGraph compileMonitorFile(const GraphDocument& graph, const MonitorPlace& place) {
    CompiledGraph result;
    const auto fail = [&result](const std::string& message) {
        result.errors.push_back({-1, message});
        return result;
    };
    GraphDocument alone;
    const GraphDocument* table = &graph;
    FlatGraph flat;
    int node = -1;
    if (flattenFor(graph, flat, result)) {
        node = placeInFlat(flat, place);
    }
    if (node < 0 && !place.body.empty()) {
        const GraphDocument* body = graph.findSubgraph(place.body);
        if (body != nullptr) {
            result.errors.clear();
            alone = standaloneBody(graph, *body);
            table = &alone;
            if (flattenFor(alone, flat, result)) {
                MonitorPlace inside;
                inside.node = place.node;
                node = placeInFlat(flat, inside);
            }
        }
    }
    if (!result.errors.empty()) {
        return result;
    }
    if (node < 0) {
        return fail("The node is not there any more");
    }
    GraphDocument& doc = flat.graph;
    doc.linkLimit = kMaxFlatLinks;
    int port = 0;
    const GraphNode* watched = doc.find(node);
    const NodeSpec* spec = watched != nullptr ? findNodeSpec(watched->type) : nullptr;
    if (spec != nullptr && spec->outputs.empty()) {
        const GraphLink* feeding = doc.linkInto(node, 0);
        if (feeding == nullptr) {
            return fail("Nothing is connected to this node");
        }
        node = feeding->fromNode;
        port = feeding->fromPort;
    } else if (spec != nullptr) {
        port = place.port >= 0 && place.port < static_cast<int>(spec->outputs.size()) ? place.port : pictureOutputPort(*spec);
    } else {
        port = std::max(place.port, 0);
    }
    for (int guard = 0; guard < 64; ++guard) {
        const auto next = flat.outputOf.find({node, port});
        if (next == flat.outputOf.end()) {
            break;
        }
        node = next->second.first;
        port = next->second.second;
    }
    if (doc.find(node) == nullptr) {
        return fail("Nothing is connected to this output");
    }

    int output = -1;
    for (auto it = doc.nodes.begin(); it != doc.nodes.end();) {
        const NodeSpec* kind = findNodeSpec(it->type);
        if (kind != nullptr && kind->isOutput) {
            output = it->id;
        }
        it = isBoundaryOutType(it->type) ? doc.nodes.erase(it) : std::next(it);
    }
    doc.links.erase(std::remove_if(doc.links.begin(), doc.links.end(), [&doc](const GraphLink& link) { return doc.find(link.toNode) == nullptr || doc.find(link.fromNode) == nullptr; }), doc.links.end());
    const auto add = [&doc](const char* type) {
        GraphNode made;
        made.id = doc.nextId++;
        made.type = type;
        fillNodeValues(*findNodeSpec(type), made.values);
        doc.nodes.push_back(made);
        return made.id;
    };
    if (output < 0) {
        output = add("output");
    }
    doc.disconnect(output, 0);
    result.shown = outputPortType(doc, node, port);
    if (result.shown == PortType::Vec2) {
        const int parts = add("splitvec2");
        const int colour = add("makecolour");
        doc.links.push_back({node, port, parts, 0});
        doc.links.push_back({parts, 0, colour, 0});
        doc.links.push_back({parts, 1, colour, 1});
        doc.links.push_back({colour, 0, output, 0});
    } else {
        doc.links.push_back({node, port, output, 0});
    }
    const PortType type = result.shown;
    result = buildFile(doc, flat.origin, *table, true);
    result.shown = type;
    return result;
}

}
