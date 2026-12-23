#include "app/graph_canvas.hpp"
#include "app/canvas_tools.hpp"
#include "app/shortcut_keys.hpp"

#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

constexpr float kDragThreshold = 3.0f;
constexpr float kPortReach = 9.0f;
constexpr float kResizeHandle = 14.0f;
constexpr size_t kSearchShown = 14;

struct Camera {
    ImVec2 origin{0.0f, 0.0f};
    ImVec2 pan{0.0f, 0.0f};
    float k = 1.0f;
    float zoom = 1.0f;

    ImVec2 toScreen(float x, float y) const { return ImVec2(origin.x + pan.x + x * k, origin.y + pan.y + y * k); }
    ImVec2 toCanvas(const ImVec2& p) const { return ImVec2((p.x - origin.x - pan.x) / k, (p.y - origin.y - pan.y) / k); }
};

ImU32 withAlpha(ImU32 colour, float alpha) {
    ImVec4 value = ImGui::ColorConvertU32ToFloat4(colour);
    value.w *= alpha;
    return ImGui::ColorConvertFloat4ToU32(value);
}

float distanceBetween(const ImVec2& a, const ImVec2& b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

ImVec2 inputPin(const Camera& cam, const CanvasNodeView& node, int port) {
    return cam.toScreen(node.x, node.y + kCanvasTitleHeight + kCanvasSubtitleHeight + (static_cast<float>(port) + 0.5f) * kCanvasRowHeight);
}

ImVec2 outputPin(const Camera& cam, const CanvasNodeView& node) {
    return cam.toScreen(node.x + kCanvasNodeWidth, node.y + kCanvasTitleHeight + kCanvasSubtitleHeight + 0.5f * kCanvasRowHeight);
}

bool insideNode(const Camera& cam, const CanvasNodeView& node, const ImVec2& mouse) {
    const ImVec2 a = cam.toScreen(node.x, node.y);
    const ImVec2 b = cam.toScreen(node.x + kCanvasNodeWidth, node.y + canvasNodeHeight(node.inputs.size()));
    return mouse.x >= a.x && mouse.x <= b.x && mouse.y >= a.y && mouse.y <= b.y;
}

int nodeAt(const Camera& cam, const CanvasModel& model, const ImVec2& mouse) {
    for (int i = static_cast<int>(model.nodes.size()) - 1; i >= 0; --i) {
        if (insideNode(cam, model.nodes[static_cast<size_t>(i)], mouse)) {
            return i;
        }
    }
    return -1;
}

struct PortHit {
    int node = -1;
    int port = 0;
    bool output = false;
};

PortHit portAt(const Camera& cam, const CanvasModel& model, const ImVec2& mouse) {
    const float reach = kPortReach * cam.k;
    for (int i = static_cast<int>(model.nodes.size()) - 1; i >= 0; --i) {
        const CanvasNodeView& node = model.nodes[static_cast<size_t>(i)];
        if (node.output && distanceBetween(mouse, outputPin(cam, node)) <= reach) {
            return {i, 0, true};
        }
        for (size_t p = 0; p < node.inputs.size(); ++p) {
            if (distanceBetween(mouse, inputPin(cam, node, static_cast<int>(p))) <= reach) {
                return {i, static_cast<int>(p), false};
            }
        }
    }
    return {};
}

int commentHeaderAt(const Camera& cam, const std::vector<GraphComment>& comments, const ImVec2& mouse) {
    for (size_t i = comments.size(); i > 0; --i) {
        const GraphComment& c = comments[i - 1];
        const ImVec2 a = cam.toScreen(c.x, c.y);
        const ImVec2 b = cam.toScreen(c.x + c.w, c.y + kCanvasTitleHeight);
        if (mouse.x >= a.x && mouse.x <= b.x && mouse.y >= a.y && mouse.y <= b.y) {
            return c.id;
        }
    }
    return 0;
}

int commentHandleAt(const Camera& cam, const std::vector<GraphComment>& comments, const ImVec2& mouse) {
    const float reach = kResizeHandle * std::max(cam.k, 0.6f);
    for (size_t i = comments.size(); i > 0; --i) {
        const GraphComment& c = comments[i - 1];
        const ImVec2 corner = cam.toScreen(c.x + c.w, c.y + c.h);
        if (mouse.x >= corner.x - reach && mouse.x <= corner.x && mouse.y >= corner.y - reach && mouse.y <= corner.y) {
            return c.id;
        }
    }
    return 0;
}

int edgeAt(const Camera& cam, const CanvasModel& model, const ImVec2& mouse, float reach, int skip) {
    int best = -1;
    float nearest = reach;
    for (size_t i = 0; i < model.edges.size(); ++i) {
        const CanvasEdgeView& edge = model.edges[i];
        if (edge.from < 0 || edge.to < 0 || edge.from == skip || edge.to == skip || static_cast<size_t>(edge.from) >= model.nodes.size() || static_cast<size_t>(edge.to) >= model.nodes.size()) {
            continue;
        }
        const float away = wireDistance(outputPin(cam, model.nodes[static_cast<size_t>(edge.from)]), inputPin(cam, model.nodes[static_cast<size_t>(edge.to)], edge.port), cam.k, mouse);
        if (away < nearest) {
            nearest = away;
            best = static_cast<int>(i);
        }
    }
    return best;
}

bool insertable(const CanvasModel& model, int node) {
    if (node < 0 || static_cast<size_t>(node) >= model.nodes.size() || model.nodes[static_cast<size_t>(node)].inputs.empty() || !model.nodes[static_cast<size_t>(node)].output) {
        return false;
    }
    return std::none_of(model.edges.begin(), model.edges.end(), [node](const CanvasEdgeView& edge) { return edge.from == node || edge.to == node; });
}

void drawEdge(ImDrawList* list, const ImVec2& from, const ImVec2& to, ImU32 colour, float thickness, float k) {
    const float reach = std::max(40.0f * k, std::fabs(to.x - from.x) * 0.5f);
    list->AddBezierCubic(from, ImVec2(from.x + reach, from.y), ImVec2(to.x - reach, to.y), to, colour, thickness);
}

void selectOnly(CanvasState& s, int node) {
    s.nodes.clear();
    s.comments.clear();
    if (node >= 0) {
        s.nodes.push_back(node);
    }
}

void toggle(std::vector<int>& list, int value) {
    const auto it = std::find(list.begin(), list.end(), value);
    if (it == list.end()) {
        list.push_back(value);
    } else {
        list.erase(it);
    }
}

void beginChange(const std::function<void()>& before, bool& started) {
    if (!started) {
        started = true;
        if (before) {
            before();
        }
    }
}

void fire(const std::function<void()>& before) {
    if (before) {
        before();
    }
}

void applyZoom(CanvasState& s, const ImVec2& local, float target) {
    const float current = std::clamp(s.zoom, kCanvasZoomMin, kCanvasZoomMax);
    const float next = std::clamp(target, kCanvasZoomMin, kCanvasZoomMax);
    if (next == current) {
        return;
    }
    const float ratio = next / current;
    s.pan.x = local.x - (local.x - s.pan.x) * ratio;
    s.pan.y = local.y - (local.y - s.pan.y) * ratio;
    s.zoom = next;
}

void startDrag(CanvasState& s, const CanvasModel& model, const std::vector<GraphComment>& comments, const ImVec2& mouse) {
    s.dragging = true;
    s.dragStarted = false;
    s.dragMouse = mouse;
    s.dragNodes.clear();
    s.dragComments.clear();
    std::vector<int> carried = s.nodes;
    for (int id : s.comments) {
        const GraphComment* comment = findGraphComment(comments, id);
        if (!comment) {
            continue;
        }
        s.dragComments.push_back({id, ImVec2(comment->x, comment->y)});
        for (size_t i = 0; i < model.nodes.size(); ++i) {
            const CanvasNodeView& node = model.nodes[i];
            if (commentCoversRect(*comment, node.x, node.y, kCanvasNodeWidth, canvasNodeHeight(node.inputs.size())) && !canvasSelected(carried, static_cast<int>(i))) {
                carried.push_back(static_cast<int>(i));
            }
        }
    }
    for (int index : carried) {
        if (index >= 0 && static_cast<size_t>(index) < model.nodes.size()) {
            s.dragNodes.push_back({index, ImVec2(model.nodes[static_cast<size_t>(index)].x, model.nodes[static_cast<size_t>(index)].y)});
        }
    }
}

void drawComments(ImDrawList* list, const Camera& cam, const CanvasState& s, const std::vector<GraphComment>& comments) {
    drawCanvasComments(list, cam.origin, cam.pan, cam.k, cam.zoom, comments, s.comments);
}

void drawNodes(ImDrawList* list, const Camera& cam, const CanvasState& s, const CanvasModel& model, const ImVec2& mouse, bool interactive) {
    ImFont* font = ImGui::GetFont();
    const float fontSize = ImGui::GetFontSize() * cam.zoom;
    const float k = cam.k;
    for (size_t i = 0; i < model.nodes.size(); ++i) {
        const CanvasNodeView& node = model.nodes[i];
        const ImVec2 a = cam.toScreen(node.x, node.y);
        const ImVec2 b = cam.toScreen(node.x + kCanvasNodeWidth, node.y + canvasNodeHeight(node.inputs.size()));
        const float rounding = 6.0f * k;
        const bool selected = canvasSelected(s.nodes, static_cast<int>(i));
        list->AddRectFilled(a, b, IM_COL32(32, 32, 36, 245), rounding);
        list->AddRectFilled(a, ImVec2(b.x, a.y + kCanvasTitleHeight * k), node.accent, rounding, ImDrawFlags_RoundCornersTop);
        list->PushClipRect(a, b, true);
        list->AddText(font, fontSize, ImVec2(a.x + 8.0f * k, a.y + (kCanvasTitleHeight * k - fontSize) * 0.5f), IM_COL32(245, 245, 245, 255), node.title.c_str());
        list->AddText(font, fontSize * 0.9f, ImVec2(a.x + 8.0f * k, a.y + kCanvasTitleHeight * k + 1.0f * k), IM_COL32(170, 170, 178, 255), node.subtitle.c_str());
        list->PopClipRect();
        if (node.bypass) {
            drawBypassMark(list, a, b, k, kCanvasTitleHeight, fontSize, 8.0f);
        }
        if (node.severity >= 2) {
            list->AddRect(a, b, IM_COL32(235, 70, 70, 255), rounding, 0, 2.0f);
        } else if (node.severity == 1) {
            list->AddRect(a, b, IM_COL32(240, 180, 60, 255), rounding, 0, 2.0f);
        } else if (selected) {
            list->AddRect(a, b, ImGui::GetColorU32(ui::kAccent), rounding, 0, 2.0f);
        } else {
            list->AddRect(a, b, ui::kHighContrast ? IM_COL32(190, 190, 200, 255) : IM_COL32(90, 90, 100, 255), rounding, 0, ui::kHighContrast ? 1.5f : 1.0f);
        }
        if (node.severity > 0 && selected) {
            list->AddRect(ImVec2(a.x - 2.0f * k, a.y - 2.0f * k), ImVec2(b.x + 2.0f * k, b.y + 2.0f * k), ImGui::GetColorU32(ui::kAccent), rounding, 0, 1.5f);
        }
        const float radius = 5.0f * k;
        for (size_t p = 0; p < node.inputs.size(); ++p) {
            const ImVec2 pin = inputPin(cam, node, static_cast<int>(p));
            bool linked = false;
            for (const CanvasEdgeView& edge : model.edges) {
                linked = linked || (edge.to == static_cast<int>(i) && edge.port == static_cast<int>(p));
            }
            const bool close = interactive && distanceBetween(mouse, pin) <= kPortReach * k;
            const ImU32 colour = IM_COL32(190, 190, 190, 255);
            if (linked) {
                list->AddCircleFilled(pin, close ? radius + 1.5f * k : radius, colour);
            } else {
                list->AddCircleFilled(pin, radius, IM_COL32(20, 20, 24, 255));
                list->AddCircle(pin, close ? radius + 1.5f * k : radius, colour, 0, 1.5f);
            }
            list->AddText(font, fontSize, ImVec2(pin.x + 10.0f * k, pin.y - fontSize * 0.5f), ui::kHighContrast ? IM_COL32(255, 255, 255, 255) : IM_COL32(205, 205, 205, 255), node.inputs[p].c_str());
        }
        if (node.output) {
            const ImVec2 pin = outputPin(cam, node);
            const bool close = interactive && distanceBetween(mouse, pin) <= kPortReach * k;
            list->AddCircleFilled(pin, close ? radius + 1.5f * k : radius, IM_COL32(230, 170, 90, 255));
        }
        if (!node.note.empty() && node.severity > 0) {
            const float wrap = kCanvasNodeWidth * k * 1.4f;
            list->AddText(font, fontSize * 0.9f, ImVec2(a.x, b.y + 3.0f * k), node.severity >= 2 ? IM_COL32(255, 130, 130, 255) : IM_COL32(255, 205, 110, 255), node.note.c_str(), nullptr, wrap);
        }
    }
}

}

void drawCanvasComments(ImDrawList* list, const ImVec2& origin, const ImVec2& pan, float k, float zoom, const std::vector<GraphComment>& comments, const std::vector<int>& selected) {
    Camera cam;
    cam.origin = origin;
    cam.pan = pan;
    cam.k = k;
    cam.zoom = zoom;
    ImFont* font = ImGui::GetFont();
    const float fontSize = ImGui::GetFontSize() * zoom;
    for (const GraphComment& c : comments) {
        const ImVec2 a = cam.toScreen(c.x, c.y);
        const ImVec2 b = cam.toScreen(c.x + c.w, c.y + c.h);
        const bool chosen = canvasSelected(selected, c.id);
        list->AddRectFilled(a, b, commentColour(c.colour, 0.16f), 6.0f * k);
        list->AddRectFilled(a, ImVec2(b.x, a.y + kCanvasTitleHeight * k), commentColour(c.colour, 0.42f), 6.0f * k, ImDrawFlags_RoundCornersTop);
        list->AddRect(a, b, chosen ? ImGui::GetColorU32(ui::kAccent) : commentColour(c.colour, 0.9f), 6.0f * k, 0, chosen ? 2.0f : 1.0f);
        list->PushClipRect(a, b, true);
        list->AddText(font, fontSize, ImVec2(a.x + 8.0f * k, a.y + (kCanvasTitleHeight * k - fontSize) * 0.5f), IM_COL32(245, 245, 245, 255), c.text.c_str(), nullptr, std::max(c.w * k - 16.0f * k, 20.0f));
        list->PopClipRect();
        const float h = kResizeHandle * k * 0.6f;
        list->AddTriangleFilled(ImVec2(b.x, b.y - h), ImVec2(b.x, b.y), ImVec2(b.x - h, b.y), commentColour(c.colour, 0.9f));
    }
}

int canvasCommentHeaderAt(const ImVec2& origin, const ImVec2& pan, float k, const std::vector<GraphComment>& comments, const ImVec2& mouse) {
    Camera cam;
    cam.origin = origin;
    cam.pan = pan;
    cam.k = k;
    return commentHeaderAt(cam, comments, mouse);
}

int canvasCommentHandleAt(const ImVec2& origin, const ImVec2& pan, float k, const std::vector<GraphComment>& comments, const ImVec2& mouse) {
    Camera cam;
    cam.origin = origin;
    cam.pan = pan;
    cam.k = k;
    return commentHandleAt(cam, comments, mouse);
}

float canvasNodeHeight(size_t inputs) {
    const float rows = static_cast<float>(std::max<size_t>(inputs, 1));
    return kCanvasTitleHeight + kCanvasSubtitleHeight + rows * kCanvasRowHeight + kCanvasNodePadding;
}

bool canvasSelected(const std::vector<int>& list, int value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}

ImU32 commentColour(int colour, float alpha) {
    static const ImU32 palette[kCommentColours] = {
        IM_COL32(120, 140, 180, 255), IM_COL32(110, 180, 130, 255), IM_COL32(220, 170, 80, 255),
        IM_COL32(210, 100, 100, 255), IM_COL32(170, 120, 210, 255), IM_COL32(130, 130, 130, 255)};
    return withAlpha(palette[std::clamp(colour, 0, kCommentColours - 1)], alpha);
}

void canvasFit(CanvasState& state, const CanvasModel& model, const std::vector<GraphComment>& comments) {
    float minX = FLT_MAX;
    float minY = FLT_MAX;
    float maxX = -FLT_MAX;
    float maxY = -FLT_MAX;
    for (const CanvasNodeView& node : model.nodes) {
        minX = std::min(minX, node.x);
        minY = std::min(minY, node.y);
        maxX = std::max(maxX, node.x + kCanvasNodeWidth);
        maxY = std::max(maxY, node.y + canvasNodeHeight(node.inputs.size()));
    }
    for (const GraphComment& c : comments) {
        minX = std::min(minX, c.x);
        minY = std::min(minY, c.y);
        maxX = std::max(maxX, c.x + c.w);
        maxY = std::max(maxY, c.y + c.h);
    }
    if (minX > maxX || state.size.x < 40.0f || state.size.y < 40.0f) {
        state.pan = ImVec2(40.0f, 40.0f);
        state.zoom = 1.0f;
        return;
    }
    const float base = std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.5f);
    const float width = std::max(maxX - minX, 1.0f);
    const float height = std::max(maxY - minY, 1.0f);
    const float fit = std::min((state.size.x - 60.0f) / (width * base), (state.size.y - 60.0f) / (height * base));
    state.zoom = std::clamp(fit, kCanvasZoomMin, 1.0f);
    const float k = base * state.zoom;
    state.pan = ImVec2((state.size.x - width * k) * 0.5f - minX * k, (state.size.y - height * k) * 0.5f - minY * k);
}

CanvasOutput drawGraphCanvas(const char* id, CanvasState& s, const CanvasModel& model, std::vector<GraphComment>& comments, const ImVec2& size, const std::function<void()>& beforeChange) {
    CanvasOutput out;
    ImGui::PushID(id);
    ImGui::InvisibleButton("##canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
    const ImVec2 cmin = ImGui::GetItemRectMin();
    const ImVec2 cmax = ImGui::GetItemRectMax();
    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 mouse = io.MousePos;

    s.nodes.erase(std::remove_if(s.nodes.begin(), s.nodes.end(), [&](int v) { return v < 0 || static_cast<size_t>(v) >= model.nodes.size(); }), s.nodes.end());
    s.comments.erase(std::remove_if(s.comments.begin(), s.comments.end(), [&](int v) { return !findGraphComment(comments, v); }), s.comments.end());

    s.size = ImVec2(cmax.x - cmin.x, cmax.y - cmin.y);
    s.origin = cmin;
    s.zoom = std::clamp(s.zoom, kCanvasZoomMin, kCanvasZoomMax);
    const float base = std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.5f);
    if (s.fitRequest) {
        canvasFit(s, model, comments);
        s.fitRequest = false;
    }
    Camera cam;
    cam.origin = cmin;
    cam.pan = s.pan;
    cam.zoom = s.zoom;
    cam.k = base * s.zoom;

    const auto commit = [&]() { out.selectionChanged = true; };
    const bool overlay = ImGui::IsItemHovered() && s.overview && !model.nodes.empty() && overviewHovered(cmin, cmax, cam.k, cam.zoom);
    const bool hovered = ImGui::IsItemHovered() && !overlay && !s.overviewDrag;
    if (s.showNode >= 0 && static_cast<size_t>(s.showNode) < model.nodes.size()) {
        const CanvasNodeView& shown = model.nodes[static_cast<size_t>(s.showNode)];
        s.pan = ImVec2(s.size.x * 0.5f - (shown.x + kCanvasNodeWidth * 0.5f) * cam.k, s.size.y * 0.5f - (shown.y + canvasNodeHeight(shown.inputs.size()) * 0.5f) * cam.k);
        cam.pan = s.pan;
        s.showNode = -1;
    }

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const PortHit port = portAt(cam, model, mouse);
        const int handle = commentHandleAt(cam, comments, mouse);
        const int node = nodeAt(cam, model, mouse);
        const int header = commentHeaderAt(cam, comments, mouse);
        if (port.node >= 0) {
            s.linking = true;
            s.linkMoved = false;
            s.linkStart = mouse;
            s.pickedTo = -1;
            if (port.output) {
                s.linkFromOutput = true;
                s.linkNode = port.node;
                s.linkPort = 0;
            } else {
                int source = -1;
                for (const CanvasEdgeView& edge : model.edges) {
                    if (edge.to == port.node && edge.port == port.port) {
                        source = edge.from;
                    }
                }
                if (source >= 0) {
                    s.linkFromOutput = true;
                    s.linkNode = source;
                    s.linkPort = 0;
                    s.pickedTo = port.node;
                    s.pickedPort = port.port;
                } else {
                    s.linkFromOutput = false;
                    s.linkNode = port.node;
                    s.linkPort = port.port;
                }
            }
        } else if (handle != 0 && node < 0) {
            s.resizing = true;
            s.resizeStarted = false;
            s.resizeComment = handle;
            s.resizeMouse = mouse;
            const GraphComment* c = findGraphComment(comments, handle);
            s.resizeOrigin = c ? ImVec2(c->w, c->h) : ImVec2(0.0f, 0.0f);
            s.comments = {handle};
            s.nodes.clear();
            commit();
        } else if (node >= 0) {
            if (io.KeyCtrl || io.KeyShift) {
                toggle(s.nodes, node);
            } else if (!canvasSelected(s.nodes, node)) {
                selectOnly(s, node);
            }
            commit();
            if (canvasSelected(s.nodes, node)) {
                startDrag(s, model, comments, mouse);
            }
        } else if (header != 0) {
            if (io.KeyCtrl || io.KeyShift) {
                toggle(s.comments, header);
            } else if (!canvasSelected(s.comments, header)) {
                s.nodes.clear();
                s.comments = {header};
            }
            commit();
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                s.openCommentEdit = true;
                s.editComment = header;
                const GraphComment* c = findGraphComment(comments, header);
                std::snprintf(s.commentText, sizeof(s.commentText), "%s", c ? c->text.c_str() : "");
            } else if (canvasSelected(s.comments, header)) {
                startDrag(s, model, comments, mouse);
            }
        } else if (io.KeyShift) {
            s.boxing = true;
            s.boxStart = mouse;
        } else {
            if (!io.KeyCtrl) {
                s.nodes.clear();
                s.comments.clear();
                commit();
            }
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && model.canAdd) {
                s.openAdd = true;
                s.menuAt = cam.toCanvas(mouse);
                s.addFrom = -1;
                s.addEdge = edgeAt(cam, model, mouse, 8.0f, -1);
                s.query[0] = 0;
            } else {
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
        const int node = nodeAt(cam, model, mouse);
        const int header = commentHeaderAt(cam, comments, mouse);
        if (node >= 0) {
            if (!canvasSelected(s.nodes, node)) {
                selectOnly(s, node);
                commit();
            }
            s.menuNode = node;
            s.openNodeMenu = true;
        } else if (header != 0) {
            if (!canvasSelected(s.comments, header)) {
                s.nodes.clear();
                s.comments = {header};
                commit();
            }
            s.menuComment = header;
            s.openCommentMenu = true;
        } else {
            s.menuAt = cam.toCanvas(mouse);
            s.addFrom = -1;
            s.addEdge = edgeAt(cam, model, mouse, 8.0f, -1);
            s.query[0] = 0;
            s.openAdd = true;
        }
    }
    if (hovered && io.MouseWheel != 0.0f) {
        if (io.KeyCtrl) {
            applyZoom(s, ImVec2(mouse.x - cmin.x, mouse.y - cmin.y), s.zoom * std::pow(1.1f, io.MouseWheel));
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
    if (s.dragging) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            if (s.insertEdge >= 0 && static_cast<size_t>(s.insertEdge) < model.edges.size() && s.dragNodes.size() == 1) {
                out.insertNode = s.dragNodes.front().first;
                out.insertInto = model.edges[static_cast<size_t>(s.insertEdge)];
            }
            s.insertEdge = -1;
            s.dragging = false;
        } else {
            const ImVec2 delta(mouse.x - s.dragMouse.x, mouse.y - s.dragMouse.y);
            if (!s.dragStarted && distanceBetween(mouse, s.dragMouse) > kDragThreshold) {
                beginChange(beforeChange, s.dragStarted);
            }
            if (s.dragStarted) {
                const bool snap = s.snap && !io.KeyAlt;
                for (const auto& item : s.dragNodes) {
                    const float x = item.second.x + delta.x / cam.k;
                    const float y = item.second.y + delta.y / cam.k;
                    out.moves.push_back({item.first, std::clamp(snap ? snapCanvas(x) : x, -kCanvasLimit, kCanvasLimit), std::clamp(snap ? snapCanvas(y) : y, -kCanvasLimit, kCanvasLimit)});
                }
                s.insertEdge = s.dragNodes.size() == 1 && s.dragComments.empty() && insertable(model, s.dragNodes.front().first) ? edgeAt(cam, model, mouse, 14.0f, s.dragNodes.front().first) : -1;
                for (const auto& item : s.dragComments) {
                    GraphComment* c = findGraphComment(comments, item.first);
                    if (c) {
                        c->x = std::clamp(item.second.x + delta.x / cam.k, -kCanvasLimit, kCanvasLimit);
                        c->y = std::clamp(item.second.y + delta.y / cam.k, -kCanvasLimit, kCanvasLimit);
                        out.commentsChanged = true;
                    }
                }
            }
        }
    }
    if (s.resizing) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            s.resizing = false;
        } else {
            GraphComment* c = findGraphComment(comments, s.resizeComment);
            if (c) {
                if (!s.resizeStarted && distanceBetween(mouse, s.resizeMouse) > kDragThreshold) {
                    beginChange(beforeChange, s.resizeStarted);
                }
                if (s.resizeStarted) {
                    c->w = s.resizeOrigin.x + (mouse.x - s.resizeMouse.x) / cam.k;
                    c->h = s.resizeOrigin.y + (mouse.y - s.resizeMouse.y) / cam.k;
                    clampComment(*c);
                    out.commentsChanged = true;
                }
            } else {
                s.resizing = false;
            }
        }
    }
    if (s.boxing) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const ImVec2 a(std::min(s.boxStart.x, mouse.x), std::min(s.boxStart.y, mouse.y));
            const ImVec2 b(std::max(s.boxStart.x, mouse.x), std::max(s.boxStart.y, mouse.y));
            if (!io.KeyCtrl) {
                s.nodes.clear();
                s.comments.clear();
            }
            for (size_t i = 0; i < model.nodes.size(); ++i) {
                const ImVec2 na = cam.toScreen(model.nodes[i].x, model.nodes[i].y);
                const ImVec2 nb = cam.toScreen(model.nodes[i].x + kCanvasNodeWidth, model.nodes[i].y + canvasNodeHeight(model.nodes[i].inputs.size()));
                if (nb.x >= a.x && na.x <= b.x && nb.y >= a.y && na.y <= b.y && !canvasSelected(s.nodes, static_cast<int>(i))) {
                    s.nodes.push_back(static_cast<int>(i));
                }
            }
            for (const GraphComment& c : comments) {
                const ImVec2 ca = cam.toScreen(c.x, c.y);
                const ImVec2 cb = cam.toScreen(c.x + c.w, c.y + c.h);
                if (cb.x >= a.x && ca.x <= b.x && cb.y >= a.y && ca.y <= b.y && !canvasSelected(s.comments, c.id)) {
                    s.comments.push_back(c.id);
                }
            }
            s.boxing = false;
            commit();
        }
    }
    if (s.linking) {
        if (distanceBetween(mouse, s.linkStart) > kDragThreshold) {
            s.linkMoved = true;
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            s.linking = false;
            if (s.linkMoved) {
                const PortHit hit = portAt(cam, model, mouse);
                if (s.linkFromOutput) {
                    if (hit.node >= 0 && !hit.output && hit.node != s.linkNode) {
                        const bool same = hit.node == s.pickedTo && hit.port == s.pickedPort;
                        if (!same) {
                            fire(beforeChange);
                            out.linkMade = true;
                            out.linkFrom = s.linkNode;
                            out.linkTo = hit.node;
                            out.linkPort = hit.port;
                        }
                    } else if (hit.node < 0 && nodeAt(cam, model, mouse) < 0) {
                        if (s.pickedTo >= 0) {
                            fire(beforeChange);
                            out.edgeRemoved = true;
                            out.edgeTo = s.pickedTo;
                            out.edgePort = s.pickedPort;
                        } else if (model.canAdd) {
                            s.openAdd = true;
                            s.menuAt = cam.toCanvas(mouse);
                            s.addFrom = s.linkNode;
                            s.addEdge = -1;
                            s.query[0] = 0;
                        }
                    }
                } else if (hit.node >= 0 && hit.output && hit.node != s.linkNode) {
                    fire(beforeChange);
                    out.linkMade = true;
                    out.linkFrom = hit.node;
                    out.linkTo = s.linkNode;
                    out.linkPort = s.linkPort;
                }
            }
            s.pickedTo = -1;
        }
    }

    const bool typing = io.WantTextInput;
    if ((focused || hovered) && !typing && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) {
        using shortcuts::Action;
        if (editorShortcutPressed(Action::GraphDelete) || editorShortcutPressed(Action::GraphDeleteAlt)) {
            if (!s.nodes.empty() || !s.comments.empty()) {
                fire(beforeChange);
                out.removeNodes = s.nodes;
                for (int cid : s.comments) {
                    removeGraphComment(comments, cid);
                }
                if (!s.comments.empty()) {
                    out.commentsChanged = true;
                }
                s.comments.clear();
                s.nodes.clear();
                commit();
            }
        }
        if (editorShortcutPressed(Action::GraphCopy)) {
            out.copy = true;
        }
        if (editorShortcutPressed(Action::GraphCut)) {
            out.cut = true;
        }
        if (editorShortcutPressed(Action::GraphPaste)) {
            out.paste = true;
            out.pasteAt = hovered ? cam.toCanvas(mouse) : cam.toCanvas(ImVec2(cmin.x + s.size.x * 0.5f, cmin.y + s.size.y * 0.5f));
        }
        if (editorShortcutPressed(Action::GraphDuplicate)) {
            out.duplicate = true;
        }
        if (editorShortcutPressed(Action::NodeFind)) {
            s.openFind = true;
        }
        if (editorShortcutPressed(Action::NodeBypass)) {
            out.bypassNodes = s.nodes;
        }
        if (editorShortcutPressed(Action::GraphSelectAll)) {
            s.nodes.clear();
            for (size_t i = 0; i < model.nodes.size(); ++i) {
                s.nodes.push_back(static_cast<int>(i));
            }
            s.comments.clear();
            for (const GraphComment& c : comments) {
                s.comments.push_back(c.id);
            }
            commit();
        }
        if (editorShortcutPressed(Action::GraphUndo)) {
            out.undo = true;
        }
        if (editorShortcutPressed(Action::GraphRedo) || fixedRedoPressed()) {
            out.redo = true;
        }
        const ImVec2 centre(s.size.x * 0.5f, s.size.y * 0.5f);
        if (editorShortcutPressed(Action::GraphZoomIn, true)) {
            applyZoom(s, centre, s.zoom * 1.1f);
        } else if (editorShortcutPressed(Action::GraphZoomOut, true)) {
            applyZoom(s, centre, s.zoom / 1.1f);
        } else if (editorShortcutPressed(Action::GraphZoomReset)) {
            applyZoom(s, centre, 1.0f);
        } else if (editorShortcutPressed(Action::GraphFit)) {
            s.fitRequest = true;
        }
    }

    cam.pan = s.pan;
    cam.zoom = s.zoom;
    cam.k = base * s.zoom;

    ImDrawList* list = ImGui::GetWindowDrawList();
    list->PushClipRect(cmin, cmax, true);
    list->AddRectFilled(cmin, cmax, IM_COL32(18, 18, 21, 255));
    const float grid = 32.0f * cam.k;
    const float startX = std::fmod(s.pan.x, grid);
    const float startY = std::fmod(s.pan.y, grid);
    for (float x = startX; x < cmax.x - cmin.x; x += grid) {
        list->AddLine(ImVec2(cmin.x + x, cmin.y), ImVec2(cmin.x + x, cmax.y), IM_COL32(255, 255, 255, 10));
    }
    for (float y = startY; y < cmax.y - cmin.y; y += grid) {
        list->AddLine(ImVec2(cmin.x, cmin.y + y), ImVec2(cmax.x, cmin.y + y), IM_COL32(255, 255, 255, 10));
    }
    drawComments(list, cam, s, comments);
    for (const CanvasEdgeView& edge : model.edges) {
        if (edge.from < 0 || edge.to < 0 || static_cast<size_t>(edge.from) >= model.nodes.size() || static_cast<size_t>(edge.to) >= model.nodes.size()) {
            continue;
        }
        const CanvasNodeView& from = model.nodes[static_cast<size_t>(edge.from)];
        const CanvasNodeView& to = model.nodes[static_cast<size_t>(edge.to)];
        if (edge.port < 0 || static_cast<size_t>(edge.port) >= to.inputs.size()) {
            continue;
        }
        const bool picked = s.linking && s.pickedTo == edge.to && s.pickedPort == edge.port;
        const bool target = s.insertEdge >= 0 && &edge == &model.edges[static_cast<size_t>(s.insertEdge)];
        drawEdge(list, outputPin(cam, from), inputPin(cam, to, edge.port), target ? IM_COL32(255, 255, 255, 255) : (picked ? IM_COL32(200, 200, 200, 70) : IM_COL32(230, 170, 90, 215)), (target ? 4.0f : 2.0f) * cam.k, cam.k);
    }
    const bool interactive = hovered && !s.panning && !s.dragging && !s.resizing;
    drawNodes(list, cam, s, model, mouse, interactive);
    if (s.linking && s.linkMoved && s.linkNode >= 0 && static_cast<size_t>(s.linkNode) < model.nodes.size()) {
        const CanvasNodeView& node = model.nodes[static_cast<size_t>(s.linkNode)];
        if (s.linkFromOutput) {
            drawEdge(list, outputPin(cam, node), mouse, IM_COL32(255, 255, 255, 200), 2.0f * cam.k, cam.k);
        } else if (static_cast<size_t>(s.linkPort) < node.inputs.size()) {
            drawEdge(list, mouse, inputPin(cam, node, s.linkPort), IM_COL32(255, 255, 255, 200), 2.0f * cam.k, cam.k);
        }
    }
    if (s.boxing) {
        const ImVec2 a(std::min(s.boxStart.x, mouse.x), std::min(s.boxStart.y, mouse.y));
        const ImVec2 b(std::max(s.boxStart.x, mouse.x), std::max(s.boxStart.y, mouse.y));
        list->AddRectFilled(a, b, IM_COL32(255, 140, 30, 30));
        list->AddRect(a, b, IM_COL32(255, 140, 30, 180));
    }
    if (s.overview) {
        std::vector<OverviewItem> items;
        items.reserve(model.nodes.size());
        for (size_t i = 0; i < model.nodes.size(); ++i) {
            const CanvasNodeView& node = model.nodes[i];
            items.push_back({ImVec2(node.x, node.y), ImVec2(node.x + kCanvasNodeWidth, node.y + canvasNodeHeight(node.inputs.size())), node.accent, canvasSelected(s.nodes, static_cast<int>(i))});
        }
        drawOverview(list, items, s.pan, cam.k, cam.zoom, cmin, cmax, s.overviewDrag);
    } else {
        s.overviewDrag = false;
    }
    list->PopClipRect();

    if (interactive && !s.linking) {
        const int node = nodeAt(cam, model, mouse);
        if (node >= 0 && model.nodes[static_cast<size_t>(node)].severity > 0 && !model.nodes[static_cast<size_t>(node)].note.empty()) {
            ImGui::SetTooltip("%s", model.nodes[static_cast<size_t>(node)].note.c_str());
        }
    }

    if (s.openAdd) {
        ImGui::OpenPopup("##canvasAdd");
        s.openAdd = false;
    }
    if (s.openFind) {
        ImGui::OpenPopup("##canvasFind");
        s.openFind = false;
        s.findText[0] = 0;
    }
    if (s.openNodeMenu) {
        ImGui::OpenPopup("##canvasNode");
        s.openNodeMenu = false;
    }
    if (s.openCommentMenu) {
        ImGui::OpenPopup("##canvasComment");
        s.openCommentMenu = false;
    }
    if (s.openCommentEdit) {
        ImGui::OpenPopup("##canvasCommentEdit");
        s.openCommentEdit = false;
    }

    if (ImGui::BeginPopup("##canvasAdd")) {
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(220.0f);
        ImGui::InputTextWithHint("##search", tr("Search..."), s.query, sizeof(s.query));
        const std::string query = s.query;
        std::vector<size_t> shown;
        if (query.empty()) {
            for (size_t i = 0; i < model.addChoices.size() && shown.size() < kSearchShown; ++i) {
                shown.push_back(i);
            }
        } else {
            for (const SearchHit& hit : searchRank(model.addChoices, query, kSearchShown)) {
                shown.push_back(hit.index);
            }
        }
        int chosen = -1;
        ImGui::BeginDisabled(!model.canAdd);
        for (size_t i = 0; i < shown.size(); ++i) {
            if (ImGui::Selectable(model.addChoices[shown[i]].c_str()) || (i == 0 && !query.empty() && ImGui::IsKeyPressed(ImGuiKey_Enter, false))) {
                chosen = static_cast<int>(shown[i]);
            }
        }
        ImGui::EndDisabled();
        if (shown.empty()) {
            ImGui::TextDisabled("%s", tr("Nothing found"));
        }
        if (chosen >= 0) {
            out.addChoice = chosen;
            out.addFrom = s.addFrom;
            out.addAt = s.menuAt;
            if (s.addEdge >= 0 && static_cast<size_t>(s.addEdge) < model.edges.size()) {
                out.addInto = model.edges[static_cast<size_t>(s.addEdge)];
            }
            s.addEdge = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::Separator();
        ImGui::BeginDisabled(!model.canComment);
        if (ImGui::MenuItem(tr("Add a comment"))) {
            fire(beforeChange);
            const int made = addGraphComment(comments, s.menuAt.x, s.menuAt.y, tr("Comment"));
            if (made != 0) {
                s.nodes.clear();
                s.comments = {made};
                out.commentsChanged = true;
                commit();
            }
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!model.canPaste);
        if (ImGui::MenuItem(tr("Paste"))) {
            out.paste = true;
            out.pasteAt = s.menuAt;
        }
        ImGui::EndDisabled();
        if (ImGui::MenuItem(tr("Arrange the nodes"))) {
            out.layout = true;
        }
        if (ImGui::MenuItem(tr("Show everything"))) {
            s.fitRequest = true;
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##canvasNode")) {
        if (ImGui::MenuItem(tr("Copy"))) {
            out.copy = true;
        }
        if (ImGui::MenuItem(tr("Duplicate"))) {
            out.duplicate = true;
        }
        const CanvasNodeView* view = s.menuNode >= 0 && static_cast<size_t>(s.menuNode) < model.nodes.size() ? &model.nodes[static_cast<size_t>(s.menuNode)] : nullptr;
        if (ImGui::MenuItem(tr("Bypass"), editorShortcutText(shortcuts::Action::NodeBypass).c_str(), view != nullptr && view->bypass, view != nullptr && view->canBypass)) {
            out.bypassNodes = s.nodes;
        }
        ImGui::SetItemTooltip("%s", tr("Passes the first input straight to the output, so you can compare with and without this node"));
        if (ImGui::MenuItem(tr("Remove"))) {
            fire(beforeChange);
            out.removeNodes = s.nodes;
            s.nodes.clear();
            commit();
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##canvasFind")) {
        std::vector<std::string> names;
        names.reserve(model.nodes.size());
        for (const CanvasNodeView& node : model.nodes) {
            names.push_back(node.subtitle.empty() ? node.title : node.title + "  " + node.subtitle);
        }
        const int chosen = drawFindList(tr("Find a node in this graph"), s.findText, sizeof(s.findText), names);
        if (chosen >= 0) {
            selectOnly(s, chosen);
            s.showNode = chosen;
            commit();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##canvasComment")) {
        if (ImGui::MenuItem(tr("Edit the text"))) {
            const GraphComment* c = findGraphComment(comments, s.menuComment);
            if (c) {
                s.editComment = c->id;
                utf::copyTo(s.commentText, c->text);
                s.openCommentEdit = true;
            }
        }
        for (int colour = 0; colour < kCommentColours; ++colour) {
            ImGui::PushID(colour);
            const ImVec4 swatch = ImGui::ColorConvertU32ToFloat4(commentColour(colour, 1.0f));
            if (ImGui::ColorButton("##colour", swatch, ImGuiColorEditFlags_NoTooltip, ImVec2(20.0f, 20.0f))) {
                GraphComment* c = findGraphComment(comments, s.menuComment);
                if (c && c->colour != colour) {
                    fire(beforeChange);
                    c->colour = colour;
                    out.commentsChanged = true;
                }
                ImGui::CloseCurrentPopup();
            }
            ImGui::PopID();
            if (colour + 1 < kCommentColours) {
                ImGui::SameLine();
            }
        }
        if (ImGui::MenuItem(tr("Remove"))) {
            fire(beforeChange);
            removeGraphComment(comments, s.menuComment);
            s.comments.clear();
            out.commentsChanged = true;
            commit();
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##canvasCommentEdit")) {
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(260.0f);
        const bool enter = ImGui::InputText("##commentText", s.commentText, sizeof(s.commentText), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        const bool ok = ImGui::Button(tr("OK"));
        if (enter || ok) {
            GraphComment* c = findGraphComment(comments, s.editComment);
            const std::string text = cleanCommentText(s.commentText);
            if (c && c->text != text) {
                fire(beforeChange);
                c->text = text;
                out.commentsChanged = true;
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return out;
}

}
