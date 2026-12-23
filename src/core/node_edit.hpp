#pragma once

#include "core/node_graph.hpp"

#include <string>
#include <vector>

namespace nvj {

struct NodeChange {
    bool ok = false;
    std::string error;
    int keptLinks = 0;
    int lostLinks = 0;
};

bool nodeTakesWire(const GraphDocument& graph, const NodeSpec& spec, int wireNode, int wirePort, bool fromOutput);
bool nodeFitsInto(const GraphDocument& graph, const NodeSpec& spec, const GraphLink& link);
bool nodeKindReplaceable(const NodeSpec& spec);
NodeChange changeNodeKind(GraphDocument& graph, int id, const std::string& type);
int copyNodeValues(const GraphNode& from, GraphNode& to);
GraphDocument graphWithLevel(const GraphDocument& root, const std::string& group, const GraphDocument& level);
bool readNumberInput(const std::string& text, float current, float& value);

}
