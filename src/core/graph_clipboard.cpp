#include "core/graph_clipboard.hpp"

#include "core/graph_workspace_json.hpp"
#include "scene3d/geometry_graph_json.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace nvj {

using json = nlohmann::json;

namespace {

const char* kFragmentFormat = "nyrexvj-graph-fragment";

bool parseEnvelope(const std::string& text, const char* kind, json& graph, std::string& error) {
    if (text.empty() || text.size() > kMaxClipboardBytes) {
        error = "The clipboard has no graph";
        return false;
    }
    const json doc = json::parse(text, nullptr, false);
    if (!doc.is_object()) {
        error = "The clipboard has no graph";
        return false;
    }
    const auto format = doc.find("format");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != kFragmentFormat) {
        error = "The clipboard has no graph";
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer() || version->get<int>() != 1) {
        error = "The clipboard was made by another version";
        return false;
    }
    const auto found = doc.find("kind");
    if (found == doc.end() || !found->is_string() || found->get<std::string>() != kind) {
        error = "The clipboard holds a different kind of graph";
        return false;
    }
    const auto inner = doc.find("graph");
    if (inner == doc.end() || !inner->is_object()) {
        error = "The clipboard has no graph";
        return false;
    }
    graph = *inner;
    return true;
}

std::string envelope(const char* kind, const json& graph) {
    json doc;
    doc["format"] = kFragmentFormat;
    doc["version"] = 1;
    doc["kind"] = kind;
    doc["graph"] = graph;
    return doc.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::vector<GraphComment> pickComments(const std::vector<GraphComment>& all, const std::vector<int>& ids) {
    std::vector<GraphComment> out;
    for (int id : ids) {
        const GraphComment* comment = findGraphComment(all, id);
        if (comment) {
            out.push_back(*comment);
        }
    }
    return out;
}

void addComments(std::vector<GraphComment>& target, const std::vector<GraphComment>& source, float dx, float dy, PasteResult& result) {
    for (const GraphComment& item : source) {
        GraphComment copy = item;
        copy.x += dx;
        copy.y += dy;
        const int id = addGraphComment(target, copy.x, copy.y, copy.text);
        if (id == 0) {
            ++result.skipped;
            continue;
        }
        GraphComment* made = findGraphComment(target, id);
        made->w = copy.w;
        made->h = copy.h;
        made->colour = copy.colour;
        clampComment(*made);
        result.comments.push_back(id);
    }
}

struct Box {
    float x = 1.0e9f;
    float y = 1.0e9f;
    bool any = false;
    void add(float px, float py) {
        x = std::min(x, px);
        y = std::min(y, py);
        any = true;
    }
};

}

std::string fragmentKind(const std::string& text) {
    if (text.empty() || text.size() > kMaxClipboardBytes) {
        return std::string();
    }
    const json doc = json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("format") || !doc["format"].is_string() || doc["format"].get<std::string>() != kFragmentFormat || !doc.contains("kind") || !doc["kind"].is_string()) {
        return std::string();
    }
    return doc["kind"].get<std::string>();
}

std::string copyEffectFragment(const GraphDocument& graph, const std::vector<int>& nodes, const std::vector<int>& comments) {
    GraphDocument part;
    part.name = "Fragment";
    part.mode = graph.mode;
    std::set<int> chosen(nodes.begin(), nodes.end());
    std::set<std::string> refs;
    for (const GraphNode& node : graph.nodes) {
        if (chosen.count(node.id)) {
            const NodeSpec* spec = findNodeSpec(node.type);
            if (spec && spec->isOutput) {
                continue;
            }
            part.nodes.push_back(node);
            part.nextId = std::max(part.nextId, node.id + 1);
            if (!node.ref.empty()) {
                refs.insert(node.ref);
            }
        }
    }
    for (const GraphLink& link : graph.links) {
        const bool a = std::any_of(part.nodes.begin(), part.nodes.end(), [&](const GraphNode& n) { return n.id == link.fromNode; });
        const bool b = std::any_of(part.nodes.begin(), part.nodes.end(), [&](const GraphNode& n) { return n.id == link.toNode; });
        if (a && b) {
            part.links.push_back(link);
        }
    }
    bool grew = true;
    while (grew) {
        grew = false;
        for (const GraphDocument& body : graph.subgraphs) {
            if (!refs.count(body.name)) {
                continue;
            }
            for (const GraphNode& node : body.nodes) {
                if (!node.ref.empty() && refs.insert(node.ref).second) {
                    grew = true;
                }
            }
        }
    }
    for (const GraphDocument& body : graph.subgraphs) {
        if (refs.count(body.name)) {
            part.subgraphs.push_back(body);
        }
    }
    part.comments = pickComments(graph.comments, comments);
    part.linkLimit = kMaxFlatLinks;
    return envelope("effect", json::parse(graphToJson(part)));
}

PasteResult pasteEffectFragment(GraphDocument& graph, const std::string& text, float x, float y, const GraphDocument* whole) {
    PasteResult result;
    json inner;
    if (!parseEnvelope(text, "effect", inner, result.error)) {
        return result;
    }
    GraphDocument fragment;
    std::string problem;
    if (!graphFromJson(inner.dump(), fragment, problem)) {
        result.error = problem;
        return result;
    }
    GraphDocument work = graph;
    GraphDocument taken;
    const GraphDocument* const own = &graph;
    for (const GraphDocument* used : {own, whole}) {
        for (size_t i = 0; used != nullptr && i < used->subgraphs.size(); ++i) {
            if (taken.findSubgraph(used->subgraphs[i].name) == nullptr) {
                taken.subgraphs.emplace_back().name = used->subgraphs[i].name;
            }
        }
    }
    std::map<std::string, std::string> renamed;
    for (const GraphDocument& body : fragment.subgraphs) {
        const GraphDocument* existing = work.findSubgraph(body.name);
        if (existing && *existing == body) {
            renamed[body.name] = body.name;
            continue;
        }
        if (taken.subgraphs.size() >= kMaxSubgraphs) {
            result.error = "Too many groups in the effect: " + std::to_string(kMaxSubgraphs);
            return result;
        }
        GraphDocument copy = body;
        copy.name = uniqueSubgraphName(taken, body.name);
        taken.subgraphs.emplace_back().name = copy.name;
        for (GraphNode& node : copy.nodes) {
            if (!node.ref.empty()) {
                const auto it = renamed.find(node.ref);
                if (it == renamed.end()) {
                    result.error = "A pasted group refers to a group that is not there";
                    return result;
                }
                node.ref = it->second;
                const GraphDocument* target = work.findSubgraph(node.ref);
                if (node.type != "collection") {
                    node.type = target ? groupTypeFor(*target) : std::string();
                }
            }
        }
        renamed[body.name] = copy.name;
        work.subgraphs.push_back(std::move(copy));
    }
    Box box;
    for (const GraphNode& node : fragment.nodes) {
        box.add(node.x, node.y);
    }
    for (const GraphComment& comment : fragment.comments) {
        box.add(comment.x, comment.y);
    }
    const float dx = box.any ? x - box.x : 0.0f;
    const float dy = box.any ? y - box.y : 0.0f;
    bool hasOutput = false;
    for (const GraphNode& node : work.nodes) {
        const NodeSpec* spec = findNodeSpec(node.type);
        hasOutput = hasOutput || (spec && spec->isOutput);
    }
    std::map<int, int> mapped;
    for (const GraphNode& source : fragment.nodes) {
        const NodeSpec* spec = findNodeSpec(source.type);
        if (!spec || (spec->isOutput && hasOutput) || work.nodes.size() >= kMaxGraphNodes) {
            ++result.skipped;
            continue;
        }
        GraphNode copy = source;
        copy.id = work.nextId++;
        copy.x = std::clamp(source.x + dx, -kCanvasLimit, kCanvasLimit);
        copy.y = std::clamp(source.y + dy, -kCanvasLimit, kCanvasLimit);
        if (!copy.ref.empty()) {
            const auto it = renamed.find(copy.ref);
            const GraphDocument* body = it == renamed.end() ? nullptr : work.findSubgraph(it->second);
            const std::string type = body ? groupTypeFor(*body) : std::string();
            if (type.empty()) {
                ++result.skipped;
                continue;
            }
            copy.ref = it->second;
            if (copy.type != "collection") {
                copy.type = type;
            }
        }
        mapped[source.id] = copy.id;
        result.nodes.push_back(copy.id);
        work.nodes.push_back(std::move(copy));
    }
    for (const GraphLink& link : fragment.links) {
        const auto from = mapped.find(link.fromNode);
        const auto to = mapped.find(link.toNode);
        if (from == mapped.end() || to == mapped.end()) {
            continue;
        }
        if (!work.connect(from->second, link.fromPort, to->second, link.toPort).empty()) {
            ++result.skipped;
        }
    }
    addComments(work.comments, fragment.comments, dx, dy, result);
    if (result.nodes.empty() && result.comments.empty()) {
        result.error = "Nothing could be pasted";
        return result;
    }
    graph = std::move(work);
    result.ok = true;
    return result;
}

std::string copyEventFragment(const EventGraph& graph, const std::vector<int>& nodes, const std::vector<int>& comments) {
    EventGraph part;
    std::set<int> chosen(nodes.begin(), nodes.end());
    for (const EventNode& node : graph.nodes) {
        if (chosen.count(node.id)) {
            part.nodes.push_back(node);
        }
    }
    for (EventNode& node : part.nodes) {
        for (int& input : node.in) {
            if (input != 0 && !chosen.count(input)) {
                input = 0;
            }
        }
    }
    if (std::any_of(part.nodes.begin(), part.nodes.end(), [](const EventNode& n) { return !n.placed; })) {
        EventGraph laid = part;
        eventAutoLayout(laid, false);
        part = laid;
    }
    part.comments = pickComments(graph.comments, comments);
    return envelope("event", json::parse(eventGraphToJson(part)));
}

PasteResult pasteEventFragment(EventGraph& graph, const std::string& text, float x, float y) {
    PasteResult result;
    json inner;
    if (!parseEnvelope(text, "event", inner, result.error)) {
        return result;
    }
    EventGraph fragment;
    if (!eventGraphFromJson(inner.dump(), fragment)) {
        result.error = "The clipboard graph is damaged";
        return result;
    }
    if (graph.nodes.size() + fragment.nodes.size() > kEventMaxNodes) {
        result.error = "Too many nodes in the graph after pasting: " + std::to_string(kEventMaxNodes);
        return result;
    }
    Box box;
    for (const EventNode& node : fragment.nodes) {
        box.add(node.x, node.y);
    }
    for (const GraphComment& comment : fragment.comments) {
        box.add(comment.x, comment.y);
    }
    const float dx = box.any ? x - box.x : 0.0f;
    const float dy = box.any ? y - box.y : 0.0f;
    EventGraph work = graph;
    std::map<int, int> mapped;
    int next = nextEventNodeId(work);
    for (const EventNode& source : fragment.nodes) {
        EventNode copy = source;
        copy.id = next++;
        copy.x = std::clamp(source.x + dx, -kCanvasLimit, kCanvasLimit);
        copy.y = std::clamp(source.y + dy, -kCanvasLimit, kCanvasLimit);
        copy.placed = true;
        mapped[source.id] = copy.id;
        work.nodes.push_back(std::move(copy));
        result.nodes.push_back(work.nodes.back().id);
    }
    for (size_t i = work.nodes.size() - fragment.nodes.size(); i < work.nodes.size(); ++i) {
        for (int& input : work.nodes[i].in) {
            if (input == 0) {
                continue;
            }
            const auto it = mapped.find(input);
            input = it == mapped.end() ? 0 : it->second;
        }
    }
    addComments(work.comments, fragment.comments, dx, dy, result);
    if (result.nodes.empty() && result.comments.empty()) {
        result.error = "Nothing could be pasted";
        return result;
    }
    graph = std::move(work);
    result.ok = true;
    return result;
}

std::string copyGeoFragment(const GeometryGraph& graph, const std::vector<std::string>& nodes, const std::vector<int>& comments) {
    GeometryGraph part;
    part.name = "Fragment";
    std::set<std::string> chosen(nodes.begin(), nodes.end());
    for (const GeoNode& node : graph.nodes) {
        if (chosen.count(node.id) && node.type != GeoNodeType::Output) {
            part.nodes.push_back(node);
        }
    }
    std::set<std::string> kept;
    for (const GeoNode& node : part.nodes) {
        kept.insert(node.id);
    }
    for (GeoNode& node : part.nodes) {
        for (std::string& input : node.inputs) {
            if (!input.empty() && !kept.count(input)) {
                input.clear();
            }
        }
    }
    if (std::any_of(part.nodes.begin(), part.nodes.end(), [](const GeoNode& n) { return !n.placed; })) {
        geoAutoLayout(part, false);
    }
    part.comments = pickComments(graph.comments, comments);
    json inner;
    geometryGraphToJson(part, inner);
    return envelope("geometry", inner);
}

PasteResult pasteGeoFragment(GeometryGraph& graph, const std::string& text, float x, float y) {
    PasteResult result;
    json inner;
    if (!parseEnvelope(text, "geometry", inner, result.error)) {
        return result;
    }
    GeometryGraph fragment;
    if (!geometryGraphFromJson(inner, fragment, nullptr)) {
        result.error = "The clipboard graph is damaged";
        return result;
    }
    if (graph.nodes.size() + fragment.nodes.size() > kGeoMaxNodes) {
        result.error = "Too many nodes in the graph after pasting: " + std::to_string(kGeoMaxNodes);
        return result;
    }
    Box box;
    for (const GeoNode& node : fragment.nodes) {
        box.add(node.x, node.y);
    }
    for (const GraphComment& comment : fragment.comments) {
        box.add(comment.x, comment.y);
    }
    const float dx = box.any ? x - box.x : 0.0f;
    const float dy = box.any ? y - box.y : 0.0f;
    GeometryGraph work = graph;
    std::map<std::string, std::string> mapped;
    for (const GeoNode& source : fragment.nodes) {
        if (source.type == GeoNodeType::Output) {
            ++result.skipped;
            continue;
        }
        GeoNode copy = source;
        copy.id = geoNewNodeId(work);
        copy.x = std::clamp(source.x + dx, -kCanvasLimit, kCanvasLimit);
        copy.y = std::clamp(source.y + dy, -kCanvasLimit, kCanvasLimit);
        copy.placed = true;
        mapped[source.id] = copy.id;
        result.keys.push_back(copy.id);
        work.nodes.push_back(std::move(copy));
    }
    for (GeoNode& node : work.nodes) {
        if (std::find(result.keys.begin(), result.keys.end(), node.id) == result.keys.end()) {
            continue;
        }
        for (std::string& input : node.inputs) {
            if (input.empty()) {
                continue;
            }
            const auto it = mapped.find(input);
            input = it == mapped.end() ? std::string() : it->second;
        }
    }
    addComments(work.comments, fragment.comments, dx, dy, result);
    if (result.keys.empty() && result.comments.empty()) {
        result.error = "Nothing could be pasted";
        return result;
    }
    graph = std::move(work);
    result.ok = true;
    return result;
}

}
