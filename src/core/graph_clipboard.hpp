#pragma once

#include "control/event_graph.hpp"
#include "core/node_graph.hpp"
#include "scene3d/geometry_graph.hpp"

#include <string>
#include <vector>

namespace nvj {

struct PasteResult {
    bool ok = false;
    std::string error;
    std::vector<int> nodes;
    std::vector<std::string> keys;
    std::vector<int> comments;
    size_t skipped = 0;
};

std::string copyEffectFragment(const GraphDocument& graph, const std::vector<int>& nodes, const std::vector<int>& comments);
PasteResult pasteEffectFragment(GraphDocument& graph, const std::string& text, float x, float y, const GraphDocument* whole = nullptr);

std::string copyEventFragment(const EventGraph& graph, const std::vector<int>& nodes, const std::vector<int>& comments);
PasteResult pasteEventFragment(EventGraph& graph, const std::string& text, float x, float y);

std::string copyGeoFragment(const GeometryGraph& graph, const std::vector<std::string>& nodes, const std::vector<int>& comments);
PasteResult pasteGeoFragment(GeometryGraph& graph, const std::string& text, float x, float y);

std::string fragmentKind(const std::string& text);

}
