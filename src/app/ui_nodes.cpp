#include "app/app.hpp"
#include "app/graph_canvas.hpp"
#include "app/flow_link.hpp"
#include "app/shortcut_keys.hpp"
#include "app/ui_common.hpp"

#include "core/color_lut.hpp"
#include "core/graph_clipboard.hpp"
#include "core/log.hpp"
#include "core/node_files.hpp"
#include "core/node_transition.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/transition_library.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace nvj {

namespace {

constexpr size_t kUndoDepth = 64;
constexpr double kSaveDelay = 0.35;
constexpr double kStatusSeconds = 5.0;

ImU32 withAlpha(ImU32 colour, float alpha) {
    ImVec4 value = ImGui::ColorConvertU32ToFloat4(colour);
    value.w *= alpha;
    return ImGui::ColorConvertFloat4ToU32(value);
}

ImU32 typeColour(PortType type) {
    switch (type) {
    case PortType::Float:
        return IM_COL32(190, 190, 190, 255);
    case PortType::Vec2:
        return IM_COL32(110, 200, 120, 255);
    case PortType::Vec3:
        return IM_COL32(255, 160, 60, 255);
    case PortType::Vec4:
        return IM_COL32(230, 100, 200, 255);
    }
    return IM_COL32(255, 255, 255, 255);
}

ImU32 nodeTint(int index) {
    static const unsigned char kTints[9][3] = {{0, 0, 0}, {196, 60, 60}, {210, 120, 40}, {200, 180, 50}, {70, 170, 80}, {40, 170, 185}, {60, 105, 210}, {130, 80, 200}, {200, 80, 160}};
    const int c = std::clamp(index, 0, 8);
    return IM_COL32(kTints[c][0], kTints[c][1], kTints[c][2], 255);
}

const char* const kNodeTintNames[9] = {"Category colour", "Red", "Orange", "Yellow", "Green", "Cyan", "Blue", "Violet", "Pink"};

ImU32 categoryColour(const char* category) {
    struct Entry {
        const char* name;
        ImU32 colour;
    };
    static const Entry kColours[] = {
        {"Input", IM_COL32(176, 64, 64, 255)},     {"Shape", IM_COL32(204, 112, 48, 255)},  {"Noise", IM_COL32(190, 140, 50, 255)},
        {"Colour", IM_COL32(178, 160, 40, 255)},   {"Vector", IM_COL32(110, 80, 170, 255)}, {"Maths", IM_COL32(60, 110, 180, 255)},
        {"Distort", IM_COL32(40, 150, 150, 255)},  {"Filter", IM_COL32(70, 150, 80, 255)},  {"Output", IM_COL32(150, 40, 60, 255)},
        {"Group", IM_COL32(60, 140, 100, 255)},    {"Transition", IM_COL32(180, 80, 150, 255)}, {"Logic", IM_COL32(150, 90, 200, 255)},
    };
    for (const Entry& entry : kColours) {
        if (std::strcmp(entry.name, category) == 0) {
            return entry.colour;
        }
    }
    unsigned int hash = 2166136261u;
    for (const char* p = category; *p; ++p) {
        hash = (hash ^ static_cast<unsigned char>(*p)) * 16777619u;
    }
    const ImColor colour = ImColor::HSV(static_cast<float>(hash % 360u) / 360.0f, 0.42f, 0.52f);
    return static_cast<ImU32>(colour);
}

std::vector<std::string> splitChoices(const char* choices) {
    std::vector<std::string> items;
    if (!choices) {
        return items;
    }
    std::string current;
    for (const char* p = choices; *p; ++p) {
        if (*p == ',') {
            items.push_back(current);
            current.clear();
        } else {
            current.push_back(*p);
        }
    }
    items.push_back(current);
    return items;
}

struct ValueMeta {
    const char* name = "";
    float minimum = 0.0f;
    float maximum = 1.0f;
    bool integer = false;
    const char* choices = nullptr;
};

ValueMeta valueMeta(const NodeSpec& spec, size_t index) {
    ValueMeta meta;
    if (index < spec.inputs.size()) {
        const PortSpec& port = spec.inputs[index];
        meta.name = port.name;
        meta.minimum = port.minimum;
        meta.maximum = port.maximum;
        return meta;
    }
    const ConstSpec& constant = spec.consts[index - spec.inputs.size()];
    meta.name = constant.name;
    meta.minimum = constant.minimum;
    meta.maximum = constant.maximum;
    meta.integer = constant.integer;
    meta.choices = constant.choices;
    return meta;
}

bool editableInput(const NodeSpec& spec, size_t port) {
    return spec.inputs[port].expression == nullptr;
}

struct View {
    ImVec2 origin{0.0f, 0.0f};
    ImVec2 pan{0.0f, 0.0f};
    float k = 1.0f;
    float zoom = 1.0f;

    ImVec2 position(const GraphNode& node) const {
        return ImVec2(origin.x + pan.x + node.x * k, origin.y + pan.y + node.y * k);
    }
    ImVec2 extent(const NodeSpec& spec) const {
        return ImVec2(kNodeWidth * k, nodeHeight(spec) * k);
    }
    float rowTop(const GraphNode& node, int row) const {
        return position(node).y + (kNodeTitleHeight + static_cast<float>(row) * kNodeRowHeight) * k;
    }
    float rowMid(const GraphNode& node, int row) const {
        return rowTop(node, row) + kNodeRowHeight * 0.5f * k;
    }
    ImVec2 inputPos(const GraphNode& node, int port) const {
        return ImVec2(position(node).x, rowMid(node, port));
    }
    ImVec2 outputPos(const GraphNode& node, const NodeSpec& spec, int port) const {
        const int row = static_cast<int>(spec.inputs.size() + spec.consts.size()) + port;
        return ImVec2(position(node).x + kNodeWidth * k, rowMid(node, row));
    }
    ImVec2 boxMin(const GraphNode& node, int row) const {
        return ImVec2(position(node).x + 12.0f * k, rowTop(node, row) + 2.0f * k);
    }
    ImVec2 boxMax(const GraphNode& node, int row) const {
        return ImVec2(position(node).x + (kNodeWidth - 8.0f) * k, rowTop(node, row) + (kNodeRowHeight - 2.0f) * k);
    }
};

struct PortHit {
    int node = -1;
    int index = -1;
    bool output = false;
};

struct ValueHit {
    int node = -1;
    int index = -1;
};

bool inside(const ImVec2& point, const ImVec2& a, const ImVec2& b) {
    return point.x >= a.x && point.x <= b.x && point.y >= a.y && point.y <= b.y;
}

float distance(const ImVec2& a, const ImVec2& b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}

void syncOrder(NodeEditorState& s) {
    s.order.erase(std::remove_if(s.order.begin(), s.order.end(), [&](int id) { return s.graph.find(id) == nullptr; }), s.order.end());
    for (const GraphNode& node : s.graph.nodes) {
        if (std::find(s.order.begin(), s.order.end(), node.id) == s.order.end()) {
            s.order.push_back(node.id);
        }
    }
}

void bringToFront(NodeEditorState& s, int id) {
    s.order.erase(std::remove(s.order.begin(), s.order.end(), id), s.order.end());
    s.order.push_back(id);
}

bool isPicked(const NodeEditorState& s, int id) {
    return std::find(s.picked.begin(), s.picked.end(), id) != s.picked.end();
}

void pickOnly(NodeEditorState& s, int id) {
    s.picked.clear();
    s.pickedComments.clear();
    if (id >= 0) {
        s.picked.push_back(id);
    }
    s.selected = id;
}

void pickToggle(NodeEditorState& s, int id) {
    const auto it = std::find(s.picked.begin(), s.picked.end(), id);
    if (it == s.picked.end()) {
        s.picked.push_back(id);
        s.selected = id;
    } else {
        s.picked.erase(it);
        s.selected = s.picked.empty() ? -1 : s.picked.back();
    }
}

void cleanPicks(NodeEditorState& s) {
    s.picked.erase(std::remove_if(s.picked.begin(), s.picked.end(), [&](int id) { return s.graph.find(id) == nullptr; }), s.picked.end());
    s.pickedComments.erase(std::remove_if(s.pickedComments.begin(), s.pickedComments.end(), [&](int id) { return findGraphComment(s.graph.comments, id) == nullptr; }), s.pickedComments.end());
    if (s.selected >= 0 && s.graph.find(s.selected) == nullptr) {
        s.selected = s.picked.empty() ? -1 : s.picked.back();
    }
}

bool scopeAllowed(const NodeSpec& spec, GraphMode mode) {
    return nodeScopeAllowed(spec, mode);
}

PortHit findPort(const NodeEditorState& s, const View& view, const ImVec2& mouse) {
    const float radius = 9.0f * view.k;
    for (auto it = s.order.rbegin(); it != s.order.rend(); ++it) {
        const GraphNode* node = s.graph.find(*it);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (!spec) {
            continue;
        }
        for (size_t i = 0; i < spec->inputs.size(); ++i) {
            if (distance(mouse, view.inputPos(*node, static_cast<int>(i))) <= radius) {
                return {node->id, static_cast<int>(i), false};
            }
        }
        for (size_t o = 0; o < spec->outputs.size(); ++o) {
            if (distance(mouse, view.outputPos(*node, *spec, static_cast<int>(o))) <= radius) {
                return {node->id, static_cast<int>(o), true};
            }
        }
    }
    return PortHit{};
}

int findNodeAt(const NodeEditorState& s, const View& view, const ImVec2& mouse) {
    for (auto it = s.order.rbegin(); it != s.order.rend(); ++it) {
        const GraphNode* node = s.graph.find(*it);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (!spec) {
            continue;
        }
        const ImVec2 a = view.position(*node);
        const ImVec2 size = view.extent(*spec);
        if (inside(mouse, a, ImVec2(a.x + size.x, a.y + size.y))) {
            return node->id;
        }
    }
    return -1;
}

ValueHit findValue(const NodeEditorState& s, const View& view, const ImVec2& mouse, int nodeId) {
    const GraphNode* node = s.graph.find(nodeId);
    const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
    if (!spec) {
        return ValueHit{};
    }
    for (size_t i = 0; i < spec->valueCount(); ++i) {
        if (i < spec->inputs.size() && (!editableInput(*spec, i) || s.graph.linkInto(node->id, static_cast<int>(i)))) {
            continue;
        }
        const int row = static_cast<int>(i);
        if (inside(mouse, view.boxMin(*node, row), view.boxMax(*node, row))) {
            return {node->id, static_cast<int>(i)};
        }
    }
    return ValueHit{};
}

void setStatus(NodeEditorState& s, const std::string& text) {
    s.status = text;
    s.statusUntil = ImGui::GetTime() + kStatusSeconds;
}

GraphDocument assembleRoot(const NodeEditorState& s) {
    if (s.stack.empty()) {
        return s.graph;
    }
    GraphDocument root = s.root;
    GraphDocument* body = root.findSubgraph(s.stack.back());
    if (body) {
        body->nodes = s.graph.nodes;
        body->links = s.graph.links;
        body->nextId = s.graph.nextId;
        body->comments = s.graph.comments;
        refreshAllGroupNodes(root);
    }
    return root;
}

void loadLevel(NodeEditorState& s, const GraphDocument& root) {
    if (s.stack.empty()) {
        s.graph = root;
    } else {
        const GraphDocument* body = root.findSubgraph(s.stack.back());
        if (!body) {
            s.stack.clear();
            s.graph = root;
        } else {
            size_t index = 0;
            for (size_t i = 0; i < root.subgraphs.size(); ++i) {
                if (root.subgraphs[i].name == body->name) {
                    index = i;
                }
            }
            s.graph = *body;
            s.graph.subgraphs.assign(root.subgraphs.begin(), root.subgraphs.begin() + static_cast<std::ptrdiff_t>(index));
            s.graph.controls = root.controls;
            s.graph.mode = root.mode;
            s.graph.linkLimit = kMaxFlatLinks;
        }
    }
    s.root = root;
    s.committed = s.graph;
    s.saved = s.graph;
    s.undo.clear();
    s.redo.clear();
    s.picked.clear();
    s.pickedComments.clear();
    s.selected = -1;
    s.dragNode = -1;
    s.linking = false;
    s.valueNode = -1;
    s.compiledValid = false;
    s.order.clear();
    s.pan = ImVec2(24.0f, 24.0f);
}

void drawLink(ImDrawList* list, const ImVec2& from, const ImVec2& to, ImU32 colour, float thickness, float k) {
    const float reach = std::max(40.0f * k, std::fabs(to.x - from.x) * 0.5f);
    list->AddBezierCubic(from, ImVec2(from.x + reach, from.y), ImVec2(to.x - reach, to.y), to, colour, thickness);
}

int linkNear(const NodeEditorState& s, const View& view, const ImVec2& point, float reach, int skipNode) {
    int best = -1;
    float bestDistance = reach;
    for (size_t i = 0; i < s.graph.links.size(); ++i) {
        const GraphLink& link = s.graph.links[i];
        if (link.fromNode == skipNode || link.toNode == skipNode) {
            continue;
        }
        const GraphNode* from = s.graph.find(link.fromNode);
        const GraphNode* to = s.graph.find(link.toNode);
        const NodeSpec* fromSpec = from ? findNodeSpec(from->type) : nullptr;
        if (!from || !to || !fromSpec || link.fromPort < 0 || static_cast<size_t>(link.fromPort) >= fromSpec->outputs.size()) {
            continue;
        }
        const ImVec2 a = view.outputPos(*from, *fromSpec, link.fromPort);
        const ImVec2 d = view.inputPos(*to, link.toPort);
        const float bend = std::max(40.0f * view.k, std::fabs(d.x - a.x) * 0.5f);
        const ImVec2 b(a.x + bend, a.y);
        const ImVec2 c(d.x - bend, d.y);
        for (int step = 0; step <= 32; ++step) {
            const float t = static_cast<float>(step) / 32.0f;
            const float u = 1.0f - t;
            const ImVec2 p(u * u * u * a.x + 3.0f * u * u * t * b.x + 3.0f * u * t * t * c.x + t * t * t * d.x, u * u * u * a.y + 3.0f * u * u * t * b.y + 3.0f * u * t * t * c.y + t * t * t * d.y);
            const float dist = std::hypot(p.x - point.x, p.y - point.y);
            if (dist < bestDistance) {
                bestDistance = dist;
                best = static_cast<int>(i);
            }
        }
    }
    return best;
}

bool nodeIsLoose(const NodeEditorState& s, int id) {
    for (const GraphLink& link : s.graph.links) {
        if (link.fromNode == id || link.toNode == id) {
            return false;
        }
    }
    return true;
}

bool insertOnLink(NodeEditorState& s, int node, int linkIndex) {
    if (linkIndex < 0 || static_cast<size_t>(linkIndex) >= s.graph.links.size()) {
        return false;
    }
    const GraphNode* inserted = s.graph.find(node);
    const NodeSpec* spec = inserted ? findNodeSpec(inserted->type) : nullptr;
    if (!spec || spec->inputs.empty() || spec->outputs.empty()) {
        return false;
    }
    const GraphLink old = s.graph.links[static_cast<size_t>(linkIndex)];
    s.graph.disconnect(old.toNode, old.toPort);
    int input = -1;
    for (size_t p = 0; p < spec->inputs.size(); ++p) {
        if (s.graph.connect(old.fromNode, old.fromPort, node, static_cast<int>(p)).empty()) {
            input = static_cast<int>(p);
            break;
        }
    }
    if (input >= 0 && s.graph.connect(node, 0, old.toNode, old.toPort).empty()) {
        return true;
    }
    if (input >= 0) {
        s.graph.disconnect(node, input);
    }
    s.graph.connect(old.fromNode, old.fromPort, old.toNode, old.toPort);
    return false;
}

std::string valueText(const ValueMeta& meta, float value) {
    char buffer[48];
    if (meta.choices) {
        const std::vector<std::string> items = splitChoices(meta.choices);
        const int index = std::clamp(static_cast<int>(std::lround(value)), 0, static_cast<int>(items.size()) - 1);
        return items[static_cast<size_t>(index)];
    }
    if (meta.integer) {
        std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(std::lround(value)));
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    }
    return buffer;
}

void drawValueBox(ImDrawList* list, const View& view, const GraphNode& node, const NodeSpec& spec, size_t index, float alpha, bool hot) {
    const ValueMeta meta = valueMeta(spec, index);
    const int row = static_cast<int>(index);
    const ImVec2 a = view.boxMin(node, row);
    const ImVec2 b = view.boxMax(node, row);
    const float value = index < node.values.size() ? node.values[index] : 0.0f;
    const float rounding = 3.0f * view.k;
    list->AddRectFilled(a, b, withAlpha(hot ? IM_COL32(52, 52, 60, 255) : IM_COL32(24, 24, 28, 255), alpha), rounding);
    if (!meta.choices && meta.maximum > meta.minimum) {
        const float t = std::clamp((value - meta.minimum) / (meta.maximum - meta.minimum), 0.0f, 1.0f);
        if (t > 0.0f) {
            list->AddRectFilled(a, ImVec2(a.x + (b.x - a.x) * t, b.y), withAlpha(ImGui::GetColorU32(ui::kAccentDim), alpha), rounding);
        }
    }
    ImFont* font = ImGui::GetFont();
    const float fontSize = ImGui::GetFontSize() * view.zoom;
    const float textY = a.y + ((b.y - a.y) - fontSize) * 0.5f;
    const ImU32 textColour = withAlpha(ui::kHighContrast ? IM_COL32(255, 255, 255, 255) : IM_COL32(225, 225, 225, 255), alpha);
    const std::string text = valueText(meta, value);
    const ImVec2 size = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text.c_str());
    list->PushClipRect(a, ImVec2(std::max(a.x, b.x - size.x - 8.0f * view.k), b.y), true);
    list->AddText(font, fontSize, ImVec2(a.x + 4.0f * view.k, textY), textColour, meta.name);
    list->PopClipRect();
    list->AddText(font, fontSize, ImVec2(b.x - size.x - 4.0f * view.k, textY), textColour, text.c_str());
}

void drawNode(ImDrawList* list, const View& view, const NodeEditorState& s, const GraphNode& node, const NodeSpec& spec, bool used, const std::string& error, const ImVec2& mouse, bool interactive) {
    const float k = view.k;
    const float alpha = used ? 1.0f : 0.5f;
    const ImVec2 a = view.position(node);
    const ImVec2 size = view.extent(spec);
    const ImVec2 b(a.x + size.x, a.y + size.y);
    const float rounding = 6.0f * k;
    ImFont* font = ImGui::GetFont();
    const float fontSize = ImGui::GetFontSize() * view.zoom;
    list->AddRectFilled(a, b, withAlpha(IM_COL32(32, 32, 36, 245), alpha), rounding);
    list->AddRectFilled(a, ImVec2(b.x, a.y + kNodeTitleHeight * k), withAlpha(node.color != 0 ? nodeTint(node.color) : categoryColour(spec.category), alpha), rounding, ImDrawFlags_RoundCornersTop);
    list->AddText(font, fontSize, ImVec2(a.x + 8.0f * k, a.y + (kNodeTitleHeight * k - fontSize) * 0.5f), withAlpha(IM_COL32(245, 245, 245, 255), alpha), node.label.empty() ? spec.title : node.label.c_str());
    if (node.bypass) {
        list->PushClipRect(a, b, true);
        for (float x = a.x - (b.y - a.y); x < b.x; x += 12.0f * k) {
            list->AddLine(ImVec2(x, b.y), ImVec2(x + (b.y - a.y), a.y), IM_COL32(255, 200, 60, 40), 2.0f * k);
        }
        list->PopClipRect();
        const char* tag = tr("bypass");
        const ImVec2 tagSize = font->CalcTextSizeA(fontSize * 0.85f, FLT_MAX, 0.0f, tag);
        list->AddText(font, fontSize * 0.85f, ImVec2(b.x - tagSize.x - 20.0f * k, a.y + (kNodeTitleHeight * k - fontSize * 0.85f) * 0.5f), IM_COL32(255, 210, 90, 255), tag);
    }
    {
        const int cost = nodeCost(spec, node);
        const ImU32 costColour = cost <= 2 ? IM_COL32(90, 200, 110, 255) : (cost <= 12 ? IM_COL32(230, 190, 60, 255) : IM_COL32(235, 80, 70, 255));
        const float dot = 3.5f * k;
        list->AddCircleFilled(ImVec2(b.x - (error.empty() ? 10.0f : 24.0f) * k, a.y + kNodeTitleHeight * k * 0.5f), dot, withAlpha(costColour, alpha));
    }
    if (s.monitorNode == node.id) {
        list->AddRect(ImVec2(a.x - 3.0f * k, a.y - 3.0f * k), ImVec2(b.x + 3.0f * k, b.y + 3.0f * k), IM_COL32(80, 200, 255, 220), rounding + 3.0f * k, 0, 1.5f);
    }
    const bool selected = isPicked(s, node.id);
    if (!error.empty()) {
        list->AddRect(a, b, IM_COL32(235, 70, 70, 255), rounding, 0, 2.0f);
        list->AddText(font, fontSize, ImVec2(b.x - fontSize - 6.0f * k, a.y + (kNodeTitleHeight * k - fontSize) * 0.5f), IM_COL32(255, 230, 230, 255), "!");
    } else if (selected) {
        list->AddRect(a, b, ImGui::GetColorU32(ui::kAccent), rounding, 0, 2.0f);
    } else {
        list->AddRect(a, b, withAlpha(ui::kHighContrast ? IM_COL32(190, 190, 200, 255) : IM_COL32(90, 90, 100, 255), alpha), rounding, 0, ui::kHighContrast ? 1.5f : 1.0f);
    }
    const float radius = 5.0f * k;
    const ImU32 portText = ui::kHighContrast ? IM_COL32(255, 255, 255, 255) : IM_COL32(205, 205, 205, 255);
    for (size_t i = 0; i < spec.inputs.size(); ++i) {
        const PortSpec& port = spec.inputs[i];
        const int row = static_cast<int>(i);
        const ImVec2 pin = view.inputPos(node, row);
        const bool linked = s.graph.linkInto(node.id, row) != nullptr;
        const bool closeBy = interactive && distance(mouse, pin) <= 9.0f * k;
        const ImU32 colour = port.generic ? typeColour(PortType::Float) : typeColour(port.type);
        if (linked) {
            list->AddCircleFilled(pin, closeBy ? radius + 1.5f * k : radius, colour);
        } else {
            list->AddCircleFilled(pin, radius, IM_COL32(20, 20, 24, 255));
            list->AddCircle(pin, closeBy ? radius + 1.5f * k : radius, colour, 0, 1.5f);
        }
        if (!linked && editableInput(spec, i)) {
            const bool hot = interactive && inside(mouse, view.boxMin(node, row), view.boxMax(node, row));
            drawValueBox(list, view, node, spec, i, alpha, hot);
        } else {
            list->AddText(font, fontSize, ImVec2(pin.x + 10.0f * k, pin.y - fontSize * 0.5f), withAlpha(portText, alpha), port.name);
        }
    }
    for (size_t c = 0; c < spec.consts.size(); ++c) {
        const size_t index = spec.inputs.size() + c;
        const ImVec2 box0 = view.boxMin(node, static_cast<int>(index));
        const ImVec2 box1 = view.boxMax(node, static_cast<int>(index));
        const bool hot = interactive && inside(mouse, box0, box1);
        drawValueBox(list, view, node, spec, index, alpha, hot);
    }
    for (size_t o = 0; o < spec.outputs.size(); ++o) {
        const PortSpec& port = spec.outputs[o];
        const ImVec2 pin = view.outputPos(node, spec, static_cast<int>(o));
        const bool closeBy = interactive && distance(mouse, pin) <= 9.0f * k;
        const ImU32 colour = port.generic ? typeColour(PortType::Float) : typeColour(port.type);
        list->AddCircleFilled(pin, closeBy ? radius + 1.5f * k : radius, colour);
        const ImVec2 text = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, port.name);
        list->AddText(font, fontSize, ImVec2(pin.x - 10.0f * k - text.x, pin.y - fontSize * 0.5f), withAlpha(portText, alpha), port.name);
    }
    if (!error.empty()) {
        const float wrap = kNodeWidth * k * 1.3f;
        list->AddText(font, fontSize * 0.9f, ImVec2(a.x, b.y + 3.0f * k), IM_COL32(255, 130, 130, 255), error.c_str(), nullptr, wrap);
    }
}

bool structureEqual(const GraphDocument& a, const GraphDocument& b) {
    if (a.controls != b.controls || a.nodes.size() != b.nodes.size() || a.links != b.links || a.mode != b.mode || a.subgraphs != b.subgraphs) {
        return false;
    }
    for (size_t i = 0; i < a.nodes.size(); ++i) {
        if (a.nodes[i].id != b.nodes[i].id || a.nodes[i].type != b.nodes[i].type || a.nodes[i].values != b.nodes[i].values || a.nodes[i].bypass != b.nodes[i].bypass || a.nodes[i].code != b.nodes[i].code) {
            return false;
        }
    }
    return true;
}

void recompile(NodeEditorState& s) {
    if (s.compiledValid && structureEqual(s.graph, s.compiledFor)) {
        return;
    }
    s.compiled = s.stack.empty() ? compileGraph(s.graph) : CompiledGraph();
    s.compiledFor = s.graph;
    s.compiledValid = true;
}

void loadDocument(NodeEditorState& s, const GraphDocument& graph, const std::string& stem) {
    s.hasGraph = true;
    s.stem = stem;
    s.graph = graph;
    s.graph.name = stem;
    s.committed = s.graph;
    s.saved = s.graph;
    s.undo.clear();
    s.redo.clear();
    s.compiledValid = false;
    s.order.clear();
    s.selected = -1;
    s.picked.clear();
    s.pickedComments.clear();
    s.stack.clear();
    s.root = GraphDocument();
    s.dragNode = -1;
    s.panning = false;
    s.linking = false;
    s.valueNode = -1;
    s.resizing = false;
    s.boxing = false;
    s.saveTimer = 0.0;
    s.pan = ImVec2(24.0f, 24.0f);
    std::snprintf(s.nameBuffer, sizeof(s.nameBuffer), "%s", stem.c_str());
    syncOrder(s);
    recompile(s);
}

bool writeCurrent(NodeEditorState& s) {
    if (!s.hasGraph) {
        return true;
    }
    GraphDocument copy = assembleRoot(s);
    copy.name = s.stem;
    if (s.stack.empty()) {
        pruneSubgraphs(copy);
    }
    std::string error;
    if (!saveGraph(graphsFolder(), s.stem, copy, error)) {
        setStatus(s, error);
        return false;
    }
    if (copy.mode == GraphMode::Transition) {
        const CompiledTransition made = compileTransitionGraph(copy, s.stem);
        if (!made.ok) {
            setStatus(s, made.firstError());
        } else if (!saveTransitionShader(pathFromUtf8(shaderDirectory()), s.stem, made.source, error)) {
            setStatus(s, error);
        } else {
            s.syncTransitions = true;
        }
    }
    if (copy.mode == GraphMode::Source) {
        const CompiledGraph made = compileGraph(copy);
        if (!made.ok) {
            setStatus(s, made.firstError());
        } else if (!saveSourceShader(pathFromUtf8(shaderDirectory()), s.stem, made.shaderFile, error)) {
            setStatus(s, error);
        } else {
            s.syncTransitions = true;
        }
    }
    s.saved = s.graph;
    s.syncName = copy.mode == GraphMode::Effect ? graphEffectName(s.stem) : std::string();
    s.saveTimer = 0.0;
    s.filesAt = -1.0e9;
    return true;
}

void commitChanges(NodeEditorState& s) {
    if (s.graph == s.committed) {
        return;
    }
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsAnyItemActive()) {
        return;
    }
    s.undo.push_back(s.committed);
    if (s.undo.size() > kUndoDepth) {
        s.undo.erase(s.undo.begin());
    }
    s.redo.clear();
    s.committed = s.graph;
}

void afterHistoryJump(NodeEditorState& s) {
    s.graph.name = s.stem;
    s.committed = s.graph;
    s.linking = false;
    s.dragNode = -1;
    s.valueNode = -1;
    cleanPicks(s);
    syncOrder(s);
}

void undoStep(NodeEditorState& s) {
    commitChanges(s);
    if (s.undo.empty()) {
        return;
    }
    s.redo.push_back(s.graph);
    s.graph = s.undo.back();
    s.undo.pop_back();
    afterHistoryJump(s);
}

void redoStep(NodeEditorState& s) {
    if (s.redo.empty()) {
        return;
    }
    s.undo.push_back(s.graph);
    s.graph = s.redo.back();
    s.redo.pop_back();
    afterHistoryJump(s);
}

void refreshFiles(NodeEditorState& s) {
    const double now = ImGui::GetTime();
    if (now - s.filesAt < 1.0) {
        return;
    }
    s.filesAt = now;
    s.files.clear();
    s.fileKinds.clear();
    for (const GraphFileInfo& file : scanGraphFiles(graphsFolder(), true)) {
        s.files.push_back(file.stem);
        s.fileKinds.push_back(static_cast<char>(file.mode));
    }
}

bool openStem(NodeEditorState& s, const std::string& stem) {
    GraphDocument graph;
    std::string error;
    const std::filesystem::path file = findGraphPath(graphsFolder(), stem);
    if (file.empty() || !readGraphFile(file, graph, error)) {
        setStatus(s, error.empty() ? std::string(tr("The effect file was not found")) : error);
        return false;
    }
    if (!writeCurrent(s)) {
        return false;
    }
    loadDocument(s, graph, stem);
    return true;
}

bool createGraph(NodeEditorState& s, const std::string& wanted, const GraphDocument* source, GraphMode kind = GraphMode::Effect) {
    if (!writeCurrent(s)) {
        return false;
    }
    const std::string stem = uniqueGraphName(graphsFolder(), wanted);
    GraphDocument graph = source ? *source : (kind == GraphMode::Transition ? newTransitionGraph(stem) : kind == GraphMode::Source ? newSourceGraph(stem) : kind == GraphMode::Mixer ? newMixerGraph(stem) : newGraph(stem));
    if (!source) {
        arrangeGraph(graph);
    }
    graph.name = stem;
    std::string error;
    if (!saveGraph(graphsFolder(), stem, graph, error)) {
        setStatus(s, error);
        return false;
    }
    loadDocument(s, graph, stem);
    s.syncName = graph.mode != GraphMode::Effect ? std::string() : graphEffectName(stem);
    s.filesAt = -1.0e9;
    if (graph.mode == GraphMode::Transition || graph.mode == GraphMode::Source) {
        writeCurrent(s);
    }
    return true;
}

bool renameCurrent(NodeEditorState& s, const std::string& wanted) {
    const std::string clean = sanitizeGraphName(wanted);
    if (clean.empty() || clean == s.stem) {
        std::snprintf(s.nameBuffer, sizeof(s.nameBuffer), "%s", s.stem.c_str());
        return false;
    }
    const std::string target = uniqueGraphName(graphsFolder(), clean);
    const std::string previous = s.stem;
    GraphDocument copy = assembleRoot(s);
    copy.name = target;
    std::string error;
    if (!saveGraph(graphsFolder(), target, copy, error)) {
        setStatus(s, error);
        return false;
    }
    deleteGraph(graphsFolder(), previous, error);
    if (copy.mode == GraphMode::Transition) {
        removeTransitionShader(pathFromUtf8(shaderDirectory()), previous);
        s.syncTransitions = true;
    }
    if (copy.mode == GraphMode::Source) {
        removeSourceShader(pathFromUtf8(shaderDirectory()), previous);
        s.syncTransitions = true;
    }
    s.stem = target;
    s.graph.name = target;
    s.committed.name = target;
    s.saved = s.graph;
    for (GraphDocument& entry : s.undo) {
        entry.name = target;
    }
    for (GraphDocument& entry : s.redo) {
        entry.name = target;
    }
    std::snprintf(s.nameBuffer, sizeof(s.nameBuffer), "%s", target.c_str());
    s.syncName = copy.mode != GraphMode::Effect ? std::string() : graphEffectName(target);
    s.filesAt = -1.0e9;
    if (copy.mode == GraphMode::Transition || copy.mode == GraphMode::Source) {
        writeCurrent(s);
    }
    return true;
}

void addNodeAt(NodeEditorState& s, const std::string& type) {
    int id = -1;
    if (isGroupType(type)) {
        for (const GraphDocument& body : s.graph.subgraphs) {
            if (groupTypeFor(body) == type) {
                int made = -1;
                if (addGroupNode(s.graph, body.name, s.menuCanvas.x, s.menuCanvas.y, made).empty()) {
                    id = made;
                }
                break;
            }
        }
    } else {
        id = s.graph.addNode(type, s.menuCanvas.x, s.menuCanvas.y);
    }
    if (id < 0) {
        const NodeSpec* spec = findNodeSpec(type);
        if (spec && spec->isOutput) {
            setStatus(s, tr("There is only one Output node"));
        } else {
            setStatus(s, tr("The graph has too many nodes"));
        }
        return;
    }
    pickOnly(s, id);
    syncOrder(s);
    bringToFront(s, id);
    const NodeSpec* spec = findNodeSpec(type);
    if (s.menuInsertLink >= 0) {
        const int link = s.menuInsertLink;
        s.menuInsertLink = -1;
        if (insertOnLink(s, id, link)) {
            setStatus(s, tr("Inserted into the wire"));
        } else {
            setStatus(s, tr("This node does not fit into that wire"));
        }
        return;
    }
    if (!spec || s.menuLinkNode < 0) {
        return;
    }
    if (s.menuLinkFromOutput) {
        for (size_t p = 0; p < spec->inputs.size(); ++p) {
            if (s.graph.connect(s.menuLinkNode, s.menuLinkPort, id, static_cast<int>(p)).empty()) {
                break;
            }
        }
    } else if (!spec->outputs.empty()) {
        s.graph.connect(id, 0, s.menuLinkNode, s.menuLinkPort);
    }
}

void removeSelected(NodeEditorState& s) {
    bool removed = false;
    const std::vector<int> ids = s.picked.empty() && s.selected >= 0 ? std::vector<int>{s.selected} : s.picked;
    for (int id : ids) {
        const GraphNode* node = s.graph.find(id);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (!spec) {
            continue;
        }
        if (spec->isOutput) {
            setStatus(s, tr("The Output node cannot be deleted"));
            continue;
        }
        s.graph.removeNode(id);
        removed = true;
    }
    for (int id : s.pickedComments) {
        removed = removeGraphComment(s.graph.comments, id) || removed;
    }
    s.picked.clear();
    s.pickedComments.clear();
    s.selected = -1;
    if (removed && s.stack.empty()) {
        pruneSubgraphs(s.graph);
    }
    syncOrder(s);
}

float nodeExtent(const GraphNode& node) {
    const NodeSpec* spec = findNodeSpec(node.type);
    return spec ? nodeHeight(*spec) : 60.0f;
}

void copyPicked(NodeEditorState& s, bool cut) {
    if (s.picked.empty() && s.pickedComments.empty()) {
        setStatus(s, tr("Select nodes first."));
        return;
    }
    ImGui::SetClipboardText(copyEffectFragment(s.graph, s.picked, s.pickedComments).c_str());
    s.pasteReady = true;
    if (cut) {
        removeSelected(s);
    }
}

void pastePicked(NodeEditorState& s, const std::string& text, float x, float y) {
    const PasteResult result = pasteEffectFragment(s.graph, text, x, y);
    if (!result.ok) {
        setStatus(s, trMessage(result.error));
        return;
    }
    s.picked = result.nodes;
    s.pickedComments = result.comments;
    s.selected = result.nodes.empty() ? -1 : result.nodes.back();
    syncOrder(s);
    for (int id : result.nodes) {
        bringToFront(s, id);
    }
    if (result.skipped > 0) {
        setStatus(s, tr("Some parts could not be pasted."));
    }
}

void duplicatePicked(NodeEditorState& s, float offset = 24.0f) {
    if (s.picked.empty() && s.pickedComments.empty() && s.selected >= 0) {
        s.picked.push_back(s.selected);
    }
    if (s.picked.empty() && s.pickedComments.empty()) {
        return;
    }
    const std::string text = copyEffectFragment(s.graph, s.picked, s.pickedComments);
    float minX = 1.0e9f;
    float minY = 1.0e9f;
    for (int id : s.picked) {
        const GraphNode* node = s.graph.find(id);
        if (node) {
            minX = std::min(minX, node->x);
            minY = std::min(minY, node->y);
        }
    }
    for (int id : s.pickedComments) {
        const GraphComment* comment = findGraphComment(s.graph.comments, id);
        if (comment) {
            minX = std::min(minX, comment->x);
            minY = std::min(minY, comment->y);
        }
    }
    pastePicked(s, text, minX + offset, minY + offset);
}

void groupPicked(NodeEditorState& s) {
    if (s.picked.empty()) {
        setStatus(s, tr("Select the nodes to group first"));
        return;
    }
    s.openGroupName = true;
    const std::string wanted = uniqueSubgraphName(s.graph, "Group");
    std::snprintf(s.groupName, sizeof(s.groupName), "%s", wanted.c_str());
}

void enterGroup(NodeEditorState& s, const std::string& name) {
    if (s.stack.size() >= static_cast<size_t>(kMaxGroupDepth)) {
        setStatus(s, tr("Groups can be nested only a few levels deep"));
        return;
    }
    GraphDocument root = assembleRoot(s);
    if (!root.findSubgraph(name)) {
        setStatus(s, tr("The group does not exist"));
        return;
    }
    s.stack.push_back(name);
    loadLevel(s, root);
}

void leaveGroup(NodeEditorState& s) {
    if (s.stack.empty()) {
        return;
    }
    GraphDocument root = assembleRoot(s);
    s.stack.pop_back();
    loadLevel(s, root);
    s.compiledValid = false;
}

void drawAddMenu(NodeEditorState& s) {
    if (!ImGui::BeginPopup("##addnode")) {
        return;
    }
    if (ImGui::IsWindowAppearing()) {
        s.search[0] = '\0';
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(ui::px(220.0f));
    const bool entered = ImGui::InputTextWithHint("##nodesearch", tr("Search nodes"), s.search, sizeof(s.search), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::Separator();
    bool hasOutput = false;
    for (const GraphNode& node : s.graph.nodes) {
        const NodeSpec* spec = findNodeSpec(node.type);
        hasOutput = hasOutput || (spec && spec->isOutput);
    }
    const bool inside = !s.stack.empty();
    const auto listed = [&](const NodeSpec& spec) {
        if (!scopeAllowed(spec, s.graph.mode)) {
            return false;
        }
        if (isBoundaryInType(spec.id) || isBoundaryOutType(spec.id)) {
            return inside;
        }
        if (spec.isOutput && inside) {
            return false;
        }
        return true;
    };
    std::string picked;
    if (s.search[0] != '\0') {
        std::vector<std::string> names;
        std::vector<const NodeSpec*> specs;
        for (const NodeSpec& spec : nodeCatalogue()) {
            if (listed(spec)) {
                names.push_back(std::string(spec.title) + " " + spec.category + " " + spec.id);
                specs.push_back(&spec);
            }
        }
        for (const GraphDocument& body : s.graph.subgraphs) {
            names.push_back(body.name + " group");
        }
        int shown = 0;
        for (const SearchHit& hit : searchRank(names, s.search, 40)) {
            if (hit.index < specs.size()) {
                const NodeSpec& spec = *specs[hit.index];
                const bool blocked = spec.isOutput && hasOutput;
                ImGui::BeginDisabled(blocked);
                if (ImGui::Selectable(spec.title) || (entered && shown == 0 && !blocked)) {
                    picked = spec.id;
                }
                if (nodeDescription(spec.id)[0] != '\0') {
                    ImGui::SetItemTooltip("%s", tr(nodeDescription(spec.id)));
                }
                ImGui::SameLine();
                ImGui::TextDisabled("%s", spec.category);
                ImGui::EndDisabled();
            } else {
                const GraphDocument& body = s.graph.subgraphs[hit.index - specs.size()];
                if (ImGui::Selectable(body.name.c_str()) || (entered && shown == 0)) {
                    picked = groupTypeFor(body);
                }
                ImGui::SameLine();
                ImGui::TextDisabled("%s", tr("Group"));
            }
            ++shown;
        }
        if (shown == 0) {
            ImGui::TextDisabled("%s", tr("Nothing found"));
        }
    } else {
        for (const std::string& category : nodeCategories()) {
            bool any = false;
            for (const NodeSpec& spec : nodeCatalogue()) {
                any = any || (category == spec.category && listed(spec));
            }
            if (!any || !ImGui::BeginMenu(category.c_str())) {
                continue;
            }
            for (const NodeSpec& spec : nodeCatalogue()) {
                if (category != spec.category || !listed(spec)) {
                    continue;
                }
                const bool blocked = spec.isOutput && hasOutput;
                if (ImGui::MenuItem(spec.title, nullptr, false, !blocked)) {
                    picked = spec.id;
                }
                if (nodeDescription(spec.id)[0] != '\0') {
                    ImGui::SetItemTooltip("%s", tr(nodeDescription(spec.id)));
                }
            }
            ImGui::EndMenu();
        }
        ImGui::BeginDisabled(s.graph.subgraphs.empty());
        if (ImGui::BeginMenu(tr("Your groups"))) {
            for (const GraphDocument& body : s.graph.subgraphs) {
                if (ImGui::MenuItem(body.name.c_str())) {
                    picked = groupTypeFor(body);
                }
            }
            ImGui::EndMenu();
        }
        ImGui::EndDisabled();
    }
    if (!picked.empty()) {
        addNodeAt(s, picked);
        ImGui::CloseCurrentPopup();
    }
    ImGui::Separator();
    ImGui::BeginDisabled(s.graph.comments.size() >= kMaxGraphComments);
    if (ImGui::MenuItem(tr("Add a comment"))) {
        const int id = addGraphComment(s.graph.comments, s.menuCanvas.x, s.menuCanvas.y, tr("Comment"));
        if (id != 0) {
            s.picked.clear();
            s.pickedComments = {id};
            s.selected = -1;
        }
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!s.pasteReady);
    if (ImGui::MenuItem(tr("Paste"), editorShortcutText(shortcuts::Action::NodePaste).c_str())) {
        const char* clip = ImGui::GetClipboardText();
        pastePicked(s, clip ? clip : "", s.menuCanvas.x, s.menuCanvas.y);
    }
    ImGui::EndDisabled();
    ImGui::EndPopup();
}

void alignPicked(NodeEditorState& s, int how) {
    std::vector<GraphNode*> nodes;
    for (int id : s.picked) {
        if (GraphNode* node = s.graph.find(id)) {
            nodes.push_back(node);
        }
    }
    if (nodes.size() < 2) {
        return;
    }
    if (how == 0 || how == 1) {
        float edge = how == 0 ? nodes[0]->x : nodes[0]->y;
        for (const GraphNode* node : nodes) {
            edge = std::min(edge, how == 0 ? node->x : node->y);
        }
        for (GraphNode* node : nodes) {
            (how == 0 ? node->x : node->y) = edge;
        }
        return;
    }
    const bool across = how == 2;
    std::sort(nodes.begin(), nodes.end(), [across](const GraphNode* a, const GraphNode* b) { return across ? a->x < b->x : a->y < b->y; });
    float cursor = across ? nodes.front()->x : nodes.front()->y;
    for (GraphNode* node : nodes) {
        if (across) {
            node->x = cursor;
            cursor += kNodeWidth + 40.0f;
        } else {
            node->y = cursor;
            cursor += nodeExtent(*node) + 24.0f;
        }
    }
}


std::vector<int> unusedNodes(const NodeEditorState& s) {
    std::vector<int> reached;
    std::vector<int> stack;
    for (const GraphNode& node : s.graph.nodes) {
        const NodeSpec* spec = findNodeSpec(node.type);
        if (spec && (spec->isOutput || isBoundaryOutType(node.type))) {
            stack.push_back(node.id);
        }
    }
    while (!stack.empty()) {
        const int id = stack.back();
        stack.pop_back();
        if (std::find(reached.begin(), reached.end(), id) != reached.end()) {
            continue;
        }
        reached.push_back(id);
        for (const GraphLink& link : s.graph.links) {
            if (link.toNode == id) {
                stack.push_back(link.fromNode);
            }
        }
    }
    std::vector<int> unused;
    for (const GraphNode& node : s.graph.nodes) {
        if (std::find(reached.begin(), reached.end(), node.id) == reached.end()) {
            unused.push_back(node.id);
        }
    }
    return unused;
}

bool pickedBounds(const NodeEditorState& s, bool everything, ImVec2& lo, ImVec2& hi) {
    lo = ImVec2(1.0e9f, 1.0e9f);
    hi = ImVec2(-1.0e9f, -1.0e9f);
    bool any = false;
    for (const GraphNode& node : s.graph.nodes) {
        if (!everything && !isPicked(s, node.id)) {
            continue;
        }
        lo.x = std::min(lo.x, node.x);
        lo.y = std::min(lo.y, node.y);
        hi.x = std::max(hi.x, node.x + kNodeWidth);
        hi.y = std::max(hi.y, node.y + nodeExtent(node));
        any = true;
    }
    return any;
}

void frameNodes(NodeEditorState& s, bool everything) {
    ImVec2 lo;
    ImVec2 hi;
    if (!pickedBounds(s, everything, lo, hi) && !pickedBounds(s, true, lo, hi)) {
        return;
    }
    const float baseScale = std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.5f);
    const float w = std::max(hi.x - lo.x, 40.0f) + 120.0f;
    const float h = std::max(hi.y - lo.y, 40.0f) + 120.0f;
    const float zoom = std::clamp(std::min(s.canvasSize.x / (w * baseScale), s.canvasSize.y / (h * baseScale)), kNodeZoomMin, kNodeZoomMax);
    s.zoom = zoom;
    const float k = baseScale * zoom;
    s.pan = ImVec2(s.canvasSize.x * 0.5f - (lo.x + hi.x) * 0.5f * k, s.canvasSize.y * 0.5f - (lo.y + hi.y) * 0.5f * k);
}

void commentAround(NodeEditorState& s) {
    ImVec2 lo;
    ImVec2 hi;
    if (!pickedBounds(s, false, lo, hi)) {
        const ImVec2 at((s.canvasSize.x * 0.5f - s.pan.x) / std::max(s.zoom, 0.01f), (s.canvasSize.y * 0.5f - s.pan.y) / std::max(s.zoom, 0.01f));
        const int id = addGraphComment(s.graph.comments, at.x, at.y, tr("Comment"));
        if (id != 0) {
            s.pickedComments = {id};
        }
        return;
    }
    const int id = addGraphComment(s.graph.comments, lo.x - 24.0f, lo.y - 48.0f, tr("Comment"));
    if (GraphComment* comment = findGraphComment(s.graph.comments, id)) {
        comment->w = hi.x - lo.x + 48.0f;
        comment->h = hi.y - lo.y + 72.0f;
        clampComment(*comment);
        s.pickedComments = {id};
        setStatus(s, tr("Comment added around the selection"));
    } else {
        setStatus(s, tr("The graph has too many comments"));
    }
}

void packPicked(NodeEditorState& s) {
    std::vector<GraphNode*> nodes;
    for (int id : s.picked) {
        GraphNode* node = s.graph.find(id);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (spec && !spec->outputs.empty() && (spec->outputs[0].type == PortType::Float || spec->outputs[0].generic)) {
            nodes.push_back(node);
        }
    }
    if (nodes.size() < 2 || nodes.size() > 3) {
        setStatus(s, tr("Pick two or three nodes that give a number"));
        return;
    }
    std::sort(nodes.begin(), nodes.end(), [](const GraphNode* a, const GraphNode* b) { return a->y < b->y; });
    float right = -1.0e9f;
    float top = 1.0e9f;
    std::vector<int> ids;
    for (const GraphNode* node : nodes) {
        right = std::max(right, node->x + kNodeWidth);
        top = std::min(top, node->y);
        ids.push_back(node->id);
    }
    const int made = s.graph.addNode(ids.size() == 2 ? "makevec2" : "makecolour", right + 60.0f, top);
    if (made < 0) {
        setStatus(s, tr("The graph has too many nodes"));
        return;
    }
    for (size_t i = 0; i < ids.size(); ++i) {
        s.graph.connect(ids[i], 0, made, static_cast<int>(i));
    }
    pickOnly(s, made);
    syncOrder(s);
    bringToFront(s, made);
}

void arrangePicked(NodeEditorState& s) {
    if (s.picked.size() < 2) {
        arrangeGraph(s.graph);
        return;
    }
    GraphDocument part;
    float minX = 1.0e9f;
    float minY = 1.0e9f;
    for (int id : s.picked) {
        if (const GraphNode* node = s.graph.find(id)) {
            part.nodes.push_back(*node);
            minX = std::min(minX, node->x);
            minY = std::min(minY, node->y);
        }
    }
    for (const GraphLink& link : s.graph.links) {
        if (isPicked(s, link.fromNode) && isPicked(s, link.toNode)) {
            part.links.push_back(link);
        }
    }
    arrangeGraph(part);
    for (const GraphNode& placed : part.nodes) {
        if (GraphNode* node = s.graph.find(placed.id)) {
            node->x = std::clamp(minX + placed.x, -kCanvasLimit, kCanvasLimit);
            node->y = std::clamp(minY + placed.y, -kCanvasLimit, kCanvasLimit);
        }
    }
}

void toggleBypass(NodeEditorState& s) {
    const std::vector<int> ids = s.picked.empty() && s.selected >= 0 ? std::vector<int>{s.selected} : s.picked;
    bool any = false;
    bool turnOn = false;
    for (int id : ids) {
        if (const GraphNode* node = s.graph.find(id)) {
            turnOn = turnOn || !node->bypass;
        }
    }
    for (int id : ids) {
        GraphNode* node = s.graph.find(id);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (spec && !spec->isOutput && !spec->inputs.empty() && !spec->outputs.empty()) {
            node->bypass = turnOn;
            any = true;
        }
    }
    if (any) {
        setStatus(s, turnOn ? tr("Passing the first input through") : tr("Bypass off"));
    } else {
        setStatus(s, tr("Only nodes with an input and an output can be bypassed"));
    }
}

void disconnectPicked(NodeEditorState& s) {
    const std::vector<int> ids = s.picked.empty() && s.selected >= 0 ? std::vector<int>{s.selected} : s.picked;
    const size_t before = s.graph.links.size();
    s.graph.links.erase(std::remove_if(s.graph.links.begin(), s.graph.links.end(), [&](const GraphLink& link) {
        return std::find(ids.begin(), ids.end(), link.fromNode) != ids.end() || std::find(ids.begin(), ids.end(), link.toNode) != ids.end();
    }), s.graph.links.end());
    setStatus(s, std::string(tr("Links removed: ")) + std::to_string(before - s.graph.links.size()));
}

void startRename(NodeEditorState& s, int id) {
    const GraphNode* node = s.graph.find(id);
    if (!node) {
        return;
    }
    s.renameNode = id;
    std::snprintf(s.renameText, sizeof(s.renameText), "%s", node->label.c_str());
    s.openRename = true;
}

void drawExtraPopups(NodeEditorState& s) {
    if (s.openRename) {
        ImGui::OpenPopup("##noderename");
        s.openRename = false;
    }
    if (ImGui::BeginPopup("##noderename")) {
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        const bool done = ImGui::InputTextWithHint("##renametext", tr("Name of the node"), s.renameText, sizeof(s.renameText), ImGuiInputTextFlags_EnterReturnsTrue);
        if (done || ImGui::Button(tr("Apply"))) {
            if (GraphNode* node = s.graph.find(s.renameNode)) {
                node->label = std::string(s.renameText).substr(0, kMaxGraphLabel);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Use the normal name"))) {
            if (GraphNode* node = s.graph.find(s.renameNode)) {
                node->label.clear();
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (s.openFind) {
        ImGui::OpenPopup("##nodefind");
        s.openFind = false;
        s.findText[0] = '\0';
    }
    if (ImGui::BeginPopup("##nodefind")) {
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(ui::px(260.0f));
        const bool entered = ImGui::InputTextWithHint("##findtext", tr("Find a node in this graph"), s.findText, sizeof(s.findText), ImGuiInputTextFlags_EnterReturnsTrue);
        std::string needle = s.findText;
        std::transform(needle.begin(), needle.end(), needle.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        int shown = 0;
        for (const GraphNode& node : s.graph.nodes) {
            const NodeSpec* spec = findNodeSpec(node.type);
            std::string name = node.label.empty() ? std::string(spec ? spec->title : node.type.c_str()) : node.label;
            std::string lower = name + " " + node.type;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (!needle.empty() && lower.find(needle) == std::string::npos) {
                continue;
            }
            ImGui::PushID(node.id);
            if (ImGui::Selectable(name.c_str()) || (entered && shown == 0)) {
                pickOnly(s, node.id);
                bringToFront(s, node.id);
                frameNodes(s, false);
                ImGui::CloseCurrentPopup();
            }
            ImGui::PopID();
            if (++shown >= 30) {
                break;
            }
        }
        if (shown == 0) {
            ImGui::TextDisabled("%s", tr("Nothing found"));
        }
        ImGui::EndPopup();
    }
}

void drawCostsWindow(NodeEditorState& s) {
    if (!s.costsOpen) {
        return;
    }
    ui::setNextWindowSize(ImVec2(360.0f, 360.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Cost of the nodes")) + "###nodeCosts";
    if (ui::beginTool(title.c_str(), &s.costsOpen)) {
        ImGui::TextWrapped("%s", tr("Each node costs about as much as the times it reads the picture. Green is cheap, yellow costs more, red is expensive. Click a row to show the node."));
        if (ImGui::BeginTable("##costs", 3, ImGuiTableFlags_Sortable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn(tr("Node"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(tr("Group"), ImGuiTableColumnFlags_WidthFixed, ui::px(80.0f));
            ImGui::TableSetupColumn(tr("Cost"), ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortDescending, ui::px(60.0f));
            ImGui::TableHeadersRow();
            struct Row {
                int id;
                std::string name;
                std::string group;
                int cost;
            };
            std::vector<Row> rows;
            for (const GraphNode& node : s.graph.nodes) {
                const NodeSpec* spec = findNodeSpec(node.type);
                if (!spec) {
                    continue;
                }
                rows.push_back(Row{node.id, node.label.empty() ? std::string(spec->title) : node.label, spec->category, nodeCost(*spec, node)});
            }
            int column = 2;
            bool ascending = false;
            if (const ImGuiTableSortSpecs* sort = ImGui::TableGetSortSpecs()) {
                if (sort->SpecsCount > 0) {
                    column = sort->Specs[0].ColumnIndex;
                    ascending = sort->Specs[0].SortDirection == ImGuiSortDirection_Ascending;
                }
            }
            std::stable_sort(rows.begin(), rows.end(), [&](const Row& a, const Row& b) {
                const bool less = column == 0 ? a.name < b.name : (column == 1 ? a.group < b.group : a.cost < b.cost);
                const bool more = column == 0 ? b.name < a.name : (column == 1 ? b.group < a.group : b.cost < a.cost);
                return ascending ? less : more;
            });
            int total = 0;
            for (const Row& row : rows) {
                total += row.cost;
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::PushID(row.id);
                if (ImGui::Selectable(row.name.c_str(), isPicked(s, row.id), ImGuiSelectableFlags_SpanAllColumns)) {
                    pickOnly(s, row.id);
                    frameNodes(s, false);
                }
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%s", row.group.c_str());
                ImGui::TableNextColumn();
                const ImVec4 colour = row.cost <= 2 ? ImVec4(0.35f, 0.8f, 0.45f, 1.0f) : (row.cost <= 12 ? ImVec4(0.9f, 0.75f, 0.25f, 1.0f) : ImVec4(0.92f, 0.32f, 0.28f, 1.0f));
                ImGui::TextColored(colour, "%d", row.cost);
            }
            ImGui::EndTable();
            ImGui::Text(tr("Together: %d"), total);
        }
    }
    ImGui::End();
}

void drawMinimap(NodeEditorState& s, const View& view, const ImVec2& cmin, const ImVec2& cmax) {
    if (!s.minimap || s.graph.nodes.empty()) {
        s.minimapDrag = false;
        return;
    }
    float lx = s.graph.nodes[0].x;
    float ly = s.graph.nodes[0].y;
    float hx = lx;
    float hy = ly;
    for (const GraphNode& node : s.graph.nodes) {
        lx = std::min(lx, node.x);
        ly = std::min(ly, node.y);
        hx = std::max(hx, node.x + kNodeWidth);
        hy = std::max(hy, node.y + nodeExtent(node));
    }
    const float viewLeft = -s.pan.x / view.k;
    const float viewTop = -s.pan.y / view.k;
    const float viewRight = viewLeft + (cmax.x - cmin.x) / view.k;
    const float viewBottom = viewTop + (cmax.y - cmin.y) / view.k;
    lx = std::min(lx, viewLeft) - 40.0f;
    ly = std::min(ly, viewTop) - 40.0f;
    hx = std::max(hx, viewRight) + 40.0f;
    hy = std::max(hy, viewBottom) + 40.0f;
    const float boxW = std::min(220.0f * view.k / std::max(view.zoom, 0.01f), (cmax.x - cmin.x) * 0.3f);
    const float boxH = boxW * 0.62f;
    if (boxW < 60.0f) {
        return;
    }
    const ImVec2 bmax(cmax.x - 10.0f, cmax.y - 10.0f);
    const ImVec2 bmin(bmax.x - boxW, bmax.y - boxH);
    const float scale = std::min(boxW / (hx - lx), boxH / (hy - ly));
    const ImVec2 base(bmin.x + (boxW - (hx - lx) * scale) * 0.5f, bmin.y + (boxH - (hy - ly) * scale) * 0.5f);
    const auto toMap = [&](float x, float y) { return ImVec2(base.x + (x - lx) * scale, base.y + (y - ly) * scale); };
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddRectFilled(bmin, bmax, IM_COL32(10, 10, 12, 220), 4.0f);
    list->AddRect(bmin, bmax, IM_COL32(255, 255, 255, 40), 4.0f);
    for (const GraphNode& node : s.graph.nodes) {
        const NodeSpec* spec = findNodeSpec(node.type);
        const ImU32 colour = spec ? categoryColour(spec->category) : IM_COL32(120, 120, 120, 255);
        list->AddRectFilled(toMap(node.x, node.y), toMap(node.x + kNodeWidth, node.y + nodeExtent(node)), withAlpha(colour, isPicked(s, node.id) ? 1.0f : 0.7f), 1.5f);
    }
    list->AddRect(toMap(viewLeft, viewTop), toMap(viewRight, viewBottom), IM_COL32(255, 200, 80, 220), 2.0f, 0, 1.5f);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const bool over = mouse.x >= bmin.x && mouse.x <= bmax.x && mouse.y >= bmin.y && mouse.y <= bmax.y;
    if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        s.minimapDrag = true;
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        s.minimapDrag = false;
    }
    if (s.minimapDrag) {
        const float gx = lx + (mouse.x - base.x) / scale;
        const float gy = ly + (mouse.y - base.y) / scale;
        s.pan.x = -(gx - (viewRight - viewLeft) * 0.5f) * view.k;
        s.pan.y = -(gy - (viewBottom - viewTop) * 0.5f) * view.k;
    }
}

bool overMinimap(const NodeEditorState& s, const ImVec2& cmax, float k, float zoom, float width) {
    if (!s.minimap || s.graph.nodes.empty()) {
        return false;
    }
    const float boxW = std::min(220.0f * k / std::max(zoom, 0.01f), width * 0.3f);
    if (boxW < 60.0f) {
        return false;
    }
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    return mouse.x >= cmax.x - 10.0f - boxW && mouse.x <= cmax.x - 10.0f && mouse.y >= cmax.y - 10.0f - boxW * 0.62f && mouse.y <= cmax.y - 10.0f;
}

void drawNodeMenu(NodeEditorState& s) {
    if (!ImGui::BeginPopup("##nodemenu")) {
        return;
    }
    const GraphNode* node = s.graph.find(s.menuNode);
    const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
    if (!spec) {
        ImGui::EndPopup();
        return;
    }
    ImGui::TextDisabled("%s", spec->title);
    ImGui::Separator();
    if (!node->ref.empty() && ImGui::MenuItem(tr("Open the group"))) {
        const std::string name = node->ref;
        ImGui::CloseCurrentPopup();
        enterGroup(s, name);
        ImGui::EndPopup();
        return;
    }
    if (ImGui::MenuItem(tr("Copy"), editorShortcutText(shortcuts::Action::NodeCopy).c_str(), false, !spec->isOutput)) {
        copyPicked(s, false);
    }
    if (ImGui::MenuItem(tr("Duplicate"), editorShortcutText(shortcuts::Action::NodeDuplicate).c_str(), false, !spec->isOutput)) {
        duplicatePicked(s);
    }
    if (ImGui::MenuItem(tr("Group the selection"), editorShortcutText(shortcuts::Action::NodeGroup).c_str(), false, !s.picked.empty())) {
        groupPicked(s);
    }
    if (ImGui::MenuItem(tr("Delete"), editorShortcutText(shortcuts::Action::NodeDelete).c_str(), false, !spec->isOutput)) {
        removeSelected(s);
    }
    if (ImGui::MenuItem(tr("Rename..."), editorShortcutText(shortcuts::Action::NodeRename).c_str())) {
        startRename(s, s.menuNode);
    }
    if (ImGui::MenuItem(tr("Bypass"), editorShortcutText(shortcuts::Action::NodeBypass).c_str(), node->bypass, !spec->isOutput && !spec->inputs.empty() && !spec->outputs.empty())) {
        toggleBypass(s);
    }
    ImGui::SetItemTooltip("%s", tr("Passes the first input straight to the output, so you can compare with and without this node"));
    if (ImGui::MenuItem(tr("Put a comment around the selection"), editorShortcutText(shortcuts::Action::NodeComment).c_str())) {
        commentAround(s);
    }
    if (ImGui::MenuItem(tr("Pack into a vector or colour"), editorShortcutText(shortcuts::Action::NodePack).c_str(), false, s.picked.size() == 2 || s.picked.size() == 3)) {
        packPicked(s);
    }
    if (ImGui::MenuItem(tr("Remove all links of the selection"), editorShortcutText(shortcuts::Action::NodeDisconnect).c_str())) {
        disconnectPicked(s);
    }
    if (s.picked.size() >= 2) {
        if (ImGui::MenuItem(tr("Arrange the selection"), editorShortcutText(shortcuts::Action::NodeArrange).c_str())) {
            arrangePicked(s);
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Align left"))) {
            alignPicked(s, 0);
        }
        if (ImGui::MenuItem(tr("Align top"))) {
            alignPicked(s, 1);
        }
        if (ImGui::MenuItem(tr("Spread out from left to right"))) {
            alignPicked(s, 2);
        }
        if (ImGui::MenuItem(tr("Spread out from top to bottom"))) {
            alignPicked(s, 3);
        }
        ImGui::Separator();
    }
    if (ImGui::BeginMenu(tr("Colour"))) {
        for (int c = 0; c < 9; ++c) {
            ImGui::PushID(c);
            ImGui::ColorButton("##tint", ImGui::ColorConvertU32ToFloat4(c == 0 ? categoryColour(spec->category) : nodeTint(c)), ImGuiColorEditFlags_NoTooltip, ImVec2(ImGui::GetFontSize(), ImGui::GetFontSize()));
            ImGui::SameLine();
            if (ImGui::MenuItem(tr(kNodeTintNames[c]), nullptr, node->color == c)) {
                for (const int id : s.picked.empty() ? std::vector<int>{s.menuNode} : s.picked) {
                    if (GraphNode* target = s.graph.find(id)) {
                        target->color = static_cast<std::uint8_t>(c);
                    }
                }
            }
            ImGui::PopID();
        }
        ImGui::EndMenu();
    }
    if (isGroupType(node->type) || node->type == "collection") {
        const GraphDocument* body = s.graph.findSubgraph(node->ref);
        bool fits = body != nullptr;
        int outs = 0;
        if (body != nullptr) {
            for (const GraphNode& member : body->nodes) {
                fits = fits && !isBoundaryInType(member.type);
                outs += member.type == "sub_out_vec4" ? 1 : 0;
                fits = fits && (!isBoundaryOutType(member.type) || member.type == "sub_out_vec4");
            }
        }
        fits = fits && outs == 1;
        if (isGroupType(node->type)) {
            if (ImGui::MenuItem(tr("Turn into a collection"), nullptr, false, fits)) {
                if (GraphNode* target = s.graph.find(s.menuNode)) {
                    target->type = "collection";
                    target->values.clear();
                    if (const NodeSpec* made = findNodeSpec("collection")) {
                        fillNodeValues(*made, target->values);
                    }
                }
            }
            ImGui::SetItemTooltip("%s", fits ? tr("Runs the group many times. Copy Number tells each copy which one it is.") : tr("Needs a group without inputs and with one colour output."));
        } else if (body != nullptr && ImGui::MenuItem(tr("Turn back into a group"))) {
            const std::string type = groupTypeFor(*body);
            if (!type.empty()) {
                s.graph.disconnect(s.menuNode, 0);
                if (GraphNode* target = s.graph.find(s.menuNode)) {
                    target->type = type;
                    target->values.clear();
                    if (const NodeSpec* made = findNodeSpec(type)) {
                        fillNodeValues(*made, target->values);
                    }
                }
            }
        }
    }
    if (!spec->isOutput && ImGui::MenuItem(tr("Show in the monitor"), nullptr, s.monitorNode == s.menuNode)) {
        s.monitorNode = s.monitorNode == s.menuNode ? -1 : s.menuNode;
        s.monitorOpen = true;
    }
    ImGui::SetItemTooltip("%s", tr("The monitor shows the picture as it is at this node, on the clip of the selected layer."));
    {
        bool anyFree = false;
        for (size_t i = 0; i < spec->inputs.size(); ++i) {
            anyFree = anyFree || (s.graph.linkInto(s.menuNode, static_cast<int>(i)) == nullptr && spec->inputs[i].type == PortType::Float && !spec->inputs[i].generic);
        }
        if (ImGui::BeginMenu(tr("Make an input a slider"), anyFree)) {
            for (size_t i = 0; i < spec->inputs.size(); ++i) {
                const PortSpec& port = spec->inputs[i];
                if (s.graph.linkInto(s.menuNode, static_cast<int>(i)) != nullptr || port.type != PortType::Float || port.generic) {
                    continue;
                }
                if (ImGui::MenuItem(tr(port.name))) {
                    std::array<bool, kGraphControls + 1> used{};
                    for (const GraphNode& other : s.graph.nodes) {
                        if (other.type == "control" && !other.values.empty()) {
                            const int number = static_cast<int>(std::lround(other.values[0]));
                            if (number >= 1 && number <= kGraphControls) {
                                used[static_cast<size_t>(number)] = true;
                            }
                        }
                    }
                    int number = 1;
                    while (number <= kGraphControls && used[static_cast<size_t>(number)]) {
                        ++number;
                    }
                    if (number > kGraphControls) {
                        setStatus(s, tr("All 16 sliders are in use"));
                    } else {
                        const GraphNode copy = *node;
                        const float current = i < copy.values.size() ? copy.values[i] : 0.5f;
                        const int made = s.graph.addNode("control", copy.x - 190.0f, copy.y + static_cast<float>(i) * 24.0f);
                        if (made > 0) {
                            s.graph.setValue(made, 0, static_cast<float>(number));
                            s.graph.connect(made, 0, copy.id, static_cast<int>(i));
                            GraphControl& control = s.graph.controls[static_cast<size_t>(number - 1)];
                            control.label = std::string(port.name).substr(0, 24);
                            control.value = std::clamp(current, 0.0f, 1.0f);
                        }
                    }
                }
            }
            ImGui::EndMenu();
        }
        ImGui::SetItemTooltip("%s", tr("Adds a Control node for this input, so it shows as a slider in the effect rack and can be moved by MIDI, OSC and the timeline."));
    }
    if (ImGui::MenuItem(tr("Disconnect inputs"))) {
        for (size_t i = 0; i < spec->inputs.size(); ++i) {
            s.graph.disconnect(s.menuNode, static_cast<int>(i));
        }
    }
    if (ImGui::MenuItem(tr("Disconnect outputs"))) {
        const int id = s.menuNode;
        s.graph.links.erase(std::remove_if(s.graph.links.begin(), s.graph.links.end(), [id](const GraphLink& l) { return l.fromNode == id; }), s.graph.links.end());
    }
    ImGui::EndPopup();
}

void drawCommentPopups(NodeEditorState& s) {
    if (ImGui::BeginPopup("##commentmenu")) {
        if (ImGui::MenuItem(tr("Edit the text"))) {
            const GraphComment* c = findGraphComment(s.graph.comments, s.menuComment);
            if (c) {
                s.editComment = c->id;
                std::snprintf(s.commentText, sizeof(s.commentText), "%s", c->text.c_str());
                s.openCommentEdit = true;
            }
        }
        for (int colour = 0; colour < kCommentColours; ++colour) {
            ImGui::PushID(colour);
            const ImVec4 swatch = ImGui::ColorConvertU32ToFloat4(commentColour(colour, 1.0f));
            if (ImGui::ColorButton("##colour", swatch, ImGuiColorEditFlags_NoTooltip, ImVec2(20.0f, 20.0f))) {
                GraphComment* c = findGraphComment(s.graph.comments, s.menuComment);
                if (c) {
                    c->colour = colour;
                }
                ImGui::CloseCurrentPopup();
            }
            ImGui::PopID();
            if (colour + 1 < kCommentColours) {
                ImGui::SameLine();
            }
        }
        if (ImGui::MenuItem(tr("Delete"), editorShortcutText(shortcuts::Action::NodeDelete).c_str())) {
            removeGraphComment(s.graph.comments, s.menuComment);
            s.pickedComments.clear();
        }
        ImGui::EndPopup();
    }
    if (s.openCommentEdit) {
        ImGui::OpenPopup("##commentedit");
        s.openCommentEdit = false;
    }
    if (ImGui::BeginPopup("##commentedit")) {
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(ui::px(260.0f));
        const bool enter = ImGui::InputText("##commenttext", s.commentText, sizeof(s.commentText), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (ImGui::Button(tr("OK")) || enter) {
            GraphComment* c = findGraphComment(s.graph.comments, s.editComment);
            if (c) {
                c->text = cleanCommentText(s.commentText);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (s.openGroupName) {
        ImGui::OpenPopup("##groupname");
        s.openGroupName = false;
    }
    if (ImGui::BeginPopup("##groupname")) {
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::TextUnformatted(tr("Name of the group"));
        ImGui::SetNextItemWidth(ui::px(220.0f));
        const bool enter = ImGui::InputText("##groupnametext", s.groupName, sizeof(s.groupName), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (ImGui::Button(tr("Group")) || enter) {
            int groupNode = -1;
            const std::string error = groupSelection(s.graph, s.picked, s.groupName, groupNode);
            if (!error.empty()) {
                setStatus(s, trMessage(error));
            } else {
                pickOnly(s, groupNode);
                syncOrder(s);
                bringToFront(s, groupNode);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void drawValuePopups(NodeEditorState& s) {
    if (ImGui::BeginPopup("##nodevalue")) {
        const GraphNode* node = s.graph.find(s.editNode);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (!spec || s.editIndex < 0 || static_cast<size_t>(s.editIndex) >= spec->valueCount()) {
            ImGui::EndPopup();
            return;
        }
        const ValueMeta meta = valueMeta(*spec, static_cast<size_t>(s.editIndex));
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(ui::px(140.0f));
        if (ImGui::InputFloat(meta.name, &s.editValue, 0.0f, 0.0f, "%.4f", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
            s.graph.setValue(s.editNode, static_cast<size_t>(s.editIndex), s.editValue);
            ImGui::CloseCurrentPopup();
        }
        ImGui::TextDisabled("%.2f ... %.2f", meta.minimum, meta.maximum);
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##nodechoice")) {
        const GraphNode* node = s.graph.find(s.choiceNode);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (!spec || s.choiceIndex < 0 || static_cast<size_t>(s.choiceIndex) >= spec->valueCount()) {
            ImGui::EndPopup();
            return;
        }
        const ValueMeta meta = valueMeta(*spec, static_cast<size_t>(s.choiceIndex));
        const std::vector<std::string> items = splitChoices(meta.choices);
        const int current = static_cast<int>(std::lround(s.graph.value(s.choiceNode, static_cast<size_t>(s.choiceIndex))));
        for (size_t i = 0; i < items.size(); ++i) {
            if (ImGui::Selectable(items[i].c_str(), static_cast<int>(i) == current)) {
                s.graph.setValue(s.choiceNode, static_cast<size_t>(s.choiceIndex), static_cast<float>(i));
            }
        }
        ImGui::EndPopup();
    }
}

void finishLink(NodeEditorState& s, const View& view, const ImVec2& mouse) {
    const PortHit target = findPort(s, view, mouse);
    const bool toPort = target.node >= 0 && target.output != s.linkFromOutput;
    bool connected = false;
    if (toPort) {
        const int fromNode = s.linkFromOutput ? s.linkNode : target.node;
        const int fromPort = s.linkFromOutput ? s.linkPort : target.index;
        const int toNode = s.linkFromOutput ? target.node : s.linkNode;
        const int toIndex = s.linkFromOutput ? target.index : s.linkPort;
        const std::string error = s.graph.connect(fromNode, fromPort, toNode, toIndex);
        if (error.empty()) {
            connected = true;
        } else {
            setStatus(s, error);
        }
    }
    if (!connected && s.linkRestore && (!s.linkMoved || toPort)) {
        s.graph.connect(s.linkOld.fromNode, s.linkOld.fromPort, s.linkOld.toNode, s.linkOld.toPort);
    }
    if (!connected && !toPort && s.linkMoved && target.node < 0 && findNodeAt(s, view, mouse) < 0 && !s.linkRestore) {
        s.menuLinkNode = s.linkNode;
        s.menuLinkPort = s.linkPort;
        s.menuLinkFromOutput = s.linkFromOutput;
        s.menuCanvas = ImVec2((mouse.x - view.origin.x - view.pan.x) / view.k, (mouse.y - view.origin.y - view.pan.y) / view.k);
        s.openAddMenu = true;
    }
    s.linking = false;
    s.linkRestore = false;
}

void applyZoom(NodeEditorState& s, const ImVec2& local, float target) {
    const float current = std::clamp(s.zoom, kNodeZoomMin, kNodeZoomMax);
    const float next = std::clamp(target, kNodeZoomMin, kNodeZoomMax);
    if (next == current) {
        return;
    }
    const float ratio = next / current;
    s.pan.x = local.x - (local.x - s.pan.x) * ratio;
    s.pan.y = local.y - (local.y - s.pan.y) * ratio;
    s.zoom = next;
}

void zoomCanvas(NodeEditorState& s, const View& view, const ImVec2& anchor, float target) {
    applyZoom(s, ImVec2(anchor.x - view.origin.x, anchor.y - view.origin.y), target);
}

void startPickedDrag(NodeEditorState& s, const ImVec2& mouse) {
    s.dragNode = 0;
    s.dragMouse = mouse;
    s.dragMoved = false;
    s.dragOrigins.clear();
    s.dragCommentOrigins.clear();
    std::vector<int> ids = s.picked;
    for (int id : s.pickedComments) {
        const GraphComment* comment = findGraphComment(s.graph.comments, id);
        if (!comment) {
            continue;
        }
        s.dragCommentOrigins.push_back({id, ImVec2(comment->x, comment->y)});
        for (const GraphNode& node : s.graph.nodes) {
            if (commentCoversRect(*comment, node.x, node.y, kNodeWidth, nodeExtent(node)) && std::find(ids.begin(), ids.end(), node.id) == ids.end()) {
                ids.push_back(node.id);
            }
        }
    }
    for (int id : ids) {
        const GraphNode* node = s.graph.find(id);
        if (node) {
            s.dragOrigins.push_back({id, ImVec2(node->x, node->y)});
        }
    }
}

void handleCanvasInput(NodeEditorState& s, const View& view, bool hovered, bool windowFocused) {
    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 mouse = io.MousePos;

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const PortHit port = findPort(s, view, mouse);
        if (port.node >= 0) {
            s.linking = true;
            s.linkMoved = false;
            s.linkStart = mouse;
            s.linkRestore = false;
            if (!port.output) {
                const GraphLink* existing = s.graph.linkInto(port.node, port.index);
                if (existing) {
                    s.linkOld = *existing;
                    s.linkRestore = true;
                    s.linkFromOutput = true;
                    s.linkNode = existing->fromNode;
                    s.linkPort = existing->fromPort;
                    s.graph.disconnect(port.node, port.index);
                } else {
                    s.linkFromOutput = false;
                    s.linkNode = port.node;
                    s.linkPort = port.index;
                }
            } else {
                s.linkFromOutput = true;
                s.linkNode = port.node;
                s.linkPort = port.index;
            }
        } else {
            const int nodeId = findNodeAt(s, view, mouse);
            const int handle = nodeId < 0 ? canvasCommentHandleAt(view.origin, view.pan, view.k, s.graph.comments, mouse) : 0;
            const int header = nodeId < 0 ? canvasCommentHeaderAt(view.origin, view.pan, view.k, s.graph.comments, mouse) : 0;
            const bool additive = io.KeyCtrl || io.KeyShift;
            if (handle != 0) {
                s.resizing = true;
                s.resizeMoved = false;
                s.resizeComment = handle;
                s.resizeMouse = mouse;
                const GraphComment* c = findGraphComment(s.graph.comments, handle);
                s.resizeOrigin = c ? ImVec2(c->w, c->h) : ImVec2(0.0f, 0.0f);
                s.picked.clear();
                s.pickedComments = {handle};
                s.selected = -1;
            } else if (header != 0) {
                if (additive) {
                    const auto at = std::find(s.pickedComments.begin(), s.pickedComments.end(), header);
                    if (at == s.pickedComments.end()) {
                        s.pickedComments.push_back(header);
                    } else {
                        s.pickedComments.erase(at);
                    }
                } else if (std::find(s.pickedComments.begin(), s.pickedComments.end(), header) == s.pickedComments.end()) {
                    s.picked.clear();
                    s.pickedComments = {header};
                    s.selected = -1;
                }
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    const GraphComment* c = findGraphComment(s.graph.comments, header);
                    s.editComment = header;
                    std::snprintf(s.commentText, sizeof(s.commentText), "%s", c ? c->text.c_str() : "");
                    s.openCommentEdit = true;
                    s.openCommentMenu = false;
                } else if (std::find(s.pickedComments.begin(), s.pickedComments.end(), header) != s.pickedComments.end()) {
                    startPickedDrag(s, mouse);
                }
            } else if (nodeId >= 0) {
                if (additive) {
                    pickToggle(s, nodeId);
                } else if (!isPicked(s, nodeId)) {
                    pickOnly(s, nodeId);
                } else {
                    s.selected = nodeId;
                }
                bringToFront(s, nodeId);
                const GraphNode* opened = s.graph.find(nodeId);
                if (!additive && opened && !opened->ref.empty() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    const std::string name = opened->ref;
                    enterGroup(s, name);
                    return;
                }
                if (!additive && opened && (opened->type == "image" || opened->type == "lut" || opened->type == "video_picture" || opened->type == "text_picture") && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    s.codeNode = nodeId;
                    s.codeBuffer = opened->code;
                    return;
                }
                if (!additive && opened && opened->type == "code" && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    s.codeNode = nodeId;
                    s.codeBuffer = opened->code.empty() ? std::string("vec4 seen = texture(uTex, uv);\nreturn mix(colour, seen, a);") : opened->code;
                    return;
                }
                const ValueHit value = additive ? ValueHit{} : findValue(s, view, mouse, nodeId);
                const GraphNode* node = s.graph.find(nodeId);
                const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
                if (value.node >= 0 && spec) {
                    const ValueMeta meta = valueMeta(*spec, static_cast<size_t>(value.index));
                    if (meta.choices) {
                        s.choiceNode = value.node;
                        s.choiceIndex = value.index;
                        s.openChoiceMenu = true;
                    } else if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || io.KeyCtrl) {
                        s.editNode = value.node;
                        s.editIndex = value.index;
                        s.editValue = s.graph.value(value.node, static_cast<size_t>(value.index));
                        s.openTypedValue = true;
                    } else {
                        const int row = value.index;
                        s.valueNode = value.node;
                        s.valueIndex = value.index;
                        s.valueAccum = s.graph.value(value.node, static_cast<size_t>(value.index));
                        s.valueMouse = mouse.x;
                        s.valueWidth = std::max(20.0f, view.boxMax(*node, row).x - view.boxMin(*node, row).x);
                    }
                } else if (node && isPicked(s, nodeId)) {
                    if (io.KeyAlt && !spec->isOutput) {
                        duplicatePicked(s, 0.0f);
                        setStatus(s, tr("Copied, drag to place the copy"));
                    }
                    startPickedDrag(s, mouse);
                }
            } else if (io.KeyShift) {
                s.boxing = true;
                s.boxStart = mouse;
            } else if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && linkNear(s, view, mouse, 8.0f, -1) >= 0) {
                s.menuInsertLink = linkNear(s, view, mouse, 8.0f, -1);
                s.menuLinkNode = -1;
                s.menuLinkPort = -1;
                s.menuCanvas = ImVec2((mouse.x - view.origin.x - view.pan.x) / view.k, (mouse.y - view.origin.y - view.pan.y) / view.k);
                s.openAddMenu = true;
                s.panning = false;
            } else {
                if (!io.KeyCtrl) {
                    s.picked.clear();
                    s.pickedComments.clear();
                    s.selected = -1;
                }
                s.panning = true;
                s.panGrab = ImVec2(mouse.x - s.pan.x, mouse.y - s.pan.y);
            }
        }
    }
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) {
        s.panning = true;
        s.panGrab = ImVec2(mouse.x - s.pan.x, mouse.y - s.pan.y);
    }
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        const int nodeId = findNodeAt(s, view, mouse);
        const int header = nodeId < 0 ? canvasCommentHeaderAt(view.origin, view.pan, view.k, s.graph.comments, mouse) : 0;
        if (nodeId >= 0) {
            if (!isPicked(s, nodeId)) {
                pickOnly(s, nodeId);
            }
            s.selected = nodeId;
            s.menuNode = nodeId;
            s.openNodeMenu = true;
        } else if (header != 0) {
            if (std::find(s.pickedComments.begin(), s.pickedComments.end(), header) == s.pickedComments.end()) {
                s.picked.clear();
                s.pickedComments = {header};
            }
            s.menuComment = header;
            s.openCommentMenu = true;
        } else {
            s.menuLinkNode = -1;
            s.menuLinkPort = -1;
            s.menuInsertLink = -1;
            s.menuCanvas = ImVec2((mouse.x - view.origin.x - view.pan.x) / view.k, (mouse.y - view.origin.y - view.pan.y) / view.k);
            s.openAddMenu = true;
        }
    }
    if (hovered && io.MouseWheel != 0.0f) {
        if (io.KeyCtrl) {
            zoomCanvas(s, view, mouse, view.zoom * std::pow(1.1f, io.MouseWheel));
        } else if (io.KeyShift) {
            s.pan.x += io.MouseWheel * 48.0f;
        } else {
            s.pan.y += io.MouseWheel * 48.0f;
        }
    }

    if (s.panning) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
            s.panning = false;
        } else {
            s.pan = ImVec2(mouse.x - s.panGrab.x, mouse.y - s.panGrab.y);
        }
    }
    if (s.dragNode >= 0) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            if (s.insertLink >= 0 && s.dragOrigins.size() == 1) {
                if (insertOnLink(s, s.dragOrigins.front().first, s.insertLink)) {
                    setStatus(s, tr("Inserted into the wire"));
                } else {
                    setStatus(s, tr("This node does not fit into that wire"));
                }
            }
            s.insertLink = -1;
            s.dragNode = -1;
            s.dragOrigins.clear();
            s.dragCommentOrigins.clear();
        } else {
            const float dx = (mouse.x - s.dragMouse.x) / view.k;
            const float dy = (mouse.y - s.dragMouse.y) / view.k;
            if (!s.dragMoved && distance(mouse, s.dragMouse) > 3.0f) {
                s.dragMoved = true;
            }
            if (s.dragMoved) {
                for (const auto& origin : s.dragOrigins) {
                    GraphNode* node = s.graph.find(origin.first);
                    if (node) {
                        float nx = origin.second.x + dx;
                        float ny = origin.second.y + dy;
                        if (s.snap && !ImGui::GetIO().KeyAlt) {
                            nx = std::round(nx / kNodeSnap) * kNodeSnap;
                            ny = std::round(ny / kNodeSnap) * kNodeSnap;
                        }
                        node->x = std::clamp(nx, -kCanvasLimit, kCanvasLimit);
                        node->y = std::clamp(ny, -kCanvasLimit, kCanvasLimit);
                    }
                }
                for (const auto& origin : s.dragCommentOrigins) {
                    GraphComment* comment = findGraphComment(s.graph.comments, origin.first);
                    if (comment) {
                        comment->x = std::clamp(origin.second.x + dx, -kCanvasLimit, kCanvasLimit);
                        comment->y = std::clamp(origin.second.y + dy, -kCanvasLimit, kCanvasLimit);
                    }
                }
                s.insertLink = -1;
                if (s.dragOrigins.size() == 1 && s.dragCommentOrigins.empty() && nodeIsLoose(s, s.dragOrigins.front().first)) {
                    const GraphNode* moving = s.graph.find(s.dragOrigins.front().first);
                    const NodeSpec* spec = moving ? findNodeSpec(moving->type) : nullptr;
                    if (spec && !spec->inputs.empty() && !spec->outputs.empty()) {
                        s.insertLink = linkNear(s, view, mouse, 14.0f, moving->id);
                    }
                }
            }
        }
    }
    if (s.resizing) {
        GraphComment* comment = findGraphComment(s.graph.comments, s.resizeComment);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || !comment) {
            s.resizing = false;
        } else {
            comment->w = s.resizeOrigin.x + (mouse.x - s.resizeMouse.x) / view.k;
            comment->h = s.resizeOrigin.y + (mouse.y - s.resizeMouse.y) / view.k;
            clampComment(*comment);
        }
    }
    if (s.boxing && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        const ImVec2 a(std::min(s.boxStart.x, mouse.x), std::min(s.boxStart.y, mouse.y));
        const ImVec2 b(std::max(s.boxStart.x, mouse.x), std::max(s.boxStart.y, mouse.y));
        if (!io.KeyCtrl) {
            s.picked.clear();
            s.pickedComments.clear();
        }
        for (const GraphNode& node : s.graph.nodes) {
            const NodeSpec* spec = findNodeSpec(node.type);
            if (!spec) {
                continue;
            }
            const ImVec2 na = view.position(node);
            const ImVec2 size = view.extent(*spec);
            if (na.x + size.x >= a.x && na.x <= b.x && na.y + size.y >= a.y && na.y <= b.y && !isPicked(s, node.id)) {
                s.picked.push_back(node.id);
            }
        }
        for (const GraphComment& comment : s.graph.comments) {
            const ImVec2 ca(view.origin.x + view.pan.x + comment.x * view.k, view.origin.y + view.pan.y + comment.y * view.k);
            const ImVec2 cb(ca.x + comment.w * view.k, ca.y + comment.h * view.k);
            if (cb.x >= a.x && ca.x <= b.x && cb.y >= a.y && ca.y <= b.y) {
                s.pickedComments.push_back(comment.id);
            }
        }
        s.selected = s.picked.empty() ? -1 : s.picked.back();
        s.boxing = false;
    }
    if (s.valueNode >= 0) {
        const GraphNode* node = s.graph.find(s.valueNode);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || !spec) {
            s.valueNode = -1;
        } else {
            const ValueMeta meta = valueMeta(*spec, static_cast<size_t>(s.valueIndex));
            const float range = meta.maximum - meta.minimum;
            const float step = meta.integer ? range / s.valueWidth : range / (s.valueWidth * 2.0f);
            const float scale = io.KeyShift ? step * 0.1f : step;
            s.valueAccum = std::clamp(s.valueAccum + (mouse.x - s.valueMouse) * scale, meta.minimum, meta.maximum);
            s.valueMouse = mouse.x;
            s.graph.setValue(s.valueNode, static_cast<size_t>(s.valueIndex), meta.integer ? std::round(s.valueAccum) : s.valueAccum);
        }
    }
    if (s.linking) {
        if (distance(mouse, s.linkStart) > 4.0f) {
            s.linkMoved = true;
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            finishLink(s, view, mouse);
        }
    }

    if (windowFocused && !io.WantTextInput) {
        using shortcuts::Action;
        if (editorShortcutPressed(Action::NodeDelete) || editorShortcutPressed(Action::NodeDeleteAlt)) {
            removeSelected(s);
        }
        const ImVec2 centre(view.origin.x + s.canvasSize.x * 0.5f, view.origin.y + s.canvasSize.y * 0.5f);
        if (editorShortcutPressed(Action::NodeZoomIn, true)) {
            zoomCanvas(s, view, centre, view.zoom * 1.1f);
        } else if (editorShortcutPressed(Action::NodeZoomOut, true)) {
            zoomCanvas(s, view, centre, view.zoom / 1.1f);
        } else if (editorShortcutPressed(Action::NodeZoomReset)) {
            zoomCanvas(s, view, centre, 1.0f);
        }
        if (editorShortcutPressed(Action::NodeDuplicate)) {
            duplicatePicked(s);
        }
        if (editorShortcutPressed(Action::NodeCopy)) {
            copyPicked(s, false);
        }
        if (editorShortcutPressed(Action::NodeCut)) {
            copyPicked(s, true);
        }
        if (editorShortcutPressed(Action::NodePaste)) {
            const char* clip = ImGui::GetClipboardText();
            const ImVec2 at = hovered ? ImVec2((mouse.x - view.origin.x - view.pan.x) / view.k, (mouse.y - view.origin.y - view.pan.y) / view.k) : ImVec2((s.canvasSize.x * 0.5f - view.pan.x) / view.k, (s.canvasSize.y * 0.5f - view.pan.y) / view.k);
            pastePicked(s, clip ? clip : "", at.x, at.y);
        }
        if (editorShortcutPressed(Action::NodeGroup)) {
            groupPicked(s);
        }
        if (editorShortcutPressed(Action::NodeSelectUnused)) {
            s.picked = unusedNodes(s);
            s.pickedComments.clear();
            s.selected = s.picked.empty() ? -1 : s.picked.back();
            setStatus(s, s.picked.empty() ? std::string(tr("Every node reaches the output")) : std::string(tr("Nodes that do not reach the output: ")) + std::to_string(s.picked.size()));
        }
        if (editorShortcutPressed(Action::NodeComment)) {
            commentAround(s);
        }
        if (editorShortcutPressed(Action::NodePack)) {
            packPicked(s);
        }
        if (editorShortcutPressed(Action::NodeArrange)) {
            arrangePicked(s);
        }
        if (editorShortcutPressed(Action::NodeRename) && s.selected >= 0) {
            startRename(s, s.selected);
        }
        if (editorShortcutPressed(Action::NodeFrame)) {
            frameNodes(s, s.picked.empty());
        }
        if (editorShortcutPressed(Action::NodeBypass)) {
            toggleBypass(s);
        }
        if (editorShortcutPressed(Action::NodeFind)) {
            s.openFind = true;
        }
        if (editorShortcutPressed(Action::NodeDisconnect)) {
            disconnectPicked(s);
        }
        if (editorShortcutPressed(Action::NodeInsertOnLink) && hovered) {
            const int link = linkNear(s, view, mouse, 14.0f, -1);
            if (link >= 0) {
                s.menuInsertLink = link;
                s.menuLinkNode = -1;
                s.menuLinkPort = -1;
                s.menuCanvas = ImVec2((mouse.x - view.origin.x - view.pan.x) / view.k, (mouse.y - view.origin.y - view.pan.y) / view.k);
                s.openAddMenu = true;
            } else {
                setStatus(s, tr("Point at a wire first"));
            }
        }
        if (editorShortcutPressed(Action::NodeAddMenu)) {
            s.menuInsertLink = -1;
            s.menuLinkNode = -1;
            s.menuLinkPort = -1;
            const ImVec2 at = hovered ? mouse : ImVec2(view.origin.x + s.canvasSize.x * 0.5f, view.origin.y + s.canvasSize.y * 0.5f);
            s.menuCanvas = ImVec2((at.x - view.origin.x - view.pan.x) / view.k, (at.y - view.origin.y - view.pan.y) / view.k);
            s.openAddMenu = true;
        }
        if (editorShortcutPressed(Action::NodeSelectAll)) {
            s.picked.clear();
            for (const GraphNode& node : s.graph.nodes) {
                s.picked.push_back(node.id);
            }
            s.pickedComments.clear();
            for (const GraphComment& comment : s.graph.comments) {
                s.pickedComments.push_back(comment.id);
            }
            s.selected = s.picked.empty() ? -1 : s.picked.back();
        }
        if (editorShortcutPressed(Action::NodeUndo)) {
            undoStep(s);
        }
        if (editorShortcutPressed(Action::NodeRedo) || fixedRedoPressed()) {
            redoStep(s);
        }
    }
}

void drawCanvas(NodeEditorState& s, const ImVec2& size, bool windowFocused) {
    ImGui::InvisibleButton("##nodecanvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 cmin = ImGui::GetItemRectMin();
    const ImVec2 cmax = ImGui::GetItemRectMax();

    View view;
    view.origin = cmin;
    view.pan = s.pan;
    s.canvasSize = size;
    s.canvasOrigin = cmin;
    s.zoom = std::clamp(s.zoom, kNodeZoomMin, kNodeZoomMax);
    view.zoom = s.zoom;
    const float baseScale = std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.5f);
    view.k = baseScale * view.zoom;

    syncOrder(s);
    cleanPicks(s);
    const bool onMap = s.minimapDrag || overMinimap(s, cmax, view.k, view.zoom, cmax.x - cmin.x);
    handleCanvasInput(s, view, hovered && !onMap, windowFocused);
    view.pan = s.pan;
    view.zoom = s.zoom;
    view.k = baseScale * view.zoom;
    recompile(s);

    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const bool interactive = hovered && !s.panning && s.dragNode < 0 && s.valueNode < 0;
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->PushClipRect(cmin, cmax, true);
    list->AddRectFilledMultiColor(cmin, cmax, IM_COL32(24, 24, 28, 255), IM_COL32(24, 24, 28, 255), IM_COL32(14, 14, 17, 255), IM_COL32(14, 14, 17, 255));
    const float grid = 32.0f * view.k;
    if (grid >= 6.0f) {
        const float originX = s.pan.x;
        const float originY = s.pan.y;
        const int firstX = static_cast<int>(std::floor(-originX / grid));
        const int firstY = static_cast<int>(std::floor(-originY / grid));
        for (int i = firstX; cmin.x + originX + static_cast<float>(i) * grid < cmax.x; ++i) {
            const float x = cmin.x + originX + static_cast<float>(i) * grid;
            const bool major = i % 4 == 0;
            list->AddLine(ImVec2(x, cmin.y), ImVec2(x, cmax.y), major ? IM_COL32(255, 255, 255, 22) : IM_COL32(255, 255, 255, 9));
        }
        for (int i = firstY; cmin.y + originY + static_cast<float>(i) * grid < cmax.y; ++i) {
            const float y = cmin.y + originY + static_cast<float>(i) * grid;
            const bool major = i % 4 == 0;
            list->AddLine(ImVec2(cmin.x, y), ImVec2(cmax.x, y), major ? IM_COL32(255, 255, 255, 22) : IM_COL32(255, 255, 255, 9));
        }
    }

    drawCanvasComments(list, view.origin, view.pan, view.k, view.zoom, s.graph.comments, s.pickedComments);
    for (const GraphLink& link : s.graph.links) {
        const GraphNode* from = s.graph.find(link.fromNode);
        const GraphNode* to = s.graph.find(link.toNode);
        const NodeSpec* fromSpec = from ? findNodeSpec(from->type) : nullptr;
        if (!from || !to || !fromSpec || link.fromPort < 0 || static_cast<size_t>(link.fromPort) >= fromSpec->outputs.size()) {
            continue;
        }
        const PortSpec& port = fromSpec->outputs[static_cast<size_t>(link.fromPort)];
        const ImU32 colour = port.generic ? typeColour(PortType::Float) : typeColour(port.type);
        const bool target = s.insertLink >= 0 && static_cast<size_t>(s.insertLink) < s.graph.links.size() && &link == &s.graph.links[static_cast<size_t>(s.insertLink)];
        const bool live = s.flow && s.compiled.ok && std::find(s.compiled.usedNodes.begin(), s.compiled.usedNodes.end(), link.toNode) != s.compiled.usedNodes.end();
        ui::drawFlowLink(list, view.outputPos(*from, *fromSpec, link.fromPort), view.inputPos(*to, link.toPort), target ? IM_COL32(255, 255, 255, 255) : withAlpha(colour, 0.85f), (target ? 4.0f : 2.0f) * view.k, view.k, live);
    }

    for (int id : s.order) {
        const GraphNode* node = s.graph.find(id);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (!spec) {
            continue;
        }
        const bool used = !s.compiled.ok || std::find(s.compiled.usedNodes.begin(), s.compiled.usedNodes.end(), id) != s.compiled.usedNodes.end();
        drawNode(list, view, s, *node, *spec, used, s.compiled.errorFor(id), mouse, interactive);
    }

    if (s.linking) {
        const GraphNode* node = s.graph.find(s.linkNode);
        const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
        if (node && spec) {
            if (s.linkFromOutput && static_cast<size_t>(s.linkPort) < spec->outputs.size()) {
                drawLink(list, view.outputPos(*node, *spec, s.linkPort), mouse, IM_COL32(255, 255, 255, 200), 2.0f * view.k, view.k);
            } else if (!s.linkFromOutput && static_cast<size_t>(s.linkPort) < spec->inputs.size()) {
                drawLink(list, mouse, view.inputPos(*node, s.linkPort), IM_COL32(255, 255, 255, 200), 2.0f * view.k, view.k);
            }
        }
    }
    if (s.boxing) {
        const ImVec2 a(std::min(s.boxStart.x, mouse.x), std::min(s.boxStart.y, mouse.y));
        const ImVec2 b(std::max(s.boxStart.x, mouse.x), std::max(s.boxStart.y, mouse.y));
        list->AddRectFilled(a, b, IM_COL32(255, 140, 30, 30));
        list->AddRect(a, b, IM_COL32(255, 140, 30, 180));
    }
    drawMinimap(s, view, cmin, cmax);
    {
        const std::string info = std::to_string(s.graph.nodes.size()) + " " + tr("nodes") + "  |  " + std::to_string(s.graph.links.size()) + " " + tr("links") + "  |  " + std::to_string(static_cast<int>(std::lround(s.zoom * 100.0f))) + " %" + (s.picked.empty() ? std::string() : "  |  " + std::to_string(s.picked.size()) + " " + tr("selected"));
        const ImVec2 at(cmin.x + 10.0f, cmax.y - ImGui::GetFontSize() - 10.0f);
        const ImVec2 textSize = ImGui::CalcTextSize(info.c_str());
        list->AddRectFilled(ImVec2(at.x - 6.0f, at.y - 3.0f), ImVec2(at.x + textSize.x + 6.0f, at.y + textSize.y + 3.0f), IM_COL32(10, 10, 12, 200), 4.0f);
        list->AddText(at, s.compiled.ok ? IM_COL32(200, 200, 205, 255) : IM_COL32(255, 120, 100, 255), info.c_str());
    }
    list->PopClipRect();

    if (interactive && !s.linking) {
        const PortHit port = findPort(s, view, mouse);
        if (port.node >= 0) {
            const GraphNode* node = s.graph.find(port.node);
            const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
            if (spec) {
                const PortSpec& info = port.output ? spec->outputs[static_cast<size_t>(port.index)] : spec->inputs[static_cast<size_t>(port.index)];
                ImGui::SetTooltip("%s (%s)", info.name, info.generic ? "Float / Vec2 / Vec3 / Vec4" : portTypeName(info.type));
            }
        } else {
            const int nodeId = findNodeAt(s, view, mouse);
            const std::string error = nodeId >= 0 ? s.compiled.errorFor(nodeId) : std::string();
            if (!error.empty()) {
                ImGui::SetTooltip("%s", error.c_str());
            } else if (nodeId >= 0 && ImGui::GetIO().MouseDelta.x == 0.0f && ImGui::GetIO().MouseDelta.y == 0.0f) {
                const GraphNode* node = s.graph.find(nodeId);
                const char* text = node ? nodeDescription(node->type) : "";
                if (text[0] != '\0') {
                    if (s.hoverNode != nodeId) {
                        s.hoverNode = nodeId;
                        s.hoverSince = ImGui::GetTime();
                    } else if (ImGui::GetTime() - s.hoverSince > 0.6) {
                        ImGui::SetNextWindowSize(ImVec2(ui::px(300.0f), 0.0f));
                        ImGui::BeginTooltip();
                        const NodeSpec* spec = findNodeSpec(node->type);
                        ImGui::TextColored(ui::kAccent, "%s", spec ? spec->title : node->type.c_str());
                        ImGui::PushTextWrapPos(0.0f);
                        ImGui::TextUnformatted(tr(text));
                        if (std::find(s.compiled.usedNodes.begin(), s.compiled.usedNodes.end(), nodeId) == s.compiled.usedNodes.end() && s.compiled.ok) {
                            ImGui::TextDisabled("%s", tr("Not connected to the Output, so it does nothing yet."));
                        }
                        ImGui::PopTextWrapPos();
                        ImGui::EndTooltip();
                    }
                }
            } else if (nodeId < 0) {
                s.hoverNode = -1;
            }
        }
    }

    if (s.openAddMenu) {
        ImGui::OpenPopup("##addnode");
        s.openAddMenu = false;
    }
    if (s.openNodeMenu) {
        ImGui::OpenPopup("##nodemenu");
        s.openNodeMenu = false;
    }
    if (s.openCommentMenu) {
        ImGui::OpenPopup("##commentmenu");
        s.openCommentMenu = false;
    }
    const double clipNow = ImGui::GetTime();
    if (clipNow - s.pasteCheck > 0.5) {
        s.pasteCheck = clipNow;
        const char* clip = ImGui::GetClipboardText();
        s.pasteReady = clip && fragmentKind(clip) == "effect";
    }
    if (s.openTypedValue) {
        ImGui::OpenPopup("##nodevalue");
        s.openTypedValue = false;
    }
    if (s.openChoiceMenu) {
        ImGui::OpenPopup("##nodechoice");
        s.openChoiceMenu = false;
    }
    drawAddMenu(s);
    drawNodeMenu(s);
    drawCommentPopups(s);
    drawValuePopups(s);
    drawExtraPopups(s);
}

bool inputLabel(const char* id, std::string& value, size_t capacity, const char* hint) {
    char buffer[512];
    std::snprintf(buffer, sizeof(buffer), "%s", value.c_str());
    if (capacity > sizeof(buffer) - 1) {
        capacity = sizeof(buffer) - 1;
    }
    if (ImGui::InputTextWithHint(id, hint, buffer, capacity + 1)) {
        value = buffer;
        return true;
    }
    return false;
}

}

void App::openNodeEditor(const std::string& stem) {
    if (!nodes_) {
        nodes_ = std::make_unique<NodeEditorState>();
    }
    nodesOpen_ = true;
    nodesFocus_ = true;
    if (!stem.empty() && (!nodes_->hasGraph || nodes_->stem != stem)) {
        openStem(*nodes_, stem);
    }
}

void App::openNodeEditorNew() {
    openNodeEditor(std::string());
    if (!nodes_->hasGraph) {
        createGraph(*nodes_, "New effect", nullptr);
    }
}

bool App::importNodeGraph(const std::string& path) {
    std::string name;
    std::string error;
    if (!importGraph(graphsFolder(), pathFromUtf8(path), name, error)) {
        toast(std::string(tr("Could not import the effect: ")) + error);
        return false;
    }
    GraphDocument imported;
    const std::filesystem::path importedFile = findGraphPath(graphsFolder(), name);
    std::string readError;
    if (!importedFile.empty() && readGraphFile(importedFile, imported, readError) && imported.mode == GraphMode::Source) {
        const CompiledGraph made = compileGraph(imported);
        if (made.ok) {
            saveSourceShader(pathFromUtf8(shaderDirectory()), name, made.shaderFile, readError);
        } else {
            toast(made.firstError());
        }
        syncNodeEffects(std::string());
    } else if (!importedFile.empty() && readGraphFile(importedFile, imported, readError) && imported.mode == GraphMode::Transition) {
        const CompiledTransition made = compileTransitionGraph(imported, name);
        if (made.ok) {
            saveTransitionShader(pathFromUtf8(shaderDirectory()), name, made.source, readError);
        } else {
            toast(made.firstError());
        }
        syncNodeEffects(std::string());
    } else {
        syncNodeEffects(graphEffectName(name));
    }
    toast(std::string(tr("Imported effect: ")) + name);
    if (nodesOpen_ && nodes_) {
        nodes_->filesAt = -1.0e9;
        openStem(*nodes_, name);
    }
    return true;
}

void App::drawNodeEditor() {
    if (!nodes_) {
        nodesHasFocus_ = false;
        return;
    }
    NodeEditorState& s = *nodes_;
    if (!nodesOpen_) {
        if (s.hadFocus || s.hasGraph) {
            if (writeCurrent(s)) {
                s.hadFocus = false;
            }
            if (!s.syncName.empty() || s.syncTransitions) {
                syncNodeEffects(s.syncName);
                s.syncName.clear();
                s.syncTransitions = false;
            }
        }
        nodesHasFocus_ = false;
        return;
    }
    s.hadFocus = true;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ui::setNextWindowSize(ImVec2(std::min(1240.0f, viewport->WorkSize.x * 0.92f), std::min(760.0f, viewport->WorkSize.y * 0.88f)), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    if (nodesFocus_) {
        ImGui::SetNextWindowFocus();
        nodesFocus_ = false;
    }
    const std::string title = std::string(tr("Node effect editor")) + "###nodeeditor";
    if (!ui::beginTool(title.c_str(), &nodesOpen_, ImGuiWindowFlags_NoDocking)) {
        ImGui::End();
        nodesHasFocus_ = false;
        return;
    }
    nodesHasFocus_ = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    refreshFiles(s);
    const std::string folder = graphsFolder().string();

    if (ui::accentButton(tr("How nodes work"), s.helpOpen)) {
        s.helpOpen = !s.helpOpen;
    }
    ImGui::SameLine();
    if (ui::accentButton(tr("Monitor"), s.monitorOpen)) {
        s.monitorOpen = !s.monitorOpen;
    }
    ImGui::SetItemTooltip("%s", tr("Shows the picture at the selected node. Right click a node and choose Show in the monitor to pin it."));
    ImGui::SameLine();
    if (s.codeNode >= 0 && s.hasGraph) {
        GraphNode* coded = s.graph.find(s.codeNode);
        bool open = coded != nullptr && (coded->type == "code" || coded->type == "image" || coded->type == "lut" || coded->type == "video_picture" || coded->type == "text_picture");
        if (open && (coded->type == "video_picture" || coded->type == "text_picture")) {
            ui::setNextWindowSize(ImVec2(440.0f, 220.0f), ImGuiCond_FirstUseEver);
            const std::string panelTitle = std::string(coded->type == "video_picture" ? tr("Video of the node") : tr("Text of the node")) + "###nodeFile";
            if (ui::beginTool(panelTitle.c_str(), &open)) {
                if (coded->type == "video_picture") {
                    ImGui::SetNextItemWidth(ui::px(300.0f));
                    if (ui::beginCombo("##nodeVideo", coded->code.empty() ? tr("Choose a video clip") : coded->code.c_str())) {
                        int listed = 0;
                        for (const ClipDef& clip : clipLibrary()) {
                            if (clip.kind != ClipKind::VideoFile || clip.missing) {
                                continue;
                            }
                            ++listed;
                            if (ImGui::Selectable(clip.name.c_str(), clip.name == coded->code)) {
                                coded->code = clip.name;
                            }
                        }
                        if (listed == 0) {
                            ImGui::TextDisabled("%s", tr("No video clips in the library yet"));
                        }
                        ImGui::EndCombo();
                    }
                    ImGui::TextDisabled("%s", tr("The video plays in a loop. An effect can show one live, video or text picture."));
                } else {
                    char text[241];
                    std::snprintf(text, sizeof(text), "%s", coded->code.c_str());
                    if (ImGui::InputTextMultiline("##nodeText", text, sizeof(text), ImVec2(-FLT_MIN, ui::px(90.0f)))) {
                        coded->code = text;
                    }
                    ImGui::TextDisabled("%s", tr("White text on a clear background. Tint it with the colour nodes."));
                }
            }
            ImGui::End();
            open = open && s.graph.find(s.codeNode) != nullptr;
        } else if (open && coded->type != "code") {
            ui::setNextWindowSize(ImVec2(460.0f, 200.0f), ImGuiCond_FirstUseEver);
            const std::string fileTitle = std::string(coded->type == "lut" ? tr("LUT of the node") : tr("Picture of the node")) + "###nodeFile";
            if (ui::beginTool(fileTitle.c_str(), &open)) {
                if (coded->type == "lut") {
                    const std::vector<std::string> cubes = listCubeFiles(lutDirectory());
                    ImGui::SetNextItemWidth(ui::px(260.0f));
                    if (ui::beginCombo("##nodeLut", coded->code.empty() ? tr("Choose a .cube file") : coded->code.c_str())) {
                        if (cubes.empty()) {
                            ImGui::TextDisabled("%s", tr("No .cube files in the LUT folder yet"));
                        }
                        for (const std::string& cube : cubes) {
                            if (ImGui::Selectable(cube.c_str(), cube == coded->code)) {
                                coded->code = cube;
                            }
                        }
                        ImGui::EndCombo();
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton(tr("LUT folder"))) {
                        std::error_code lutError;
                        std::filesystem::create_directories(lutDirectory(), lutError);
                        platform::openFolder(lutDirectory().string());
                    }
                } else {
                    char path[1024];
                    std::snprintf(path, sizeof(path), "%s", coded->code.c_str());
                    ImGui::SetNextItemWidth(ui::px(300.0f));
                    if (ImGui::InputTextWithHint("##nodeImagePath", tr("File path"), path, sizeof(path), ImGuiInputTextFlags_EnterReturnsTrue)) {
                        coded->code = path;
                    }
                    ImGui::SameLine();
                    if (browseButton("nodeImageBrowse", path, sizeof(path), platform::PickKind::OpenFile, "Image", "*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif")) {
                        coded->code = path;
                    }
                    if (ImGui::Button(tr("Snapshot of the output"))) {
                        const std::string picture = monitorImage(false, false);
                        if (!picture.empty()) {
                            std::error_code snapError;
                            const std::filesystem::path folder = graphsFolder().parent_path() / "snapshots";
                            std::filesystem::create_directories(folder, snapError);
                            const auto stamp = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                            const std::filesystem::path target = folder / ("snapshot-" + std::to_string(stamp) + ".png");
                            std::ofstream out(target, std::ios::binary);
                            out.write(picture.data(), static_cast<std::streamsize>(picture.size()));
                            if (out) {
                                const std::u8string text = target.u8string();
                                coded->code = std::string(text.begin(), text.end());
                            } else {
                                setStatus(s, tr("Could not write the snapshot"));
                            }
                        }
                    }
                    ImGui::SetItemTooltip("%s", tr("Saves the output as a PNG file and uses it in this node."));
                }
                ImGui::TextDisabled("%s", tr("An effect can use one picture file and one LUT."));
            }
            ImGui::End();
            open = open && s.graph.find(s.codeNode) != nullptr;
        } else if (open) {
            ui::setNextWindowSize(ImVec2(560.0f, 420.0f), ImGuiCond_FirstUseEver);
            const std::string codeTitle = std::string(tr("Shader code")) + "###nodeCode";
            if (ui::beginTool(codeTitle.c_str(), &open)) {
                ImGui::TextWrapped("%s", tr("vec4 nodeCode(vec2 uv, vec4 colour, float a, float b) {   ...your code...   }   uTex is the picture, uTime the time, uBeat the beat. Return a vec4."));
                ImGui::TextWrapped("%s", tr("An ISF header with INPUTS at the top makes up to four sliders, Value 1 to 4 of the node, and the code can use their names."));
                std::vector<char> edit(kMaxNodeCode + 1, '\0');
                std::snprintf(edit.data(), edit.size(), "%s", s.codeBuffer.c_str());
                const float height = std::max(ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() * 2.0f, ui::px(120.0f));
                if (ImGui::InputTextMultiline("##nodeCodeText", edit.data(), edit.size(), ImVec2(-FLT_MIN, height), ImGuiInputTextFlags_AllowTabInput)) {
                    s.codeBuffer = edit.data();
                }
                if (ImGui::Button(tr("Apply"))) {
                    coded->code = s.codeBuffer;
                    std::string headerError;
                    const std::vector<CodeInput> header = codeHeaderInputs(coded->code, headerError);
                    const NodeSpec* codeSpec = findNodeSpec(coded->type);
                    if (codeSpec != nullptr && headerError.empty()) {
                        fillNodeValues(*codeSpec, coded->values);
                        for (size_t k = 0; k < header.size(); ++k) {
                            const size_t at = codeSpec->inputs.size() + k;
                            if (at < coded->values.size()) {
                                coded->values[at] = header[k].value;
                            }
                        }
                    }
                }
                ImGui::SameLine();
                const std::string problem = s.compiled.errorFor(s.codeNode);
                if (!problem.empty()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "%s", problem.c_str());
                } else {
                    ImGui::TextDisabled("%s", tr("Errors of the graphics driver show on the effect in the rack."));
                }
            }
            ImGui::End();
        }
        if (!open) {
            s.codeNode = -1;
        }
    }
    if (s.hasGraph) {
        drawCostsWindow(s);
    }
    if (s.monitorOpen && s.hasGraph) {
        ui::setNextWindowSize(ImVec2(400.0f, 290.0f), ImGuiCond_FirstUseEver);
        const std::string monitorTitle = std::string(tr("Node monitor")) + "###nodeMonitor";
        if (ui::beginTool(monitorTitle.c_str(), &s.monitorOpen)) {
            const int watched = s.monitorNode >= 0 && s.graph.find(s.monitorNode) != nullptr ? s.monitorNode : s.selected;
            if (watched != s.monitorFrom || !(s.graph == s.monitorFor)) {
                s.monitorFrom = watched;
                s.monitorFor = s.graph;
                s.monitorOk = false;
                s.monitorNote.clear();
                GraphDocument variant;
                if (watched < 0) {
                    s.monitorNote = "Select a node to see its picture.";
                } else if (!monitorGraph(s.graph, watched, variant)) {
                    s.monitorNote = "This node has no output that can be shown as a picture.";
                } else {
                    const CompiledGraph compiled = compileGraph(variant);
                    if (!compiled.ok) {
                        s.monitorNote = compiled.firstError();
                    } else {
                        if (compiled.hash != s.monitorHash || s.monitorEffect < 0) {
                            s.monitorEffect = setMonitorEffect(compiled.glsl, compiled.usesPrevious, compiled.usesMacros, compiled.hash);
                            engine_.reloadNodeEffects({static_cast<size_t>(s.monitorEffect)});
                            s.monitorHash = compiled.hash;
                        }
                        s.monitorOk = true;
                    }
                }
            }
            const bool ok = s.monitorOk && s.monitorEffect >= 0;
            const std::string& note = s.monitorNote;
            {
                if (ok) {
                    EffectChain chain;
                    setEffect(chain[0], s.monitorEffect);
                    for (int c = 0; c < kGraphControls && c < kParamCount; ++c) {
                        chain[0].params[static_cast<size_t>(c)] = s.graph.controls[static_cast<size_t>(c)].value;
                    }
                    engine_.requestChainPreview(chain, engine_.time());
                }
            }
            const GraphNode* shown = watched >= 0 ? s.graph.find(watched) : nullptr;
            const NodeSpec* shownSpec = shown != nullptr ? findNodeSpec(shown->type) : nullptr;
            ImGui::TextDisabled("%s%s", shownSpec != nullptr ? tr(shownSpec->title) : "", s.monitorNode >= 0 ? (std::string("  (") + tr("pinned") + ")").c_str() : "");
            if (s.monitorNode >= 0) {
                ImGui::SameLine();
                if (ImGui::SmallButton(tr("Unpin"))) {
                    s.monitorNode = -1;
                }
            }
            const GLuint texture = engine_.chainPreviewTexture();
            if (ok && texture != 0) {
                const float width = ImGui::GetContentRegionAvail().x;
                ImGui::Image(ui::texId(texture), ImVec2(width, width * 9.0f / 16.0f), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
            } else {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextDisabled("%s", note.empty() ? tr("The picture appears in a moment.") : trMessage(note).c_str());
                ImGui::PopTextWrapPos();
            }
            if (shown != nullptr && shownSpec != nullptr) {
                const int cost = nodeCost(*shownSpec, *shown);
                ImGui::TextDisabled("%s: %s", tr("Cost of this node"), cost <= 2 ? tr("low") : (cost <= 12 ? tr("medium") : tr("high")));
                ImGui::SetItemTooltip("%s", tr("An estimate from the number of picture reads and loops in the node. The dot in the title of every node shows the same: green low, yellow medium, red high. The whole graph runs as one shader, so the real time per node cannot be measured."));
            }
        }
        ImGui::End();
    }
    if (s.helpOpen) {
        ui::setNextWindowSize(ImVec2(460.0f, 520.0f), ImGuiCond_FirstUseEver);
        const std::string helpTitle = std::string(tr("How nodes work")) + "###nodeHelp";
        if (ui::beginTool(helpTitle.c_str(), &s.helpOpen)) {
            ImGui::PushTextWrapPos(0.0f);
            const char* steps[] = {
                "1. Every node does one small job. Data flows from left to right along the wires.",
                "2. The Picture node gives you the picture of the layer. The Output node is what you see. Everything in between changes the picture.",
                "3. Drag from a dot on the right side of a node (an output) to a dot on the left side of another node (an input) to connect them.",
                "4. Let go of a wire on empty space and the Add menu opens with nodes that fit. Right click or press Shift + A to add a node anywhere.",
                "5. Grey dots carry one number, green two numbers (a position), orange a colour and pink a colour with transparency. Grey inputs also take any of the others.",
                "6. A faded node is not connected to the Output and does nothing yet. Select unused finds them.",
                "7. Click a value on a node to type a number, drag it to change it. A Control node turns a value into a slider in the effect rack.",
                "8. Select several nodes and press Group to fold them into one node. Double click a group to open it."};
            for (const char* step : steps) {
                ImGui::TextUnformatted(tr(step));
                ImGui::Spacing();
            }
            ui::sectionHeader(tr("Colours of the dots"));
            const std::pair<PortType, const char*> legend[] = {{PortType::Float, "Number"}, {PortType::Vec2, "Position (two numbers)"}, {PortType::Vec3, "Colour"}, {PortType::Vec4, "Colour with transparency"}};
            for (const auto& [type, label] : legend) {
                const ImVec2 at = ImGui::GetCursorScreenPos();
                const float r = ImGui::GetFontSize() * 0.35f;
                ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(at.x + r + 2.0f, at.y + ImGui::GetFontSize() * 0.5f), r, typeColour(type));
                ImGui::Dummy(ImVec2(r * 2.0f + 6.0f, ImGui::GetFontSize()));
                ImGui::SameLine();
                ImGui::TextUnformatted(tr(label));
            }
            ui::sectionHeader(tr("A first effect in one minute"));
            ImGui::TextUnformatted(tr("New, New effect. Add Distort, Kaleidoscope and Distort, Sample Picture. Connect the UV output of Kaleidoscope to the UV input of Sample Picture and Sample Picture to Output. Add Input, Beat and connect it to Rotation: the kaleidoscope now turns with the music."));
            ImGui::PopTextWrapPos();
        }
        ImGui::End();
    }
    if (ImGui::Button(tr("New"))) {
        ImGui::OpenPopup("##newgraph");
    }
    if (ImGui::BeginPopup("##newgraph")) {
        if (ImGui::MenuItem(tr("New effect"))) {
            createGraph(s, "New effect", nullptr);
        }
        if (ImGui::MenuItem(tr("New transition"))) {
            createGraph(s, "New transition", nullptr, GraphMode::Transition);
        }
        ImGui::SetItemTooltip("%s", tr("A transition blends the picture it comes from into the one it goes to. It is saved as a shader and appears in the transition list."));
        if (ImGui::MenuItem(tr("New source"))) {
            createGraph(s, "New source", nullptr, GraphMode::Source);
        }
        ImGui::SetItemTooltip("%s", tr("Makes a picture of its own and appears in the Library like a clip."));
        if (ImGui::MenuItem(tr("New mixer"))) {
            createGraph(s, "New mixer", nullptr, GraphMode::Mixer);
        }
        ImGui::SetItemTooltip("%s", tr("A blend mode of your own. It appears in the Blend list of every layer."));
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(220.0f));
    if (ui::beginCombo("##nodeopen", s.hasGraph ? s.stem.c_str() : tr("Open an effect..."))) {
        for (size_t i = 0; i < s.files.size(); ++i) {
            const std::string& stem = s.files[i];
            const int kind = i < s.fileKinds.size() ? s.fileKinds[i] : 0;
            const std::string label = kind == 1 ? stem + "  (" + tr("transition") + ")" : kind == 2 ? stem + "  (" + tr("source") + ")" : kind == 3 ? stem + "  (" + tr("mixer") + ")" : stem;
            if (ImGui::Selectable(label.c_str(), s.hasGraph && stem == s.stem)) {
                openStem(s, stem);
            }
        }
        if (s.files.empty()) {
            ImGui::TextDisabled("%s", tr("No node effects yet"));
        }
        ImGui::EndCombo();
    }
    if (!s.stack.empty()) {
        ImGui::SameLine();
        if (ImGui::Button(tr("Back"))) {
            leaveGroup(s);
        }
        ImGui::SetItemTooltip("%s", tr("Leave the group and go back to the level above"));
        ImGui::SameLine();
        std::string path = s.stem;
        for (const std::string& level : s.stack) {
            path += " > " + level;
        }
        ImGui::TextDisabled("%s", path.c_str());
    }
    if (s.hasGraph) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(200.0f));
        ImGui::InputText("##nodename", s.nameBuffer, sizeof(s.nameBuffer));
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            renameCurrent(s, s.nameBuffer);
        }
        ImGui::SetItemTooltip("%s", tr("Name of the effect. It appears in the library as Node: and the name."));
        ImGui::SameLine();
        if (ImGui::Button(tr("Duplicate"))) {
            createGraph(s, s.stem + " copy", &s.graph);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Delete"))) {
            s.openDeleteConfirm = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Arrange"))) {
            arrangeGraph(s.graph);
            s.pan = ImVec2(24.0f, 24.0f);
        }
        ImGui::SetItemTooltip("%s", tr("Place the nodes in columns from the inputs to the output"));
        ImGui::SameLine();
        ImGui::Checkbox(trId("Snap", "nodeSnap"), &s.snap);
        ImGui::SetItemTooltip("%s", tr("Nodes snap to the grid while you move them. Hold Alt to move freely."));
        ImGui::SameLine();
        if (ImGui::Button(tr("Select unused"))) {
            s.picked.clear();
            for (const GraphNode& node : s.graph.nodes) {
                const NodeSpec* spec = findNodeSpec(node.type);
                if (spec && !spec->isOutput && std::find(s.compiled.usedNodes.begin(), s.compiled.usedNodes.end(), node.id) == s.compiled.usedNodes.end()) {
                    s.picked.push_back(node.id);
                }
            }
            setStatus(s, std::to_string(s.picked.size()) + " " + tr("nodes do not reach the Output"));
        }
        ImGui::SetItemTooltip("%s", tr("Selects every node that is not connected to the Output. Delete removes them."));
        ImGui::SameLine();
        ImGui::Checkbox(trId("Overview", "nodeMinimap"), &s.minimap);
        ImGui::SetItemTooltip("%s", tr("Shows a small map of the whole graph in the corner. Click or drag in it to move the view."));
        ImGui::SameLine();
        ImGui::Checkbox(trId("Flow", "nodeFlow"), &s.flow);
        ImGui::SetItemTooltip("%s", tr("Small dots run along the wires that reach the Output, and arrows show where each wire goes."));
        ImGui::SameLine();
        if (ImGui::Button(tr("Find"))) {
            s.openFind = true;
        }
        ImGui::SetItemTooltip("%s", (std::string(tr("Finds a node by its name and shows it")) + editorShortcutHint(shortcuts::Action::NodeFind)).c_str());
        ImGui::SameLine();
        if (ui::accentButton(tr("Costs"), s.costsOpen)) {
            s.costsOpen = !s.costsOpen;
        }
        ImGui::SetItemTooltip("%s", tr("Lists what each node costs, sorted"));
        ImGui::SameLine();
        ImGui::BeginDisabled(s.picked.empty());
        if (ImGui::Button(tr("Group"))) {
            groupPicked(s);
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", (std::string(tr("Turns the selected nodes into one group node. Double click a group to open it.")) + editorShortcutHint(shortcuts::Action::NodeGroup)).c_str());
        ImGui::SameLine();
        ImGui::BeginDisabled(s.undo.empty() && s.graph == s.committed);
        if (ImGui::Button(tr("Undo"))) {
            undoStep(s);
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(s.redo.empty());
        if (ImGui::Button(tr("Redo"))) {
            redoStep(s);
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        const std::string addLabel = std::string(tr("Add to layer ")) + std::to_string(selectedLayer_ + 1);
        ImGui::BeginDisabled(s.graph.mode != GraphMode::Effect || !s.stack.empty());
        if (ui::accentButton(addLabel.c_str(), false)) {
            writeCurrent(s);
            syncNodeEffects(graphEffectName(s.stem));
            s.syncName.clear();
            const int index = effectIndexByName(graphEffectName(s.stem));
            if (index >= 0) {
                addEffectToLayer(index, selectedLayer_);
            }
        }
        ImGui::EndDisabled();
    }

    ImGui::SetNextItemWidth(ui::px(360.0f));
    ImGui::InputTextWithHint("##nodepath", tr("File path"), s.pathBuffer, sizeof(s.pathBuffer));
    ImGui::SameLine();
    browseButton("nodepathBrowse", s.pathBuffer, sizeof(s.pathBuffer), platform::PickKind::OpenFile, "Node graph", "*.*");
    ImGui::SameLine();
    ImGui::BeginDisabled(!s.hasGraph || s.pathBuffer[0] == '\0');
    if (ImGui::Button(tr("Export"))) {
        writeCurrent(s);
        std::string error;
        if (exportGraph(graphsFolder(), s.stem, pathFromUtf8(s.pathBuffer), error)) {
            toast(std::string(tr("Exported: ")) + s.stem);
        } else {
            setStatus(s, error);
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(s.pathBuffer[0] == '\0');
    if (ImGui::Button(tr("Import"))) {
        importNodeGraph(s.pathBuffer);
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("You can also drop a .nyxfx file on the window"));
    ImGui::SameLine();
    if (ImGui::Button(tr("Create examples"))) {
        const int written = writeExampleGraphs(graphsFolder());
        s.filesAt = -1.0e9;
        syncNodeEffects();
        toast(written > 0 ? std::string(tr("Examples created: ")) + std::to_string(written) : std::string(tr("The examples already exist")));
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Open folder"))) {
        platform::openFolder(folder);
    }

    if (s.openDeleteConfirm) {
        ImGui::OpenPopup("##deletenode");
        s.openDeleteConfirm = false;
    }
    if (ImGui::BeginPopupModal("##deletenode", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar)) {
        ImGui::Text("%s", tr("Delete this effect?"));
        ImGui::TextDisabled("%s", tr("The file is removed from the node effects folder."));
        if (ImGui::Button(tr("Delete"))) {
            std::string error;
            const bool wasTransition = s.graph.mode == GraphMode::Transition;
            const bool wasSource = s.graph.mode == GraphMode::Source;
            if (deleteGraph(graphsFolder(), s.stem, error)) {
                if (wasTransition) {
                    removeTransitionShader(pathFromUtf8(shaderDirectory()), s.stem);
                    s.syncTransitions = true;
                }
                if (wasSource) {
                    removeSourceShader(pathFromUtf8(shaderDirectory()), s.stem);
                    s.syncTransitions = true;
                }
                s.syncName = s.graph.mode != GraphMode::Effect ? std::string() : graphEffectName(s.stem);
                s.stack.clear();
                s.picked.clear();
                s.pickedComments.clear();
                s.hasGraph = false;
                s.graph = GraphDocument();
                s.committed = s.graph;
                s.saved = s.graph;
                s.undo.clear();
                s.redo.clear();
                s.filesAt = -1.0e9;
                syncNodeEffects(s.syncName);
                s.syncName.clear();
                s.syncTransitions = false;
            } else {
                setStatus(s, error);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel"))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::Separator();
    if (!s.hasGraph) {
        ImGui::Spacing();
        ImGui::TextDisabled("%s", tr("No effect is open"));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Create a new effect or open one from the list. Create examples adds four ready made effects."));
        ImGui::PopTextWrapPos();
        ImGui::End();
        return;
    }

    const float statusHeight = ImGui::GetTextLineHeightWithSpacing() * 2.0f + ImGui::GetStyle().ItemSpacing.y;
    const float sideWidth = 250.0f * std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.0f);
    if (s.graph.locked || !s.graph.author.empty()) {
        std::string about = s.graph.author.empty() ? std::string() : std::string(tr("Made by")) + " " + s.graph.author;
        if (!s.graph.license.empty()) {
            about += (about.empty() ? "" : " \xC2\xB7 ") + s.graph.license;
        }
        if (s.graph.locked) {
            about += (about.empty() ? "" : " \xC2\xB7 ") + std::string(tr("Please ask the maker before you change and share it."));
        }
        ImGui::TextColored(s.graph.locked ? ImVec4(1.0f, 0.75f, 0.35f, 1.0f) : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), "%s", about.c_str());
        if (!s.graph.credits.empty()) {
            ImGui::SetItemTooltip("%s", s.graph.credits.c_str());
        }
    }
    ImVec2 avail = ImGui::GetContentRegionAvail();
    const ImVec2 canvasSize(std::max(120.0f, avail.x - sideWidth - ImGui::GetStyle().ItemSpacing.x), std::max(120.0f, avail.y - statusHeight));
    drawCanvas(s, canvasSize, nodesHasFocus_);

    ImGui::SameLine();
    ImGui::BeginChild("##nodeside", ImVec2(0.0f, canvasSize.y), ImGuiChildFlags_Borders);
    if (ui::section(tr("Effect controls"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Control 1 to 16 nodes read these values. A control without a label is not shown in the effect."));
        ImGui::PopTextWrapPos();
        int shownControls = 4;
        for (int i = 0; i < kGraphControls; ++i) {
            if (!s.graph.controls[static_cast<size_t>(i)].label.empty()) {
                shownControls = std::max(shownControls, i + 1);
            }
        }
        shownControls = std::clamp(std::max(shownControls, nodeControlsShown_), 4, kGraphControls);
        for (int i = 0; i < shownControls; ++i) {
            ImGui::PushID(i);
            GraphControl& control = s.graph.controls[static_cast<size_t>(i)];
            ImGui::Text("%s %d", tr("Control"), i + 1);
            ImGui::SetNextItemWidth(-FLT_MIN);
            inputLabel("##label", control.label, kMaxGraphLabel, tr("Label"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            ui::sliderFloat("##default", &control.value, 0.0f, 1.0f, "%.2f");
            ImGui::SetItemTooltip("%s", tr("Default value of the control"));
            if (!control.label.empty() && ImGui::TreeNodeEx("##controlMore", ImGuiTreeNodeFlags_SpanAvailWidth, "%s", tr("Look and range"))) {
                int kind = static_cast<int>(control.kind);
                const char* kinds[] = {tr("Slider"), tr("Switch"), tr("Trigger button")};
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::Combo("##controlKind", &kind, kinds, 3)) {
                    control.kind = static_cast<GraphControlKind>(kind);
                }
                ImGui::SetItemTooltip("%s", tr("A switch is off or on, a trigger button is on only while it is held."));
                if (control.kind == GraphControlKind::Slider) {
                    const char* units[] = {tr("No unit"), "%", "px", tr("Degrees"), tr("Seconds")};
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    ImGui::Combo("##controlUnit", &control.unit, units, kControlUnitCount);
                    float range[2] = {control.low, control.high};
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::InputFloat2("##controlRange", range, "%.2f", ImGuiInputTextFlags_EnterReturnsTrue) && std::isfinite(range[0]) && std::isfinite(range[1]) && range[0] != range[1]) {
                        control.low = std::clamp(range[0], -1.0e6f, 1.0e6f);
                        control.high = std::clamp(range[1], -1.0e6f, 1.0e6f);
                    }
                    ImGui::SetItemTooltip("%s", tr("The numbers the slider shows from left to right. The node still gets 0 to 1."));
                }
                ImGui::SetNextItemWidth(-FLT_MIN);
                inputLabel("##controlGroup", control.group, kMaxGraphLabel, tr("Group"));
                ImGui::SetItemTooltip("%s", tr("Controls with the same group are shown together under its name."));
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        if (shownControls < kGraphControls && ImGui::SmallButton(tr("+ Control"))) {
            nodeControlsShown_ = shownControls + 1;
        }
        if (ui::section(tr("About this effect"))) {
            ImGui::SetNextItemWidth(-FLT_MIN);
            inputLabel("##graphAuthor", s.graph.author, 120, tr("Author"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            inputLabel("##graphCredits", s.graph.credits, 400, tr("Credits"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            inputLabel("##graphLicense", s.graph.license, 120, tr("Licence, for example CC BY 4.0"));
            ImGui::Checkbox(tr("Ask others to check with you before changing it"), &s.graph.locked);
            std::vector<GraphNode*> fileNodes;
            const auto gatherFiles = [&fileNodes](GraphDocument& doc) {
                for (GraphNode& node : doc.nodes) {
                    if ((node.type == "image" || node.type == "lut" || node.type == "video_picture") && !node.code.empty()) {
                        fileNodes.push_back(&node);
                    }
                }
            };
            gatherFiles(s.graph);
            for (GraphDocument& body : s.graph.subgraphs) {
                gatherFiles(body);
            }
            ImGui::TextUnformatted(tr("Files this effect needs"));
            if (fileNodes.empty()) {
                ImGui::TextDisabled("%s", tr("None, the effect only needs its nodes."));
            }
            bool copyable = false;
            for (const GraphNode* node : fileNodes) {
                if (node->type == "video_picture") {
                    ImGui::BulletText("%s: %s", tr("Video clip"), node->code.c_str());
                    continue;
                }
                std::error_code ec;
                const bool there = std::filesystem::is_regular_file(pathFromUtf8(node->code), ec);
                copyable = copyable || there;
                ImGui::Bullet();
                ImGui::SameLine();
                ImGui::TextColored(there ? ImGui::GetStyleColorVec4(ImGuiCol_Text) : ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s: %s", node->type == "lut" ? "LUT" : tr("Picture"), node->code.c_str());
                if (!there) {
                    ImGui::SetItemTooltip("%s", tr("This file is missing"));
                }
            }
            ImGui::BeginDisabled(!copyable || s.stem.empty());
            if (ImGui::SmallButton(tr("Copy the files next to the effect"))) {
                const std::filesystem::path folder = graphsFolder() / pathFromUtf8(s.stem + " files");
                std::error_code ec;
                std::filesystem::create_directories(folder, ec);
                int copied = 0;
                for (GraphNode* node : fileNodes) {
                    if (node->type == "video_picture") {
                        continue;
                    }
                    const std::filesystem::path from = pathFromUtf8(node->code);
                    if (!std::filesystem::is_regular_file(from, ec) || from.parent_path() == folder) {
                        continue;
                    }
                    const std::filesystem::path to = folder / from.filename();
                    std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, ec);
                    if (!ec) {
                        node->code = pathToUtf8(to);
                        ++copied;
                    }
                }
                toast(std::string(tr("Files copied next to the effect")) + ": " + std::to_string(copied));
            }
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("%s", tr("Copies pictures and LUTs into a folder next to the effect file and points the nodes there, so the effect keeps working when you move or share the folder."));
            ImGui::SetItemTooltip("%s", tr("Whoever opens the shared file sees a note at the top with your name and this wish. It does not stop anyone from editing."));
        }
        const GraphNode* picked = s.graph.find(s.selected);
        const NodeSpec* pickedSpec = picked ? findNodeSpec(picked->type) : nullptr;
        if (pickedSpec) {
            if (ui::section(tr("Selected node"))) {
                ImGui::Text("%s", pickedSpec->title);
                ImGui::TextDisabled("%s", pickedSpec->category);
                if (pickedSpec->reads > 0) {
                    ImGui::TextDisabled("%s %d", tr("Texture reads:"), pickedSpec->reads);
                }
            }
        }
    }
    if (ui::section(tr("Zoom"))) {
        const ImVec2 zoomCentre(s.canvasSize.x * 0.5f, s.canvasSize.y * 0.5f);
        if (ImGui::SmallButton("-##zoomOut")) {
            applyZoom(s, zoomCentre, s.zoom / 1.1f);
        }
        ImGui::SetItemTooltip("%s", tr("Zoom out"));
        ImGui::SameLine();
        ImGui::Text("%d%%", static_cast<int>(std::lround(s.zoom * 100.0f)));
        ImGui::SameLine();
        if (ImGui::SmallButton("+##zoomIn")) {
            applyZoom(s, zoomCentre, s.zoom * 1.1f);
        }
        ImGui::SetItemTooltip("%s", tr("Zoom in"));
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Reset", "nodeZoomReset"))) {
            applyZoom(s, zoomCentre, 1.0f);
        }
        ImGui::SetItemTooltip("%s", tr("Back to 100 %"));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled(tr("Ctrl + mouse wheel zooms the view. The keys %s and %s zoom out and in, %s resets the zoom."), editorShortcutText(shortcuts::Action::NodeZoomOut).c_str(), editorShortcutText(shortcuts::Action::NodeZoomIn).c_str(), editorShortcutText(shortcuts::Action::NodeZoomReset).c_str());
        ImGui::PopTextWrapPos();
    }
    ui::sectionHeader(tr("Mouse and keys"));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Right click: add a node or a comment. Drag from a pin: connect. Drag a connected input away: remove the link. Double click or Ctrl+click a value to type it. Ctrl+click or Shift+drag on empty space: select several. Delete: remove. Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+D: copy, cut, paste, duplicate. Ctrl+G: group. Middle mouse or empty space: move the view."));
    drawChangedKeysNote(shortcuts::Scope::Node);
    ImGui::PopTextWrapPos();
    ImGui::EndChild();

    if (ImGui::GetTime() > s.statusUntil) {
        s.status.clear();
    }
    if (!s.stack.empty()) {
        ImGui::TextDisabled("%s", tr("You are inside a group. Group Input and Group Output nodes make the connections of the group node. The whole effect is checked when you go back."));
    } else if (!s.compiled.ok) {
        std::string message = s.compiled.firstError();
        for (const GraphError& item : s.compiled.errors) {
            const GraphNode* node = s.graph.find(item.node);
            const NodeSpec* spec = node ? findNodeSpec(node->type) : nullptr;
            if (spec) {
                message = std::string(spec->title) + ": " + item.message;
                break;
            }
        }
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", message.c_str());
    } else {
        const char* compiles = s.graph.mode == GraphMode::Transition ? tr("The transition compiles") : s.graph.mode == GraphMode::Source ? tr("The source compiles") : s.graph.mode == GraphMode::Mixer ? tr("The mixer compiles") : tr("The effect compiles");
        ImGui::TextColored(ImVec4(0.45f, 0.9f, 0.55f, 1.0f), "%s", compiles);
        if (s.compiled.passCount > 1) {
            ImGui::SameLine();
            ImGui::TextDisabled("%d %s", s.compiled.passCount, tr("passes"));
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%d %s", s.compiled.textureReads, tr("texture reads"));
        if (s.compiled.usesPrevious) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", tr("uses the previous frame"));
        }
        if (s.graph.mode == GraphMode::Transition) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s %s", tr("Name in the transition list:"), transitionClipName(s.stem).c_str());
        }
        if (s.graph.mode == GraphMode::Source) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s Shader: %s", tr("Name in the Library:"), s.stem.c_str());
        }
        if (s.graph.mode == GraphMode::Mixer) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", tr("Choose it in the Blend list of a layer."));
        }
    }
    if (!s.status.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.35f, 1.0f), "%s", s.status.c_str());
    } else {
        ImGui::TextDisabled("%s", s.graph == s.saved ? tr("Saved") : tr("Saving..."));
    }

    commitChanges(s);
    if (s.graph != s.saved) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsAnyItemActive()) {
            s.saveTimer = 0.0;
        } else {
            s.saveTimer += static_cast<double>(ImGui::GetIO().DeltaTime);
            if (s.saveTimer >= kSaveDelay) {
                writeCurrent(s);
            }
        }
    }

    if (!s.syncName.empty() || s.syncTransitions) {
        syncNodeEffects(s.syncName);
        s.syncName.clear();
        s.syncTransitions = false;
    }
    ImGui::End();
}

}
