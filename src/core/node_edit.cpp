#include "core/node_edit.hpp"

#include "core/expression.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace nvj {

namespace {

const char* valueName(const NodeSpec& spec, size_t index) {
    return index < spec.inputs.size() ? spec.inputs[index].name : spec.consts[index - spec.inputs.size()].name;
}

bool valueUsed(const NodeSpec& spec, size_t index) {
    return index >= spec.inputs.size() || spec.inputs[index].expression == nullptr;
}

int sameNamed(const std::vector<PortSpec>& ports, const std::string& name) {
    for (size_t i = 0; i < ports.size(); ++i) {
        if (name == ports[i].name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::vector<int> portOrder(const std::vector<PortSpec>& ports, const PortSpec* before, int index) {
    std::vector<int> order;
    const auto add = [&order, &ports](int port) {
        if (port >= 0 && port < static_cast<int>(ports.size()) && std::find(order.begin(), order.end(), port) == order.end()) {
            order.push_back(port);
        }
    };
    if (before != nullptr) {
        add(sameNamed(ports, before->name));
    }
    add(index);
    for (size_t i = 0; i < ports.size(); ++i) {
        add(static_cast<int>(i));
    }
    return order;
}

}

bool nodeTakesWire(const GraphDocument& graph, const NodeSpec& spec, int wireNode, int wirePort, bool fromOutput) {
    const GraphNode* node = graph.find(wireNode);
    const NodeSpec* own = node != nullptr ? findNodeSpec(node->type) : nullptr;
    if (own == nullptr || wirePort < 0) {
        return true;
    }
    const size_t port = static_cast<size_t>(wirePort);
    if (fromOutput) {
        if (port >= own->outputs.size()) {
            return false;
        }
        const PortType type = outputPortType(graph, wireNode, wirePort);
        return std::any_of(spec.inputs.begin(), spec.inputs.end(), [type](const PortSpec& input) { return input.generic || portTypesConnect(type, input.type); });
    }
    if (port >= own->inputs.size()) {
        return false;
    }
    const PortSpec& wanted = own->inputs[port];
    return std::any_of(spec.outputs.begin(), spec.outputs.end(), [&wanted](const PortSpec& output) { return wanted.generic || output.generic || portTypesConnect(output.type, wanted.type); });
}

bool nodeFitsInto(const GraphDocument& graph, const NodeSpec& spec, const GraphLink& link) {
    return !spec.inputs.empty() && !spec.outputs.empty() && nodeTakesWire(graph, spec, link.fromNode, link.fromPort, true) && nodeTakesWire(graph, spec, link.toNode, link.toPort, false);
}

bool nodeKindReplaceable(const NodeSpec& spec) {
    return !spec.isOutput && !isGroupType(spec.id) && !isBoundaryInType(spec.id) && !isBoundaryOutType(spec.id) && std::string(spec.id) != "collection";
}

int copyNodeValues(const GraphNode& from, GraphNode& to) {
    const NodeSpec* source = findNodeSpec(from.type);
    const NodeSpec* target = findNodeSpec(to.type);
    if (source == nullptr || target == nullptr) {
        return 0;
    }
    std::vector<float> given = from.values;
    fillNodeValues(*source, given);
    fillNodeValues(*target, to.values);
    int copied = 0;
    for (size_t i = 0; i < target->valueCount(); ++i) {
        if (!valueUsed(*target, i)) {
            continue;
        }
        for (size_t k = 0; k < source->valueCount(); ++k) {
            const size_t at = from.type == to.type ? i : k;
            if (valueUsed(*source, at) && std::string(valueName(*source, at)) == valueName(*target, i)) {
                to.values[i] = clampNodeValue(*target, i, given[at]);
                ++copied;
                break;
            }
        }
    }
    if (from.type == to.type && (from.code != to.code || from.font != to.font)) {
        to.code = from.code;
        to.font = from.font;
        ++copied;
    }
    return copied;
}

NodeChange changeNodeKind(GraphDocument& graph, int id, const std::string& type) {
    NodeChange change;
    GraphNode* node = graph.find(id);
    const NodeSpec* before = node != nullptr ? findNodeSpec(node->type) : nullptr;
    const NodeSpec* after = findNodeSpec(type);
    if (before == nullptr || after == nullptr) {
        change.error = "Unknown node type: " + type;
        return change;
    }
    if (!nodeKindReplaceable(*before) || !nodeKindReplaceable(*after) || !nodeScopeAllowed(*after, graph.mode)) {
        change.error = "This node cannot be changed into another kind";
        return change;
    }
    change.ok = true;
    if (node->type == type) {
        return change;
    }
    const GraphNode old = *node;
    std::vector<GraphLink> into;
    std::vector<GraphLink> out;
    for (const GraphLink& link : graph.links) {
        if (link.toNode == id) {
            into.push_back(link);
        } else if (link.fromNode == id) {
            out.push_back(link);
        }
    }
    graph.links.erase(std::remove_if(graph.links.begin(), graph.links.end(), [id](const GraphLink& link) { return link.fromNode == id || link.toNode == id; }), graph.links.end());
    node->type = type;
    node->values.clear();
    node->code.clear();
    node->font.clear();
    node->bypass = old.bypass && !after->inputs.empty() && !after->outputs.empty();
    fillNodeValues(*after, node->values);
    copyNodeValues(old, *node);
    std::sort(into.begin(), into.end(), [](const GraphLink& a, const GraphLink& b) { return a.toPort < b.toPort; });
    for (const GraphLink& link : into) {
        const PortSpec* port = static_cast<size_t>(link.toPort) < before->inputs.size() ? &before->inputs[static_cast<size_t>(link.toPort)] : nullptr;
        bool placed = false;
        for (const int candidate : portOrder(after->inputs, port, link.toPort)) {
            if (graph.linkInto(id, candidate) == nullptr && graph.connect(link.fromNode, link.fromPort, id, candidate).empty()) {
                placed = true;
                break;
            }
        }
        (placed ? change.keptLinks : change.lostLinks) += 1;
    }
    std::map<int, int> moved;
    for (const GraphLink& link : out) {
        const PortSpec* port = static_cast<size_t>(link.fromPort) < before->outputs.size() ? &before->outputs[static_cast<size_t>(link.fromPort)] : nullptr;
        std::vector<int> order = portOrder(after->outputs, port, link.fromPort);
        const auto known = moved.find(link.fromPort);
        if (known != moved.end()) {
            order.insert(order.begin(), known->second);
        }
        bool placed = false;
        for (const int candidate : order) {
            if (graph.connect(id, candidate, link.toNode, link.toPort).empty()) {
                moved[link.fromPort] = candidate;
                placed = true;
                break;
            }
        }
        (placed ? change.keptLinks : change.lostLinks) += 1;
    }
    return change;
}

GraphDocument graphWithLevel(const GraphDocument& root, const std::string& group, const GraphDocument& level) {
    GraphDocument whole = root;
    whole.controls = level.controls;
    whole.author = level.author;
    whole.credits = level.credits;
    whole.license = level.license;
    whole.locked = level.locked;
    size_t at = 0;
    while (at < whole.subgraphs.size() && whole.subgraphs[at].name != group) {
        ++at;
    }
    if (at == whole.subgraphs.size()) {
        return whole;
    }
    for (const GraphDocument& made : level.subgraphs) {
        if (whole.findSubgraph(made.name) == nullptr) {
            whole.subgraphs.insert(whole.subgraphs.begin() + static_cast<std::ptrdiff_t>(at), made);
            ++at;
        }
    }
    GraphDocument& body = whole.subgraphs[at];
    body.nodes = level.nodes;
    body.links = level.links;
    body.nextId = level.nextId;
    body.comments = level.comments;
    refreshAllGroupNodes(whole);
    return whole;
}

bool readNumberInput(const std::string& text, float current, float& value) {
    const size_t first = text.find_first_not_of(" \t");
    if (first == std::string::npos) {
        return false;
    }
    std::string wanted = text.substr(first);
    if (wanted.find('(') == std::string::npos) {
        std::replace(wanted.begin(), wanted.end(), ',', '.');
    }
    if (wanted[0] == '*' || wanted[0] == '/' || wanted[0] == '+') {
        wanted = "(" + expr::formatNumber(static_cast<double>(current)) + ")" + wanted;
    }
    double result = 0.0;
    if (!expr::evaluate(wanted, result) || !std::isfinite(result) || std::fabs(result) > 1.0e9) {
        return false;
    }
    value = static_cast<float>(result);
    return true;
}

}
