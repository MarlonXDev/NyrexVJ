#include "core/node_compile.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>

namespace nvj {

namespace {

bool writesBuffer(const std::string& type) {
    return type == "pass" || type == "delay";
}

bool passType(const std::string& type) {
    return type == "pass" || type == "pass_read" || type == "delay";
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

bool graphUsesPasses(const GraphDocument& graph) {
    for (const GraphNode& node : graph.nodes) {
        if (passType(node.type)) {
            return true;
        }
    }
    for (const GraphDocument& body : graph.subgraphs) {
        for (const GraphNode& node : body.nodes) {
            if (passType(node.type)) {
                return true;
            }
        }
    }
    return false;
}

CompiledGraph compileGraphFile(const GraphDocument& input) {
    CompiledGraph result;
    const auto fail = [&result](int node, const std::string& message) {
        result.errors.push_back({node, message});
    };
    if (input.mode != GraphMode::Effect && input.mode != GraphMode::Source) {
        fail(-1, "Passes work in an effect or a source");
        return result;
    }
    GraphDocument flat;
    std::map<int, int> origin;
    if (hasGroupNodes(input)) {
        const FlatGraph made = flattenGraph(input);
        if (!made.error.empty()) {
            fail(made.errorNode, made.error);
            return result;
        }
        flat = made.graph;
        origin = made.origin;
    } else {
        flat = input;
    }
    const auto shown = [&origin](int id) {
        const auto it = origin.find(id);
        return it == origin.end() ? id : it->second;
    };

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
        fail(-1, input.mode == GraphMode::Source ? "The source needs an Output node" : "The effect needs an Output node");
        return result;
    }
    int highest = 0;
    for (int i = 0; i < kGraphControls; ++i) {
        if (controlUsed[static_cast<size_t>(i)]) {
            highest = i + 1;
        }
    }
    if (highest > 8) {
        fail(-1, "A source or an effect with passes can use the controls 1 to 8");
        return result;
    }

    std::string params;
    std::string paramAt = "float paramAt(int i) {\n";
    std::string packed = "vec4(";
    for (int i = 0; i < highest; ++i) {
        const GraphControl& control = input.controls[static_cast<size_t>(i)];
        params += "#pragma nyrexvj param ctl" + std::to_string(i + 1) + " float \"" + cleanLabel(control.label, i) + "\" 0 1 " + formatShaderFloat(std::clamp(control.value, 0.0f, 1.0f)) + "\n";
        paramAt += "    if (i == " + std::to_string(i) + ") {\n        return ctl" + std::to_string(i + 1) + ";\n    }\n";
    }
    paramAt += "    return 0.0;\n}\n";
    for (int i = 0; i < 4; ++i) {
        packed += i < highest ? "ctl" + std::to_string(i + 1) : std::string("0.0");
        packed += i < 3 ? ", " : ")";
    }

    const bool filter = input.mode == GraphMode::Effect;
    std::set<int> used;
    std::string sections;
    int passes = 0;

    const auto buildSection = [&](int root, int buffer) -> bool {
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
        options.table = &input;
        const CompiledGraph made = compileGraphWith(copy, options);
        const std::string where = root < 0 ? std::string("Picture: ") : std::string("Buffer ") + static_cast<char>('A' + buffer) + ": ";
        if (!made.ok) {
            for (const GraphError& error : made.errors) {
                result.errors.push_back({error.node < 0 ? error.node : shown(error.node), where + error.message});
            }
            return false;
        }
        std::set<int> reads;
        for (int id : made.usedNodes) {
            used.insert(shown(id));
            const GraphNode* node = copy.find(id);
            if (node == nullptr) {
                continue;
            }
            if (node->type == "previous" || node->type == "macro" || node->type == "person" || node->type == "depth" || node->type == "image" || node->type == "lut" || node->type == "ndi_picture" || node->type == "spout_picture" || node->type == "spectrum_flux") {
                const NodeSpec* spec = findNodeSpec(node->type);
                fail(shown(id), std::string(spec ? spec->title : node->type.c_str()) + (input.mode == GraphMode::Source ? " cannot be used in a source" : " cannot be used in an effect with passes"));
                return false;
            }
            if (passType(node->type)) {
                reads.insert(bufferOf(*node));
            }
        }
        if (delayRoot) {
            reads.insert(buffer);
        }
        const bool picture = filter && made.glsl.find("uTex") != std::string::npos;
        if (static_cast<int>(reads.size()) + (picture ? 1 : 0) > 4) {
            fail(root < 0 ? -1 : shown(root), where + "a pass can read four pictures at most");
            return false;
        }
        std::string text;
        if (root < 0) {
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
        text += defines;
        text += paramAt;
        text += nodeFilePrelude();
        text += readPass;
        text += readDelay;
        text += made.glsl;
        if (delayRoot) {
            text += "\nvoid main() {\n    ivec2 px = ivec2(gl_FragCoord.xy);\n    if (px.y > 0 || px.x > 127) {\n        fragColor = vec4(0.0);\n        return;\n    }\n    if (px.x == 0) {\n        fragColor = vec4(effect(vec2(0.5), " + packed + ").r, 0.0, 0.0, 1.0);\n        return;\n    }\n    fragColor = texelFetch(nvjSelf, ivec2(px.x - 1, 0), 0);\n}\n";
        } else {
            text += "\nvoid main() {\n    fragColor = effect(vUv, " + packed + ");\n}\n";
        }
        sections += text;
        ++passes;
        return true;
    };

    for (int b = 0; b < 4; ++b) {
        if (writer[static_cast<size_t>(b)] >= 0 && !buildSection(writer[static_cast<size_t>(b)], b)) {
            return result;
        }
    }
    if (!buildSection(-1, 0)) {
        return result;
    }
    std::string file;
    if (filter) {
        file += "#pragma nyrexvj filter\n";
    } else {
        file += "#pragma nyrexvj alpha\n";
    }
    file += params;
    file += sections;
    result.ok = true;
    result.shaderFile = file;
    result.passCount = passes;
    result.usedNodes.assign(used.begin(), used.end());
    result.hash = hashText(file);
    return result;
}

}
