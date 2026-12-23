#include "core/node_graph.hpp"

#include "core/graph_workspace_json.hpp"
#include "core/log.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <mutex>
#include <set>

namespace nvj {

using json = nlohmann::json;

const char* portTypeName(PortType type) {
    switch (type) {
    case PortType::Float:
        return "Number";
    case PortType::Vec2:
        return "Vector 2";
    case PortType::Vec3:
        return "Colour";
    case PortType::Vec4:
        return "Colour with alpha";
    }
    return "Number";
}

const char* portTypeGlsl(PortType type) {
    switch (type) {
    case PortType::Float:
        return "float";
    case PortType::Vec2:
        return "vec2";
    case PortType::Vec3:
        return "vec3";
    case PortType::Vec4:
        return "vec4";
    }
    return "float";
}

int portComponents(PortType type) {
    return static_cast<int>(type);
}

float clampNodeValue(const NodeSpec& spec, size_t index, float value) {
    if (!std::isfinite(value)) {
        value = 0.0f;
    }
    if (index < spec.inputs.size()) {
        const PortSpec& port = spec.inputs[index];
        return std::clamp(value, port.minimum, port.maximum);
    }
    const size_t c = index - spec.inputs.size();
    if (c >= spec.consts.size()) {
        return value;
    }
    const ConstSpec& cs = spec.consts[c];
    value = std::clamp(value, cs.minimum, cs.maximum);
    if (cs.integer) {
        value = std::round(value);
    }
    return value;
}

void fillNodeValues(const NodeSpec& spec, std::vector<float>& values) {
    const size_t before = values.size();
    values.resize(spec.valueCount());
    for (size_t i = before; i < values.size(); ++i) {
        values[i] = i < spec.inputs.size() ? spec.inputs[i].value : spec.consts[i - spec.inputs.size()].value;
    }
    for (size_t i = 0; i < values.size(); ++i) {
        values[i] = clampNodeValue(spec, i, values[i]);
    }
}

const GraphNode* GraphDocument::find(int id) const {
    for (const GraphNode& node : nodes) {
        if (node.id == id) {
            return &node;
        }
    }
    return nullptr;
}

GraphNode* GraphDocument::find(int id) {
    for (GraphNode& node : nodes) {
        if (node.id == id) {
            return &node;
        }
    }
    return nullptr;
}

int GraphDocument::addNode(const std::string& type, float x, float y) {
    const NodeSpec* spec = findNodeSpec(type);
    if (!spec || nodes.size() >= kMaxGraphNodes) {
        return -1;
    }
    if (spec->isOutput) {
        for (const GraphNode& node : nodes) {
            if (node.type == type) {
                return -1;
            }
        }
    }
    GraphNode node;
    node.id = nextId++;
    node.type = type;
    node.x = std::isfinite(x) ? x : 0.0f;
    node.y = std::isfinite(y) ? y : 0.0f;
    fillNodeValues(*spec, node.values);
    nodes.push_back(std::move(node));
    return nodes.back().id;
}

bool GraphDocument::removeNode(int id) {
    const auto it = std::find_if(nodes.begin(), nodes.end(), [id](const GraphNode& n) { return n.id == id; });
    if (it == nodes.end()) {
        return false;
    }
    nodes.erase(it);
    links.erase(std::remove_if(links.begin(), links.end(), [id](const GraphLink& l) { return l.fromNode == id || l.toNode == id; }), links.end());
    return true;
}

const GraphLink* GraphDocument::linkInto(int toNode, int toPort) const {
    for (const GraphLink& link : links) {
        if (link.toNode == toNode && link.toPort == toPort) {
            return &link;
        }
    }
    return nullptr;
}

bool GraphDocument::reaches(int fromNode, int toNode) const {
    if (fromNode == toNode) {
        return true;
    }
    std::vector<int> stack{fromNode};
    std::vector<int> seen;
    while (!stack.empty()) {
        const int current = stack.back();
        stack.pop_back();
        if (std::find(seen.begin(), seen.end(), current) != seen.end()) {
            continue;
        }
        seen.push_back(current);
        for (const GraphLink& link : links) {
            if (link.fromNode != current) {
                continue;
            }
            if (link.toNode == toNode) {
                return true;
            }
            stack.push_back(link.toNode);
        }
    }
    return false;
}

namespace {

bool convertible(PortType from, PortType to) {
    if (from == to) {
        return true;
    }
    if (from == PortType::Float) {
        return true;
    }
    return (from == PortType::Vec3 && to == PortType::Vec4) || (from == PortType::Vec4 && to == PortType::Vec3);
}

}

std::string GraphDocument::connect(int fromNode, int fromPort, int toNode, int toPort) {
    const GraphNode* a = find(fromNode);
    const GraphNode* b = find(toNode);
    if (!a || !b) {
        return "The node does not exist";
    }
    if (fromNode == toNode) {
        return "A node cannot be connected to itself";
    }
    const NodeSpec* sa = findNodeSpec(a->type);
    const NodeSpec* sb = findNodeSpec(b->type);
    if (!sa || !sb) {
        return "The node type is unknown";
    }
    if (fromPort < 0 || static_cast<size_t>(fromPort) >= sa->outputs.size()) {
        return "The output does not exist";
    }
    if (toPort < 0 || static_cast<size_t>(toPort) >= sb->inputs.size()) {
        return "The input does not exist";
    }
    const PortSpec& source = sa->outputs[static_cast<size_t>(fromPort)];
    const PortSpec& target = sb->inputs[static_cast<size_t>(toPort)];
    if (!source.generic && !target.generic && !convertible(source.type, target.type)) {
        return std::string(portTypeName(source.type)) + " cannot be connected to " + portTypeName(target.type);
    }
    if (reaches(toNode, fromNode)) {
        return "This connection would make a loop";
    }
    const bool replaces = linkInto(toNode, toPort) != nullptr;
    if (!replaces && links.size() >= linkLimit) {
        return "The graph has too many connections";
    }
    links.erase(std::remove_if(links.begin(), links.end(), [&](const GraphLink& l) { return l.toNode == toNode && l.toPort == toPort; }), links.end());
    links.push_back({fromNode, fromPort, toNode, toPort});
    return std::string();
}

bool GraphDocument::disconnect(int toNode, int toPort) {
    const size_t before = links.size();
    links.erase(std::remove_if(links.begin(), links.end(), [&](const GraphLink& l) { return l.toNode == toNode && l.toPort == toPort; }), links.end());
    return links.size() != before;
}

float GraphDocument::value(int nodeId, size_t index) const {
    const GraphNode* node = find(nodeId);
    if (!node || index >= node->values.size()) {
        return 0.0f;
    }
    return node->values[index];
}

void GraphDocument::setValue(int nodeId, size_t index, float value) {
    GraphNode* node = find(nodeId);
    if (!node) {
        return;
    }
    const NodeSpec* spec = findNodeSpec(node->type);
    if (!spec || index >= spec->valueCount()) {
        return;
    }
    fillNodeValues(*spec, node->values);
    node->values[index] = clampNodeValue(*spec, index, value);
}

GraphDocument newGraph(const std::string& name) {
    GraphDocument graph;
    graph.name = name;
    const int picture = graph.addNode("picture", 0.0f, 0.0f);
    const int output = graph.addNode("output", 320.0f, 0.0f);
    graph.connect(picture, 0, output, 0);
    return graph;
}

GraphDocument newTransitionGraph(const std::string& name) {
    GraphDocument graph;
    graph.name = name;
    graph.mode = GraphMode::Transition;
    const int from = graph.addNode("transition_from", 0.0f, 0.0f);
    const int to = graph.addNode("transition_to", 0.0f, 120.0f);
    const int progress = graph.addNode("transition_progress", 0.0f, 240.0f);
    const int mix = graph.addNode("mix", 260.0f, 120.0f);
    const int output = graph.addNode("output", 520.0f, 120.0f);
    graph.connect(from, 0, mix, 0);
    graph.connect(to, 0, mix, 1);
    graph.connect(progress, 0, mix, 2);
    graph.connect(mix, 0, output, 0);
    return graph;
}

GraphDocument newSourceGraph(const std::string& name) {
    GraphDocument graph;
    graph.name = name;
    graph.mode = GraphMode::Source;
    const int rings = graph.addNode("rings", 0.0f, 0.0f);
    const int palette = graph.addNode("palette", 260.0f, 0.0f);
    const int output = graph.addNode("output", 520.0f, 0.0f);
    graph.connect(rings, 0, palette, 0);
    graph.connect(palette, 0, output, 0);
    return graph;
}

GraphDocument newMixerGraph(const std::string& name) {
    GraphDocument graph;
    graph.name = name;
    graph.mode = GraphMode::Mixer;
    const int below = graph.addNode("mixer_base", 0.0f, 0.0f);
    const int layer = graph.addNode("mixer_layer", 0.0f, 120.0f);
    const int mix = graph.addNode("mix", 260.0f, 60.0f);
    const int output = graph.addNode("output", 520.0f, 60.0f);
    graph.connect(below, 0, mix, 0);
    graph.connect(layer, 0, mix, 1);
    graph.connect(mix, 0, output, 0);
    return graph;
}

int nodeRowCount(const NodeSpec& spec) {
    return static_cast<int>(spec.inputs.size() + spec.consts.size() + spec.outputs.size());
}

float nodeHeight(const NodeSpec& spec) {
    return kNodeTitleHeight + static_cast<float>(nodeRowCount(spec)) * kNodeRowHeight + kNodePadding;
}

void arrangeGraph(GraphDocument& graph) {
    const size_t count = graph.nodes.size();
    std::vector<int> depth(count, 0);
    std::vector<int> index(count);
    for (size_t i = 0; i < count; ++i) {
        index[i] = graph.nodes[i].id;
    }
    const auto slot = [&](int id) -> int {
        for (size_t i = 0; i < count; ++i) {
            if (index[i] == id) {
                return static_cast<int>(i);
            }
        }
        return -1;
    };
    for (size_t pass = 0; pass < count + 1; ++pass) {
        bool changed = false;
        for (const GraphLink& link : graph.links) {
            const int from = slot(link.fromNode);
            const int to = slot(link.toNode);
            if (from < 0 || to < 0) {
                continue;
            }
            if (depth[static_cast<size_t>(to)] < depth[static_cast<size_t>(from)] + 1) {
                depth[static_cast<size_t>(to)] = depth[static_cast<size_t>(from)] + 1;
                changed = true;
            }
        }
        if (!changed) {
            break;
        }
    }
    int columns = 0;
    for (int d : depth) {
        columns = std::max(columns, d + 1);
    }
    for (int column = 0; column < columns; ++column) {
        std::vector<size_t> members;
        for (size_t i = 0; i < count; ++i) {
            if (depth[i] == column) {
                members.push_back(i);
            }
        }
        std::stable_sort(members.begin(), members.end(), [&](size_t a, size_t b) { return graph.nodes[a].y < graph.nodes[b].y; });
        float y = 0.0f;
        for (size_t i : members) {
            GraphNode& node = graph.nodes[i];
            const NodeSpec* spec = findNodeSpec(node.type);
            node.x = static_cast<float>(column) * (kNodeWidth + kNodeGap);
            node.y = y;
            y += (spec ? nodeHeight(*spec) : kNodeTitleHeight) + 16.0f;
        }
    }
}

bool isBoundaryInType(const std::string& type) {
    return type == "sub_in_float" || type == "sub_in_vec2" || type == "sub_in_vec3" || type == "sub_in_vec4";
}

bool isBoundaryOutType(const std::string& type) {
    return type == "sub_out_float" || type == "sub_out_vec2" || type == "sub_out_vec3" || type == "sub_out_vec4";
}

bool isGroupType(const std::string& type) {
    return type.rfind("group:", 0) == 0;
}

PortType boundaryPortType(const std::string& type) {
    if (type.size() < 5) {
        return PortType::Float;
    }
    const std::string tail = type.substr(type.size() - 4);
    if (tail == "vec2") {
        return PortType::Vec2;
    }
    if (tail == "vec3") {
        return PortType::Vec3;
    }
    if (tail == "vec4") {
        return PortType::Vec4;
    }
    return PortType::Float;
}

namespace {

std::string cleanLabel(const std::string& text) {
    std::string result;
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7F) {
            continue;
        }
        result.push_back(c);
    }
    if (result.size() > kMaxGraphLabel) {
        size_t cut = kMaxGraphLabel;
        while (cut > 0 && (static_cast<unsigned char>(result[cut]) & 0xC0) == 0x80) {
            --cut;
        }
        result.resize(cut);
    }
    return result;
}

struct GroupSpecStore {
    std::string id;
    std::string title;
    std::vector<std::string> names;
    NodeSpec spec;
};

constexpr size_t kMaxGroupSpecs = 512;

std::mutex& registryMutex() {
    static std::mutex mutex;
    return mutex;
}

std::deque<GroupSpecStore>& registry() {
    static std::deque<GroupSpecStore> store;
    return store;
}

std::string hex8(unsigned long long value) {
    static const char* digits = "0123456789abcdef";
    std::string out(8, '0');
    for (int i = 7; i >= 0; --i) {
        out[static_cast<size_t>(i)] = digits[value & 0xF];
        value >>= 4;
    }
    return out;
}

unsigned long long fnv(const std::string& text) {
    unsigned long long hash = 1469598103934665603ull;
    for (unsigned char c : text) {
        hash ^= c;
        hash *= 1099511628211ull;
    }
    return hash;
}

const char* defaultExpression(PortType type) {
    switch (type) {
    case PortType::Vec2:
        return "vec2(0.0)";
    case PortType::Vec3:
        return "vec3(0.0)";
    case PortType::Vec4:
        return "vec4(0.0)";
    case PortType::Float:
        break;
    }
    return nullptr;
}

}

GroupInterface groupInterface(const GraphDocument& body) {
    GroupInterface face;
    std::vector<const GraphNode*> sorted;
    for (const GraphNode& node : body.nodes) {
        if (isBoundaryInType(node.type) || isBoundaryOutType(node.type)) {
            sorted.push_back(&node);
        }
    }
    std::sort(sorted.begin(), sorted.end(), [](const GraphNode* a, const GraphNode* b) { return a->id < b->id; });
    for (const GraphNode* node : sorted) {
        GroupPort port;
        port.node = node->id;
        port.type = boundaryPortType(node->type);
        const bool input = isBoundaryInType(node->type);
        std::vector<GroupPort>& list = input ? face.inputs : face.outputs;
        port.name = node->label.empty() ? std::string(input ? "In " : "Out ") + std::to_string(list.size() + 1) : node->label;
        port.value = input && port.type == PortType::Float && !node->values.empty() ? node->values[0] : 0.0f;
        list.push_back(port);
    }
    return face;
}

std::string groupTypeFor(const GraphDocument& body) {
    const GroupInterface face = groupInterface(body);
    if (face.inputs.size() > kMaxGroupPorts || face.outputs.size() > kMaxGroupPorts) {
        return std::string();
    }
    std::string key = cleanLabel(body.name) + "|";
    for (const GroupPort& port : face.inputs) {
        key += "i" + std::to_string(static_cast<int>(port.type)) + ":" + port.name + ":" + std::to_string(port.value) + ";";
    }
    for (const GroupPort& port : face.outputs) {
        key += "o" + std::to_string(static_cast<int>(port.type)) + ":" + port.name + ";";
    }
    const std::string id = "group:" + hex8(fnv(key));
    std::lock_guard<std::mutex> lock(registryMutex());
    std::deque<GroupSpecStore>& store = registry();
    for (const GroupSpecStore& entry : store) {
        if (entry.id == id) {
            return id;
        }
    }
    if (store.size() >= kMaxGroupSpecs) {
        return std::string();
    }
    store.emplace_back();
    GroupSpecStore& entry = store.back();
    entry.id = id;
    entry.title = cleanLabel(body.name);
    entry.names.reserve(face.inputs.size() + face.outputs.size());
    for (const GroupPort& port : face.inputs) {
        entry.names.push_back(port.name);
    }
    for (const GroupPort& port : face.outputs) {
        entry.names.push_back(port.name);
    }
    entry.spec.id = entry.id.c_str();
    entry.spec.title = entry.title.c_str();
    entry.spec.category = "Group";
    entry.spec.code = "";
    size_t nameIndex = 0;
    for (const GroupPort& port : face.inputs) {
        PortSpec spec;
        spec.name = entry.names[nameIndex++].c_str();
        spec.type = port.type;
        spec.expression = defaultExpression(port.type);
        spec.value = port.value;
        entry.spec.inputs.push_back(spec);
    }
    for (const GroupPort& port : face.outputs) {
        PortSpec spec;
        spec.name = entry.names[nameIndex++].c_str();
        spec.type = port.type;
        entry.spec.outputs.push_back(spec);
    }
    return id;
}

bool groupSpecsFull() {
    std::lock_guard<std::mutex> lock(registryMutex());
    return registry().size() >= kMaxGroupSpecs;
}

const NodeSpec* findGroupSpec(const std::string& id) {
    std::lock_guard<std::mutex> lock(registryMutex());
    for (const GroupSpecStore& entry : registry()) {
        if (entry.id == id) {
            return &entry.spec;
        }
    }
    return nullptr;
}

int refreshAllGroupNodes(GraphDocument& graph) {
    int removed = refreshGroupNodes(graph);
    for (size_t i = 0; i < graph.subgraphs.size(); ++i) {
        GraphDocument view = graph.subgraphs[i];
        view.subgraphs.assign(graph.subgraphs.begin(), graph.subgraphs.begin() + static_cast<std::ptrdiff_t>(i));
        removed += refreshGroupNodes(view);
        graph.subgraphs[i].nodes = view.nodes;
        graph.subgraphs[i].links = view.links;
    }
    return removed;
}

int pruneSubgraphs(GraphDocument& graph) {
    std::set<std::string> used;
    std::vector<std::string> pending;
    for (const GraphNode& node : graph.nodes) {
        if (!node.ref.empty() && used.insert(node.ref).second) {
            pending.push_back(node.ref);
        }
    }
    while (!pending.empty()) {
        const std::string name = pending.back();
        pending.pop_back();
        const GraphDocument* body = graph.findSubgraph(name);
        if (!body) {
            continue;
        }
        for (const GraphNode& node : body->nodes) {
            if (!node.ref.empty() && used.insert(node.ref).second) {
                pending.push_back(node.ref);
            }
        }
    }
    const size_t before = graph.subgraphs.size();
    graph.subgraphs.erase(std::remove_if(graph.subgraphs.begin(), graph.subgraphs.end(), [&](const GraphDocument& body) { return used.count(body.name) == 0; }), graph.subgraphs.end());
    return static_cast<int>(before - graph.subgraphs.size());
}

bool hasGroupNodes(const GraphDocument& graph) {
    for (const GraphNode& node : graph.nodes) {
        if (isGroupType(node.type)) {
            return true;
        }
    }
    return false;
}

const GraphDocument* GraphDocument::findSubgraph(const std::string& wanted) const {
    for (const GraphDocument& body : subgraphs) {
        if (body.name == wanted) {
            return &body;
        }
    }
    return nullptr;
}

GraphDocument* GraphDocument::findSubgraph(const std::string& wanted) {
    for (GraphDocument& body : subgraphs) {
        if (body.name == wanted) {
            return &body;
        }
    }
    return nullptr;
}

int refreshGroupNodes(GraphDocument& graph) {
    int removed = 0;
    for (GraphNode& node : graph.nodes) {
        if (node.ref.empty() || !isGroupType(node.type)) {
            continue;
        }
        const GraphDocument* body = graph.findSubgraph(node.ref);
        if (!body) {
            continue;
        }
        const std::string wanted = groupTypeFor(*body);
        if (wanted.empty() || wanted == node.type) {
            continue;
        }
        const NodeSpec* before = findNodeSpec(node.type);
        const NodeSpec* after = findNodeSpec(wanted);
        if (!after) {
            continue;
        }
        const auto matchPort = [](const std::vector<PortSpec>& from, const PortSpec& wantedPort) -> int {
            for (size_t i = 0; i < from.size(); ++i) {
                if (std::string(from[i].name) == wantedPort.name && from[i].type == wantedPort.type) {
                    return static_cast<int>(i);
                }
            }
            return -1;
        };
        std::vector<float> values(after->inputs.size(), 0.0f);
        std::vector<int> inputMap(before ? before->inputs.size() : 0, -1);
        std::vector<int> outputMap(before ? before->outputs.size() : 0, -1);
        for (size_t k = 0; k < after->inputs.size(); ++k) {
            values[k] = after->inputs[k].value;
            const int old = before ? matchPort(before->inputs, after->inputs[k]) : -1;
            if (old >= 0) {
                inputMap[static_cast<size_t>(old)] = static_cast<int>(k);
                if (static_cast<size_t>(old) < node.values.size()) {
                    values[k] = node.values[static_cast<size_t>(old)];
                }
            }
        }
        for (size_t k = 0; k < after->outputs.size(); ++k) {
            const int old = before ? matchPort(before->outputs, after->outputs[k]) : -1;
            if (old >= 0) {
                outputMap[static_cast<size_t>(old)] = static_cast<int>(k);
            }
        }
        std::vector<GraphLink> kept;
        for (const GraphLink& link : graph.links) {
            GraphLink next = link;
            bool keep = true;
            if (link.toNode == node.id) {
                const int mapped = link.toPort >= 0 && static_cast<size_t>(link.toPort) < inputMap.size() ? inputMap[static_cast<size_t>(link.toPort)] : -1;
                keep = mapped >= 0;
                next.toPort = mapped;
            }
            if (keep && link.fromNode == node.id) {
                const int mapped = link.fromPort >= 0 && static_cast<size_t>(link.fromPort) < outputMap.size() ? outputMap[static_cast<size_t>(link.fromPort)] : -1;
                keep = mapped >= 0;
                next.fromPort = mapped;
            }
            if (keep) {
                kept.push_back(next);
            } else {
                ++removed;
            }
        }
        graph.links = std::move(kept);
        node.type = wanted;
        node.values = std::move(values);
    }
    return removed;
}

std::string uniqueSubgraphName(const GraphDocument& graph, const std::string& wanted) {
    std::string base = cleanLabel(wanted);
    if (base.empty()) {
        base = "Group";
    }
    if (!graph.findSubgraph(base)) {
        return base;
    }
    for (int i = 2; i < 1000; ++i) {
        const std::string suffix = " " + std::to_string(i);
        std::string candidate = base;
        if (candidate.size() + suffix.size() > kMaxGraphLabel) {
            utf::clamp(candidate, kMaxGraphLabel - suffix.size());
        }
        candidate += suffix;
        if (!graph.findSubgraph(candidate)) {
            return candidate;
        }
    }
    return base;
}

std::string makeGroupNode(GraphDocument& target, const GraphDocument& body, float x, float y, int& nodeId) {
    nodeId = -1;
    if (target.nodes.size() >= kMaxGraphNodes) {
        return "The graph has too many nodes";
    }
    const std::string type = groupTypeFor(body);
    if (type.empty()) {
        return "Too many inputs or outputs in a group, the limit per side is: " + std::to_string(kMaxGroupPorts);
    }
    const NodeSpec* spec = findNodeSpec(type);
    if (!spec) {
        return "The group cannot be used";
    }
    GraphNode node;
    node.id = target.nextId++;
    node.type = type;
    node.ref = body.name;
    node.x = std::isfinite(x) ? x : 0.0f;
    node.y = std::isfinite(y) ? y : 0.0f;
    for (const PortSpec& port : spec->inputs) {
        node.values.push_back(port.value);
    }
    target.nodes.push_back(std::move(node));
    nodeId = target.nodes.back().id;
    return std::string();
}

std::string addSubgraph(GraphDocument& graph, const GraphDocument& body, std::string& storedName) {
    storedName.clear();
    if (graph.subgraphs.size() >= kMaxSubgraphs) {
        return "Too many groups in the effect: " + std::to_string(kMaxSubgraphs);
    }
    if (body.nodes.empty()) {
        return "The group is empty";
    }
    if (body.nodes.size() > kMaxGraphNodes) {
        return "The group has too many nodes";
    }
    for (const GraphNode& node : body.nodes) {
        if (isGroupType(node.type) || !node.ref.empty()) {
            return "A group that contains other groups cannot be inserted";
        }
        const NodeSpec* spec = findNodeSpec(node.type);
        if (!spec) {
            return "The group has an unknown node";
        }
        if (spec->isOutput) {
            return "A group cannot contain an Output node";
        }
    }
    GraphDocument copy = body;
    copy.subgraphs.clear();
    copy.mode = GraphMode::Effect;
    copy.name = uniqueSubgraphName(graph, body.name);
    if (groupTypeFor(copy).empty()) {
        return "Too many inputs or outputs in a group, the limit per side is: " + std::to_string(kMaxGroupPorts);
    }
    storedName = copy.name;
    graph.subgraphs.push_back(std::move(copy));
    return std::string();
}

std::string addGroupNode(GraphDocument& graph, const std::string& subgraph, float x, float y, int& nodeId) {
    nodeId = -1;
    const GraphDocument* body = graph.findSubgraph(subgraph);
    if (!body) {
        return "The group does not exist";
    }
    return makeGroupNode(graph, *body, x, y, nodeId);
}

namespace {

PortType resolvedOutputType(const GraphDocument& graph, int nodeId, int port, std::map<int, PortType>& memo, int depth) {
    const GraphNode* node = graph.find(nodeId);
    const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
    if (!spec || port < 0 || static_cast<size_t>(port) >= spec->outputs.size()) {
        return PortType::Float;
    }
    const PortSpec& out = spec->outputs[static_cast<size_t>(port)];
    if (!out.generic) {
        return out.type;
    }
    if (depth > 200) {
        return PortType::Float;
    }
    const auto known = memo.find(nodeId);
    if (known != memo.end()) {
        return known->second;
    }
    PortType generic = PortType::Float;
    for (size_t k = 0; k < spec->inputs.size(); ++k) {
        if (!spec->inputs[k].generic) {
            continue;
        }
        const GraphLink* link = graph.linkInto(nodeId, static_cast<int>(k));
        if (!link) {
            continue;
        }
        const PortType from = resolvedOutputType(graph, link->fromNode, link->fromPort, memo, depth + 1);
        if (from != PortType::Float) {
            generic = from;
            break;
        }
    }
    memo[nodeId] = generic;
    return generic;
}

const char* boundaryTypeName(bool input, PortType type) {
    static const char* const kIn[] = {"sub_in_float", "sub_in_vec2", "sub_in_vec3", "sub_in_vec4"};
    static const char* const kOut[] = {"sub_out_float", "sub_out_vec2", "sub_out_vec3", "sub_out_vec4"};
    const int index = std::clamp(static_cast<int>(type), 1, 4) - 1;
    return input ? kIn[index] : kOut[index];
}

}

std::string groupSelection(GraphDocument& graph, const std::vector<int>& nodes, const std::string& name, int& groupNode) {
    groupNode = -1;
    if (nodes.empty()) {
        return "Select the nodes to group first";
    }
    if (graph.subgraphs.size() >= kMaxSubgraphs) {
        return "Too many groups in the effect: " + std::to_string(kMaxSubgraphs);
    }
    std::vector<int> inside;
    for (int id : nodes) {
        const GraphNode* node = graph.find(id);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (!node || !spec) {
            return "A selected node does not exist";
        }
        if (spec->isOutput) {
            return "The Output node cannot be part of a group";
        }
        if (isBoundaryInType(node->type) || isBoundaryOutType(node->type)) {
            return "Group inputs and outputs cannot be grouped again";
        }
        if (std::find(inside.begin(), inside.end(), id) == inside.end()) {
            inside.push_back(id);
        }
    }
    const auto isInside = [&](int id) { return std::find(inside.begin(), inside.end(), id) != inside.end(); };

    std::map<int, PortType> memo;
    GraphDocument body;
    body.name = uniqueSubgraphName(graph, name);
    std::map<int, int> newId;
    float minX = 1.0e9f;
    float minY = 1.0e9f;
    float maxX = -1.0e9f;
    float maxY = -1.0e9f;
    for (int id : inside) {
        const GraphNode* node = graph.find(id);
        minX = std::min(minX, node->x);
        minY = std::min(minY, node->y);
        maxX = std::max(maxX, node->x);
        maxY = std::max(maxY, node->y);
    }
    for (int id : inside) {
        GraphNode copy = *graph.find(id);
        copy.id = body.nextId++;
        copy.x = copy.x - minX + 260.0f;
        copy.y = copy.y - minY;
        newId[id] = copy.id;
        body.nodes.push_back(std::move(copy));
    }
    for (const GraphLink& link : graph.links) {
        if (isInside(link.fromNode) && isInside(link.toNode)) {
            body.links.push_back({newId[link.fromNode], link.fromPort, newId[link.toNode], link.toPort});
        }
    }

    struct Edge {
        int node;
        int port;
    };
    std::vector<Edge> sources;
    std::vector<int> inputNodes;
    std::vector<Edge> sinks;
    std::vector<int> outputNodes;
    float inputY = 0.0f;
    for (const GraphLink& link : graph.links) {
        if (!isInside(link.fromNode) && isInside(link.toNode)) {
            size_t slot = sources.size();
            for (size_t i = 0; i < sources.size(); ++i) {
                if (sources[i].node == link.fromNode && sources[i].port == link.fromPort) {
                    slot = i;
                }
            }
            if (slot == sources.size()) {
                sources.push_back({link.fromNode, link.fromPort});
                const PortType type = resolvedOutputType(graph, link.fromNode, link.fromPort, memo, 0);
                GraphNode boundary;
                boundary.id = body.nextId++;
                boundary.type = boundaryTypeName(true, type);
                boundary.x = 0.0f;
                boundary.y = inputY;
                inputY += 70.0f;
                const GraphNode* from = graph.find(link.fromNode);
                const NodeSpec* fromSpec = from ? findNodeSpec(from->type) : nullptr;
                boundary.label = cleanLabel(fromSpec && static_cast<size_t>(link.fromPort) < fromSpec->outputs.size() ? fromSpec->outputs[static_cast<size_t>(link.fromPort)].name : "Input");
                const NodeSpec* spec = findNodeSpec(boundary.type);
                fillNodeValues(*spec, boundary.values);
                inputNodes.push_back(boundary.id);
                body.nodes.push_back(std::move(boundary));
            }
            body.links.push_back({inputNodes[slot], 0, newId[link.toNode], link.toPort});
        }
    }
    float outputY = 0.0f;
    for (const GraphLink& link : graph.links) {
        if (isInside(link.fromNode) && !isInside(link.toNode)) {
            size_t slot = sinks.size();
            for (size_t i = 0; i < sinks.size(); ++i) {
                if (sinks[i].node == link.fromNode && sinks[i].port == link.fromPort) {
                    slot = i;
                }
            }
            if (slot == sinks.size()) {
                sinks.push_back({link.fromNode, link.fromPort});
                const PortType type = resolvedOutputType(graph, link.fromNode, link.fromPort, memo, 0);
                GraphNode boundary;
                boundary.id = body.nextId++;
                boundary.type = boundaryTypeName(false, type);
                boundary.x = maxX - minX + 260.0f + kNodeWidth + kNodeGap;
                boundary.y = outputY;
                outputY += 70.0f;
                const GraphNode* from = graph.find(link.fromNode);
                const NodeSpec* fromSpec = from ? findNodeSpec(from->type) : nullptr;
                boundary.label = cleanLabel(fromSpec && static_cast<size_t>(link.fromPort) < fromSpec->outputs.size() ? fromSpec->outputs[static_cast<size_t>(link.fromPort)].name : "Output");
                const NodeSpec* spec = findNodeSpec(boundary.type);
                fillNodeValues(*spec, boundary.values);
                outputNodes.push_back(boundary.id);
                body.links.push_back({newId[link.fromNode], link.fromPort, boundary.id, 0});
                body.nodes.push_back(std::move(boundary));
            }
        }
    }
    if (inputNodes.size() > kMaxGroupPorts || outputNodes.size() > kMaxGroupPorts) {
        return "Too many connections cross the border of the group, the limit per side is: " + std::to_string(kMaxGroupPorts);
    }
    if (body.nodes.size() > kMaxGraphNodes) {
        return "The group has too many nodes";
    }
    {
        GraphDocument probe = body;
        const std::string type = groupTypeFor(probe);
        if (type.empty()) {
            return "The group cannot be created";
        }
    }

    std::vector<GraphLink> outerLinks;
    for (const GraphLink& link : graph.links) {
        if (!isInside(link.fromNode) && !isInside(link.toNode)) {
            outerLinks.push_back(link);
        }
    }
    const std::vector<GraphLink> original = graph.links;
    graph.subgraphs.push_back(body);
    const GraphDocument& stored = graph.subgraphs.back();
    graph.links = outerLinks;
    for (int id : inside) {
        graph.nodes.erase(std::remove_if(graph.nodes.begin(), graph.nodes.end(), [id](const GraphNode& n) { return n.id == id; }), graph.nodes.end());
    }
    int created = -1;
    const std::string problem = makeGroupNode(graph, stored, (minX + maxX) * 0.5f, (minY + maxY) * 0.5f, created);
    if (!problem.empty()) {
        return problem;
    }
    groupNode = created;
    for (const GraphLink& link : original) {
        if (!isInside(link.fromNode) && isInside(link.toNode)) {
            for (size_t i = 0; i < sources.size(); ++i) {
                if (sources[i].node == link.fromNode && sources[i].port == link.fromPort) {
                    graph.links.push_back({link.fromNode, link.fromPort, created, static_cast<int>(i)});
                    break;
                }
            }
        }
    }
    for (const GraphLink& link : original) {
        if (isInside(link.fromNode) && !isInside(link.toNode)) {
            for (size_t i = 0; i < sinks.size(); ++i) {
                if (sinks[i].node == link.fromNode && sinks[i].port == link.fromPort) {
                    graph.links.push_back({created, static_cast<int>(i), link.toNode, link.toPort});
                    break;
                }
            }
        }
    }
    return std::string();
}

FlatGraph flattenGraph(const GraphDocument& input) {
    FlatGraph flat;
    flat.graph = input;
    flat.graph.subgraphs.clear();
    flat.graph.comments.clear();
    flat.graph.linkLimit = kMaxFlatLinks;
    for (const GraphNode& node : flat.graph.nodes) {
        flat.origin[node.id] = node.id;
    }
    const auto fail = [&flat](int node, const std::string& message) {
        flat.error = message;
        flat.errorNode = node;
    };
    for (int round = 0; round <= kMaxGroupDepth; ++round) {
        std::vector<int> groups;
        for (const GraphNode& node : flat.graph.nodes) {
            if (isGroupType(node.type)) {
                groups.push_back(node.id);
            }
        }
        if (groups.empty()) {
            return flat;
        }
        if (round == kMaxGroupDepth) {
            fail(flat.origin[groups.front()], "Groups are nested too deeply, the limit is: " + std::to_string(kMaxGroupDepth));
            return flat;
        }
        for (int groupId : groups) {
            const GraphNode* found = flat.graph.find(groupId);
            if (!found) {
                continue;
            }
            const GraphNode instanceCopy = *found;
            const GraphNode* instance = &instanceCopy;
            const int shown = flat.origin[groupId];
            const GraphDocument* body = input.findSubgraph(instance->ref);
            if (!body) {
                fail(shown, "The group is missing");
                return flat;
            }
            if (groupTypeFor(*body) != instance->type) {
                fail(shown, "The group has changed, open the effect again to update it");
                return flat;
            }
            const GroupInterface face = groupInterface(*body);
            if (flat.graph.nodes.size() + body->nodes.size() > kMaxFlatNodes) {
                fail(shown, "The groups make the effect too large, the limit is: " + std::to_string(kMaxFlatNodes));
                return flat;
            }

            std::map<int, int> mapped;
            std::map<int, int> inputIndex;
            std::map<int, int> outputIndex;
            for (size_t k = 0; k < face.inputs.size(); ++k) {
                inputIndex[face.inputs[k].node] = static_cast<int>(k);
            }
            for (size_t k = 0; k < face.outputs.size(); ++k) {
                outputIndex[face.outputs[k].node] = static_cast<int>(k);
            }
            for (const GraphNode& node : body->nodes) {
                if (inputIndex.count(node.id) || outputIndex.count(node.id)) {
                    continue;
                }
                const NodeSpec* spec = findNodeSpec(node.type);
                if (!spec || spec->isOutput) {
                    fail(shown, "The group has a node that cannot be used in a group");
                    return flat;
                }
                GraphNode copy = node;
                copy.id = flat.graph.nextId++;
                mapped[node.id] = copy.id;
                flat.origin[copy.id] = shown;
                flat.graph.nodes.push_back(std::move(copy));
            }

            std::vector<GraphLink> outerIn(face.inputs.size());
            std::vector<bool> hasOuterIn(face.inputs.size(), false);
            std::vector<GraphLink> outerOut;
            std::vector<GraphLink> kept;
            for (const GraphLink& link : flat.graph.links) {
                if (link.toNode == groupId) {
                    if (link.toPort >= 0 && static_cast<size_t>(link.toPort) < outerIn.size()) {
                        outerIn[static_cast<size_t>(link.toPort)] = link;
                        hasOuterIn[static_cast<size_t>(link.toPort)] = true;
                    }
                } else if (link.fromNode == groupId) {
                    outerOut.push_back(link);
                } else {
                    kept.push_back(link);
                }
            }
            flat.graph.links = std::move(kept);

            std::vector<int> constants(face.inputs.size(), -1);
            const auto inputSource = [&](size_t k, int& node, int& port) {
                if (hasOuterIn[k]) {
                    node = outerIn[k].fromNode;
                    port = outerIn[k].fromPort;
                    return;
                }
                if (constants[k] < 0) {
                    GraphNode number;
                    number.id = flat.graph.nextId++;
                    number.type = "number";
                    const NodeSpec* numberSpec = findNodeSpec("number");
                    fillNodeValues(*numberSpec, number.values);
                    const float given = static_cast<size_t>(k) < instance->values.size() ? instance->values[k] : 0.0f;
                    number.values[0] = face.inputs[k].type == PortType::Float ? clampNodeValue(*numberSpec, 0, given) : 0.0f;
                    flat.origin[number.id] = shown;
                    constants[k] = number.id;
                    flat.graph.nodes.push_back(std::move(number));
                }
                node = constants[k];
                port = 0;
            };

            std::vector<std::pair<int, int>> outputSource(face.outputs.size(), {-1, 0});
            std::vector<GraphLink> pending;
            for (const GraphLink& link : body->links) {
                const bool fromBoundary = inputIndex.count(link.fromNode) != 0;
                const bool toBoundary = outputIndex.count(link.toNode) != 0;
                int sourceNode = -1;
                int sourcePort = 0;
                if (fromBoundary) {
                    inputSource(static_cast<size_t>(inputIndex[link.fromNode]), sourceNode, sourcePort);
                } else if (mapped.count(link.fromNode)) {
                    sourceNode = mapped[link.fromNode];
                    sourcePort = link.fromPort;
                } else {
                    continue;
                }
                if (toBoundary) {
                    outputSource[static_cast<size_t>(outputIndex[link.toNode])] = {sourceNode, sourcePort};
                } else if (mapped.count(link.toNode)) {
                    pending.push_back({sourceNode, sourcePort, mapped[link.toNode], link.toPort});
                }
            }
            flat.graph.removeNode(groupId);
            flat.origin.erase(groupId);
            for (const GraphLink& link : pending) {
                const std::string problem = flat.graph.connect(link.fromNode, link.fromPort, link.toNode, link.toPort);
                if (!problem.empty()) {
                    fail(shown, "Inside a group: " + problem);
                    return flat;
                }
            }
            for (const GraphLink& link : outerOut) {
                int sourceNode = -1;
                int sourcePort = 0;
                if (link.fromPort >= 0 && static_cast<size_t>(link.fromPort) < outputSource.size() && outputSource[static_cast<size_t>(link.fromPort)].first >= 0) {
                    sourceNode = outputSource[static_cast<size_t>(link.fromPort)].first;
                    sourcePort = outputSource[static_cast<size_t>(link.fromPort)].second;
                } else {
                    GraphNode number;
                    number.id = flat.graph.nextId++;
                    number.type = "number";
                    fillNodeValues(*findNodeSpec("number"), number.values);
                    number.values[0] = 0.0f;
                    flat.origin[number.id] = shown;
                    sourceNode = number.id;
                    flat.graph.nodes.push_back(std::move(number));
                }
                const std::string problem = flat.graph.connect(sourceNode, sourcePort, link.toNode, link.toPort);
                if (!problem.empty()) {
                    fail(shown, "The group gives a value that does not fit: " + problem);
                    return flat;
                }
            }
        }
    }
    return flat;
}

namespace {

bool usesExtensions(const GraphDocument& graph) {
    if (graph.mode != GraphMode::Effect || !graph.comments.empty() || !graph.subgraphs.empty()) {
        return true;
    }
    for (const GraphNode& node : graph.nodes) {
        if (!node.label.empty() || !node.ref.empty()) {
            return true;
        }
    }
    return false;
}

json nodesToJson(const GraphDocument& graph) {
    json nodes = json::array();
    for (const GraphNode& node : graph.nodes) {
        json item;
        item["id"] = node.id;
        item["type"] = isGroupType(node.type) ? std::string("group") : node.type;
        item["x"] = node.x;
        item["y"] = node.y;
        json values = json::array();
        for (float v : node.values) {
            values.push_back(v);
        }
        item["values"] = values;
        if (!node.label.empty()) {
            item["label"] = node.label;
        }
        if (!node.ref.empty()) {
            item["ref"] = node.ref;
        }
        if (node.color != 0) {
            item["color"] = node.color;
        }
        if (!node.code.empty()) {
            item["code"] = node.code;
        }
        if (node.bypass) {
            item["bypass"] = true;
        }
        nodes.push_back(item);
    }
    return nodes;
}

json linksToJson(const GraphDocument& graph) {
    json links = json::array();
    for (const GraphLink& link : graph.links) {
        links.push_back(json{{"from", link.fromNode}, {"fromPort", link.fromPort}, {"to", link.toNode}, {"toPort", link.toPort}});
    }
    return links;
}


}

int graphFileVersion(const GraphDocument& graph) {
    return usesExtensions(graph) ? 2 : 1;
}

std::string graphToJson(const GraphDocument& graph) {
    json doc;
    doc["format"] = "nyrexvj-effect";
    doc["version"] = graphFileVersion(graph);
    doc["name"] = graph.name;
    if (graph.mode != GraphMode::Effect) {
        doc["mode"] = graphModeName(graph.mode);
    }
    json controls = json::array();
    for (const GraphControl& control : graph.controls) {
        json item{{"label", control.label}, {"value", control.value}};
        if (control.kind != GraphControlKind::Slider) {
            item["kind"] = control.kind == GraphControlKind::Switch ? "switch" : "trigger";
        }
        if (control.unit != 0) {
            item["unit"] = control.unit;
        }
        if (control.low != 0.0f || control.high != 1.0f) {
            item["low"] = control.low;
            item["high"] = control.high;
        }
        if (!control.group.empty()) {
            item["group"] = control.group;
        }
        controls.push_back(item);
    }
    doc["controls"] = controls;
    if (!graph.author.empty()) {
        doc["author"] = graph.author;
    }
    if (!graph.credits.empty()) {
        doc["credits"] = graph.credits;
    }
    if (!graph.license.empty()) {
        doc["license"] = graph.license;
    }
    if (graph.locked) {
        doc["locked"] = true;
    }
    doc["nodes"] = nodesToJson(graph);
    doc["links"] = linksToJson(graph);
    if (!graph.comments.empty()) {
        doc["comments"] = commentsToJson(graph.comments);
    }
    if (!graph.subgraphs.empty()) {
        json bodies = json::array();
        for (const GraphDocument& body : graph.subgraphs) {
            json item;
            item["name"] = body.name;
            item["nodes"] = nodesToJson(body);
            item["links"] = linksToJson(body);
            if (!body.comments.empty()) {
                item["comments"] = commentsToJson(body.comments);
            }
            bodies.push_back(item);
        }
        doc["subgraphs"] = bodies;
    }
    return doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

namespace {

bool readInt(const json& item, const char* key, int& out) {
    const auto it = item.find(key);
    if (it == item.end() || !it->is_number_integer()) {
        return false;
    }
    const long long v = it->get<long long>();
    if (v < -1000000 || v > 1000000) {
        return false;
    }
    out = static_cast<int>(v);
    return true;
}

float readFloat(const json& item, const char* key, float fallback) {
    const auto it = item.find(key);
    if (it == item.end() || !it->is_number()) {
        return fallback;
    }
    const double v = it->get<double>();
    return std::isfinite(v) ? static_cast<float>(v) : fallback;
}

bool parseNodes(const json& nodes, GraphDocument& result, std::string& error, const GraphDocument* table, size_t allowedSubgraphs, bool body) {
    if (!nodes.is_array()) {
        error = "The effect file has no nodes";
        return false;
    }
    if (nodes.size() > kMaxGraphNodes) {
        error = "Too many nodes in the effect: " + std::to_string(kMaxGraphNodes);
        return false;
    }
    int outputs = 0;
    for (const json& item : nodes) {
        if (!item.is_object()) {
            error = "A node is damaged";
            return false;
        }
        GraphNode node;
        if (!readInt(item, "id", node.id) || node.id <= 0) {
            error = "A node has no valid number";
            return false;
        }
        if (result.find(node.id)) {
            error = "Node number " + std::to_string(node.id) + " is used twice";
            return false;
        }
        const auto type = item.find("type");
        if (type == item.end() || !type->is_string()) {
            error = "A node has no type";
            return false;
        }
        node.type = type->get<std::string>();
        const auto label = item.find("label");
        if (label != item.end() && label->is_string()) {
            node.label = cleanLabel(label->get<std::string>());
        }
        const auto code = item.find("code");
        if (code != item.end() && code->is_string() && code->get<std::string>().size() <= kMaxNodeCode) {
            node.code = code->get<std::string>();
        }
        const auto tint = item.find("color");
        if (tint != item.end() && tint->is_number_unsigned()) {
            node.color = static_cast<std::uint8_t>(std::min<unsigned>(tint->get<unsigned>(), 8u));
        }
        const auto bypass = item.find("bypass");
        node.bypass = bypass != item.end() && bypass->is_boolean() && bypass->get<bool>();
        if (node.type == "group") {
            const auto ref = item.find("ref");
            if (ref == item.end() || !ref->is_string() || !table) {
                error = "A group node has no group";
                return false;
            }
            node.ref = cleanLabel(ref->get<std::string>());
            const GraphDocument* found = nullptr;
            size_t position = 0;
            for (size_t i = 0; i < table->subgraphs.size(); ++i) {
                if (table->subgraphs[i].name == node.ref) {
                    found = &table->subgraphs[i];
                    position = i;
                }
            }
            if (!found) {
                error = "The group does not exist";
                return false;
            }
            if (body && position >= allowedSubgraphs) {
                error = "The group is used before it is defined";
                return false;
            }
            node.type = groupTypeFor(*found);
            if (node.type.empty()) {
                error = "The group cannot be used";
                return false;
            }
        }
        if (node.type == "collection") {
            const auto ref = item.find("ref");
            if (ref == item.end() || !ref->is_string() || !table) {
                error = "A collection node has no group";
                return false;
            }
            node.ref = cleanLabel(ref->get<std::string>());
            bool known = false;
            for (size_t i = 0; i < table->subgraphs.size(); ++i) {
                known = known || (table->subgraphs[i].name == node.ref && (!body || i < allowedSubgraphs));
            }
            if (!known) {
                error = "The group of a collection does not exist";
                return false;
            }
        }
        const NodeSpec* spec = findNodeSpec(node.type);
        if (!spec) {
            error = "Unknown node type '" + utf::cut(node.type, 40) + "'";
            return false;
        }
        if (spec->isOutput && ++outputs > 1) {
            error = "The effect has more than one Output node";
            return false;
        }
        if (body && spec->isOutput) {
            error = "A group cannot contain an Output node";
            return false;
        }
        node.x = std::clamp(readFloat(item, "x", 0.0f), -kCanvasLimit, kCanvasLimit);
        node.y = std::clamp(readFloat(item, "y", 0.0f), -kCanvasLimit, kCanvasLimit);
        const auto values = item.find("values");
        if (values != item.end() && values->is_array()) {
            for (size_t i = 0; i < values->size() && i < spec->valueCount(); ++i) {
                const json& v = (*values)[i];
                node.values.push_back(v.is_number() ? static_cast<float>(v.get<double>()) : 0.0f);
            }
        }
        const size_t given = node.values.size();
        fillNodeValues(*spec, node.values);
        for (size_t i = 0; i < given; ++i) {
            node.values[i] = clampNodeValue(*spec, i, node.values[i]);
        }
        result.nextId = std::max(result.nextId, node.id + 1);
        result.nodes.push_back(std::move(node));
    }
    return true;
}

bool parseLinks(const json& doc, GraphDocument& result, std::string& error) {
    const auto links = doc.find("links");
    if (links == doc.end()) {
        return true;
    }
    if (!links->is_array()) {
        error = "The connections are damaged";
        return false;
    }
    if (links->size() > kMaxGraphLinks) {
        error = "Too many connections in the effect: " + std::to_string(kMaxGraphLinks);
        return false;
    }
    for (const json& item : *links) {
        GraphLink link;
        if (!item.is_object() || !readInt(item, "from", link.fromNode) || !readInt(item, "fromPort", link.fromPort) || !readInt(item, "to", link.toNode) || !readInt(item, "toPort", link.toPort)) {
            error = "A connection is damaged";
            return false;
        }
        if (result.linkInto(link.toNode, link.toPort)) {
            error = "An input has two connections";
            return false;
        }
        const std::string problem = result.connect(link.fromNode, link.fromPort, link.toNode, link.toPort);
        if (!problem.empty()) {
            error = problem;
            return false;
        }
    }
    return true;
}

}

bool graphFromJson(const std::string& text, GraphDocument& graph, std::string& error) {
    error.clear();
    if (text.size() > kMaxGraphFileBytes) {
        error = "The effect file is larger than 256 KiB";
        return false;
    }
    const json doc = json::parse(text, nullptr, false);
    if (!doc.is_object()) {
        error = "The file is not an effect file";
        return false;
    }
    const auto format = doc.find("format");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != "nyrexvj-effect") {
        error = "The file is not an effect file";
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer()) {
        error = "The effect file has no version";
        return false;
    }
    if (version->get<int>() > kGraphVersion) {
        error = "The effect file was made by a newer NyrexVJ";
        return false;
    }
    if (version->get<int>() < 1) {
        error = "The effect file has an unknown version";
        return false;
    }

    GraphDocument result;
    if (doc.contains("name") && doc["name"].is_string()) {
        result.name = cleanLabel(doc["name"].get<std::string>());
    }
    const auto info = [&doc](const char* key) {
        if (!doc.contains(key) || !doc[key].is_string()) {
            return std::string();
        }
        std::string text = doc[key].get<std::string>();
        text.erase(std::remove_if(text.begin(), text.end(), [](char c) { const unsigned char u = static_cast<unsigned char>(c); return (u < 0x20 && c != '\n') || u == 0x7F; }), text.end());
        return utf::cut(text, 400);
    };
    result.author = info("author");
    result.credits = info("credits");
    result.license = info("license");
    result.locked = doc.contains("locked") && doc["locked"].is_boolean() && doc["locked"].get<bool>();
    if (doc.contains("mode") && doc["mode"].is_string()) {
        const std::string mode = doc["mode"].get<std::string>();
        if (mode == "transition") {
            result.mode = GraphMode::Transition;
        } else if (mode == "source") {
            result.mode = GraphMode::Source;
        } else if (mode == "mixer") {
            result.mode = GraphMode::Mixer;
        } else if (mode != "effect") {
            error = "The effect file has an unknown mode";
            return false;
        }
    }
    if (doc.contains("controls") && doc["controls"].is_array()) {
        const json& controls = doc["controls"];
        for (size_t i = 0; i < controls.size() && i < static_cast<size_t>(kGraphControls); ++i) {
            const json& item = controls[i];
            if (!item.is_object()) {
                continue;
            }
            GraphControl& control = result.controls[i];
            if (item.contains("label") && item["label"].is_string()) {
                control.label = cleanLabel(item["label"].get<std::string>());
            }
            if (item.contains("value") && item["value"].is_number()) {
                const double v = item["value"].get<double>();
                control.value = std::isfinite(v) ? std::clamp(static_cast<float>(v), 0.0f, 1.0f) : 0.5f;
            }
            if (item.contains("kind") && item["kind"].is_string()) {
                const std::string kind = item["kind"].get<std::string>();
                control.kind = kind == "switch" ? GraphControlKind::Switch : (kind == "trigger" ? GraphControlKind::Trigger : GraphControlKind::Slider);
            }
            if (item.contains("unit") && item["unit"].is_number_integer()) {
                control.unit = std::clamp(item["unit"].get<int>(), 0, kControlUnitCount - 1);
            }
            if (item.contains("low") && item["low"].is_number() && item.contains("high") && item["high"].is_number()) {
                const double low = item["low"].get<double>();
                const double high = item["high"].get<double>();
                if (std::isfinite(low) && std::isfinite(high) && std::fabs(low) <= 1.0e6 && std::fabs(high) <= 1.0e6 && low != high) {
                    control.low = static_cast<float>(low);
                    control.high = static_cast<float>(high);
                }
            }
            if (item.contains("group") && item["group"].is_string()) {
                control.group = cleanLabel(item["group"].get<std::string>());
            }
        }
    }

    const auto bodies = doc.find("subgraphs");
    if (bodies != doc.end()) {
        if (!bodies->is_array() || bodies->size() > kMaxSubgraphs) {
            error = "The groups are damaged";
            return false;
        }
        for (const json& item : *bodies) {
            if (!item.is_object()) {
                error = "A group is damaged";
                return false;
            }
            GraphDocument body;
            const auto name = item.find("name");
            if (name == item.end() || !name->is_string()) {
                error = "A group has no name";
                return false;
            }
            body.name = cleanLabel(name->get<std::string>());
            if (body.name.empty() || result.findSubgraph(body.name)) {
                error = "A group has no name or its name is used twice";
                return false;
            }
            const size_t earlier = result.subgraphs.size();
            const auto nodes = item.find("nodes");
            if (nodes == item.end() || !parseNodes(*nodes, body, error, &result, earlier, true)) {
                if (error.empty()) {
                    error = "A group has no nodes";
                }
                return false;
            }
            if (!parseLinks(item, body, error)) {
                return false;
            }
            commentsFromJson(item, body.comments);
            result.subgraphs.push_back(std::move(body));
        }
    }

    const auto nodes = doc.find("nodes");
    if (nodes == doc.end() || !nodes->is_array()) {
        error = "The effect file has no nodes";
        return false;
    }
    if (!parseNodes(*nodes, result, error, &result, result.subgraphs.size(), false)) {
        return false;
    }
    if (!parseLinks(doc, result, error)) {
        return false;
    }
    commentsFromJson(doc, result.comments);
    graph = std::move(result);
    return true;
}

bool isGraphFileName(const std::string& name) {
    if (name.size() < 7) {
        return false;
    }
    std::string tail = name.substr(name.size() - 6);
    std::transform(tail.begin(), tail.end(), tail.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return tail == ".nyxfx";
}

std::string graphFileName(const std::string& stem) {
    return stem + ".nyxfx";
}

std::string transitionGraphFileName(const std::string& stem) {
    return stem + ".nyxtr";
}

bool isTransitionGraphFileName(const std::string& name) {
    if (name.size() < 7) {
        return false;
    }
    std::string tail = name.substr(name.size() - 6);
    std::transform(tail.begin(), tail.end(), tail.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return tail == ".nyxtr";
}

const char* graphFileExtension(GraphMode mode) {
    switch (mode) {
    case GraphMode::Transition:
        return ".nyxtr";
    case GraphMode::Source:
        return ".nyxsrc";
    case GraphMode::Mixer:
        return ".nyxmix";
    default:
        return ".nyxfx";
    }
}

std::string graphFileNameFor(const std::string& stem, GraphMode mode) {
    return stem + graphFileExtension(mode);
}

bool graphFileModeOf(const std::string& name, GraphMode& mode) {
    std::string low = name;
    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (GraphMode candidate : {GraphMode::Effect, GraphMode::Transition, GraphMode::Source, GraphMode::Mixer}) {
        const std::string tail = graphFileExtension(candidate);
        if (low.size() > tail.size() && low.compare(low.size() - tail.size(), tail.size(), tail) == 0) {
            mode = candidate;
            return true;
        }
    }
    return false;
}

std::string graphEffectName(const std::string& stem) {
    return "Node: " + stem;
}

bool graphStemFromEffectName(const std::string& name, std::string& stem) {
    const std::string prefix = "Node: ";
    if (name.size() <= prefix.size() || name.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    stem = name.substr(prefix.size());
    return true;
}

std::string graphDirectory() {
    return (std::filesystem::path(userDataDir()) / "nodes").string();
}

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

}

std::vector<GraphDocument> catalogueGraphs(const NodeSpec& spec) {
    std::vector<GraphDocument> graphs;
    if (spec.isOutput) {
        graphs.push_back(newGraph(spec.id));
        return graphs;
    }
    const std::string specId = spec.id;
    if (isBoundaryInType(specId) || isBoundaryOutType(specId)) {
        const PortType type = boundaryPortType(specId);
        GraphDocument body;
        body.name = "Pass";
        const int in = body.addNode(boundaryTypeName(true, type), 0.0f, 0.0f);
        const int out = body.addNode(boundaryTypeName(false, type), 240.0f, 0.0f);
        body.connect(in, 0, out, 0);
        GraphDocument g;
        g.name = specId;
        std::string stored;
        addSubgraph(g, body, stored);
        const char* sourceType = type == PortType::Float ? "number" : type == PortType::Vec2 ? "vector2" : type == PortType::Vec3 ? "colour" : "picture";
        const int source = g.addNode(sourceType, 0.0f, 0.0f);
        int group = -1;
        addGroupNode(g, stored, 240.0f, 0.0f, group);
        g.connect(source, 0, group, 0);
        const int output = g.addNode("output", 640.0f, 0.0f);
        if (type == PortType::Vec2) {
            const int sample = g.addNode("sample", 440.0f, 0.0f);
            g.connect(group, 0, sample, 0);
            g.connect(sample, 0, output, 0);
        } else {
            g.connect(group, 0, output, 0);
        }
        graphs.push_back(std::move(g));
        return graphs;
    }
    if (spec.scope == 2) {
        GraphDocument g = newTransitionGraph(utf::cut(specId, kMaxGraphLabel));
        graphs.push_back(std::move(g));
        return graphs;
    }
    if (spec.scope == 5) {
        GraphDocument g = newMixerGraph(utf::cut(specId, kMaxGraphLabel));
        if (specId == "mixer_opacity") {
            const int node = g.addNode(spec.id, 0.0f, 240.0f);
            const int mix = g.nodes[2].id;
            g.connect(node, 0, mix, 2);
        }
        graphs.push_back(std::move(g));
        return graphs;
    }
    if (specId == "collection" || specId == "copy_index") {
        GraphDocument body;
        body.name = "Copies";
        const int index = body.addNode("copy_index", 0.0f, 0.0f);
        const int centred = body.addNode("centered", 0.0f, 120.0f);
        const int circle = body.addNode("ring", 220.0f, 60.0f);
        const int palette = body.addNode("palette", 220.0f, 200.0f);
        const int alpha = body.addNode("makecoloura", 440.0f, 120.0f);
        const int out = body.addNode("sub_out_vec4", 660.0f, 120.0f);
        body.connect(centred, 0, circle, 0);
        body.connect(index, 2, palette, 0);
        body.connect(palette, 0, alpha, 0);
        body.connect(circle, 0, alpha, 1);
        body.connect(alpha, 0, out, 0);
        for (GraphMode mode : {GraphMode::Effect, GraphMode::Source}) {
            GraphDocument g;
            g.name = mode == GraphMode::Source ? "collection source" : "collection";
            g.mode = mode;
            std::string stored;
            addSubgraph(g, body, stored);
            const int node = g.addNode("collection", 240.0f, 0.0f);
            if (GraphNode* made = g.find(node)) {
                made->ref = stored;
            }
            const int output = g.addNode("output", 640.0f, 0.0f);
            g.connect(node, 0, output, 0);
            graphs.push_back(std::move(g));
        }
        return graphs;
    }
    if (spec.scope == 3) {
        for (GraphMode mode : {GraphMode::Effect, GraphMode::Source}) {
            GraphDocument g;
            g.name = utf::cut(specId + (mode == GraphMode::Source ? " source" : ""), kMaxGraphLabel);
            g.mode = mode;
            const int output = g.addNode("output", 640.0f, 0.0f);
            const int colour = g.addNode(mode == GraphMode::Source ? "rings" : "picture", 0.0f, 0.0f);
            int fed = colour;
            if (mode == GraphMode::Source) {
                fed = g.addNode("palette", 120.0f, 0.0f);
                g.connect(colour, 0, fed, 0);
            }
            if (specId == "delay") {
                const int level = g.addNode("audio", 0.0f, 120.0f);
                const int delay = g.addNode("delay", 240.0f, 120.0f);
                const int scale = g.addNode("multiply", 440.0f, 0.0f);
                g.connect(level, 3, delay, 0);
                g.connect(fed, 0, scale, 0);
                g.connect(delay, 0, scale, 1);
                g.connect(scale, 0, output, 0);
            } else {
                const int pass = g.addNode("pass", 240.0f, 0.0f);
                const int back = g.addNode("pass_read", 240.0f, 120.0f);
                const int blend = g.addNode("mix", 440.0f, 0.0f);
                g.connect(fed, 0, blend, 0);
                g.connect(back, 0, blend, 1);
                g.connect(blend, 0, pass, 0);
                g.connect(pass, 0, output, 0);
            }
            graphs.push_back(std::move(g));
        }
        return graphs;
    }
    bool hasGeneric = false;
    for (const PortSpec& port : spec.inputs) {
        hasGeneric = hasGeneric || port.generic;
    }
    const std::vector<PortType> variants = hasGeneric ? std::vector<PortType>{PortType::Float, PortType::Vec2, PortType::Vec3, PortType::Vec4} : std::vector<PortType>{PortType::Float};
    for (PortType type : variants) {
        GraphDocument g;
        g.name = utf::cut(std::string(spec.id) + " " + portTypeGlsl(type), kMaxGraphLabel);
        const int node = g.addNode(spec.id, 240.0f, 0.0f);
        const char* sourceType = type == PortType::Float ? "number" : type == PortType::Vec2 ? "vector2" : type == PortType::Vec3 ? "colour" : "picture";
        for (size_t k = 0; k < spec.inputs.size(); ++k) {
            if (!spec.inputs[k].generic) {
                continue;
            }
            const int source = g.addNode(sourceType, 0.0f, static_cast<float>(k) * 120.0f);
            g.connect(source, 0, node, static_cast<int>(k));
        }
        const PortType produced = spec.outputs[0].generic ? type : spec.outputs[0].type;
        const int output = g.addNode("output", 640.0f, 0.0f);
        if (produced == PortType::Vec2) {
            const int sample = g.addNode("sample", 440.0f, 0.0f);
            g.connect(node, 0, sample, 0);
            g.connect(sample, 0, output, 0);
        } else {
            g.connect(node, 0, output, 0);
        }
        graphs.push_back(std::move(g));
    }
    return graphs;
}

const std::vector<ExampleGraph>& exampleGraphs() {
    static const std::vector<ExampleGraph> examples = {
        {"Wavy Rainbow", buildWavyRainbow},
        {"Mirror Swirl", buildMirrorSwirl},
        {"Kick Pulse", buildKickPulse},
        {"Trails", buildTrails},
    };
    return examples;
}

int nodeCost(const NodeSpec& spec, const GraphNode& node) {
    int reads = spec.reads;
    if (spec.readsConst >= 0) {
        const size_t at = spec.inputs.size() + static_cast<size_t>(spec.readsConst);
        reads += at < node.values.size() ? static_cast<int>(std::lround(node.values[at])) : 0;
    }
    int loops = 0;
    for (const char* text : {spec.code, spec.helpers}) {
        const std::string body = text != nullptr ? text : "";
        for (size_t at = body.find("for ("); at != std::string::npos; at = body.find("for (", at + 5)) {
            ++loops;
        }
    }
    return 1 + reads * 2 + loops * 6;
}

bool monitorGraph(const GraphDocument& graph, int nodeId, GraphDocument& out) {
    const GraphNode* node = graph.find(nodeId);
    const NodeSpec* spec = node != nullptr ? findNodeSpec(node->type) : nullptr;
    if (spec == nullptr || spec->outputs.empty() || spec->isOutput) {
        return false;
    }
    int port = -1;
    for (size_t o = 0; o < spec->outputs.size() && port < 0; ++o) {
        if (spec->outputs[o].type == PortType::Vec4 || spec->outputs[o].type == PortType::Vec3) {
            port = static_cast<int>(o);
        }
    }
    if (port < 0) {
        port = 0;
    }
    out = graph;
    int output = -1;
    for (const GraphNode& candidate : out.nodes) {
        const NodeSpec* candidateSpec = findNodeSpec(candidate.type);
        if (candidateSpec != nullptr && candidateSpec->isOutput) {
            output = candidate.id;
            break;
        }
    }
    if (output < 0) {
        return false;
    }
    out.disconnect(output, 0);
    return out.connect(nodeId, port, output, 0).empty();
}

}

namespace nvj {

namespace {

bool codeIdentifier(const std::string& name) {
    if (name.empty() || name.size() > 32 || !(std::isalpha(static_cast<unsigned char>(name[0])) || name[0] == '_')) {
        return false;
    }
    for (char c : name) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) {
            return false;
        }
    }
    static const char* reserved[] = {"uv", "colour", "a", "b", "p", "TIME", "RENDERSIZE", "isf_FragNormCoord", "float", "int", "vec2", "vec3", "vec4", "return", "if", "else", "for", "while", "texture", "uTex", "uTime", "uRes"};
    for (const char* word : reserved) {
        if (name == word) {
            return false;
        }
    }
    return name.rfind("gl_", 0) != 0;
}

size_t codeHeaderEnd(const std::string& code) {
    size_t start = 0;
    while (start < code.size() && std::isspace(static_cast<unsigned char>(code[start]))) {
        ++start;
    }
    if (code.compare(start, 3, "/*{") != 0) {
        return std::string::npos;
    }
    const size_t end = code.find("}*/", start);
    return end == std::string::npos ? std::string::npos : end + 3;
}

}

std::vector<CodeInput> codeHeaderInputs(const std::string& code, std::string& error) {
    std::vector<CodeInput> inputs;
    error.clear();
    size_t start = 0;
    while (start < code.size() && std::isspace(static_cast<unsigned char>(code[start]))) {
        ++start;
    }
    if (code.compare(start, 3, "/*{") != 0) {
        return inputs;
    }
    const size_t end = codeHeaderEnd(code);
    if (end == std::string::npos) {
        error = "the ISF header is not closed with }*/";
        return inputs;
    }
    const std::string text = code.substr(start + 2, end - start - 4);
    json doc = json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        error = "the ISF header is not valid JSON";
        return inputs;
    }
    const auto list = doc.find("INPUTS");
    if (list == doc.end()) {
        return inputs;
    }
    if (!list->is_array()) {
        error = "INPUTS in the header must be a list";
        return inputs;
    }
    for (const json& item : *list) {
        if (!item.is_object()) {
            error = "an entry of INPUTS is not an object";
            return {};
        }
        const std::string type = item.contains("TYPE") && item["TYPE"].is_string() ? item["TYPE"].get<std::string>() : std::string();
        if (type != "float" && type != "bool") {
            error = "only float and bool inputs work in a node, not '" + utf::cut(type, 20) + "'";
            return {};
        }
        CodeInput input;
        input.name = item.contains("NAME") && item["NAME"].is_string() ? item["NAME"].get<std::string>() : std::string();
        if (!codeIdentifier(input.name)) {
            error = "the input name '" + utf::cut(input.name, 32) + "' cannot be used";
            return {};
        }
        for (const CodeInput& other : inputs) {
            if (other.name == input.name) {
                error = "the input name '" + input.name + "' is used twice";
                return {};
            }
        }
        input.label = item.contains("LABEL") && item["LABEL"].is_string() ? utf::cut(item["LABEL"].get<std::string>(), 24) : input.name;
        const auto number = [&item](const char* key, float fallback) {
            const auto it = item.find(key);
            if (it != item.end() && it->is_number()) {
                const double v = it->get<double>();
                return std::isfinite(v) ? static_cast<float>(std::clamp(v, -1000000.0, 1000000.0)) : fallback;
            }
            if (it != item.end() && it->is_boolean()) {
                return it->get<bool>() ? 1.0f : 0.0f;
            }
            return fallback;
        };
        if (type == "bool") {
            input.minimum = 0.0f;
            input.maximum = 1.0f;
        } else {
            input.minimum = number("MIN", 0.0f);
            input.maximum = number("MAX", 1.0f);
        }
        if (input.maximum <= input.minimum) {
            input.maximum = input.minimum + 1.0f;
        }
        const float def = std::clamp(number("DEFAULT", input.minimum), input.minimum, input.maximum);
        input.value = (def - input.minimum) / (input.maximum - input.minimum);
        inputs.push_back(input);
        if (inputs.size() > kMaxCodeInputs) {
            error = "a node takes up to 4 inputs from the header";
            return {};
        }
    }
    return inputs;
}

std::string stripCodeHeader(const std::string& code) {
    const size_t end = codeHeaderEnd(code);
    if (end == std::string::npos) {
        return code;
    }
    std::string blank;
    for (size_t i = 0; i < end; ++i) {
        if (code[i] == '\n') {
            blank.push_back('\n');
        }
    }
    return blank + code.substr(end);
}

bool codeUsesIsfNames(const std::string& code) {
    return code.find("IMG_NORM_PIXEL") != std::string::npos || code.find("IMG_THIS_NORM_PIXEL") != std::string::npos || code.find("isf_FragNormCoord") != std::string::npos || code.find("RENDERSIZE") != std::string::npos || code.find("TIME") != std::string::npos;
}

std::string isfCodeText(const std::string& code) {
    std::string text = code;
    const std::pair<const char*, const char*> swaps[] = {{"IMG_THIS_NORM_PIXEL(inputImage)", "texture(uTex, uv)"}, {"IMG_NORM_PIXEL(inputImage,", "texture(uTex,"}, {"IMG_NORM_PIXEL(inputImage ,", "texture(uTex,"}};
    for (const auto& swap : swaps) {
        const std::string from = swap.first;
        for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at)) {
            text.replace(at, from.size(), swap.second);
            at += std::string(swap.second).size();
        }
    }
    return text;
}

bool nodeScopeAllowed(const NodeSpec& spec, GraphMode mode) {
    switch (spec.scope) {
    case 1:
        return mode == GraphMode::Effect;
    case 2:
        return mode == GraphMode::Transition;
    case 3:
        return mode == GraphMode::Effect || mode == GraphMode::Source;
    case 5:
        return mode == GraphMode::Mixer;
    default:
        return true;
    }
}

const char* graphModeName(GraphMode mode) {
    switch (mode) {
    case GraphMode::Transition:
        return "transition";
    case GraphMode::Source:
        return "source";
    case GraphMode::Mixer:
        return "mixer";
    default:
        return "effect";
    }
}

const char* controlUnitSuffix(int unit) {
    switch (unit) {
    case 1:
        return "%";
    case 2:
        return " px";
    case 3:
        return "\xC2\xB0";
    case 4:
        return " s";
    default:
        return "";
    }
}

std::string formatControlValue(const GraphControl& control, float normalized) {
    if (control.kind == GraphControlKind::Switch) {
        return normalized >= 0.5f ? "on" : "off";
    }
    const float shown = control.low + std::clamp(normalized, 0.0f, 1.0f) * (control.high - control.low);
    const float span = std::fabs(control.high - control.low);
    char text[48];
    std::snprintf(text, sizeof(text), span >= 20.0f ? "%.0f%s" : (span >= 2.0f ? "%.1f%s" : "%.2f%s"), static_cast<double>(shown), controlUnitSuffix(control.unit));
    return text;
}

}
