#include "core/node_compile.hpp"
#include "core/composition.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <locale>
#include <map>
#include <sstream>

namespace nvj {

std::string formatShaderFloat(float value) {
    if (!std::isfinite(value)) {
        value = 0.0f;
    }
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream.precision(9);
    stream << value;
    std::string text = stream.str();
    if (text.find_first_of(".eE") == std::string::npos) {
        text += ".0";
    }
    if (value < 0.0f) {
        text = "(" + text + ")";
    }
    return text;
}

unsigned long long hashText(const std::string& text) {
    unsigned long long hash = 1469598103934665603ull;
    for (unsigned char c : text) {
        hash ^= c;
        hash *= 1099511628211ull;
    }
    return hash;
}

std::string CompiledGraph::errorFor(int node) const {
    for (const GraphError& error : errors) {
        if (error.node == node) {
            return error.message;
        }
    }
    return std::string();
}

std::string CompiledGraph::firstError() const {
    return errors.empty() ? std::string() : errors.front().message;
}

namespace {

struct Source {
    int node = 0;
    int port = 0;
};

struct NodeInfo {
    const GraphNode* node = nullptr;
    const NodeSpec* spec = nullptr;
    PortType generic = PortType::Float;
    std::vector<PortType> outputTypes;
};

std::string varName(int node, int port) {
    return "n" + std::to_string(node) + "_" + std::to_string(port);
}

std::string convertExpression(const std::string& expression, PortType from, PortType to) {
    if (from == to) {
        return expression;
    }
    if (from == PortType::Float) {
        return std::string(portTypeGlsl(to)) + "(" + expression + ")";
    }
    if (from == PortType::Vec3 && to == PortType::Vec4) {
        return "vec4(" + expression + ", 1.0)";
    }
    return "(" + expression + ").rgb";
}

std::string substitute(const std::string& templ, const std::vector<std::string>& inputs, const std::vector<std::string>& outputs, const std::vector<float>& values, size_t inputCount, PortType generic, int id, const std::vector<std::pair<std::string, std::string>>& extra) {
    std::string result;
    result.reserve(templ.size() * 2);
    for (size_t i = 0; i < templ.size(); ++i) {
        if (templ[i] != '{') {
            result.push_back(templ[i]);
            continue;
        }
        const size_t close = templ.find('}', i);
        if (close == std::string::npos || close - i > 7) {
            result.push_back(templ[i]);
            continue;
        }
        const std::string token = templ.substr(i + 1, close - i - 1);
        std::string replacement;
        bool known = false;
        if (token == "T") {
            replacement = portTypeGlsl(generic);
            known = true;
        } else if (token == "id") {
            replacement = std::to_string(id);
            known = true;
        } else if (const auto word = std::find_if(extra.begin(), extra.end(), [&token](const auto& item) { return item.first == token; }); word != extra.end()) {
            replacement = word->second;
            known = true;
        } else if (token.size() >= 2 && (token[0] == 'i' || token[0] == 'o' || token[0] == 'c') && std::isdigit(static_cast<unsigned char>(token[1]))) {
            size_t end = 1;
            size_t index = 0;
            while (end < token.size() && std::isdigit(static_cast<unsigned char>(token[end]))) {
                index = index * 10 + static_cast<size_t>(token[end] - '0');
                ++end;
            }
            const bool asInt = end + 1 == token.size() && token[end] == 'i';
            const bool plain = end == token.size();
            if (token[0] == 'i' && plain && index < inputs.size()) {
                replacement = inputs[index];
                known = true;
            } else if (token[0] == 'o' && plain && index < outputs.size()) {
                replacement = outputs[index];
                known = true;
            } else if (token[0] == 'c' && (plain || asInt) && inputCount + index < values.size()) {
                const float v = values[inputCount + index];
                replacement = asInt ? std::to_string(static_cast<int>(std::lround(v))) : formatShaderFloat(v);
                known = true;
            }
        }
        if (!known) {
            result.push_back(templ[i]);
            continue;
        }
        result += replacement;
        i = close;
    }
    return result;
}

std::string inputDeclarations(const NodeInputs& inputs) {
    std::string text;
    if (!inputs.signals.empty()) {
        text += "uniform vec4 uSignals[" + std::to_string(kMaxNodeSignals) + "];\n";
    }
    for (size_t i = 0; i < inputs.pictures.size(); ++i) {
        const std::string name = "uNodePicture" + std::to_string(i);
        text += "uniform sampler2D " + name + ";\nuniform float " + name + "On;\n";
    }
    for (size_t i = 0; i < inputs.luts.size(); ++i) {
        const std::string name = "uNodeLut" + std::to_string(i);
        text += "uniform sampler3D " + name + ";\nuniform float " + name + "On;\nuniform vec3 " + name + "Scale;\nuniform vec3 " + name + "Offset;\n";
    }
    return text.empty() ? text : text + "\n";
}

bool codeNames(const std::string& code, const char* name) {
    const size_t length = std::char_traits<char>::length(name);
    const auto letter = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    for (size_t at = code.find(name); at != std::string::npos; at = code.find(name, at + length)) {
        if ((at == 0 || !letter(code[at - 1])) && (at + length >= code.size() || !letter(code[at + length]))) {
            return true;
        }
    }
    return false;
}

int memorySlot(std::vector<int>& slots, int node) {
    const auto found = std::find(slots.begin(), slots.end(), node);
    if (found != slots.end()) {
        return static_cast<int>(found - slots.begin());
    }
    if (slots.size() >= kMaxNodeMemory) {
        return -1;
    }
    slots.push_back(node);
    return static_cast<int>(slots.size()) - 1;
}

}

namespace {

CompiledGraph compileFlat(const GraphDocument& graph, const CompileOptions& options) {
    const size_t nodeLimit = options.limit;
    NodeInputs& taken = *options.inputs;
    CompiledGraph result;
    const auto fail = [&result](int node, const std::string& message) {
        result.errors.push_back({node, message});
    };

    if (graph.nodes.empty()) {
        fail(-1, "The effect is empty");
        return result;
    }
    if (graph.nodes.size() > nodeLimit) {
        fail(-1, "Too many nodes in the effect: " + std::to_string(nodeLimit));
        return result;
    }

    std::map<int, NodeInfo> info;
    int outputNode = -1;
    int outputs = 0;
    for (const GraphNode& node : graph.nodes) {
        const NodeSpec* spec = findNodeSpec(node.type);
        if (!spec) {
            fail(node.id, "Unknown node type '" + utf::cut(node.type, 40) + "'");
            continue;
        }
        if (info.count(node.id)) {
            fail(node.id, "The node number is used twice");
            continue;
        }
        if (spec->scope == 2 && graph.mode != GraphMode::Transition) {
            fail(node.id, std::string(spec->title) + " works in a transition only");
            continue;
        }
        if (spec->scope == 1 && graph.mode == GraphMode::Transition) {
            fail(node.id, std::string(spec->title) + " needs the picture of an effect and cannot be used in a transition");
            continue;
        }
        if (spec->scope == 1 && graph.mode != GraphMode::Effect) {
            fail(node.id, std::string(spec->title) + " needs the picture of an effect and works in an effect only");
            continue;
        }
        if (spec->scope == 5 && graph.mode != GraphMode::Mixer) {
            fail(node.id, std::string(spec->title) + " works in a mixer only");
            continue;
        }
        if (spec->scope == 3 && (graph.mode == GraphMode::Transition || graph.mode == GraphMode::Mixer)) {
            fail(node.id, std::string(spec->title) + " works in an effect or a source only");
            continue;
        }
        if ((isPassNode(node.type) || (spec->memory && !node.bypass)) && !options.passes) {
            fail(node.id, std::string(spec->title) + " cannot be used inside a collection");
            continue;
        }
        if (isBoundaryInType(node.type) || isBoundaryOutType(node.type)) {
            fail(node.id, std::string(spec->title) + " can only be used inside a group");
            continue;
        }
        NodeInfo item;
        item.node = &node;
        item.spec = spec;
        info[node.id] = item;
        if (spec->isOutput) {
            outputNode = node.id;
            ++outputs;
        }
    }
    if (!result.errors.empty()) {
        return result;
    }
    if (outputs == 0 && !options.step) {
        fail(-1, "The effect needs an Output node");
        return result;
    }
    if (outputs > 1) {
        fail(outputNode, "The effect has more than one Output node");
        return result;
    }

    std::map<std::pair<int, int>, Source> inputSource;
    for (const GraphLink& link : graph.links) {
        const auto from = info.find(link.fromNode);
        const auto to = info.find(link.toNode);
        if (from == info.end() || to == info.end()) {
            fail(-1, "A connection points to a node that does not exist");
            return result;
        }
        if (link.fromPort < 0 || static_cast<size_t>(link.fromPort) >= from->second.spec->outputs.size() || link.toPort < 0 || static_cast<size_t>(link.toPort) >= to->second.spec->inputs.size()) {
            fail(link.toNode, "A connection points to a port that does not exist");
            return result;
        }
        if (inputSource.count({link.toNode, link.toPort})) {
            fail(link.toNode, "An input has two connections");
            return result;
        }
        inputSource[{link.toNode, link.toPort}] = {link.fromNode, link.fromPort};
    }

    const auto remembers = [](const NodeInfo& item) { return item.spec->memory && !item.node->bypass; };
    const auto readsMemory = [&](const NodeInfo& item) { return !options.step && remembers(item); };
    std::vector<int> roots;
    if (options.step) {
        roots = *options.memory;
    } else {
        roots.push_back(outputNode);
    }
    std::vector<int> order;
    std::map<int, int> state;
    bool loop = false;
    std::vector<std::pair<int, size_t>> stack;
    size_t nextRoot = 0;
    while (!loop) {
        if (stack.empty()) {
            while (nextRoot < roots.size() && (state[roots[nextRoot]] != 0 || info.count(roots[nextRoot]) == 0)) {
                ++nextRoot;
            }
            if (nextRoot >= roots.size()) {
                break;
            }
            stack.push_back({roots[nextRoot], 0});
            state[roots[nextRoot]] = 1;
        }
        auto& frame = stack.back();
        const NodeInfo& current = info[frame.first];
        if (frame.second < current.spec->inputs.size() && !readsMemory(current)) {
            const size_t port = frame.second++;
            const auto source = inputSource.find({frame.first, static_cast<int>(port)});
            if (source == inputSource.end()) {
                continue;
            }
            const int next = source->second.node;
            const int mark = state[next];
            if (mark == 1) {
                fail(next, "This node is part of a loop");
                loop = true;
            } else if (mark == 0) {
                state[next] = 1;
                stack.push_back({next, 0});
            }
        } else {
            state[frame.first] = 2;
            order.push_back(frame.first);
            stack.pop_back();
        }
    }
    if (loop) {
        return result;
    }

    std::map<int, std::vector<std::string>> expressions;
    std::string body;
    std::string codeFunctions;
    std::string collectionFunctions;
    bool copyGlobals = false;
    std::vector<std::string> helpers;
    int reads = 0;

    for (int id : order) {
        NodeInfo& item = info[id];
        const NodeSpec& spec = *item.spec;
        std::vector<float> values = item.node->values;
        fillNodeValues(spec, values);

        const bool leaf = readsMemory(item);
        PortType generic = PortType::Float;
        bool conflict = false;
        for (size_t k = 0; k < spec.inputs.size(); ++k) {
            if (!spec.inputs[k].generic || leaf) {
                continue;
            }
            const auto source = inputSource.find({id, static_cast<int>(k)});
            if (source == inputSource.end()) {
                continue;
            }
            const PortType from = info[source->second.node].outputTypes[static_cast<size_t>(source->second.port)];
            if (from == PortType::Float) {
                continue;
            }
            if (generic == PortType::Float) {
                generic = from;
            } else if (generic != from && !(portTypesConnect(from, generic) && from != PortType::Vec2 && generic != PortType::Vec2)) {
                fail(id, std::string(portTypeName(generic)) + " and " + portTypeName(from) + " cannot be combined");
                conflict = true;
            }
        }
        if (conflict) {
            return result;
        }
        item.generic = generic;
        item.outputTypes.clear();
        for (const PortSpec& port : spec.outputs) {
            item.outputTypes.push_back(port.generic ? generic : port.type);
        }

        std::vector<std::string> inputs;
        for (size_t k = 0; k < spec.inputs.size(); ++k) {
            const PortSpec& port = spec.inputs[k];
            const PortType wanted = port.generic ? generic : port.type;
            const auto source = inputSource.find({id, static_cast<int>(k)});
            if (leaf) {
                inputs.push_back("0.0");
            } else if (source != inputSource.end()) {
                const PortType from = info[source->second.node].outputTypes[static_cast<size_t>(source->second.port)];
                if (!portTypesConnect(from, wanted)) {
                    fail(id, std::string(portTypeName(from)) + " cannot be connected to " + portTypeName(wanted) + " (" + port.name + ")");
                    return result;
                }
                inputs.push_back(convertExpression(varName(source->second.node, source->second.port), from, wanted));
            } else if (port.expression) {
                inputs.push_back(port.expression);
            } else {
                inputs.push_back(convertExpression(formatShaderFloat(values[k]), PortType::Float, wanted));
            }
        }

        std::vector<std::string> names;
        std::string declarations;
        for (size_t k = 0; k < spec.outputs.size(); ++k) {
            names.push_back(varName(id, static_cast<int>(k)));
            declarations += "    " + std::string(portTypeGlsl(item.outputTypes[k])) + " " + names.back() + ";\n";
        }
        if (std::string(spec.id) == "code") {
            std::string own = item.node->code.empty() ? std::string("return colour;") : utf::cut(item.node->code, kMaxNodeCode);
            if (own.find('#') != std::string::npos) {
                fail(id, "Shader Code: lines starting with # are not allowed here");
                return result;
            }
            if (own.find("return") == std::string::npos) {
                fail(id, "Shader Code: the code needs a return with a vec4");
                return result;
            }
            if (codeNames(own, "uTex") && (graph.mode == GraphMode::Source || graph.mode == GraphMode::Transition)) {
                fail(id, "Shader Code: uTex is the picture of an effect, it does not exist here");
                return result;
            }
            if (codeNames(own, "uPrev")) {
                if (graph.mode == GraphMode::Transition || graph.mode == GraphMode::Mixer) {
                    fail(id, "Shader Code: uPrev works in an effect or a source only");
                    return result;
                }
                result.usesPrevious = true;
                taken.previous = true;
            }
            result.usesMacros = result.usesMacros || codeNames(own, "uMacros");
            std::string headerError;
            const std::vector<CodeInput> header = codeHeaderInputs(own, headerError);
            if (!headerError.empty()) {
                fail(id, "Shader Code: " + headerError);
                return result;
            }
            std::string locals;
            for (size_t k = 0; k < header.size(); ++k) {
                const CodeInput& input = header[k];
                const float v = spec.inputs.size() + k < values.size() ? values[spec.inputs.size() + k] : 0.5f;
                locals += "    float " + input.name + " = " + formatShaderFloat(input.minimum + (input.maximum - input.minimum) * v) + ";\n";
            }
            if (!header.empty() || codeUsesIsfNames(own)) {
                locals += "    float TIME = uTime;\n    vec2 RENDERSIZE = uRes;\n    vec2 isf_FragNormCoord = uv;\n";
                own = isfCodeText(stripCodeHeader(own));
            }
            codeFunctions += "vec4 nodeCode" + std::to_string(id) + "(vec2 uv, vec4 colour, float a, float b) {\n" + locals + own + "\n}\n\n";
        }
        if (std::string(spec.id) == "copy_index") {
            copyGlobals = true;
        }
        if (std::string(spec.id) == "collection") {
            const GraphDocument* table = options.table ? options.table : &graph;
            const GraphDocument* found = table->findSubgraph(item.node->ref);
            if (found == nullptr) {
                fail(id, "The collection has no group");
                return result;
            }
            if (options.depth >= 2) {
                fail(id, "Collections can be inside one other collection, not deeper");
                return result;
            }
            *options.copies += found->nodes.size();
            if (*options.copies > kMaxCollectionNodes) {
                fail(id, "The groups make the effect too large, the limit is: " + std::to_string(kMaxCollectionNodes));
                return result;
            }
            GraphDocument inner = *found;
            inner.mode = graph.mode;
            int outs = 0;
            for (GraphNode& member : inner.nodes) {
                if (isBoundaryInType(member.type)) {
                    fail(id, "The group of a collection cannot have Group Inputs. Use Copy Number inside it");
                    return result;
                }
                if (isBoundaryOutType(member.type)) {
                    if (member.type != "sub_out_vec4") {
                        fail(id, "The group of a collection needs one Group Output (Colour with alpha)");
                        return result;
                    }
                    member.type = "output";
                    ++outs;
                }
            }
            if (outs != 1) {
                fail(id, "The group of a collection needs exactly one Group Output (Colour with alpha)");
                return result;
            }
            CompileOptions nested = options;
            nested.table = table;
            nested.depth = options.depth + 1;
            nested.passes = false;
            nested.memory = nullptr;
            nested.step = false;
            nested.limit = kMaxFlatNodes;
            CompiledGraph made;
            if (hasGroupNodes(inner)) {
                inner.subgraphs = table->subgraphs;
                const FlatGraph flat = flattenGraph(inner);
                *options.copies += flat.graph.nodes.size();
                if (!flat.error.empty()) {
                    fail(id, "Collection: " + flat.error);
                    return result;
                }
                made = compileFlat(flat.graph, nested);
            } else {
                made = compileFlat(inner, nested);
            }
            if (!made.ok) {
                fail(id, "Collection: " + made.firstError());
                return result;
            }
            std::string text = made.functions + made.effectBody;
            for (const std::string tag : {"nodeCode", "nvjCollect"}) {
                for (size_t at = text.find(tag); at != std::string::npos; at = text.find(tag, at + tag.size())) {
                    text.insert(at + tag.size(), "C" + std::to_string(id) + "x");
                }
            }
            const std::string head = "vec4 effect(vec2 uv, vec4 p) {";
            const size_t headAt = text.rfind(head);
            if (headAt == std::string::npos) {
                fail(id, "Collection: the group did not compile");
                return result;
            }
            text.replace(headAt, head.size(), "vec4 nvjCollect" + std::to_string(id) + "(vec2 uv, vec4 p, float nvjIndex, float nvjCount) {");
            collectionFunctions += text + "\n";
            for (const std::string& name : made.helperNames) {
                if (std::find(helpers.begin(), helpers.end(), name) == helpers.end()) {
                    helpers.push_back(name);
                }
            }
            copyGlobals = true;
            reads += made.textureReads * 2;
            result.usesPrevious = result.usesPrevious || made.usesPrevious;
            result.usesMacros = result.usesMacros || made.usesMacros;
        }
        std::vector<std::pair<std::string, std::string>> extra;
        const bool skipped = item.node->bypass && !spec.inputs.empty();
        NodeSignal signal;
        NodePicture picture;
        if (nodeSignalOf(*item.node, spec, signal)) {
            const int slot = taken.addSignal(signal);
            if (slot < 0) {
                fail(id, "There are more than " + std::to_string(kMaxNodeSignals) + " different macro, MIDI, OSC and program values in one graph");
                return result;
            }
            extra.push_back({"s", "uSignals[" + std::to_string(slot) + "]"});
        } else if (!skipped && nodePictureOf(*item.node, spec, picture)) {
            const int slot = taken.addPicture(picture);
            if (slot < 0) {
                fail(id, "There are more than " + std::to_string(kMaxNodePictures) + " different pictures, videos, cameras and texts in one graph");
                return result;
            }
            extra.push_back({"pic", "uNodePicture" + std::to_string(slot)});
            extra.push_back({"on", "uNodePicture" + std::to_string(slot) + "On"});
        } else if (!skipped && item.node->type == "lut") {
            const int slot = taken.addLut(utf::cut(item.node->code, kMaxNodeInputName));
            if (slot < 0) {
                fail(id, "There are more than " + std::to_string(kMaxNodeLuts) + " different LUTs in one graph");
                return result;
            }
            extra.push_back({"lut", "uNodeLut" + std::to_string(slot)});
        } else if (!skipped && item.node->type == "depth") {
            taken.depth = true;
        } else if (item.node->type == "previous") {
            taken.previous = true;
        }
        std::string remembered;
        if (remembers(item)) {
            const int slot = options.memory != nullptr ? memorySlot(*options.memory, id) : -1;
            if (slot < 0) {
                fail(id, "There are more than " + std::to_string(kMaxNodeMemory) + " nodes with memory in one graph");
                return result;
            }
            const std::string now = "mem" + std::to_string(id);
            extra.push_back({"new", now});
            if (options.step) {
                const std::string old = "was" + std::to_string(id);
                extra.push_back({"old", old});
                const int start = static_cast<int>(std::lround(values.back()));
                remembered = "vec4 " + old + " = nvjOld(" + std::to_string(slot) + ", " + std::to_string(start) + ");\nvec4 " + now + " = vec4(0.0);\n" + substitute(spec.step, inputs, names, values, spec.inputs.size(), generic, id, extra) + "\n";
            } else {
                remembered = "vec4 " + now + " = texelFetch(uNodeMemory, ivec2(" + std::to_string(slot) + ", 0), 0);\n";
            }
            for (const char* helper : {"nfxMemoryDecl", "nfxMemoryStep"}) {
                const bool wanted = options.step || std::string(helper) == "nfxMemoryDecl";
                if (wanted && std::find(helpers.begin(), helpers.end(), helper) == helpers.end()) {
                    helpers.push_back(helper);
                }
            }
        }
        std::string code = remembered + substitute(spec.code, inputs, names, values, spec.inputs.size(), generic, id, extra);
        if (item.node->bypass && !spec.inputs.empty() && !spec.outputs.empty() && !spec.isOutput && std::string(spec.id) != "collection") {
            const PortType first = spec.inputs[0].generic ? generic : spec.inputs[0].type;
            code.clear();
            for (size_t k = 0; k < spec.outputs.size(); ++k) {
                const PortType wanted = item.outputTypes[k];
                std::string expression;
                if (portTypesConnect(first, wanted)) {
                    expression = convertExpression(inputs[0], first, wanted);
                } else if (wanted == PortType::Float) {
                    expression = "(" + inputs[0] + ").x";
                } else if (first == PortType::Vec2 && wanted == PortType::Vec3) {
                    expression = "vec3(" + inputs[0] + ", 0.0)";
                } else if (first == PortType::Vec2 && wanted == PortType::Vec4) {
                    expression = "vec4(" + inputs[0] + ", 0.0, 1.0)";
                } else if (wanted == PortType::Vec2) {
                    expression = "(" + inputs[0] + ").xy";
                } else {
                    expression = std::string(portTypeGlsl(wanted)) + "(0.0)";
                }
                code += names[k] + " = " + expression + ";\n";
            }
        }
        std::string indented = "    ";
        for (char c : code) {
            indented.push_back(c);
            if (c == '\n') {
                indented += "    ";
            }
        }
        body += declarations + indented + "\n";

        reads += spec.reads;
        if (spec.readsConst >= 0) {
            reads += static_cast<int>(std::lround(values[spec.inputs.size() + static_cast<size_t>(spec.readsConst)]));
        }
        result.usesPrevious = result.usesPrevious || spec.usesPrevious;
        result.usesMacros = result.usesMacros || spec.usesMacros;
        std::string list = spec.helpers;
        size_t start = 0;
        while (start < list.size()) {
            size_t comma = list.find(',', start);
            if (comma == std::string::npos) {
                comma = list.size();
            }
            const std::string name = list.substr(start, comma - start);
            if (!name.empty() && std::find(helpers.begin(), helpers.end(), name) == helpers.end()) {
                helpers.push_back(name);
            }
            start = comma + 1;
        }
        result.usedNodes.push_back(id);
    }

    result.textureReads = reads;
    if (reads > kMaxTextureReads) {
        fail(-1, "The effect reads the picture " + std::to_string(reads) + " times, the limit is " + std::to_string(kMaxTextureReads));
        return result;
    }

    std::string glsl;
    if (result.usesMacros) {
        glsl += "uniform float uMacros[" + std::to_string(kNodeInputCount) + "];\n\n";
    }
    glsl += inputDeclarations(taken);
    for (const std::string& name : nodeHelperOrder()) {
        if (std::find(helpers.begin(), helpers.end(), name) != helpers.end()) {
            glsl += nodeHelperSource(name);
            glsl += "\n";
            result.helperNames.push_back(name);
        }
    }
    if (copyGlobals && options.depth == 0) {
        glsl += "const float nvjIndex = 0.0;\nconst float nvjCount = 1.0;\n\n";
    }
    result.functions = collectionFunctions + codeFunctions;
    if (options.step) {
        for (size_t slot = 0; slot < options.memory->size(); ++slot) {
            body += "    if (slot == " + std::to_string(slot) + ") {\n        return mem" + std::to_string((*options.memory)[slot]) + ";\n    }\n";
        }
        result.effectBody = "vec4 nvjRemember(vec2 uv, vec4 p, int slot) {\n" + body + "    return vec4(0.0);\n}\n";
    } else {
        result.effectBody = "vec4 effect(vec2 uv, vec4 p) {\n" + body + "}\n";
    }
    glsl += result.functions;
    glsl += result.effectBody;
    result.glsl = glsl;
    result.inputs = taken;
    result.hash = hashText(taken.empty() ? glsl : glsl + nodeInputsToLine(taken));
    result.ok = true;
    return result;
}

}

CompiledGraph compileGraphWith(const GraphDocument& graph, const CompileOptions& wanted) {
    CompileOptions options = wanted;
    NodeInputs own;
    if (options.inputs == nullptr) {
        options.inputs = &own;
    }
    if (options.table == nullptr) {
        options.table = &graph;
    }
    size_t copies = 0;
    if (options.copies == nullptr) {
        options.copies = &copies;
    }
    if (!hasGroupNodes(graph)) {
        return compileFlat(graph, options);
    }
    const FlatGraph flat = flattenGraph(graph);
    CompiledGraph result;
    if (!flat.error.empty()) {
        result.errors.push_back({flat.errorNode, flat.error});
        return result;
    }
    options.limit = std::max(options.limit, kMaxFlatNodes);
    result = compileFlat(flat.graph, options);
    const auto shown = [&flat](int id) {
        const auto it = flat.origin.find(id);
        return it == flat.origin.end() ? id : it->second;
    };
    for (GraphError& error : result.errors) {
        error.node = error.node < 0 ? error.node : shown(error.node);
    }
    std::vector<int> mapped;
    for (int id : result.usedNodes) {
        const int top = shown(id);
        if (std::find(mapped.begin(), mapped.end(), top) == mapped.end()) {
            mapped.push_back(top);
        }
    }
    result.usedNodes = std::move(mapped);
    return result;
}

CompiledGraph compileGraph(const GraphDocument& graph) {
    if (graph.mode == GraphMode::Source || graphUsesPasses(graph)) {
        return compileGraphFile(graph);
    }
    return compileGraphWith(graph, CompileOptions{});
}

}
