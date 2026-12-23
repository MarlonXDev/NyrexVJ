#include "check.hpp"

#include "app/canvas_tools.hpp"
#include "app/graph_canvas.hpp"
#include "control/event_graph.hpp"
#include "core/graph_clipboard.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace {

using namespace nvj;

std::string gClipboard;
int gClipboardReads = 0;

const char* readClipboard(ImGuiContext*) {
    ++gClipboardReads;
    return gClipboard.empty() ? nullptr : gClipboard.c_str();
}

void makeContext() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(1000.0f, 700.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.ConfigInputTrickleEventQueue = false;
    io.ConfigMacOSXBehaviors = false;
    ImGui::GetPlatformIO().Platform_GetClipboardTextFn = readClipboard;
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
}

struct Probe {
    CanvasModel model;
    CanvasState state;
    std::vector<GraphComment> comments;
    CanvasOutput last;
    double checked = -1.0e9;
    bool ready = false;
    int befores = 0;

    void frame() {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(900.0f, 600.0f), ImGuiCond_Always);
        ImGui::Begin("Canvas");
        checkPaste("event", checked, ready);
        model.canPaste = ready;
        last = drawGraphCanvas("canvas", state, model, comments, ImVec2(-FLT_MIN, 500.0f), [this]() { ++befores; });
        ImGui::End();
        ImGui::Render();
        for (const CanvasMove& move : last.moves) {
            model.nodes[static_cast<size_t>(move.node)].x = move.x;
            model.nodes[static_cast<size_t>(move.node)].y = move.y;
        }
    }

    void frames(int count) {
        for (int i = 0; i < count; ++i) {
            frame();
        }
    }

    ImVec2 screen(float x, float y) const {
        const float k = std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.5f) * state.zoom;
        return ImVec2(state.origin.x + state.pan.x + x * k, state.origin.y + state.pan.y + y * k);
    }

    void point(const ImVec2& at) {
        ImGui::GetIO().AddMousePosEvent(at.x, at.y);
        frame();
    }

    void button(int which, bool down) {
        ImGui::GetIO().AddMouseButtonEvent(which, down);
        frame();
    }

    void menu(float x, float y) {
        point(screen(x, y));
        button(ImGuiMouseButton_Right, true);
        button(ImGuiMouseButton_Right, false);
    }

    void closeMenu() {
        point(screen(40.0f, 600.0f));
        button(ImGuiMouseButton_Left, true);
        button(ImGuiMouseButton_Left, false);
        frames(3);
    }
};

CanvasNodeView nodeAt(const char* title, float x, float y, size_t inputs) {
    CanvasNodeView view;
    view.title = title;
    view.subtitle = "a node";
    view.x = x;
    view.y = y;
    for (size_t i = 0; i < inputs; ++i) {
        view.inputs.push_back("Event");
    }
    return view;
}

bool menuOpen() {
    return ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
}

Probe twoNodes() {
    Probe probe;
    probe.model.nodes.push_back(nodeAt("Event", 0.0f, 0.0f, 0));
    probe.model.nodes.push_back(nodeAt("Delay", 320.0f, 96.0f, 1));
    probe.model.addChoices = {"Event", "Delay"};
    probe.frames(3);
    return probe;
}

ImVec2 outputOf(const Probe& probe, size_t node) {
    const CanvasNodeView& view = probe.model.nodes[node];
    return probe.screen(view.x + kCanvasNodeWidth, view.y + kCanvasTitleHeight + kCanvasSubtitleHeight + 0.5f * kCanvasRowHeight);
}

ImVec2 inputOf(const Probe& probe, size_t node, int port) {
    const CanvasNodeView& view = probe.model.nodes[node];
    return probe.screen(view.x, view.y + kCanvasTitleHeight + kCanvasSubtitleHeight + (static_cast<float>(port) + 0.5f) * kCanvasRowHeight);
}

void testClipboardIsReadForAMenuOnly() {
    EventGraph graph;
    addEventNode(graph, EventNodeType::Event);
    gClipboard = copyEventFragment(graph, {graph.nodes[0].id}, {});
    gClipboardReads = 0;
    Probe probe = twoNodes();
    probe.frames(120);
    CHECK(gClipboardReads == 0);

    probe.menu(40.0f, 260.0f);
    probe.frames(120);
    CHECK(menuOpen());
    CHECK(gClipboardReads == 1);
    CHECK(probe.ready);
    probe.closeMenu();
    probe.frames(120);
    CHECK(!menuOpen());
    CHECK(gClipboardReads == 1);

    gClipboard = "a line of text";
    probe.menu(60.0f, 280.0f);
    probe.frames(10);
    CHECK(menuOpen());
    CHECK(gClipboardReads == 2);
    CHECK(!probe.ready);
    probe.closeMenu();

    gClipboard.clear();
    probe.menu(40.0f, 260.0f);
    probe.frames(3);
    CHECK(menuOpen());
    CHECK(gClipboardReads == 3);
    CHECK(!probe.ready);
    probe.closeMenu();
    CHECK(!menuOpen());
}

void testMouse() {
    Probe probe = twoNodes();
    probe.point(probe.screen(400.0f, 108.0f));
    probe.button(ImGuiMouseButton_Left, true);
    CHECK(probe.state.nodes == std::vector<int>{1});
    probe.point(probe.screen(441.0f, 143.0f));
    probe.frame();
    probe.button(ImGuiMouseButton_Left, false);
    CHECK(probe.model.nodes[1].x == 368.0f);
    CHECK(probe.model.nodes[1].y == 128.0f);
    CHECK(probe.model.nodes[0].x == 0.0f);
    CHECK(probe.befores == 1);

    probe.point(outputOf(probe, 0));
    probe.button(ImGuiMouseButton_Left, true);
    probe.point(inputOf(probe, 1, 0));
    probe.button(ImGuiMouseButton_Left, false);
    CHECK(probe.last.linkMade);
    CHECK(probe.last.linkFrom == 0);
    CHECK(probe.last.linkTo == 1);
    CHECK(probe.last.linkPort == 0);

    probe.model.edges.push_back({0, 1, 0});
    probe.point(inputOf(probe, 1, 0));
    probe.button(ImGuiMouseButton_Left, true);
    probe.point(probe.screen(300.0f, 380.0f));
    probe.button(ImGuiMouseButton_Left, false);
    CHECK(probe.last.edgeRemoved);
    CHECK(probe.last.edgeTo == 1);
    CHECK(probe.last.edgePort == 0);

    ImGui::GetIO().AddKeyEvent(ImGuiMod_Shift, true);
    probe.point(probe.screen(-20.0f, -20.0f));
    probe.button(ImGuiMouseButton_Left, true);
    probe.point(probe.screen(600.0f, 300.0f));
    probe.button(ImGuiMouseButton_Left, false);
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Shift, false);
    probe.frame();
    CHECK(probe.state.nodes == (std::vector<int>{0, 1}));

    ImGui::GetIO().AddKeyEvent(ImGuiKey_Delete, true);
    probe.frame();
    CHECK(probe.last.removeNodes == (std::vector<int>{0, 1}));
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Delete, false);
    probe.frame();
}

void testFullEventGraph() {
    EventGraph graph;
    for (size_t i = 0; i < kEventMaxNodes; ++i) {
        addEventNode(graph, i == 0 ? EventNodeType::Event : EventNodeType::Condition);
        if (i > 0) {
            graph.nodes[i].in[0] = graph.nodes[i - 1].id;
            graph.nodes[i].in[1] = graph.nodes[0].id;
        }
    }
    eventAutoLayout(graph, true);
    Probe probe;
    for (size_t i = 0; i < graph.nodes.size(); ++i) {
        CanvasNodeView view = nodeAt("Condition", graph.nodes[i].x, graph.nodes[i].y, i == 0 ? 0 : 2);
        view.severity = 2;
        view.note = "The input of this node is open";
        probe.model.nodes.push_back(view);
        for (int slot = 0; i > 0 && slot < 2; ++slot) {
            probe.model.edges.push_back({slot == 0 ? static_cast<int>(i) - 1 : 0, static_cast<int>(i), slot});
        }
    }
    probe.state.fitRequest = true;
    probe.point(ImVec2(400.0f, 300.0f));
    std::vector<double> spent;
    for (int i = 0; i < 200; ++i) {
        const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        probe.frame();
        spent.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    std::nth_element(spent.begin(), spent.begin() + 100, spent.end());
    const int vertices = ImGui::GetDrawData()->TotalVtxCount;
    std::printf("event canvas with %zu nodes: %.3f ms and %d vertices in a frame\n", graph.nodes.size(), spent[100], vertices);
    CHECK(graph.nodes.size() == 64);
    CHECK(probe.model.edges.size() == 126);
    CHECK(spent[100] < 8.0);
    CHECK(vertices > 2000);
    CHECK(vertices < 40000);
}

}

int main() {
    makeContext();
    testClipboardIsReadForAMenuOnly();
    testMouse();
    testFullEventGraph();
    ImGui::DestroyContext();
    return testing::finish();
}
