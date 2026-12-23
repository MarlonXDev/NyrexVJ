#include "app/app.hpp"
#include "app/creator.hpp"
#include "app/graph_canvas.hpp"
#include "app/id_audit.hpp"
#include "app/node_editor.hpp"
#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "core/node_edit.hpp"
#include "core/node_files.hpp"
#include "core/node_transition.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/transition_library.hpp"
#include "scene3d/geometry_examples.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;

constexpr float kDoubleClickSeconds = 3600.0f;
constexpr int kPatience = 60;

struct NodesTestState {
    std::unique_ptr<Composition> saved;
    float doubleClickTime = 0.3f;
    int macro = -1;
    int half = -1;
    int picture = -1;
    int hue = -1;
    int output = -1;
    int uv = -1;
    size_t nodes = 0;
    size_t links = 0;
    std::vector<fs::path> made;
};

float canvasScale(float zoom) {
    return std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.5f) * zoom;
}

ImVec2 onNodeCanvas(const NodeEditorState& s, float x, float y) {
    const float k = canvasScale(s.zoom);
    return ImVec2(s.canvasOrigin.x + s.pan.x + x * k, s.canvasOrigin.y + s.pan.y + y * k);
}

ImVec2 nodeRow(const NodeEditorState& s, int id, int row, float across) {
    const GraphNode* node = s.graph.find(id);
    if (node == nullptr) {
        return ImVec2(0.0f, 0.0f);
    }
    return onNodeCanvas(s, node->x + kNodeWidth * across, node->y + kNodeTitleHeight + (static_cast<float>(row) + 0.5f) * kNodeRowHeight);
}

ImVec2 nodeTitle(const NodeEditorState& s, int id) {
    const GraphNode* node = s.graph.find(id);
    return node == nullptr ? ImVec2(0.0f, 0.0f) : onNodeCanvas(s, node->x + kNodeWidth * 0.4f, node->y + kNodeTitleHeight * 0.5f);
}

ImVec2 outputPin(const NodeEditorState& s, int id, int port) {
    const GraphNode* node = s.graph.find(id);
    const NodeSpec* spec = node != nullptr ? findNodeSpec(node->type) : nullptr;
    return spec == nullptr ? ImVec2(0.0f, 0.0f) : nodeRow(s, id, static_cast<int>(spec->inputs.size() + spec->consts.size()) + port, 1.0f);
}

ImVec2 onCanvas(const CanvasState& s, float x, float y) {
    const float k = canvasScale(s.zoom);
    return ImVec2(s.origin.x + s.pan.x + x * k, s.origin.y + s.pan.y + y * k);
}

int nodeOfType(const GraphDocument& graph, const std::string& type) {
    for (const GraphNode& node : graph.nodes) {
        if (node.type == type) {
            return node.id;
        }
    }
    return -1;
}

const ImGuiWindow* shownWindow(const char* name) {
    const ImGuiWindow* window = ImGui::FindWindowByName(name);
    return window != nullptr && window->Active && !window->Hidden ? window : nullptr;
}

std::string numbers(const NodeValue* value) {
    return value == nullptr ? std::string("no value") : formatNodeValue(*value);
}

std::vector<idaudit::Place> placesNamed(const std::string& label, const std::string& window) {
    const std::vector<idaudit::Place> places = idaudit::placesOf(tr(label.c_str()), window);
    return places.empty() ? idaudit::placesOf(label, window) : places;
}

}

void App::buildNodesTest(const std::function<void(const std::string&)>& shot) {
    using Step = ShaderEditorUiTest::Step;
    ShaderEditorUiTest& t = interfaceTest_;
    const auto record = [this](const std::string& name, bool passed, const std::string& detail) {
        const std::string full = "nodes: " + name;
        interfaceTest_.items.push_back({full, detail, passed});
        interfaceTest_.failed += passed ? 0 : 1;
        logLine("Interface UI test " + full + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    };
    const auto add = [&t](std::function<void()> act, int frames, std::function<void()> check = nullptr, std::function<bool()> until = nullptr) {
        Step step;
        step.act = std::move(act);
        step.frames = frames;
        step.until = std::move(until);
        step.check = std::move(check);
        t.steps.push_back(std::move(step));
    };
    const auto expect = [&add, record](const std::string& name, std::function<bool()> holds, std::function<std::string()> detail) {
        add(nullptr, kPatience, [record, name, holds, detail]() { record(name, holds(), detail()); }, holds);
    };
    const auto press = [&add](ImGuiKey key, bool ctrl, bool alt) {
        add([key, ctrl, alt]() {
            ImGuiIO& io = ImGui::GetIO();
            io.AddKeyEvent(ImGuiMod_Ctrl, ctrl);
            io.AddKeyEvent(ImGuiMod_Alt, alt);
            io.AddKeyEvent(key, true);
            io.AddKeyEvent(key, false);
            io.AddKeyEvent(ImGuiMod_Ctrl, false);
            io.AddKeyEvent(ImGuiMod_Alt, false);
        }, 3);
    };
    const auto type = [&add](const std::string& text) {
        add([text]() { ImGui::GetIO().AddInputCharactersUTF8(text.c_str()); }, 2);
    };
    const auto click = [&add](std::function<ImVec2()> where, int button, bool twice) {
        add([where]() {
            const ImVec2 p = where();
            ImGui::GetIO().MouseDoubleClickTime = 0.0f;
            ImGui::GetIO().AddMousePosEvent(p.x, p.y);
        }, 1);
        for (int round = 0; round < (twice ? 2 : 1); ++round) {
            add([button, round]() {
                ImGui::GetIO().MouseDoubleClickTime = round == 0 ? 0.0f : kDoubleClickSeconds;
                ImGui::GetIO().AddMouseButtonEvent(button, true);
                ImGui::GetIO().AddMouseButtonEvent(button, false);
            }, 2);
        }
    };
    const auto drag = [&add](std::function<ImVec2()> from, std::function<ImVec2()> to) {
        const auto start = std::make_shared<ImVec2>();
        const auto end = std::make_shared<ImVec2>();
        add([from, to, start, end]() {
            *start = from();
            *end = to();
            ImGui::GetIO().MouseDoubleClickTime = 0.0f;
            ImGui::GetIO().AddMousePosEvent(start->x, start->y);
        }, 1);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 1);
        for (int i = 1; i <= 3; ++i) {
            add([start, end, i]() {
                const float u = static_cast<float>(i) / 3.0f;
                ImGui::GetIO().AddMousePosEvent(start->x + (end->x - start->x) * u, start->y + (end->y - start->y) * u);
            }, 1);
        }
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 1);
    };
    const auto item = [record](const std::string& label, const std::string& window, size_t index) {
        return [record, label, window, index]() {
            const std::vector<idaudit::Place> places = placesNamed(label, window);
            if (index >= places.size()) {
                record("\"" + label + "\" is on the screen", false, std::to_string(places.size()) + " found");
                return ImVec2(-100.0f, -100.0f);
            }
            return ImVec2(places[index].x, places[index].y);
        };
    };
    const auto wait = [&add](std::function<bool()> until) {
        add(nullptr, kPatience, nullptr, std::move(until));
        add(nullptr, 1);
    };
    const auto choose = [&click, wait, item](const std::string& label, const std::string& window) {
        wait([label, window]() { return !placesNamed(label, window).empty(); });
        click(item(label, window, 0), 0, false);
    };
    const auto openMenu = [&add, wait, item](const std::string& label, const std::string& window, const std::string& appears) {
        wait([label, window]() { return !placesNamed(label, window).empty(); });
        const auto where = item(label, window, 0);
        add([where]() {
            const ImVec2 p = where();
            ImGui::GetIO().AddMousePosEvent(p.x, p.y);
        }, 1);
        wait([appears]() { return !placesNamed(appears, "##Menu").empty(); });
    };
    const auto closePopups = [&add]() {
        add([]() { ImGui::ClosePopupsExceptModals(); }, 1);
    };

    const auto state = std::make_shared<NodesTestState>();
    add([this, state]() {
        state->saved = std::make_unique<Composition>(engine_.comp);
        state->doubleClickTime = ImGui::GetIO().MouseDoubleClickTime;
        engine_.setResolutionIndex(0);
        settings_.uiScale = 1.0f;
        settings_.uiAutoScale = false;
        shortcuts_.resetAll();
        for (int layer = 0; layer < kLayerCount; ++layer) {
            engine_.clearLayer(layer);
        }
        const int plasma = clipIndexByName("Plasma");
        engine_.comp.layers[0].cells[0] = plasma;
        engine_.trigger(0, 0);
        selectedLayer_ = 0;
        nodes_.reset();
        openNodeEditorNew();
    }, kPatience, nullptr, [this]() { return nodes_ && nodes_->canvasSize.x > 50.0f && nodes_->hasGraph; });
    add([this, state]() {
        NodeEditorState& s = *nodes_;
        state->made.push_back(findGraphPath(graphsFolder(), s.stem));
        GraphDocument graph;
        graph.name = s.graph.name;
        state->macro = graph.addNode("macro", 0.0f, 0.0f);
        state->half = graph.addNode("multiply", 256.0f, 0.0f);
        state->picture = graph.addNode("picture", 256.0f, 144.0f);
        state->hue = graph.addNode("hue", 512.0f, 48.0f);
        state->output = graph.addNode("output", 768.0f, 48.0f);
        state->uv = graph.addNode("uv", 0.0f, 256.0f);
        graph.connect(state->macro, 0, state->half, 0);
        graph.setValue(state->half, 1, 0.5f);
        graph.connect(state->picture, 0, state->hue, 0);
        graph.connect(state->half, 0, state->hue, 1);
        graph.connect(state->hue, 0, state->output, 0);
        s.graph = graph;
        s.pan = ImVec2(40.0f, 40.0f);
        s.zoom = 1.0f;
        s.picked.clear();
        s.selected = -1;
        s.monitorOpen = false;
        s.snap = true;
        engine_.comp.modulators.macros[0] = 0.7f;
        ImGui::SetWindowFocus("###nodeeditor");
    }, 2);
    expect("the wires show the present numbers of a macro and what is made from it", [this, state]() {
        const NodeValue* macro = nodes_->live.output(state->macro, 0);
        const NodeValue* half = nodes_->live.output(state->half, 0);
        return nodes_->compiled.ok && macro != nullptr && half != nullptr && std::fabs(macro->v[0] - 0.7f) < 0.001f && std::fabs(half->v[0] - 0.35f) < 0.001f;
    }, [this, state]() { return numbers(nodes_->live.output(state->macro, 0)) + " and " + numbers(nodes_->live.output(state->half, 0)); });
    add(nullptr, 1, [this, record, state]() { record("a picture has no number of its own on the wire", nodes_->live.output(state->picture, 0) == nullptr, ""); });
    shot("nodes-live-numbers");

    drag([this, state]() { return outputPin(*nodes_, state->uv, 0); }, [this]() { return onNodeCanvas(*nodes_, 330.0f, 330.0f); });
    expect("letting go of a wire on empty space opens the Add menu for that wire", [this, state]() {
        const NodeEditorState& s = *nodes_;
        state->nodes = s.graph.nodes.size();
        return ImGui::IsPopupOpen("##addnode", ImGuiPopupFlags_AnyPopupId) && s.menuLinkNode == state->uv && s.menuLinkFromOutput && !s.menuEverything;
    }, [this]() { return std::to_string(nodes_->menuLinkNode); });
    shot("nodes-add-menu-filtered");
    type("Time");
    add(nullptr, 2, [record]() {
        record("a node without an input is not offered for the end of a wire", idaudit::placesOf("Time", "##Popup").empty(), std::to_string(idaudit::placesOf("Time", "##Popup").size()));
    });
    shot("nodes-add-menu-search");
    choose("Also show nodes that do not fit", "##Popup");
    expect("the switch in the Add menu shows every node again", [this]() { return nodes_->menuEverything && !idaudit::placesOf("Time", "##Popup").empty(); }, []() { return std::to_string(idaudit::placesOf("Time", "##Popup").size()); });
    choose("Also show nodes that do not fit", "##Popup");
    closePopups();
    drag([this, state]() { return outputPin(*nodes_, state->uv, 0); }, [this]() { return onNodeCanvas(*nodes_, 330.0f, 330.0f); });
    wait([]() { return ImGui::IsPopupOpen("##addnode", ImGuiPopupFlags_AnyPopupId); });
    type("Sample Picture");
    press(ImGuiKey_Enter, false, false);
    expect("Enter adds the first node that fits and connects it", [this, state]() {
        const NodeEditorState& s = *nodes_;
        const int made = nodeOfType(s.graph, "sample");
        const GraphLink* link = made >= 0 ? s.graph.linkInto(made, 0) : nullptr;
        return s.graph.nodes.size() == state->nodes + 1 && link != nullptr && link->fromNode == state->uv;
    }, [this]() { return std::to_string(nodes_->graph.nodes.size()) + " nodes"; });

    click([this, state]() { return nodeTitle(*nodes_, state->half); }, 1, false);
    wait([]() { return !placesNamed("Change into", "##").empty(); });
    shot("nodes-node-menu");
    openMenu("Change into", "##", "Maths");
    openMenu("Maths", "##Menu", "Modulo");
    shot("nodes-change-into");
    choose("Add", "##Menu");
    const auto kindOfHalf = [this, state]() {
        const GraphNode* node = nodes_->graph.find(state->half);
        return node != nullptr ? node->type : std::string("gone");
    };
    expect("Change into makes another kind of node and keeps its wires and values", [this, state, kindOfHalf]() {
        const NodeEditorState& s = *nodes_;
        const GraphLink* in = s.graph.linkInto(state->half, 0);
        const GraphLink* out = s.graph.linkInto(state->hue, 1);
        const bool wires = in != nullptr && in->fromNode == state->macro && out != nullptr && out->fromNode == state->half;
        return kindOfHalf() == "add" && wires && std::fabs(s.graph.value(state->half, 1) - 0.5f) < 0.001f && s.compiled.ok;
    }, kindOfHalf);
    add(nullptr, 1);
    press(ImGuiKey_Z, true, false);
    expect("undo brings the old kind back", [kindOfHalf]() { return kindOfHalf() == "multiply"; }, kindOfHalf);

    click([this, state]() { return nodeRow(*nodes_, state->half, 1, 0.6f); }, 0, true);
    const auto typing = []() { return ImGui::IsPopupOpen("##nodevalue", ImGuiPopupFlags_AnyPopupId); };
    const auto factor = [this, state]() { return nodes_->graph.value(state->half, 1); };
    expect("a double click on a number opens it for typing", typing, [this]() { return std::string(nodes_->editText); });
    add(nullptr, 1);
    type("1/4");
    shot("nodes-typed-value");
    press(ImGuiKey_Enter, false, false);
    expect("a formula gives the value", [factor]() { return std::fabs(factor() - 0.25f) < 0.0001f; }, [factor]() { return std::to_string(factor()); });
    click([this, state]() { return nodeRow(*nodes_, state->half, 1, 0.6f); }, 0, true);
    wait(typing);
    type("*3");
    press(ImGuiKey_Enter, false, false);
    expect("a formula that starts with a sign works on the present value", [factor]() { return std::fabs(factor() - 0.75f) < 0.0001f; }, [factor]() { return std::to_string(factor()); });
    closePopups();
    add([this]() { nodes_->costsOpen = true; }, 2);
    const auto costsWindow = []() { return shownWindow("###nodeCosts"); };
    expect("the cost list opens over the graph and leaves the buttons free", [this, costsWindow]() {
        const ImGuiWindow* costs = costsWindow();
        return costs != nullptr && costs->Pos.x >= nodes_->canvasOrigin.x && costs->Pos.y >= nodes_->canvasOrigin.y;
    }, [this, costsWindow]() { return costsWindow() != nullptr ? std::to_string(static_cast<int>(costsWindow()->Pos.y - nodes_->canvasOrigin.y)) + " px below the edge" : std::string("missing"); });
    shot("nodes-costs");
    add([this]() { nodes_->costsOpen = false; }, 1);

    add([this, state]() {
        NodeEditorState& s = *nodes_;
        const int copy = s.graph.addNode("add", 256.0f, 432.0f);
        s.graph.setValue(copy, 1, 0.1f);
        state->uv = copy;
    }, 2);
    click([this, state]() { return nodeTitle(*nodes_, state->half); }, 1, false);
    choose("Copy the values", "##");
    click([this, state]() { return nodeTitle(*nodes_, state->uv); }, 1, false);
    choose("Paste the values", "##");
    expect("values go over to another node by their names", [this, state]() { return std::fabs(nodes_->graph.value(state->uv, 1) - 0.75f) < 0.0001f; }, [this, state]() { return std::to_string(nodes_->graph.value(state->uv, 1)); });
    closePopups();

    add([this, state]() {
        NodeEditorState& s = *nodes_;
        GraphDocument graph;
        graph.name = s.graph.name;
        state->uv = graph.addNode("text_picture", 0.0f, 0.0f);
        state->macro = graph.addNode("osc_address", 0.0f, 288.0f);
        state->half = graph.addNode("midi_note", 0.0f, 448.0f);
        state->hue = graph.addNode("smooth_value", 272.0f, 288.0f);
        state->picture = graph.addNode("trigger", 272.0f, 448.0f);
        state->output = graph.addNode("output", 544.0f, 0.0f);
        graph.find(state->uv)->code = "HELLO";
        graph.connect(state->uv, 0, state->output, 0);
        graph.connect(state->macro, 0, state->hue, 0);
        graph.connect(state->half, 1, state->picture, 0);
        s.graph = graph;
        s.pan = ImVec2(40.0f, 40.0f);
        s.picked.clear();
        s.selected = -1;
    }, 2);
    click([this, state]() { return nodeTitle(*nodes_, state->uv); }, 0, true);
    expect("a double click on a Text node opens its settings", [this, state]() { return shownWindow("###nodeFile") != nullptr && nodes_->codeNode == state->uv; }, [this]() { return std::to_string(nodes_->codeNode); });
    add(nullptr, 2, [this, record]() {
        const size_t fields = idaudit::placesOf("##nodeText", "###nodeFile").size();
        const size_t colours = idaudit::placesOf("##X", "###nodeFile").size();
        record("the settings of a Text node have the text, its colour and the fonts of the program", fields == 1 && colours == 1 && nodes_->fonts.size() > 1, std::to_string(fields) + " text field, " + std::to_string(colours) + " colour, " + std::to_string(nodes_->fonts.size()) + " fonts");
    });
    shot("nodes-text-settings");
    add([this, state]() {
        OscMessage message;
        message.address = "/deck/1/fader";
        message.arguments.push_back(OscArgument::fromFloat(0.42f));
        nodeSignals_.osc(message);
        nodes_->codeNode = state->macro;
    }, 2);
    choose("/deck/1/fader   0.420", "###nodeFile");
    add([this]() {
        OscMessage message;
        message.address = "/deck/1/fader";
        message.arguments.push_back(OscArgument::fromFloat(0.42f));
        nodeSignals_.osc(message);
    }, 1);
    expect("an OSC address that came in can be chosen from the list and shows its value", [this, state]() {
        const GraphNode* node = nodes_->graph.find(state->macro);
        const NodeValue* value = nodes_->live.output(state->macro, 0);
        return node != nullptr && node->code == "/deck/1/fader" && value != nullptr && std::fabs(value->v[0] - 0.42f) < 0.001f;
    }, [this, state]() {
        const GraphNode* node = nodes_->graph.find(state->macro);
        return (node != nullptr ? node->code : std::string()) + " " + numbers(nodes_->live.output(state->macro, 0));
    });
    shot("nodes-osc-settings");
    add([this, state]() {
        nodeSignals_.midi(MidiMessage{0x92, 64, 127, 0.0});
        nodes_->codeNode = state->half;
    }, 2);
    choose("Use it on this channel", "###nodeFile");
    expect("a key that was played can be taken over with its channel", [this, state]() {
        const GraphDocument& graph = nodes_->graph;
        const NodeValue* gate = nodes_->live.output(state->half, 0);
        return std::lround(graph.value(state->half, 0)) == 64 && std::lround(graph.value(state->half, 1)) == 3 && gate != nullptr && gate->v[0] > 0.99f;
    }, [this, state]() { return std::to_string(nodes_->graph.value(state->half, 0)) + ", channel " + std::to_string(nodes_->graph.value(state->half, 1)); });
    shot("nodes-midi-settings");

    add([this]() {
        nodeSignals_.midi(MidiMessage{0x82, 64, 0, 0.0});
        nodes_->codeNode = -1;
        nodes_->examplesOpen = true;
    }, 1);
    expect("the examples have their own window", []() { return shownWindow("###nodeExamples") != nullptr; }, []() { return std::string(); });
    add(nullptr, 1);
    shot("nodes-examples");
    struct Opened {
        const char* name;
        const char* node;
        GraphMode mode;
    };
    const auto openExample = [this, &add, record, state](const char* name) {
        add([this, record, state, name]() {
            for (const ExampleGraph& example : exampleGraphs()) {
                if (std::string(example.name) == name) {
                    record(std::string("the example ") + name + " opens", openExampleGraph(*nodes_, example), nodes_->status);
                }
            }
            state->made.push_back(findGraphPath(graphsFolder(), nodes_->stem));
        }, 2);
    };
    const Opened opened[] = {{"Colour per Beat", "counter", GraphMode::Effect}, {"Aurora", "fbm", GraphMode::Source}, {"Ring Swarm", "collection", GraphMode::Source}, {"Burning Edge", "colour", GraphMode::Transition}, {"Glass Layer", "displace", GraphMode::Mixer}, {"Zoom Echo", "pass", GraphMode::Effect}};
    for (const Opened& example : opened) {
        openExample(example.name);
        add([this, example]() {
            NodeEditorState& s = *nodes_;
            s.examplesOpen = false;
            s.monitorOpen = true;
            s.monitorNode = -1;
            s.selected = nodeOfType(s.graph, example.node);
            s.picked = {s.selected};
            s.pan = ImVec2(20.0f, 20.0f);
            s.zoom = 0.7f;
        }, 90, [this, record, example]() {
            const NodeEditorState& s = *nodes_;
            const NodeMonitorState& monitor = engine_.nodeMonitor();
            record(std::string("the monitor shows the node ") + example.node + " of " + example.name, s.graph.mode == example.mode && s.selected >= 0 && s.monitorOk && monitor.texture() != 0 && s.sampleNode == s.selected, s.monitorNote.empty() ? monitor.error : s.monitorNote);
        }, [this]() { return nodes_->monitorOk && nodes_->sampleNode >= 0 && nodes_->sampleNode == nodes_->selected && engine_.nodeMonitor().texture() != 0; });
        add(nullptr, 3);
        std::string file = std::string("nodes-example-") + example.name;
        std::replace(file.begin(), file.end(), ' ', '-');
        shot(file);
    }
    const auto burningEdge = []() {
        const int index = customTransitionIndex(transitionClipName("Burning Edge"));
        return index >= 0 && transitionLibrary()[static_cast<size_t>(index)].usable() ? index : -1;
    };
    add([this]() { nodes_->monitorOpen = false; }, 150, [record, burningEdge]() {
        const int aurora = clipIndexByName(shaderClipName("Aurora"));
        record("a source example is in the Library like a clip", aurora >= 0, std::to_string(aurora));
        record("a transition example is in the list of the transitions", burningEdge() >= 0, std::to_string(burningEdge()));
    }, [burningEdge]() { return clipIndexByName(shaderClipName("Aurora")) >= 0 && burningEdge() >= 0; });

    add([this, state]() {
        nodesOpen_ = false;
    }, 2, [this, state]() {
        nodes_.reset();
        std::string error;
        for (const fs::path& file : state->made) {
            const std::string stem = pathToUtf8(file.stem());
            removeSourceShader(pathFromUtf8(shaderDirectory()), stem);
            removeTransitionShader(pathFromUtf8(shaderDirectory()), stem);
            deleteGraph(graphsFolder(), stem, error);
        }
        syncNodeEffects();
    });

    add([this]() {
        EventGraph graph;
        addEventNode(graph, EventNodeType::Event);
        addEventNode(graph, EventNodeType::Action);
        addEventNode(graph, EventNodeType::Delay);
        graph.nodes[0].kind = EventKind::Beat;
        graph.nodes[0].x = 0.0f;
        graph.nodes[0].y = 0.0f;
        graph.nodes[1].in[0] = graph.nodes[0].id;
        graph.nodes[1].target = "master/level";
        graph.nodes[1].x = 512.0f;
        graph.nodes[1].y = 0.0f;
        graph.nodes[2].x = 0.0f;
        graph.nodes[2].y = 256.0f;
        for (EventNode& node : graph.nodes) {
            node.placed = true;
        }
        events_.setGraph(graph);
        settings_.eventMode = "dry";
        eventCanvas_ = CanvasState();
        eventCanvas_.pan = ImVec2(60.0f, 60.0f);
        eventCanvasView_ = true;
        eventsOpen_ = true;
    }, kPatience, nullptr, [this]() { return shownWindow("###eventWindow") != nullptr && eventCanvas_.origin.y > 0.0f; });
    add([]() {
        const ImVec2 origin = ImGui::GetMainViewport()->Pos;
        ImGui::SetWindowPos("###eventWindow", ImVec2(origin.x + 60.0f, origin.y + 24.0f));
        ImGui::SetWindowSize("###eventWindow", ImVec2(1000.0f, 870.0f));
        ImGui::SetWindowFocus("###eventWindow");
    }, 2);
    add([this]() {
        if (ImGuiWindow* window = ImGui::FindWindowByName("###eventWindow")) {
            ImGui::SetScrollY(window, window->Scroll.y + eventCanvas_.origin.y - window->Pos.y - 60.0f);
        }
    }, 2);
    drag([this]() { return onCanvas(eventCanvas_, 80.0f, 256.0f + kCanvasTitleHeight * 0.5f); }, [this]() { return onCanvas(eventCanvas_, 80.0f + 101.0f, 256.0f + kCanvasTitleHeight * 0.5f + 37.0f); });
    expect("nodes of the event canvas snap to the grid", [this]() {
        const EventNode& node = eventEdit_.nodes[2];
        const bool grid = std::fabs(std::remainder(node.x, 16.0f)) < 0.01f && std::fabs(std::remainder(node.y, 16.0f)) < 0.01f;
        return grid && std::fabs(node.x - 96.0f) < 0.5f && std::fabs(node.y - 288.0f) < 0.5f;
    }, [this]() { return std::to_string(eventEdit_.nodes[2].x) + ", " + std::to_string(eventEdit_.nodes[2].y); });
    shot("nodes-event-canvas");
    drag([this]() { return onCanvas(eventCanvas_, eventEdit_.nodes[2].x + 80.0f, eventEdit_.nodes[2].y + kCanvasTitleHeight * 0.5f); }, [this]() {
        const float row = kCanvasTitleHeight + kCanvasSubtitleHeight + 0.5f * kCanvasRowHeight;
        return onCanvas(eventCanvas_, (eventEdit_.nodes[0].x + kCanvasNodeWidth + eventEdit_.nodes[1].x) * 0.5f, row);
    });
    expect("a node dropped on a wire of the event canvas goes into it", [this]() {
        const EventGraph& graph = eventEdit_;
        return graph.nodes[1].in[0] == graph.nodes[2].id && graph.nodes[2].in[0] == graph.nodes[0].id && events_.runner().plan().valid();
    }, [this]() { return eventCanvasStatus_; });
    add([this]() { eventCanvas_.nodes = {2}; }, 1);
    press(ImGuiKey_B, false, true);
    expect("Alt and B bypass a node of the event canvas and the graph still runs", [this]() { return eventEdit_.nodes[2].bypass && events_.runner().plan().valid(); }, [this]() { return std::to_string(events_.runner().plan().errors.size()) + " errors"; });
    shot("nodes-event-canvas-bypass");
    add([this]() { eventCanvas_.openFind = true; }, 2);
    add([]() { ImGui::GetIO().AddInputCharactersUTF8(tr("Action")); }, 2);
    press(ImGuiKey_Enter, false, false);
    expect("Find of the event canvas picks the node and moves the view to it", [this]() { return eventCanvas_.nodes == std::vector<int>{1}; }, [this]() { return eventCanvas_.nodes.empty() ? std::string("nothing picked") : std::to_string(eventCanvas_.nodes.front()); });
    add([this]() {
        eventCanvasView_ = false;
        eventsOpen_ = false;
        settings_.eventMode = "off";
        events_.setGraph(EventGraph());
        eventCanvas_ = CanvasState();
    }, 1);

    for (size_t index = 0; index < geometryExamples().size(); ++index) {
        add([this, index]() {
            openCreator();
            creator_->doc = makeDefaultDoc();
            creator_->doc.graphs.clear();
            GeometryGraph graph = geometryExamples()[index].build();
            graph.name = "Example graph";
            geoAutoLayout(graph, false);
            docAddGraph(creator_->doc, graph);
            DocObject object;
            object.kind = PrimitiveKind::Graph;
            object.name = "Example object";
            object.graph = "Example graph";
            creator_->doc.objects.clear();
            creator_->doc.objects.push_back(object);
            creator_->selectKind = CreatorSelect::Object;
            creator_->selectIndex = 0;
            creator_->rebuild = true;
            openGeometryCanvas(true);
            geometryCanvas().fitRequest = true;
        }, 2);
        expect(std::string("the geometry example ") + geometryExamples()[index].name + " is drawn", [this]() {
            const CreatorState& cs = *creator_;
            const std::shared_ptr<const GeoResult> result = evaluateGeometryGraphCached(cs.doc.graphs.back());
            const bool drawn = !cs.rebuild && !cs.pending && cs.shown && cs.shown->state() == SceneState::Ready && !geometryCanvas().fitRequest;
            return drawn && shownWindow("###geoCanvasWindow") != nullptr && result->ok && result->vertices > 0;
        }, [this]() {
            const std::shared_ptr<const GeoResult> result = evaluateGeometryGraphCached(creator_->doc.graphs.back());
            return result->errors.empty() ? std::to_string(result->vertices) + " vertices" : result->errors.front();
        });
        add(nullptr, 3);
        std::string file = std::string("nodes-geometry-") + geometryExamples()[index].name;
        std::replace(file.begin(), file.end(), ' ', '-');
        shot(file);
    }
    add([this]() {
        for (size_t i = 0; i < creator_->doc.graphs.back().nodes.size(); ++i) {
            if (geoCanBypass(creator_->doc.graphs.back().nodes[i].type)) {
                geometryCanvas().nodes = {static_cast<int>(i)};
                break;
            }
        }
        ImGui::SetWindowFocus("###geoCanvasWindow");
    }, 1);
    press(ImGuiKey_B, false, true);
    const auto bypassed = [this]() {
        const std::vector<GeoNode>& nodes = creator_->doc.graphs.back().nodes;
        return std::count_if(nodes.begin(), nodes.end(), [](const GeoNode& node) { return node.bypass; });
    };
    expect("Alt and B bypass a node of the geometry canvas", [this, bypassed]() { return bypassed() == 1 && evaluateGeometryGraphCached(creator_->doc.graphs.back())->ok; }, [bypassed]() { return std::to_string(bypassed()); });
    shot("nodes-geometry-bypass");
    if (idaudit::compiledIn()) {
        add(nullptr, 1, [record]() {
            record("no two items in one window shared an ID", idaudit::duplicates().empty(), idaudit::duplicates().empty() ? std::to_string(idaudit::itemsSeen()) + " items" : idaudit::summary(10));
        });
    }
    add([this, state]() {
        openGeometryCanvas(false);
        creatorOpen_ = false;
        creator_->doc = makeDefaultDoc();
        ImGui::GetIO().MouseDoubleClickTime = state->doubleClickTime;
        engine_.setResolutionIndex(state->saved->resolution);
        engine_.comp = *state->saved;
    }, 2);
}

}
