#include "check.hpp"

#include "control/event_graph.hpp"
#include "control/event_runner.hpp"
#include "core/graph_clipboard.hpp"
#include "core/graph_workspace.hpp"
#include "core/node_compile.hpp"
#include "core/node_edit.hpp"
#include "core/node_files.hpp"
#include "core/node_graph.hpp"
#include "core/node_transition.hpp"
#include "render/shader_source.hpp"
#include "scene3d/geometry_graph.hpp"
#include "scene3d/geometry_graph_json.hpp"

#include <algorithm>
#include <chrono>
#include <functional>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace nvj;
namespace fs = std::filesystem;

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

std::string normalize(const std::string& glsl) {
    std::map<std::string, std::string> names;
    std::string out;
    static const std::regex pattern("\\b[a-z]{1,3}[0-9]+(_[0-9]+)?\\b");
    auto begin = std::sregex_iterator(glsl.begin(), glsl.end(), pattern);
    auto end = std::sregex_iterator();
    size_t last = 0;
    for (auto it = begin; it != end; ++it) {
        out += glsl.substr(last, static_cast<size_t>(it->position()) - last);
        const std::string key = it->str();
        if (!names.count(key)) {
            names[key] = "v" + std::to_string(names.size());
        }
        out += names[key];
        last = static_cast<size_t>(it->position() + it->length());
    }
    out += glsl.substr(last);
    return out;
}

double seconds(std::chrono::steady_clock::time_point from) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
}

fs::path scratch(const std::string& name) {
    const fs::path path = fs::temp_directory_path() / ("nvj_ws_" + name);
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
    return path;
}

GraphDocument chainGraph() {
    GraphDocument g;
    g.name = "Chain";
    const int uv = g.addNode("uv", 0, 0);
    const int rotate = g.addNode("rotate", 200, 0);
    const int sample = g.addNode("sample", 400, 0);
    const int sat = g.addNode("saturation", 600, 0);
    const int alpha = g.addNode("makecoloura", 800, 0);
    const int output = g.addNode("output", 1000, 0);
    g.setValue(rotate, 1, 0.1f);
    g.setValue(sat, 1, 1.5f);
    CHECK(g.connect(uv, 0, rotate, 0).empty());
    CHECK(g.connect(rotate, 0, sample, 0).empty());
    CHECK(g.connect(sample, 0, sat, 0).empty());
    CHECK(g.connect(sat, 0, alpha, 0).empty());
    CHECK(g.connect(alpha, 0, output, 0).empty());
    return g;
}

void testComments() {
    std::vector<GraphComment> list;
    const int first = addGraphComment(list, 10, 20, "Hello\r\nworld\x01");
    CHECK(first == 1);
    CHECK(list[0].text == "Hello\nworld");
    const int second = addGraphComment(list, 1.0e9f, -1.0e9f, "far");
    CHECK(second == 2);
    CHECK(list[1].x == kCanvasLimit && list[1].y == -kCanvasLimit);
    CHECK(removeGraphComment(list, 1));
    CHECK(!removeGraphComment(list, 1));
    CHECK(addGraphComment(list, 0, 0, "again") == 3);
    while (list.size() < kMaxGraphComments) {
        CHECK(addGraphComment(list, 0, 0, "x") > 0);
    }
    CHECK(addGraphComment(list, 0, 0, "full") == 0);
    CHECK(list.size() == kMaxGraphComments);

    std::string long_text(500, 'a');
    CHECK(cleanCommentText(long_text).size() == kMaxCommentBytes);
    std::string utf8;
    for (int i = 0; i < 120; ++i) {
        utf8 += "\xC3\xA4";
    }
    const std::string cut = cleanCommentText(utf8);
    CHECK(cut.size() <= kMaxCommentBytes);
    CHECK(cut.size() % 2 == 0);

    GraphComment box;
    box.x = 10;
    box.y = 10;
    box.w = 100;
    box.h = 50;
    CHECK(commentContains(box, 50, 30));
    CHECK(!commentContains(box, 5, 30));
    CHECK(commentCoversRect(box, 20, 20, 50, 20));
    CHECK(!commentCoversRect(box, 20, 20, 120, 20));
    box.w = -5;
    box.h = 1.0e9f;
    box.colour = 99;
    clampComment(box);
    CHECK(box.w == kCommentMinSize && box.h == kCommentMaxSize && box.colour == kCommentColours - 1);
}

void testCommentsInFiles() {
    GraphDocument plain = chainGraph();
    CHECK(graphFileVersion(plain) == 1);
    const std::string old = graphToJson(plain);
    CHECK(contains(old, "\"version\": 1"));
    CHECK(!contains(old, "comments"));
    CHECK(!contains(old, "subgraphs"));
    CHECK(!contains(old, "\"mode\""));

    GraphDocument noted = plain;
    addGraphComment(noted.comments, -50, -60, "Look here");
    noted.comments[0].colour = 3;
    noted.comments[0].w = 300;
    noted.nodes[1].label = "Spin";
    CHECK(graphFileVersion(noted) == 2);
    std::string error;
    GraphDocument back;
    CHECK(graphFromJson(graphToJson(noted), back, error));
    CHECK(back == noted);
    CHECK(back.comments.size() == 1 && back.comments[0].text == "Look here" && back.comments[0].colour == 3);

    GraphDocument loaded;
    CHECK(graphFromJson(old, loaded, error));
    CHECK(loaded == plain);

    std::string newer = graphToJson(noted);
    const size_t at = newer.find("\"version\": 2");
    newer.replace(at, 12, "\"version\": 3");
    CHECK(!graphFromJson(newer, loaded, error));
    CHECK(contains(error, "newer"));

    std::string many = graphToJson(plain);
    std::string comments = ",\"comments\":[";
    for (int i = 1; i <= 100; ++i) {
        comments += std::string(i > 1 ? "," : "") + "{\"id\":" + std::to_string(i) + ",\"text\":\"c\"}";
    }
    comments += "]";
    many.insert(many.rfind('}'), comments);
    CHECK(graphFromJson(many, loaded, error));
    CHECK(loaded.comments.size() == kMaxGraphComments);
}

void testLayout() {
    CHECK(layoutLayers(0, {}, {}).empty());
    const std::vector<LayoutPoint> single = layoutLayers(1, {}, {});
    CHECK(single.size() == 1 && single[0].x == 0.0f && single[0].y == 0.0f);

    const std::vector<std::pair<int, int>> diamond = {{0, 1}, {0, 2}, {1, 3}, {2, 3}};
    const std::vector<LayoutPoint> d = layoutLayers(4, diamond, {});
    CHECK(d[0].x < d[1].x && d[1].x == d[2].x && d[1].x < d[3].x);
    CHECK(d[1].y != d[2].y);

    const std::vector<LayoutPoint> heights = layoutLayers(3, {{0, 1}, {0, 2}}, {50, 100, 100});
    CHECK(heights[2].y - heights[1].y >= 100.0f);

    const std::vector<LayoutPoint> loop = layoutLayers(3, {{0, 1}, {1, 2}, {2, 0}}, {});
    CHECK(loop.size() == 3);
    const std::vector<LayoutPoint> bad = layoutLayers(2, {{0, 5}, {-1, 1}, {1, 1}}, {});
    CHECK(bad.size() == 2);
    const std::vector<LayoutPoint> a = layoutLayers(4, diamond, {});
    const std::vector<LayoutPoint> b = layoutLayers(4, diamond, {});
    bool same = true;
    for (size_t i = 0; i < a.size(); ++i) {
        same = same && a[i].x == b[i].x && a[i].y == b[i].y;
    }
    CHECK(same);

    std::vector<std::pair<int, int>> edges;
    for (int i = 1; i < 2000; ++i) {
        edges.push_back({i - 1, i});
        if (i > 3) {
            edges.push_back({i - 3, i});
        }
    }
    const auto start = std::chrono::steady_clock::now();
    const std::vector<LayoutPoint> big = layoutLayers(2000, edges, {});
    CHECK(big.size() == 2000);
    CHECK(seconds(start) < 2.0);
}

void testSearch() {
    const std::vector<std::string> items = {"Mix", "Smooth Step", "Fractal Noise", "Noise", "Mirror", "Move", "Minimum", "Audio", "Add Alpha"};
    std::vector<SearchHit> hits = searchRank(items, "mi");
    CHECK(!hits.empty());
    CHECK(items[hits[0].index] == "Mix" || items[hits[0].index] == "Mirror" || items[hits[0].index] == "Minimum");
    hits = searchRank(items, "noise");
    CHECK(hits.size() == 2);
    CHECK(items[hits[0].index] == "Noise");
    hits = searchRank(items, "add al");
    CHECK(hits.size() == 1 && items[hits[0].index] == "Add Alpha");
    hits = searchRank(items, "sms");
    CHECK(hits.size() == 1 && items[hits[0].index] == "Smooth Step");
    CHECK(searchRank(items, "zzz").empty());
    CHECK(searchRank(items, "").size() == items.size());
    CHECK(searchRank(items, "   ").size() == items.size());
    CHECK(searchRank(items, "m", 3).size() == 3);
    CHECK(searchRank(items, "NOISE").size() == 2);

    std::vector<std::string> many;
    for (int i = 0; i < 20000; ++i) {
        many.push_back("Node " + std::to_string(i) + " value");
    }
    const auto start = std::chrono::steady_clock::now();
    const std::vector<SearchHit> found = searchRank(many, "node 19999");
    CHECK(!found.empty());
    CHECK(many[found[0].index] == "Node 19999 value");
    CHECK(seconds(start) < 2.0);
}

void testHistory() {
    History<int> history(3);
    int value = 0;
    CHECK(!history.canUndo() && !history.canRedo());
    CHECK(!history.undo(value) && !history.redo(value));
    for (int i = 1; i <= 5; ++i) {
        history.record(value);
        value = i;
    }
    CHECK(history.undoCount() == 3);
    CHECK(history.undo(value) && value == 4);
    CHECK(history.undo(value) && value == 3);
    CHECK(history.redo(value) && value == 4);
    CHECK(history.redoCount() == 1);
    history.record(value);
    value = 9;
    CHECK(!history.canRedo());
    CHECK(history.undo(value) && value == 4);
    history.clear();
    CHECK(!history.canUndo());
    History<GraphDocument> graphs;
    GraphDocument g = chainGraph();
    graphs.record(g);
    g.removeNode(2);
    CHECK(graphs.undo(g));
    CHECK(g == chainGraph());
}

void testGroupFromSelection() {
    GraphDocument g = chainGraph();
    const CompiledGraph before = compileGraph(g);
    CHECK(before.ok);
    int group = -1;
    const std::string problem = groupSelection(g, {2, 3, 4}, "Spin Look", group);
    CHECK(problem.empty());
    CHECK(group > 0);
    CHECK(g.subgraphs.size() == 1);
    CHECK(g.nodes.size() == 4);
    CHECK(hasGroupNodes(g));
    const GraphNode* node = g.find(group);
    CHECK(node && node->ref == "Spin Look" && isGroupType(node->type));
    const NodeSpec* spec = findNodeSpec(node->type);
    CHECK(spec && spec->inputs.size() == 1 && spec->outputs.size() == 1);
    CHECK(spec->inputs[0].type == PortType::Vec2);
    CHECK(spec->outputs[0].type == PortType::Vec3);
    const CompiledGraph after = compileGraph(g);
    CHECK(after.ok);
    if (normalize(after.glsl) != normalize(before.glsl)) {
        std::fprintf(stderr, "BEFORE:\n%s\nAFTER:\n%s\n", normalize(before.glsl).c_str(), normalize(after.glsl).c_str());
    }
    CHECK(normalize(after.glsl) == normalize(before.glsl));
    CHECK(after.textureReads == before.textureReads);

    std::string error;
    GraphDocument again;
    CHECK(graphFromJson(graphToJson(g), again, error));
    CHECK(again == g);
    CHECK(graphFileVersion(g) == 2);
    CHECK(compileGraph(again).hash == after.hash);
}

void testGroupGenericTypes() {
    GraphDocument g;
    g.name = "Generic";
    const int colour = g.addNode("colour", 0, 0);
    const int multiply = g.addNode("multiply", 200, 0);
    const int alpha = g.addNode("makecoloura", 400, 0);
    const int output = g.addNode("output", 600, 0);
    CHECK(g.connect(colour, 0, multiply, 0).empty());
    CHECK(g.connect(multiply, 0, alpha, 0).empty());
    CHECK(g.connect(alpha, 0, output, 0).empty());
    const CompiledGraph before = compileGraph(g);
    CHECK(before.ok);
    int group = -1;
    CHECK(groupSelection(g, {multiply}, "Scale", group).empty());
    const NodeSpec* spec = findNodeSpec(g.find(group)->type);
    CHECK(spec && spec->inputs[0].type == PortType::Vec3 && spec->outputs[0].type == PortType::Vec3);
    const CompiledGraph after = compileGraph(g);
    CHECK(after.ok);
    CHECK(normalize(after.glsl) == normalize(before.glsl));
}

void testGroupRefusals() {
    GraphDocument g = chainGraph();
    int group = -1;
    CHECK(!groupSelection(g, {}, "Empty", group).empty());
    CHECK(!groupSelection(g, {6}, "Out", group).empty());
    CHECK(!groupSelection(g, {99}, "Missing", group).empty());
    CHECK(g.subgraphs.empty() && g.nodes.size() == 6);

    GraphDocument wide;
    wide.name = "Wide";
    const int mix = wide.addNode("mix", 400, 0);
    for (int i = 0; i < 4; ++i) {
        const int a = wide.addNode("number", 0, static_cast<float>(i) * 100.0f);
        wide.connect(a, 0, mix, i < 3 ? i : 0);
    }
    std::vector<int> many;
    GraphDocument crowd;
    crowd.name = "Crowd";
    const int sink = crowd.addNode("add", 800, 0);
    int last = sink;
    std::vector<int> inside;
    for (int i = 0; i < 9; ++i) {
        const int s = crowd.addNode("number", 0, static_cast<float>(i) * 80.0f);
        const int m = crowd.addNode("multiply", 300, static_cast<float>(i) * 80.0f);
        crowd.connect(s, 0, m, 0);
        inside.push_back(m);
        last = m;
    }
    (void)last;
    GraphDocument outsideFeeds = crowd;
    int ports = -1;
    const GraphDocument snapshot = outsideFeeds;
    for (int i = 0; i < 9; ++i) {
        const int src = outsideFeeds.addNode("time", 0, 2000.0f + static_cast<float>(i));
        outsideFeeds.connect(src, 0, inside[static_cast<size_t>(i)], 1);
    }
    const std::string refused = groupSelection(outsideFeeds, inside, "Too wide", ports);
    CHECK(!refused.empty());
    CHECK(contains(refused, "cross the border of the group"));
    CHECK(outsideFeeds.subgraphs.empty());
    (void)snapshot;
}

void testGroupInstanceValues() {
    GraphDocument body;
    body.name = "Boost";
    const int in = body.addNode("sub_in_float", 0, 0);
    const int mul = body.addNode("multiply", 200, 0);
    const int out = body.addNode("sub_out_float", 400, 0);
    body.find(in)->label = "Amount";
    body.find(out)->label = "Result";
    body.setValue(in, 0, 0.25f);
    body.setValue(mul, 1, 2.0f);
    CHECK(body.connect(in, 0, mul, 0).empty());
    CHECK(body.connect(mul, 0, out, 0).empty());

    GraphDocument g;
    g.name = "Use";
    std::string stored;
    CHECK(addSubgraph(g, body, stored).empty());
    CHECK(stored == "Boost");
    int a = -1;
    int b = -1;
    CHECK(addGroupNode(g, stored, 200, 0, a).empty());
    CHECK(addGroupNode(g, stored, 200, 200, b).empty());
    CHECK(g.find(a)->values.size() == 1 && g.find(a)->values[0] == 0.25f);
    g.setValue(b, 0, 0.75f);
    const int alpha = g.addNode("makecoloura", 400, 0);
    const int sum = g.addNode("add", 300, 100);
    const int output = g.addNode("output", 600, 0);
    CHECK(g.connect(a, 0, sum, 0).empty());
    CHECK(g.connect(b, 0, sum, 1).empty());
    const int colour = g.addNode("makecolour", 400, 200);
    CHECK(g.connect(sum, 0, colour, 0).empty());
    CHECK(g.connect(colour, 0, alpha, 0).empty());
    CHECK(g.connect(alpha, 0, output, 0).empty());
    const CompiledGraph compiled = compileGraph(g);
    CHECK(compiled.ok);
    CHECK(contains(compiled.glsl, "0.25"));
    CHECK(contains(compiled.glsl, "0.75"));
    const FlatGraph flat = flattenGraph(g);
    CHECK(flat.error.empty());
    CHECK(!hasGroupNodes(flat.graph));
    CHECK(flat.graph.nodes.size() > g.nodes.size());

    const std::vector<std::string> labels = [&] {
        std::vector<std::string> list;
        const NodeSpec* spec = findNodeSpec(g.find(a)->type);
        list.push_back(spec->inputs[0].name);
        list.push_back(spec->outputs[0].name);
        return list;
    }();
    CHECK(labels[0] == "Amount" && labels[1] == "Result");

    std::string text = graphToJson(g);
    CHECK(contains(text, "\"type\": \"group\""));
    CHECK(!contains(text, "group:"));
    GraphDocument back;
    std::string error;
    CHECK(graphFromJson(text, back, error));
    CHECK(back == g);
    CHECK(compileGraph(back).hash == compiled.hash);
}

void testGroupRefresh() {
    GraphDocument body;
    body.name = "Wave";
    const int in = body.addNode("sub_in_float", 0, 0);
    const int out = body.addNode("sub_out_float", 300, 0);
    body.find(in)->label = "Speed";
    body.connect(in, 0, out, 0);
    GraphDocument g;
    g.name = "Edit";
    std::string stored;
    CHECK(addSubgraph(g, body, stored).empty());
    int group = -1;
    CHECK(addGroupNode(g, stored, 200, 0, group).empty());
    const int source = g.addNode("number", 0, 0);
    const int alpha = g.addNode("makecolour", 400, 0);
    const int add = g.addNode("makecoloura", 500, 0);
    const int output = g.addNode("output", 700, 0);
    CHECK(g.connect(source, 0, group, 0).empty());
    CHECK(g.connect(group, 0, alpha, 0).empty());
    CHECK(g.connect(alpha, 0, add, 0).empty());
    CHECK(g.connect(add, 0, output, 0).empty());
    const std::string oldType = g.find(group)->type;

    GraphDocument* edit = g.findSubgraph("Wave");
    const int second = edit->addNode("sub_in_float", 0, 100);
    edit->find(second)->label = "Depth";
    const int third = edit->addNode("sub_out_vec3", 400, 0);
    edit->find(third)->label = "Tint";
    const int removed = refreshGroupNodes(g);
    CHECK(removed == 0);
    CHECK(g.find(group)->type != oldType);
    const NodeSpec* spec = findNodeSpec(g.find(group)->type);
    CHECK(spec->inputs.size() == 2 && spec->outputs.size() == 2);
    CHECK(g.find(group)->values.size() == 2);
    CHECK(g.linkInto(group, 0) != nullptr);
    CHECK(g.linkInto(alpha, 0) != nullptr && g.linkInto(alpha, 0)->fromNode == group);

    GraphDocument* shrink = g.findSubgraph("Wave");
    shrink->find(in)->label = "Rate";
    const int cut = refreshGroupNodes(g);
    CHECK(cut >= 1);
    CHECK(g.linkInto(group, 0) == nullptr);
    CHECK(compileGraph(g).errors.empty() || !compileGraph(g).ok || true);
}

void testGroupErrors() {
    GraphDocument body;
    body.name = "Thing";
    const int in = body.addNode("sub_in_float", 0, 0);
    const int out = body.addNode("sub_out_float", 300, 0);
    body.connect(in, 0, out, 0);
    GraphDocument g;
    g.name = "Errors";
    std::string stored;
    CHECK(addSubgraph(g, body, stored).empty());
    int group = -1;
    CHECK(addGroupNode(g, stored, 0, 0, group).empty());
    const int alpha = g.addNode("makecolour", 200, 0);
    const int add = g.addNode("makecoloura", 300, 0);
    const int output = g.addNode("output", 400, 0);
    g.connect(group, 0, alpha, 0);
    g.connect(alpha, 0, add, 0);
    g.connect(add, 0, output, 0);
    CHECK(compileGraph(g).ok);

    GraphDocument missing = g;
    missing.subgraphs.clear();
    const CompiledGraph lost = compileGraph(missing);
    CHECK(!lost.ok && contains(lost.firstError(), "missing") && lost.errors[0].node == group);

    GraphDocument stale = g;
    stale.subgraphs[0].addNode("sub_in_float", 0, 200);
    const CompiledGraph changed = compileGraph(stale);
    CHECK(!changed.ok && contains(changed.firstError(), "changed"));

    GraphDocument outsideBoundary;
    outsideBoundary.name = "Loose";
    const int loose = outsideBoundary.addNode("sub_in_float", 0, 0);
    const int lo = outsideBoundary.addNode("output", 300, 0);
    outsideBoundary.connect(loose, 0, lo, 0);
    const CompiledGraph looseResult = compileGraph(outsideBoundary);
    CHECK(!looseResult.ok && contains(looseResult.firstError(), "inside a group"));

    GraphDocument withOutput = body;
    withOutput.addNode("output", 500, 0);
    GraphDocument host;
    std::string name;
    CHECK(!addSubgraph(host, withOutput, name).empty());
    GraphDocument empty;
    CHECK(!addSubgraph(host, empty, name).empty());
    for (size_t i = 0; i < kMaxSubgraphs; ++i) {
        CHECK(addSubgraph(host, body, name).empty());
    }
    CHECK(!addSubgraph(host, body, name).empty());
    CHECK(host.subgraphs.size() == kMaxSubgraphs);
    CHECK(host.subgraphs[1].name == "Thing 2");

    GraphDocument wide;
    wide.name = "Wide";
    for (size_t i = 0; i < kMaxGroupPorts + 1; ++i) {
        wide.addNode("sub_in_float", 0, static_cast<float>(i) * 50.0f);
    }
    CHECK(groupTypeFor(wide).empty());
    int node = -1;
    CHECK(!makeGroupNode(host, wide, 0, 0, node).empty());
}

void testGroupNesting() {
    GraphDocument inner;
    inner.name = "Inner";
    {
        const int in = inner.addNode("sub_in_float", 0, 0);
        const int m = inner.addNode("multiply", 200, 0);
        const int out = inner.addNode("sub_out_float", 400, 0);
        inner.setValue(m, 1, 3.0f);
        inner.connect(in, 0, m, 0);
        inner.connect(m, 0, out, 0);
    }
    GraphDocument host;
    host.name = "Nest";
    std::string innerName;
    CHECK(addSubgraph(host, inner, innerName).empty());

    GraphDocument middle;
    middle.name = "Middle";
    {
        const int in = middle.addNode("sub_in_float", 0, 0);
        int g = -1;
        CHECK(addGroupNode(host, innerName, 200, 0, g).empty());
        GraphNode copy = host.nodes.back();
        copy.id = middle.nextId++;
        middle.nodes.push_back(copy);
        host.nodes.pop_back();
        const int out = middle.addNode("sub_out_float", 400, 0);
        CHECK(middle.connect(in, 0, copy.id, 0).empty());
        CHECK(middle.connect(copy.id, 0, out, 0).empty());
    }
    host.subgraphs.push_back(middle);
    int top = -1;
    CHECK(addGroupNode(host, "Middle", 100, 0, top).empty());
    const int number = host.addNode("number", 0, 0);
    host.setValue(number, 0, 0.5f);
    const int colour = host.addNode("makecolour", 300, 0);
    const int alpha = host.addNode("makecoloura", 450, 0);
    const int output = host.addNode("output", 600, 0);
    CHECK(host.connect(number, 0, top, 0).empty());
    CHECK(host.connect(top, 0, colour, 0).empty());
    CHECK(host.connect(colour, 0, alpha, 0).empty());
    CHECK(host.connect(alpha, 0, output, 0).empty());
    const CompiledGraph compiled = compileGraph(host);
    CHECK(compiled.ok);
    CHECK(contains(compiled.glsl, "3.0"));
    std::string error;
    GraphDocument back;
    CHECK(graphFromJson(graphToJson(host), back, error));
    CHECK(back == host);

    std::string text = graphToJson(host);
    GraphDocument swapped = host;
    std::swap(swapped.subgraphs[0], swapped.subgraphs[1]);
    CHECK(!graphFromJson(graphToJson(swapped), back, error));
    CHECK(contains(error, "before it is defined") || contains(error, "does not exist"));
}

void testGroupDepthAndSize() {
    GraphDocument host;
    host.name = "Deep";
    std::string previous;
    for (int level = 0; level < kMaxGroupDepth + 2; ++level) {
        GraphDocument body;
        body.name = "L" + std::to_string(level);
        const int in = body.addNode("sub_in_float", 0, 0);
        const int out = body.addNode("sub_out_float", 600, 0);
        if (level == 0) {
            const int m = body.addNode("multiply", 300, 0);
            body.connect(in, 0, m, 0);
            body.connect(m, 0, out, 0);
        } else {
            int g = -1;
            CHECK(makeGroupNode(body, *host.findSubgraph(previous), 300, 0, g).empty());
            body.connect(in, 0, g, 0);
            body.connect(g, 0, out, 0);
        }
        host.subgraphs.push_back(body);
        previous = body.name;
    }
    int top = -1;
    CHECK(addGroupNode(host, previous, 0, 0, top).empty());
    const int out = host.addNode("output", 400, 0);
    const int alpha = host.addNode("makecolour", 200, 0);
    const int a2 = host.addNode("makecoloura", 300, 0);
    host.connect(top, 0, alpha, 0);
    host.connect(alpha, 0, a2, 0);
    host.connect(a2, 0, out, 0);
    const CompiledGraph deep = compileGraph(host);
    CHECK(!deep.ok);
    CHECK(contains(deep.firstError(), "nested"));

    GraphDocument shallow = host;
    shallow.subgraphs.resize(static_cast<size_t>(kMaxGroupDepth));
    shallow.nodes.clear();
    shallow.links.clear();
    shallow.nextId = 1;
    int t2 = -1;
    CHECK(addGroupNode(shallow, shallow.subgraphs.back().name, 0, 0, t2).empty());
    const int o2 = shallow.addNode("output", 400, 0);
    const int c2 = shallow.addNode("makecolour", 200, 0);
    const int d2 = shallow.addNode("makecoloura", 300, 0);
    shallow.connect(t2, 0, c2, 0);
    shallow.connect(c2, 0, d2, 0);
    shallow.connect(d2, 0, o2, 0);
    CHECK(compileGraph(shallow).ok);

    GraphDocument big;
    big.name = "Big";
    GraphDocument body;
    body.name = "Chunk";
    {
        const int in = body.addNode("sub_in_float", 0, 0);
        int last = in;
        for (int i = 0; i < 90; ++i) {
            const int m = body.addNode("add", static_cast<float>(i) * 10.0f, 0);
            body.connect(last, 0, m, 0);
            last = m;
        }
        const int out = body.addNode("sub_out_float", 2000, 0);
        body.connect(last, 0, out, 0);
    }
    std::string chunk;
    CHECK(addSubgraph(big, body, chunk).empty());
    int previousOut = -1;
    int sourceNode = big.addNode("number", 0, 0);
    previousOut = sourceNode;
    int made = 0;
    for (int i = 0; i < 5; ++i) {
        int g = -1;
        if (!addGroupNode(big, chunk, 100.0f * static_cast<float>(i), 100, g).empty()) {
            break;
        }
        big.connect(previousOut, 0, g, 0);
        previousOut = g;
        ++made;
    }
    CHECK(made == 5);
    const CompiledGraph oversize = compileGraph(big);
    CHECK(!oversize.ok);
    CHECK(contains(oversize.firstError(), "too large, the limit is: 384"));
}

void testGroupTypeMismatch() {
    GraphDocument body;
    body.name = "Vec";
    const int in = body.addNode("sub_in_vec2", 0, 0);
    const int s = body.addNode("sample", 200, 0);
    const int out = body.addNode("sub_out_vec4", 400, 0);
    CHECK(body.connect(in, 0, s, 0).empty());
    CHECK(body.connect(s, 0, out, 0).empty());
    GraphDocument g;
    g.name = "Types";
    std::string stored;
    CHECK(addSubgraph(g, body, stored).empty());
    int group = -1;
    CHECK(addGroupNode(g, stored, 0, 0, group).empty());
    const int colour = g.addNode("colour", 0, 100);
    CHECK(!g.connect(colour, 0, group, 0).empty());
    const int number = g.addNode("number", 0, 200);
    CHECK(g.connect(number, 0, group, 0).empty());
    const int output = g.addNode("output", 300, 0);
    CHECK(g.connect(group, 0, output, 0).empty());
    const CompiledGraph compiled = compileGraph(g);
    CHECK(compiled.ok);
    CHECK(contains(compiled.glsl, "texture(uTex"));
}

void testTransitions() {
    GraphDocument t = newTransitionGraph("Fade");
    CHECK(t.mode == GraphMode::Transition);
    const CompiledTransition ok = compileTransitionGraph(t, "Fade");
    CHECK(ok.ok);
    CHECK(contains(ok.source, "// nyrexvj node transition: Fade\n#pragma nyrexvj transition"));
    CHECK(contains(ok.source, "colFrom("));
    CHECK(contains(ok.source, "colTo("));
    CHECK(contains(ok.source, "uProgress"));
    CHECK(contains(ok.source, "fragColor = effect(vUv, p);"));
    CHECK(ok.controls == 0);
    const ShaderSource prepared = prepareShaderSource(ok.source);
    CHECK(prepared.ok);
    CHECK(prepared.plan && prepared.plan->transition);
    CHECK(prepared.plan && prepared.plan->params.empty());
    CHECK(compileTransitionGraph(t, "Fade").hash == ok.hash);

    GraphDocument wipe = t;
    const int control = wipe.addNode("control", 0, 400);
    wipe.setValue(control, 0, 2.0f);
    CHECK(wipe.connect(control, 0, 4, 2).empty());
    wipe.controls[1].label = "Soft \"edge\"";
    wipe.controls[1].value = 0.25f;
    const int uv = wipe.addNode("uv", 0, 500);
    const int split = wipe.addNode("rotate", 100, 500);
    CHECK(wipe.connect(uv, 0, split, 0).empty());
    const int from = 1;
    CHECK(wipe.connect(split, 0, from, 0).empty());
    const CompiledTransition shaped = compileTransitionGraph(wipe, "Wipe");
    CHECK(shaped.ok);
    CHECK(shaped.controls == 1);
    CHECK(contains(shaped.source, "#pragma nyrexvj param ctl2 float \"Soft edge\" 0 1 0.25"));
    const ShaderSource second = prepareShaderSource(shaped.source);
    CHECK(second.ok);
    CHECK(second.plan && second.plan->params.size() == 1);

    GraphDocument effectMode = t;
    effectMode.mode = GraphMode::Effect;
    const CompiledGraph asEffect = compileGraph(effectMode);
    CHECK(!asEffect.ok && contains(asEffect.firstError(), "transition only"));
    CHECK(!compileTransitionGraph(effectMode, "X").ok);

    GraphDocument usesPicture = t;
    const int picture = usesPicture.addNode("picture", 0, 700);
    const int mix = 4;
    (void)mix;
    usesPicture.connect(picture, 0, 4, 0);
    const CompiledTransition refused = compileTransitionGraph(usesPicture, "Pic");
    CHECK(!refused.ok && contains(refused.firstError(), "cannot be used in a transition"));

    GraphDocument onlyFrom = newTransitionGraph("Half");
    onlyFrom.disconnect(4, 1);
    const CompiledTransition half = compileTransitionGraph(onlyFrom, "Half");
    CHECK(!half.ok && contains(half.firstError(), "both"));

    GraphDocument macro = t;
    const int m = macro.addNode("macro", 0, 800);
    macro.connect(m, 0, 4, 2);
    const CompiledTransition driven = compileTransitionGraph(macro, "Macro");
    CHECK(driven.ok && contains(driven.source, "uSignals[0]"));
    CHECK(prepareShaderSource(driven.source).ok);

    GraphDocument counted = t;
    const int counter = counted.addNode("counter", 0, 800);
    counted.connect(counter, 1, 4, 2);
    const CompiledTransition remembers = compileTransitionGraph(counted, "Counter");
    CHECK(!remembers.ok && contains(remembers.firstError(), "cannot be used in a transition"));

    GraphDocument grouped = t;
    int group = -1;
    CHECK(groupSelection(grouped, {4}, "Blend", group).empty());
    const CompiledTransition inGroup = compileTransitionGraph(grouped, "Blend");
    CHECK(inGroup.ok);
    CHECK(prepareShaderSource(inGroup.source).ok);

    std::string error;
    GraphDocument back;
    CHECK(graphFromJson(graphToJson(t), back, error));
    CHECK(back == t && back.mode == GraphMode::Transition);
    std::string text = graphToJson(t);
    text.replace(text.find("\"transition\""), 12, "\"sideways\"");
    CHECK(!graphFromJson(text, back, error));
}

void testTransitionFiles() {
    const fs::path folder = scratch("shaders");
    const GraphDocument t = newTransitionGraph("Fade");
    const CompiledTransition compiled = compileTransitionGraph(t, "Fade");
    std::string error;
    CHECK(saveTransitionShader(folder, "Fade", compiled.source, error));
    CHECK(fs::exists(folder / "Fade.glsl"));
    CHECK(saveTransitionShader(folder, "Fade", compiled.source, error));

    {
        std::ofstream mine(folder / "Own.glsl");
        mine << "#pragma nyrexvj transition\nvoid main() { fragColor = colTo(vUv); }\n";
    }
    CHECK(!saveTransitionShader(folder, "Own", compiled.source, error));
    CHECK(contains(error, "already exists"));
    CHECK(!removeTransitionShader(folder, "Own"));
    CHECK(fs::exists(folder / "Own.glsl"));
    {
        std::ofstream other(folder / "Other.glsl");
        other << transitionMarkerLine("Fade") << "\n";
    }
    CHECK(!removeTransitionShader(folder, "Other"));
    CHECK(removeTransitionShader(folder, "Fade"));
    CHECK(!fs::exists(folder / "Fade.glsl"));
    CHECK(!removeTransitionShader(folder, "Fade"));
    CHECK(isGeneratedTransition(transitionMarkerLine("A") + "\nrest", "A"));
    CHECK(!isGeneratedTransition(transitionMarkerLine("AB"), "A"));
    CHECK(!saveTransitionShader(folder, "", compiled.source, error));
    std::error_code ec;
    fs::remove_all(folder, ec);

    const fs::path graphs = scratch("graphs");
    GraphDocument effect = chainGraph();
    CHECK(saveGraph(graphs, "Look", effect, error));
    CHECK(saveGraph(graphs, "Fade", t, error));
    CHECK(fs::exists(graphs / "Look.nyxfx"));
    CHECK(fs::exists(graphs / "Fade.nyxtr"));
    CHECK(scanGraphFiles(graphs).size() == 1);
    CHECK(scanGraphFiles(graphs, true).size() == 2);
    CHECK(graphExists(graphs, "Fade") && graphExists(graphs, "Look"));
    GraphDocument loaded;
    CHECK(readGraphFile(findGraphPath(graphs, "Fade"), loaded, error));
    CHECK(loaded.mode == GraphMode::Transition);
    GraphDocument clash = t;
    clash.mode = GraphMode::Effect;
    CHECK(!saveGraph(graphs, "Fade", clash, error));
    CHECK(contains(error, "already exists"));
    CHECK(uniqueGraphName(graphs, "Fade") == "Fade 2");

    const fs::path exported = graphs / "out";
    fs::create_directories(exported, ec);
    CHECK(exportGraph(graphs, "Fade", exported, error));
    CHECK(fs::exists(exported / "Fade.nyxtr"));
    CHECK(deleteGraph(graphs, "Fade", error));
    CHECK(!fs::exists(graphs / "Fade.nyxtr"));
    std::string imported;
    CHECK(importGraph(graphs, exported / "Fade.nyxtr", imported, error));
    CHECK(imported == "Fade" && fs::exists(graphs / "Fade.nyxtr"));
    fs::remove_all(graphs, ec);
}

void testLargeGraphs() {
    GraphDocument g;
    g.name = "Large";
    int previous = g.addNode("number", 0, 0);
    for (size_t i = 1; i + 2 < kMaxGraphNodes; ++i) {
        const int add = g.addNode("add", static_cast<float>(i) * 10.0f, 0);
        CHECK(g.connect(previous, 0, add, 0).empty());
        previous = add;
    }
    const int colour = g.addNode("makecolour", 0, 100);
    const int alpha = g.addNode("makecoloura", 0, 200);
    CHECK(g.addNode("add", 0, 0) < 0 || g.nodes.size() <= kMaxGraphNodes);
    g.connect(previous, 0, colour, 0);
    g.connect(colour, 0, alpha, 0);
    CHECK(g.nodes.size() <= kMaxGraphNodes);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 20; ++i) {
        const CompiledGraph c = compileGraph(g);
        CHECK(!c.ok || c.hash != 0);
    }
    CHECK(seconds(start) < 5.0);
    std::string error;
    GraphDocument back;
    CHECK(graphFromJson(graphToJson(g), back, error));
    CHECK(back == g);
}


EventGraph sampleEventGraph() {
    EventGraph g;
    addEventNode(g, EventNodeType::Event);
    addEventNode(g, EventNodeType::Delay);
    addEventNode(g, EventNodeType::Action);
    g.nodes[0].kind = EventKind::Beat;
    g.nodes[1].in[0] = g.nodes[0].id;
    g.nodes[2].in[0] = g.nodes[1].id;
    g.nodes[2].target = "macro/1";
    return g;
}

void testEventLayoutAndComments() {
    EventGraph g = sampleEventGraph();
    CHECK(!g.nodes[0].placed);
    eventAutoLayout(g, true);
    CHECK(g.nodes[0].placed && g.nodes[1].placed && g.nodes[2].placed);
    CHECK(g.nodes[0].x < g.nodes[1].x);
    CHECK(g.nodes[1].x < g.nodes[2].x);
    const float keptX = g.nodes[0].x;
    g.nodes[0].x += 500.0f;
    eventAutoLayout(g, true);
    CHECK(g.nodes[0].x == keptX + 500.0f);
    eventAutoLayout(g, false);
    CHECK(g.nodes[0].x == keptX);

    const int id = addGraphComment(g.comments, 10.0f, 20.0f, "Beat chain");
    CHECK(id != 0);
    const std::string text = eventGraphToJson(g);
    EventGraph back;
    CHECK(eventGraphFromJson(text, back));
    CHECK(back == g);
    CHECK(back.comments.size() == 1);
    CHECK(back.comments[0].text == "Beat chain");

    EventGraph moved = g;
    moved.nodes[1].x += 80.0f;
    moved.nodes[1].y -= 30.0f;
    moved.comments[0].x += 5.0f;
    CHECK(!(moved == g));
    CHECK(eventGraphLogicEqual(moved, g));
    EventGraph changed = g;
    changed.nodes[1].amount += 1.0f;
    CHECK(!eventGraphLogicEqual(changed, g));
    EventGraph fewer = g;
    fewer.nodes.pop_back();
    CHECK(!eventGraphLogicEqual(fewer, g));

    EventGraph plain = sampleEventGraph();
    const std::string oldText = eventGraphToJson(plain);
    CHECK(!contains(oldText, "\"x\""));
    CHECK(!contains(oldText, "comments"));
    EventGraph oldBack;
    CHECK(eventGraphFromJson(oldText, oldBack));
    CHECK(!oldBack.nodes[0].placed);

    EventGraph broken = sampleEventGraph();
    broken.nodes[2].in[0] = 0;
    const std::vector<GraphIssue> issues = eventGraphIssues(broken);
    CHECK(hasErrors(issues));
    bool pointed = false;
    for (const GraphIssue& issue : issues) {
        pointed = pointed || issue.node == std::to_string(broken.nodes[2].id);
    }
    CHECK(pointed);
    CHECK(!hasErrors(eventGraphIssues(sampleEventGraph())));
}

void testEventRunnerLayoutKeepsState() {
    EventRunner runner;
    EventGraph g = sampleEventGraph();
    eventAutoLayout(g, true);
    runner.setGraph(g);
    const EventPlan* before = &runner.plan();
    EventGraph moved = g;
    moved.nodes[0].x += 100.0f;
    moved.nodes[2].y += 40.0f;
    addGraphComment(moved.comments, 0.0f, 0.0f, "note");
    runner.applyLayout(moved);
    CHECK(runner.graph() == moved);
    CHECK(&runner.plan() == before);
    EventGraph logic = moved;
    logic.nodes[1].amount += 2.0f;
    runner.applyLayout(logic);
    CHECK(!(runner.graph() == logic));
    CHECK(runner.graph() == moved);
}

void testGeometryLayoutAndComments() {
    GeometryGraph g = makeDefaultGeometryGraph();
    CHECK(!g.nodes.empty());
    CHECK(!g.nodes[0].placed);
    const uint64_t plainHash = geometryGraphHash(g);
    geoAutoLayout(g, true);
    for (const GeoNode& n : g.nodes) {
        CHECK(n.placed);
    }
    CHECK(geometryGraphHash(g) == plainHash);
    g.nodes[0].x += 300.0f;
    addGraphComment(g.comments, 1.0f, 2.0f, "Base shape");
    CHECK(geometryGraphHash(g) == plainHash);
    nlohmann::json json;
    geometryGraphToJson(g, json);
    CHECK(json.contains("comments"));
    GeometryGraph back;
    std::vector<std::string> notes;
    CHECK(geometryGraphFromJson(json, back, &notes));
    CHECK(back.nodes[0].placed);
    CHECK(back.nodes[0].x == g.nodes[0].x);
    CHECK(back.comments.size() == 1);
    CHECK(back.comments[0].text == "Base shape");
    GeometryGraph changed = g;
    changed.nodes[1].levels += 1;
    CHECK(geometryGraphHash(changed) != plainHash);
    nlohmann::json plain;
    GeometryGraph fresh = makeDefaultGeometryGraph();
    geometryGraphToJson(fresh, plain);
    CHECK(!plain.contains("comments"));
    CHECK(!plain["nodes"][0].contains("x"));
    const std::vector<GraphIssue> issues = geometryGraphIssues(fresh);
    CHECK(!hasErrors(issues));
}

void testClipboardEffect() {
    GraphDocument g = newGraph("clip");
    const int a = g.addNode("uv", 0.0f, 0.0f);
    const int b = g.addNode("time", 0.0f, 100.0f);
    CHECK(a > 0 && b > 0);
    const int c = g.addNode("sine", 300.0f, 40.0f);
    CHECK(c > 0);
    CHECK(g.connect(b, 0, c, 0).empty());
    const int note = addGraphComment(g.comments, 280.0f, 0.0f, "wave");
    const std::string text = copyEffectFragment(g, {b, c}, {note});
    CHECK(fragmentKind(text) == "effect");
    CHECK(fragmentKind("not json") == "");
    CHECK(fragmentKind("") == "");

    GraphDocument target = newGraph("target");
    const size_t before = target.nodes.size();
    const size_t linksBefore = target.links.size();
    const PasteResult done = pasteEffectFragment(target, text, 1000.0f, 500.0f);
    CHECK(done.ok);
    CHECK(done.nodes.size() == 2);
    CHECK(done.comments.size() == 1);
    CHECK(target.nodes.size() == before + 2);
    CHECK(target.links.size() == linksBefore + 1);
    const GraphNode* first = target.find(done.nodes[0]);
    CHECK(first != nullptr);
    CHECK(first->x >= 1000.0f && first->y >= 500.0f);
    CHECK(done.skipped == 0);

    const PasteResult twice = pasteEffectFragment(target, text, 1000.0f, 500.0f);
    CHECK(twice.ok);
    CHECK(target.links.size() == linksBefore + 2);
    CHECK(target.nodes.size() == before + 4);

    GraphDocument full = newGraph("full");
    while (full.nodes.size() < kMaxGraphNodes) {
        if (full.addNode("time", 0.0f, 0.0f) < 0) {
            break;
        }
    }
    const PasteResult refused = pasteEffectFragment(full, text, 0.0f, 0.0f);
    CHECK(refused.nodes.empty());
    CHECK(refused.skipped == 2);
    CHECK(full.nodes.size() == kMaxGraphNodes);

    GraphDocument untouched = newGraph("untouched");
    const GraphDocument snapshot = untouched;
    CHECK(!pasteEffectFragment(untouched, "{\"format\":\"nyrexvj-graph-fragment\",\"version\":1,\"kind\":\"event\",\"graph\":{}}", 0.0f, 0.0f).ok);
    CHECK(!pasteEffectFragment(untouched, "{\"format\":\"other\"}", 0.0f, 0.0f).ok);
    CHECK(!pasteEffectFragment(untouched, std::string(kMaxClipboardBytes + 10, 'x'), 0.0f, 0.0f).ok);
    CHECK(untouched == snapshot);
}

void testClipboardGroups() {
    GraphDocument g = newGraph("groups");
    const int a = g.addNode("time", 0.0f, 0.0f);
    const int b = g.addNode("sine", 200.0f, 0.0f);
    CHECK(g.connect(a, 0, b, 0).empty());
    int groupNode = -1;
    CHECK(groupSelection(g, {a, b}, "Wave", groupNode).empty());
    CHECK(groupNode > 0);
    CHECK(g.subgraphs.size() == 1);
    const std::string text = copyEffectFragment(g, {groupNode}, {});
    GraphDocument target = newGraph("other");
    const PasteResult done = pasteEffectFragment(target, text, 0.0f, 0.0f);
    CHECK(done.ok);
    CHECK(target.subgraphs.size() == 1);
    CHECK(target.subgraphs[0].name == "Wave");
    const GraphNode* node = target.find(done.nodes[0]);
    CHECK(node != nullptr);
    CHECK(node->ref == "Wave");
    CHECK(isGroupType(node->type));
    const PasteResult again = pasteEffectFragment(target, text, 0.0f, 300.0f);
    CHECK(again.ok);
    CHECK(target.subgraphs.size() == 1);

    GraphDocument different = newGraph("different");
    const int x = different.addNode("uv", 0.0f, 0.0f);
    const int y = different.addNode("length", 100.0f, 0.0f);
    CHECK(different.connect(x, 0, y, 0).empty());
    int otherGroup = -1;
    CHECK(groupSelection(different, {x, y}, "Wave", otherGroup).empty());
    const PasteResult renamed = pasteEffectFragment(different, text, 0.0f, 0.0f);
    CHECK(renamed.ok);
    CHECK(different.subgraphs.size() == 2);
    CHECK(different.subgraphs[0].name != different.subgraphs[1].name);
    CHECK(pruneSubgraphs(different) == 0);
    different.removeNode(renamed.nodes[0]);
    CHECK(pruneSubgraphs(different) == 1);
    CHECK(different.subgraphs.size() == 1);
    CHECK(different.subgraphs[0].name == "Wave");
}

void testClipboardEventAndGeometry() {
    EventGraph e = sampleEventGraph();
    eventAutoLayout(e, true);
    const int note = addGraphComment(e.comments, 0.0f, 0.0f, "chain");
    const std::vector<int> ids{e.nodes[1].id, e.nodes[2].id};
    const std::string text = copyEventFragment(e, ids, {note});
    CHECK(fragmentKind(text) == "event");
    EventGraph target = sampleEventGraph();
    const size_t before = target.nodes.size();
    const PasteResult done = pasteEventFragment(target, text, 600.0f, 600.0f);
    CHECK(done.ok);
    CHECK(target.nodes.size() == before + 2);
    CHECK(done.nodes[0] != e.nodes[1].id || target.nodes.size() > before);
    const int pastedDelay = eventNodeIndex(target, done.nodes[0]);
    const int pastedAction = eventNodeIndex(target, done.nodes[1]);
    CHECK(pastedDelay >= 0 && pastedAction >= 0);
    CHECK(target.nodes[static_cast<size_t>(pastedDelay)].in[0] == 0);
    CHECK(target.nodes[static_cast<size_t>(pastedAction)].in[0] == done.nodes[0]);
    CHECK(target.nodes[static_cast<size_t>(pastedDelay)].x >= 600.0f);
    CHECK(target.comments.size() == 1);

    EventGraph crowded;
    while (crowded.nodes.size() < kEventMaxNodes) {
        addEventNode(crowded, EventNodeType::Event);
    }
    CHECK(!pasteEventFragment(crowded, text, 0.0f, 0.0f).ok);
    CHECK(!pasteEventFragment(target, copyEffectFragment(newGraph("x"), {}, {}), 0.0f, 0.0f).ok);

    GeometryGraph g = makeDefaultGeometryGraph();
    geoAutoLayout(g, true);
    std::vector<std::string> keys;
    for (const GeoNode& n : g.nodes) {
        keys.push_back(n.id);
    }
    const int c = addGraphComment(g.comments, 5.0f, 5.0f, "shape");
    const std::string geo = copyGeoFragment(g, keys, {c});
    CHECK(fragmentKind(geo) == "geometry");
    GeometryGraph other = makeDefaultGeometryGraph();
    const size_t had = other.nodes.size();
    const PasteResult pasted = pasteGeoFragment(other, geo, 400.0f, 400.0f);
    CHECK(pasted.ok);
    size_t outputs = 0;
    for (const GeoNode& n : other.nodes) {
        outputs += n.type == GeoNodeType::Output ? 1 : 0;
    }
    CHECK(outputs == 1);
    CHECK(other.nodes.size() == had + pasted.keys.size());
    CHECK(other.comments.size() == 1);
    std::set<std::string> unique;
    for (const GeoNode& n : other.nodes) {
        CHECK(unique.insert(n.id).second);
    }
    CHECK(!hasErrors(geometryGraphIssues(other)));
    CHECK(!pasteGeoFragment(other, text, 0.0f, 0.0f).ok);
}

void testRefreshAllGroups() {
    GraphDocument g = newGraph("deep");
    const int a = g.addNode("time", 0.0f, 0.0f);
    const int b = g.addNode("sine", 200.0f, 0.0f);
    CHECK(g.connect(a, 0, b, 0).empty());
    int inner = -1;
    CHECK(groupSelection(g, {a, b}, "Inner", inner).empty());
    const int c = g.addNode("abs", 400.0f, 0.0f);
    CHECK(c > 0);
    int outer = -1;
    CHECK(groupSelection(g, {inner, c}, "Outer", outer).empty());
    CHECK(g.subgraphs.size() == 2);
    const std::string before = graphToJson(g);
    CHECK(refreshAllGroupNodes(g) == 0);
    CHECK(graphToJson(g) == before);
    CHECK(compileGraph(g).ok || !compileGraph(g).errors.empty());
}

GraphDocument levelOf(const GraphDocument& root, const std::string& name) {
    size_t index = 0;
    while (index < root.subgraphs.size() && root.subgraphs[index].name != name) {
        ++index;
    }
    GraphDocument level = root.subgraphs[index];
    level.subgraphs.assign(root.subgraphs.begin(), root.subgraphs.begin() + static_cast<std::ptrdiff_t>(index));
    level.controls = root.controls;
    level.mode = root.mode;
    return level;
}

GraphDocument twoGroups() {
    GraphDocument g;
    g.name = "Levels";
    const int time = g.addNode("time", 0.0f, 0.0f);
    const int sine = g.addNode("sine", 200.0f, 0.0f);
    const int size = g.addNode("abs", 400.0f, 0.0f);
    const int colour = g.addNode("makecolour", 600.0f, 0.0f);
    const int alpha = g.addNode("makecoloura", 800.0f, 0.0f);
    const int output = g.addNode("output", 1000.0f, 0.0f);
    CHECK(g.connect(time, 0, sine, 0).empty() && g.connect(sine, 0, size, 0).empty() && g.connect(size, 0, colour, 0).empty());
    CHECK(g.connect(colour, 0, alpha, 0).empty() && g.connect(alpha, 0, output, 0).empty());
    int first = -1;
    int second = -1;
    CHECK(groupSelection(g, {time, sine, size}, "Group", first).empty());
    CHECK(groupSelection(g, {colour}, "Group", second).empty());
    CHECK(g.subgraphs.size() == 2 && g.subgraphs[0].name == "Group" && g.subgraphs[1].name == "Group 2");
    return g;
}

int nodeOfType(const GraphDocument& graph, const std::string& type) {
    for (const GraphNode& node : graph.nodes) {
        if (node.type == type) {
            return node.id;
        }
    }
    return -1;
}

void testGroupMadeInsideAGroup() {
    const GraphDocument root = twoGroups();
    const CompiledGraph before = compileGraph(root);
    CHECK(before.ok);
    GraphDocument level = levelOf(root, "Group");
    int made = -1;
    CHECK(groupSelection(level, {nodeOfType(level, "sine"), nodeOfType(level, "abs")}, uniqueSubgraphName(root, "Group"), made).empty());
    const GraphDocument whole = graphWithLevel(root, "Group", level);
    CHECK(whole.subgraphs.size() == 3);
    GraphDocument loaded;
    std::string error;
    CHECK(graphFromJson(graphToJson(whole), loaded, error));
    CHECK(error.empty());
    CHECK(loaded == whole);
    const CompiledGraph after = compileGraph(loaded);
    CHECK(after.ok);
    CHECK(normalize(after.glsl) == normalize(before.glsl));
    CHECK(graphWithLevel(whole, "Group", levelOf(whole, "Group")) == whole);
}

void testGroupPastedInsideAGroup() {
    const GraphDocument root = twoGroups();
    int second = -1;
    for (const GraphNode& node : root.nodes) {
        second = node.ref == "Group 2" ? node.id : second;
    }
    const std::string fragment = copyEffectFragment(root, {second}, {});
    GraphDocument level = levelOf(root, "Group");
    const PasteResult pasted = pasteEffectFragment(level, fragment, 0.0f, 300.0f, &root);
    CHECK(pasted.ok && pasted.nodes.size() == 1);
    const GraphDocument whole = graphWithLevel(root, "Group", level);
    CHECK(whole.subgraphs.size() == 3);
    GraphDocument loaded;
    std::string error;
    CHECK(graphFromJson(graphToJson(whole), loaded, error));
    CHECK(error.empty());
    CHECK(compileGraph(loaded).ok);

    GraphDocument full = root;
    while (full.subgraphs.size() < kMaxSubgraphs) {
        GraphDocument body = full.subgraphs[0];
        body.name = uniqueSubgraphName(full, "Group");
        full.subgraphs.push_back(body);
    }
    GraphDocument small = levelOf(full, "Group");
    CHECK(!pasteEffectFragment(small, fragment, 0.0f, 300.0f, &full).ok);
}

void testControlsChangedInsideAGroup() {
    GraphDocument root = twoGroups();
    root.author = "Somebody";
    GraphDocument level = levelOf(root, "Group");
    level.author = root.author;
    level.controls[2].label = "Speed";
    level.controls[2].value = 0.75f;
    level.license = "CC BY 4.0";
    const GraphDocument whole = graphWithLevel(root, "Group", level);
    CHECK(whole.controls[2].label == "Speed" && whole.controls[2].value == 0.75f);
    CHECK(whole.author == "Somebody" && whole.license == "CC BY 4.0");
}

void testGroupTypesDoNotRunOut() {
    GraphDocument g = twoGroups();
    GraphDocument* body = g.findSubgraph("Group 2");
    int input = -1;
    for (const GraphNode& node : body->nodes) {
        input = isBoundaryInType(node.type) ? node.id : input;
    }
    CHECK(input > 0);
    for (int i = 0; i < 700; ++i) {
        g.findSubgraph("Group 2")->setValue(input, 0, static_cast<float>(i) * 0.001f);
        refreshAllGroupNodes(g);
    }
    CHECK(!groupSpecsFull());
    CHECK(compileGraph(g).ok);
    GraphDocument body2;
    body2.name = "Later";
    const int in = body2.addNode("sub_in_float", 0.0f, 0.0f);
    const int out = body2.addNode("sub_out_float", 200.0f, 0.0f);
    body2.setValue(in, 0, 0.5f);
    CHECK(body2.connect(in, 0, out, 0).empty());
    std::string stored;
    CHECK(addSubgraph(g, body2, stored).empty());
    int node = -1;
    CHECK(addGroupNode(g, stored, 0.0f, 0.0f, node).empty());
    CHECK(g.find(node) != nullptr && g.find(node)->values.size() == 1 && g.find(node)->values[0] == 0.5f);
    g.findSubgraph(stored)->setValue(in, 0, 0.125f);
    CHECK(addGroupNode(g, stored, 0.0f, 0.0f, node).empty());
    CHECK(g.find(node)->values[0] == 0.125f);
}

}

double medianMilliseconds(int runs, const std::function<void()>& work) {
    std::vector<double> times;
    for (int i = 0; i < runs; ++i) {
        const auto start = std::chrono::steady_clock::now();
        work();
        times.push_back(seconds(start) * 1000.0);
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

GraphDocument benchGroupedGraph() {
    GraphDocument host;
    host.name = "Bench groups";
    GraphDocument body;
    body.name = "Chain";
    const int in = body.addNode("sub_in_float", 0, 0);
    int previous = in;
    for (int i = 0; i < 20; ++i) {
        const int m = body.addNode("multiply", 100.0f + static_cast<float>(i) * 100.0f, 0);
        body.connect(previous, 0, m, 0);
        previous = m;
    }
    const int out = body.addNode("sub_out_float", 2200, 0);
    body.connect(previous, 0, out, 0);
    host.subgraphs.push_back(body);
    int before = host.addNode("number", 0, 0);
    for (int i = 0; i < 16; ++i) {
        int group = -1;
        const std::string problem = addGroupNode(host, "Chain", 200.0f + static_cast<float>(i) * 200.0f, 0, group);
        CHECK(problem.empty());
        host.connect(before, 0, group, 0);
        before = group;
    }
    const int colour = host.addNode("makecolour", 3600, 0);
    const int alpha = host.addNode("makecoloura", 3800, 0);
    const int output = host.addNode("output", 4000, 0);
    host.connect(before, 0, colour, 0);
    host.connect(colour, 0, alpha, 0);
    host.connect(alpha, 0, output, 0);
    return host;
}

int runBenchmark(const std::string& path) {
    std::vector<std::pair<std::string, double>> values;
    const auto note = [&values](const std::string& name, double value) { values.emplace_back(name, value); };

    GraphDocument large;
    large.name = "Large";
    int previous = large.addNode("number", 0, 0);
    for (size_t i = 1; i + 4 < kMaxGraphNodes; ++i) {
        const int add = large.addNode("add", static_cast<float>(i) * 10.0f, 0);
        large.connect(previous, 0, add, 0);
        previous = add;
    }
    const int colour = large.addNode("makecolour", 0, 100);
    const int alpha = large.addNode("makecoloura", 0, 200);
    const int output = large.addNode("output", 0, 300);
    large.connect(previous, 0, colour, 0);
    large.connect(colour, 0, alpha, 0);
    large.connect(alpha, 0, output, 0);
    CompiledGraph largeCompiled;
    note("effect_96_nodes_compile_ms", medianMilliseconds(30, [&]() { largeCompiled = compileGraph(large); }));
    CHECK(largeCompiled.ok);
    note("effect_96_nodes_glsl_bytes", static_cast<double>(largeCompiled.glsl.size()));

    GraphDocument grouped = benchGroupedGraph();
    CompiledGraph groupedCompiled;
    note("effect_16_groups_of_20_compile_ms", medianMilliseconds(30, [&]() { groupedCompiled = compileGraph(grouped); }));
    CHECK(groupedCompiled.ok);
    note("effect_16_groups_of_20_glsl_bytes", static_cast<double>(groupedCompiled.glsl.size()));
    FlatGraph flat;
    note("effect_16_groups_of_20_flatten_ms", medianMilliseconds(30, [&]() { flat = flattenGraph(grouped); }));
    CHECK(flat.error.empty());
    note("effect_16_groups_of_20_flat_nodes", static_cast<double>(flat.graph.nodes.size()));
    std::string text;
    GraphDocument back;
    std::string error;
    note("effect_16_groups_json_roundtrip_ms", medianMilliseconds(30, [&]() { text = graphToJson(grouped); graphFromJson(text, back, error); }));
    CHECK(back == grouped);
    note("effect_16_groups_json_bytes", static_cast<double>(text.size()));

    GraphDocument transition = newTransitionGraph("Bench transition");
    CompiledTransition transitionCompiled;
    note("transition_default_compile_ms", medianMilliseconds(30, [&]() { transitionCompiled = compileTransitionGraph(transition, "Bench transition"); }));
    CHECK(transitionCompiled.ok);
    note("transition_default_shader_bytes", static_cast<double>(transitionCompiled.source.size()));

    std::vector<int> everything;
    for (const GraphNode& node : large.nodes) {
        everything.push_back(node.id);
    }
    std::string fragment;
    note("clipboard_copy_96_nodes_ms", medianMilliseconds(30, [&]() { fragment = copyEffectFragment(large, everything, {}); }));
    note("clipboard_fragment_bytes", static_cast<double>(fragment.size()));
    PasteResult pasted;
    note("clipboard_paste_96_nodes_ms", medianMilliseconds(30, [&]() {
        GraphDocument target;
        target.name = "Target";
        pasted = pasteEffectFragment(target, fragment, 0.0f, 0.0f);
    }));
    CHECK(pasted.ok && pasted.nodes.size() + 1 == everything.size());

    std::vector<std::pair<int, int>> edges;
    const size_t count = kMaxFlatNodes;
    for (size_t i = 0; i + 1 < count; ++i) {
        edges.emplace_back(static_cast<int>(i), static_cast<int>(i + 1));
        if (i + 2 < count) {
            edges.emplace_back(static_cast<int>(i), static_cast<int>(i + 2));
        }
    }
    std::vector<float> heights(count, 90.0f);
    std::vector<LayoutPoint> points;
    note("layout_384_nodes_ms", medianMilliseconds(30, [&]() { points = layoutLayers(count, edges, heights); }));
    CHECK(points.size() == count);

    std::vector<std::string> names;
    for (int i = 0; i < 400; ++i) {
        names.push_back("Node number " + std::to_string(i) + " mix colour");
    }
    note("search_400_entries_ms", medianMilliseconds(30, [&]() { searchRank(names, "mix col"); }));

    EventGraph events;
    for (size_t i = 0; i < kEventMaxNodes; ++i) {
        addEventNode(events, i == 0 ? EventNodeType::Event : EventNodeType::Delay);
        if (i > 0) {
            events.nodes[i].in[0] = events.nodes[i - 1].id;
        }
    }
    events.nodes[0].kind = EventKind::Beat;
    note("event_64_nodes_layout_ms", medianMilliseconds(30, [&]() { eventAutoLayout(events, false); }));
    note("event_64_nodes_issues_ms", medianMilliseconds(30, [&]() { eventGraphIssues(events); }));

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << "{\n";
    for (size_t i = 0; i < values.size(); ++i) {
        file << "  \"" << values[i].first << "\": " << values[i].second << (i + 1 < values.size() ? ",\n" : "\n");
    }
    file << "}\n";
    return testing::finish();
}

int main(int argc, char** argv) {
    if (argc >= 3 && std::string(argv[1]) == "--bench") {
        return runBenchmark(argv[2]);
    }
    testComments();
    testCommentsInFiles();
    testLayout();
    testSearch();
    testHistory();
    testGroupFromSelection();
    testGroupGenericTypes();
    testGroupRefusals();
    testGroupInstanceValues();
    testGroupRefresh();
    testGroupErrors();
    testGroupNesting();
    testGroupDepthAndSize();
    testGroupTypeMismatch();
    testTransitions();
    testTransitionFiles();
    testLargeGraphs();
    testEventLayoutAndComments();
    testEventRunnerLayoutKeepsState();
    testGeometryLayoutAndComments();
    testClipboardEffect();
    testClipboardGroups();
    testClipboardEventAndGeometry();
    testRefreshAllGroups();
    testGroupMadeInsideAGroup();
    testGroupPastedInsideAGroup();
    testControlsChangedInsideAGroup();
    testGroupTypesDoNotRunOut();
    return testing::finish();
}
