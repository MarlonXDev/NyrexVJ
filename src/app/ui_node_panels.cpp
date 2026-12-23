#include "app/app.hpp"
#include "app/node_editor.hpp"
#include "app/ui_common.hpp"

#include "core/color_lut.hpp"
#include "core/node_edit.hpp"
#include "core/node_files.hpp"
#include "core/text_font.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>

namespace nvj {

namespace {

constexpr double kMonitorRebuildSeconds = 0.2;
constexpr double kFontListSeconds = 5.0;
constexpr double kCubeListSeconds = 2.0;

constexpr const char* kPlainTitle = "Settings";

struct PanelTitle {
    const char* type;
    const char* title;
};

constexpr PanelTitle kPanels[] = {
    {"code", "Shader code"},           {"image", "Picture of the node"}, {"lut", "LUT of the node"},         {"video_picture", "Video of the node"},       {"text_picture", "Text of the node"},
    {"osc_address", kPlainTitle},      {"midi_cc", kPlainTitle},         {"midi_note", kPlainTitle},         {"program_value", kPlainTitle},
};

const char* panelTitle(const std::string& type) {
    for (const PanelTitle& panel : kPanels) {
        if (type == panel.type) {
            return panel.title;
        }
    }
    return nullptr;
}

float fieldColumn(std::initializer_list<const char*> labels) {
    float column = ui::px(56.0f);
    for (const char* label : labels) {
        column = std::max(column, ImGui::CalcTextSize(label).x + ui::px(16.0f));
    }
    return column;
}

void beginField(const char* label, float column) {
    const float height = ImGui::GetFrameHeight();
    ui::drawFieldLabel(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), column, height, label, label + std::strlen(label));
    ImGui::Dummy(ImVec2(column, height));
    ImGui::SameLine(0.0f, 0.0f);
    ImGui::SetNextItemWidth(ui::px(230.0f));
}

void placeTool(const NodeEditorState& s, const ImVec2& size, bool right, bool bottom) {
    const float margin = ui::px(12.0f);
    const float width = ui::px(size.x);
    const float height = ui::px(size.y);
    const float x = right ? s.canvasOrigin.x + s.canvasSize.x - width - margin : s.canvasOrigin.x + margin;
    const float y = bottom ? s.canvasOrigin.y + s.canvasSize.y - height - margin : s.canvasOrigin.y + margin;
    if (s.canvasSize.x > width) {
        ImGui::SetNextWindowPos(ImVec2(x, std::max(y, s.canvasOrigin.y)), ImGuiCond_FirstUseEver);
    }
    ui::setNextWindowSize(size, ImGuiCond_FirstUseEver);
}

void drawVideoPanel(GraphNode& node) {
    ImGui::SetNextItemWidth(ui::px(300.0f));
    if (ui::beginCombo("##nodeVideo", node.code.empty() ? tr("Choose a video clip") : node.code.c_str())) {
        int listed = 0;
        for (const ClipDef& clip : clipLibrary()) {
            if (clip.kind != ClipKind::VideoFile || clip.missing) {
                continue;
            }
            ++listed;
            if (ImGui::Selectable(clip.name.c_str(), clip.name == node.code)) {
                node.code = clip.name;
            }
        }
        if (listed == 0) {
            ImGui::TextDisabled("%s", tr("No video clips in the library yet"));
        }
        ImGui::EndCombo();
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("The video plays in a loop. If the same clip runs on a layer, both show the same moment."));
    ImGui::PopTextWrapPos();
}

void drawTextPanel(NodeEditorState& s, GraphNode& node) {
    char text[241];
    utf::copyTo(text, node.code);
    if (ImGui::InputTextMultiline("##nodeText", text, sizeof(text), ImVec2(-FLT_MIN, ui::px(80.0f)))) {
        node.code = text;
    }
    const NodeSpec* spec = findNodeSpec(node.type);
    if (spec == nullptr) {
        return;
    }
    fillNodeValues(*spec, node.values);
    const size_t base = spec->inputs.size();
    const double now = ImGui::GetTime();
    if (now - s.fontsAt > kFontListSeconds) {
        s.fontsAt = now;
        s.fonts.clear();
        for (const text::FontEntry& font : text::availableFonts()) {
            s.fonts.push_back(font.name);
        }
    }
    const char* sides[] = {tr("Left"), tr("Middle"), tr("Right")};
    const int side = std::clamp(static_cast<int>(std::lround(node.values[base + 1])), 0, 2);
    const float column = fieldColumn({tr("Font"), tr("Size"), tr("Horizontal alignment"), tr("Colour")});
    beginField(tr("Font"), column);
    if (ui::beginCombo("##nodeFont", node.font.empty() ? "Sans" : node.font.c_str())) {
        for (const std::string& font : s.fonts) {
            if (ImGui::Selectable(font.c_str(), font == node.font || (node.font.empty() && font == "Sans"))) {
                node.font = font == "Sans" ? std::string() : font;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Font. Put .ttf, .otf or .ttc files into the fonts folder to use your own fonts."));
    beginField(tr("Size"), column);
    ui::sliderFloat("##nodeTextSize", &node.values[base], 0.02f, 0.9f, "%.2f");
    beginField(tr("Horizontal alignment"), column);
    if (ui::beginCombo("##nodeTextAlign", sides[side])) {
        for (int i = 0; i < 3; ++i) {
            if (ImGui::Selectable(sides[i], i == side)) {
                node.values[base + 1] = static_cast<float>(i);
            }
        }
        ImGui::EndCombo();
    }
    beginField(tr("Colour"), column);
    ImGui::ColorEdit3("##nodeTextColour", &node.values[base + 2], ImGuiColorEditFlags_Float);
}

void drawLutPanel(NodeEditorState& s, GraphNode& node) {
    const double now = ImGui::GetTime();
    if (now - s.cubesAt > kCubeListSeconds) {
        s.cubesAt = now;
        s.cubes = listCubeFiles(lutDirectory());
    }
    ImGui::SetNextItemWidth(ui::px(260.0f));
    if (ui::beginCombo("##nodeLut", node.code.empty() ? tr("Choose a .cube file") : node.code.c_str())) {
        if (s.cubes.empty()) {
            ImGui::TextDisabled("%s", tr("No .cube files in the LUT folder yet"));
        }
        for (const std::string& cube : s.cubes) {
            if (ImGui::Selectable(cube.c_str(), cube == node.code)) {
                node.code = cube;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("LUT folder"))) {
        std::error_code error;
        std::filesystem::create_directories(lutDirectory(), error);
        platform::openFolder(lutDirectory().string());
    }
}

void drawOscPanel(GraphNode& node, const NodeSignals& signals, bool listening) {
    char address[129];
    utf::copyTo(address, node.code);
    ImGui::SetNextItemWidth(ui::px(320.0f));
    if (ImGui::InputTextWithHint("##nodeOsc", "/track/1/level", address, sizeof(address))) {
        node.code = address;
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        node.code = cleanOscAddress(node.code);
    }
    ImGui::TextUnformatted(tr("Received"));
    const std::vector<std::pair<std::string, NodeSignals::Address>> heard = signals.addresses();
    if (heard.empty()) {
        ImGui::TextDisabled("%s", listening ? tr("Nothing received yet") : tr("OSC is off"));
        return;
    }
    if (ImGui::BeginChild("##nodeOscList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
        const NodeSpec* spec = findNodeSpec(node.type);
        const size_t argument = spec != nullptr && spec->inputs.size() < node.values.size() ? static_cast<size_t>(std::clamp(static_cast<int>(std::lround(node.values[spec->inputs.size()])) - 1, 0, static_cast<int>(kMaxSignalArguments) - 1)) : 0;
        for (const auto& entry : heard) {
            const size_t shown = std::min(argument, entry.second.count > 0 ? entry.second.count - 1 : 0);
            char label[200];
            std::snprintf(label, sizeof(label), "%s   %.3f", entry.first.c_str(), static_cast<double>(entry.second.values[shown]));
            if (ImGui::Selectable(label, entry.first == node.code)) {
                node.code = entry.first;
            }
        }
    }
    ImGui::EndChild();
}

void drawMidiPanel(GraphNode& node, const NodeSignals& signals) {
    const bool note = node.type == "midi_note";
    const NodeSignals::LastController& last = note ? signals.lastNote() : signals.lastController();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Move a knob or press a key, then take it over."));
    ImGui::PopTextWrapPos();
    if (last.number < 0) {
        ImGui::TextDisabled("%s", tr("Nothing received yet"));
        return;
    }
    if (note) {
        ImGui::Text("%s (%d), %s %d", midiNoteName(last.number, midiMiddleC4()).c_str(), last.number, tr("Channel"), last.channel);
    } else {
        ImGui::Text("%s %d, %s %d", tr("Controller"), last.number, tr("Channel"), last.channel);
    }
    const NodeSpec* spec = findNodeSpec(node.type);
    if (spec == nullptr) {
        return;
    }
    fillNodeValues(*spec, node.values);
    const size_t base = spec->inputs.size();
    if (ImGui::Button(tr("Use it on any channel"))) {
        node.values[base] = static_cast<float>(last.number);
        node.values[base + 1] = 0.0f;
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Use it on this channel"))) {
        node.values[base] = static_cast<float>(last.number);
        node.values[base + 1] = static_cast<float>(last.channel);
    }
}

void drawProgramPanel(GraphNode& node, Engine& engine) {
    const int current = audioBandFromName(node.code);
    ImGui::SetNextItemWidth(ui::px(260.0f));
    if (ui::beginCombo("##nodeProgram", current > BandOff ? tr(audioBandName(current)) : tr("Choose..."))) {
        for (int band = BandOff + 1; band < AudioBandCount; ++band) {
            char label[96];
            std::snprintf(label, sizeof(label), "%s   %.2f###band%d", tr(audioBandName(band)), static_cast<double>(engine.sourceValue(band)), band);
            if (ImGui::Selectable(label, band == current)) {
                node.code = audioBandName(band);
            }
        }
        ImGui::EndCombo();
    }
    if (current > BandOff) {
        ImGui::SameLine();
        ImGui::Text("%.2f", static_cast<double>(engine.sourceValue(current)));
    }
}

ImVec4 costColour(int cost) {
    return cost <= 2 ? ImVec4(0.35f, 0.8f, 0.45f, 1.0f) : (cost <= 12 ? ImVec4(0.9f, 0.75f, 0.25f, 1.0f) : ImVec4(0.92f, 0.32f, 0.28f, 1.0f));
}

const char* modeWord(GraphMode mode) {
    switch (mode) {
    case GraphMode::Transition:
        return "Transition";
    case GraphMode::Source:
        return "Source";
    case GraphMode::Mixer:
        return "Mixer";
    default:
        return "Effect";
    }
}

}

bool nodeHasPanel(const std::string& type) {
    return panelTitle(type) != nullptr;
}

void App::drawNodePanels(NodeEditorState& s) {
    if (s.codeNode < 0 || !s.hasGraph) {
        return;
    }
    GraphNode* node = s.graph.find(s.codeNode);
    const char* title = node != nullptr ? panelTitle(node->type) : nullptr;
    if (title == nullptr) {
        s.codeNode = -1;
        return;
    }
    bool open = true;
    const bool code = node->type == "code";
    placeTool(s, code ? ImVec2(560.0f, 420.0f) : ImVec2(430.0f, 230.0f), true, false);
    const NodeSpec* spec = findNodeSpec(node->type);
    const std::string label = std::string(tr(title)) + (title == kPlainTitle && spec != nullptr ? std::string(": ") + spec->title : std::string()) + (code ? "###nodeCode" : "###nodeFile");
    if (ui::beginTool(label.c_str(), &open)) {
        if (node->type == "video_picture") {
            drawVideoPanel(*node);
        } else if (node->type == "text_picture") {
            drawTextPanel(s, *node);
        } else if (node->type == "lut") {
            drawLutPanel(s, *node);
        } else if (node->type == "osc_address") {
            drawOscPanel(*node, nodeSignals_, settings_.oscEnabled);
        } else if (node->type == "midi_cc" || node->type == "midi_note") {
            drawMidiPanel(*node, nodeSignals_);
        } else if (node->type == "program_value") {
            drawProgramPanel(*node, engine_);
        } else if (node->type == "image") {
            char path[1024];
            utf::copyTo(path, node->code);
            ImGui::SetNextItemWidth(ui::px(300.0f));
            if (ImGui::InputTextWithHint("##nodeImagePath", tr("File path"), path, sizeof(path), ImGuiInputTextFlags_EnterReturnsTrue)) {
                node->code = path;
            }
            ImGui::SameLine();
            if (browseButton("nodeImageBrowse", path, sizeof(path), platform::PickKind::OpenFile, "Image", "*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif")) {
                node->code = path;
            }
            if (ImGui::Button(tr("Snapshot of the output"))) {
                const std::string picture = monitorImage(false, false);
                if (!picture.empty()) {
                    std::error_code error;
                    const std::filesystem::path folder = graphsFolder().parent_path() / "snapshots";
                    std::filesystem::create_directories(folder, error);
                    const auto stamp = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                    const std::filesystem::path target = folder / ("snapshot-" + std::to_string(stamp) + ".png");
                    std::ofstream out(target, std::ios::binary);
                    out.write(picture.data(), static_cast<std::streamsize>(picture.size()));
                    if (out) {
                        const std::u8string text = target.u8string();
                        node->code = std::string(text.begin(), text.end());
                    } else {
                        nodeEditorStatus(s, tr("Could not write the snapshot"));
                    }
                }
            }
            ImGui::SetItemTooltip("%s", tr("Saves the output as a PNG file and uses it in this node."));
        } else {
            ImGui::TextWrapped("%s", tr("vec4 nodeCode(vec2 uv, vec4 colour, float a, float b) {   ...your code...   }   uTex is the picture, uTime the time, uBeat the beat. Return a vec4."));
            ImGui::TextWrapped("%s", tr("An ISF header with INPUTS at the top makes up to four sliders, Value 1 to 4 of the node, and the code can use their names."));
            std::vector<char> edit(kMaxNodeCode + 1, '\0');
            utf::copyTo(edit.data(), edit.size(), s.codeBuffer);
            const float height = std::max(ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() * 2.0f, ui::px(120.0f));
            if (ImGui::InputTextMultiline("##nodeCodeText", edit.data(), edit.size(), ImVec2(-FLT_MIN, height), ImGuiInputTextFlags_AllowTabInput)) {
                s.codeBuffer = edit.data();
            }
            if (ImGui::Button(tr("Apply"))) {
                node->code = s.codeBuffer;
                std::string headerError;
                const std::vector<CodeInput> header = codeHeaderInputs(node->code, headerError);
                if (spec != nullptr && headerError.empty()) {
                    fillNodeValues(*spec, node->values);
                    for (size_t k = 0; k < header.size(); ++k) {
                        const size_t at = spec->inputs.size() + k;
                        if (at < node->values.size()) {
                            node->values[at] = header[k].value;
                        }
                    }
                }
            }
            ImGui::SameLine();
            const std::string problem = s.compiled.errorFor(s.codeNode);
            if (!problem.empty()) {
                ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "%s", trMessage(problem).c_str());
            } else {
                ImGui::TextDisabled("%s", tr("Errors of the graphics driver show on the effect in the rack."));
            }
        }
    }
    ImGui::End();
    if (!open || s.graph.find(s.codeNode) == nullptr) {
        s.codeNode = -1;
    }
}

void App::updateNodeValues(NodeEditorState& s) {
    if (!s.hasGraph || !s.showValues) {
        s.liveReady = false;
        return;
    }
    const std::string body = s.stack.empty() ? std::string() : s.stack.back();
    if (!s.liveReady || !(s.liveFor == s.graph) || s.liveBody != body) {
        s.liveFor = s.graph;
        s.liveBody = body;
        s.liveReady = true;
        s.live.prepare(nodeEditorRoot(s), body);
    }
    struct Source final : NodeSignalSource {
        Engine* engine = nullptr;
        NodeSignalValue nodeSignal(const NodeSignal& signal) override { return engine->nodeSignal(signal); }
    };
    Source source;
    source.engine = &engine_;
    NodeValueInput input;
    input.time = engine_.time();
    input.beat = engine_.beat();
    input.delta = std::clamp(ImGui::GetIO().DeltaTime, 0.0f, 0.25f);
    input.audio = &engine_.audio();
    input.flux = engine_.spectralFlux();
    input.progress = s.monitorProgress;
    input.opacity = s.monitorProgress;
    for (size_t i = 0; i < input.controls.size(); ++i) {
        input.controls[i] = s.graph.controls[i].value;
    }
    input.signals = &source;
    s.live.step(input);
}

void App::drawNodeMonitor(NodeEditorState& s) {
    s.sampleNode = -1;
    if (!s.monitorOpen || !s.hasGraph) {
        return;
    }
    placeTool(s, ImVec2(420.0f, 350.0f), false, true);
    const std::string title = std::string(tr("Node monitor")) + "###nodeMonitor";
    if (!ui::beginTool(title.c_str(), &s.monitorOpen)) {
        ImGui::End();
        return;
    }
    const int watched = s.monitorNode >= 0 && s.graph.find(s.monitorNode) != nullptr ? s.monitorNode : s.selected;
    const GraphNode* shown = watched >= 0 ? s.graph.find(watched) : nullptr;
    const NodeSpec* spec = shown != nullptr ? findNodeSpec(shown->type) : nullptr;
    MonitorPlace place;
    place.body = s.stack.empty() ? std::string() : s.stack.back();
    place.node = watched;
    if (s.monitorPlace.node != watched || s.monitorPlace.body != place.body) {
        s.monitorPort = -1;
    }
    place.port = s.monitorPort;
    const double now = ImGui::GetTime();
    const bool changed = !(place == s.monitorPlace) || !(s.graph == s.monitorFor);
    const bool dragging = ImGui::IsMouseDown(ImGuiMouseButton_Left) && now - s.monitorBuilt < kMonitorRebuildSeconds;
    if (changed && !dragging) {
        s.monitorPlace = place;
        s.monitorFor = s.graph;
        s.monitorBuilt = now;
        s.monitorOk = false;
        s.monitorNote.clear();
        if (watched < 0) {
            s.monitorNote = "Select a node to see its picture.";
        } else {
            const CompiledGraph made = compileMonitorFile(nodeEditorRoot(s), place);
            if (!made.ok) {
                s.monitorNote = made.firstError();
            } else {
                s.monitorType = made.shown;
                if (made.hash != s.monitorHash || s.monitorEffect < 0) {
                    std::string error;
                    const int effect = setMonitorEffect(made.shaderFile, made.hash, error);
                    if (effect < 0) {
                        s.monitorNote = error;
                    } else {
                        s.monitorEffect = effect;
                        s.monitorHash = made.hash;
                        engine_.syncEffects();
                        engine_.reloadNodeEffects({static_cast<size_t>(effect)});
                    }
                }
                s.monitorOk = s.monitorNote.empty();
            }
        }
    }
    const NodeMonitorState& monitor = engine_.nodeMonitor();
    if (s.monitorOk) {
        NodeMonitorRequest request;
        request.effect = s.monitorEffect;
        request.hash = s.monitorHash;
        request.mode = s.graph.mode;
        request.type = s.monitorType;
        for (size_t i = 0; i < request.controls.size(); ++i) {
            request.controls[i] = s.graph.controls[i].value;
        }
        request.layer = selectedLayer_;
        request.progress = s.monitorProgress;
        request.probeX = s.monitorProbe.x;
        request.probeY = s.monitorProbe.y;
        engine_.requestNodeMonitor(request);
    }
    ImGui::TextDisabled("%s%s", spec != nullptr ? tr(spec->title) : "", s.monitorNode >= 0 ? (std::string("  (") + tr("pinned") + ")").c_str() : "");
    if (s.monitorNode >= 0) {
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Unpin"))) {
            s.monitorNode = -1;
        }
    }
    int port = 0;
    if (spec != nullptr && !spec->outputs.empty()) {
        port = s.monitorPort >= 0 && s.monitorPort < static_cast<int>(spec->outputs.size()) ? s.monitorPort : pictureOutputPort(*spec);
        if (spec->outputs.size() > 1) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ui::px(120.0f));
            if (ui::beginCombo("##monitorPort", tr(spec->outputs[static_cast<size_t>(port)].name))) {
                for (size_t o = 0; o < spec->outputs.size(); ++o) {
                    if (ImGui::Selectable(tr(spec->outputs[o].name), static_cast<int>(o) == port)) {
                        s.monitorPort = static_cast<int>(o);
                    }
                }
                ImGui::EndCombo();
            }
        }
    }
    const bool ready = s.monitorOk && monitor.texture() != 0;
    if (ready) {
        const float lines = ImGui::GetFrameHeightWithSpacing() * (s.graph.mode == GraphMode::Transition || s.graph.mode == GraphMode::Mixer ? 3.0f : 2.0f);
        const ImVec2 room = ImGui::GetContentRegionAvail();
        const float width = std::max(std::min(room.x, (room.y - lines) * 16.0f / 9.0f), ui::px(120.0f));
        const ImVec2 size(width, width * 9.0f / 16.0f);
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        ImGui::Image(ui::texId(monitor.texture()), size, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        if (ImGui::IsItemHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const ImVec2 mouse = ImGui::GetIO().MousePos;
            s.monitorProbe = ImVec2(std::clamp((mouse.x - origin.x) / size.x, 0.0f, 1.0f), std::clamp(1.0f - (mouse.y - origin.y) / size.y, 0.0f, 1.0f));
        }
        ImGui::SetItemTooltip("%s", tr("Click to choose the point whose value is shown below."));
        const ImVec2 cross(origin.x + s.monitorProbe.x * size.x, origin.y + (1.0f - s.monitorProbe.y) * size.y);
        ImDrawList* list = ImGui::GetWindowDrawList();
        list->AddCircle(cross, ui::px(5.0f), IM_COL32(0, 0, 0, 200), 0, 3.0f);
        list->AddCircle(cross, ui::px(5.0f), IM_COL32(255, 255, 255, 230), 0, 1.5f);
        if (monitor.sampled && monitor.sampleHash == s.monitorHash) {
            s.sample.components = portComponents(s.monitorType);
            s.sample.v = monitor.sample;
            s.sampleNode = watched;
            s.samplePort = port;
            ImGui::Text("%s: %s", tr("Value"), formatNodeValue(s.sample).c_str());
            if (s.sample.components >= 3) {
                ImGui::SameLine();
                ImGui::ColorButton("##monitorColour", ImVec4(std::clamp(s.sample.v[0], 0.0f, 1.0f), std::clamp(s.sample.v[1], 0.0f, 1.0f), std::clamp(s.sample.v[2], 0.0f, 1.0f), 1.0f), ImGuiColorEditFlags_NoTooltip, ImVec2(ImGui::GetFontSize(), ImGui::GetFontSize()));
            }
        } else {
            ImGui::TextDisabled("%s: ...", tr("Value"));
        }
    } else {
        const std::string note = !s.monitorNote.empty() ? s.monitorNote : monitor.error;
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", note.empty() ? tr("The picture appears in a moment.") : trMessage(note).c_str());
        ImGui::PopTextWrapPos();
    }
    if (s.graph.mode == GraphMode::Transition || s.graph.mode == GraphMode::Mixer) {
        ImGui::SetNextItemWidth(ui::px(200.0f));
        ui::sliderFloat(s.graph.mode == GraphMode::Transition ? trId("Progress", "monitorProgress") : trId("Opacity", "monitorProgress"), &s.monitorProgress, 0.0f, 1.0f, "%.2f");
    }
    if (shown != nullptr && spec != nullptr) {
        const int cost = nodeCost(*spec, *shown);
        ImGui::TextDisabled("%s:", tr("Cost of this node"));
        ImGui::SameLine();
        ImGui::TextColored(costColour(cost), "%s", cost <= 2 ? tr("low") : (cost <= 12 ? tr("medium") : tr("high")));
        ImGui::SetItemTooltip("%s", tr("An estimate from the number of picture reads and loops in the node. The dot in the title of every node shows the same: green low, yellow medium, red high. The whole graph runs as one shader, so the real time per node cannot be measured."));
    }
    ImGui::End();
}

void App::drawNodeExamples(NodeEditorState& s) {
    if (!s.examplesOpen) {
        return;
    }
    placeTool(s, ImVec2(600.0f, 480.0f), true, false);
    const std::string title = std::string(tr("Examples")) + "###nodeExamples";
    if (ui::beginTool(title.c_str(), &s.examplesOpen)) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Each example shows one thing. Open makes a copy of your own that you can change."));
        ImGui::PopTextWrapPos();
        if (ImGui::BeginTable("##examples", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY)) {
            ImGui::TableSetupColumn(tr("Name"), ImGuiTableColumnFlags_WidthFixed, ui::px(150.0f));
            ImGui::TableSetupColumn(tr("About"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("##open", ImGuiTableColumnFlags_WidthFixed, ui::px(80.0f));
            ImGui::TableHeadersRow();
            const std::vector<ExampleGraph>& examples = exampleGraphs();
            for (size_t i = 0; i < examples.size(); ++i) {
                const ExampleGraph& example = examples[i];
                ImGui::PushID(static_cast<int>(i));
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(example.name);
                ImGui::TextDisabled("%s", tr(modeWord(example.mode)));
                ImGui::TableNextColumn();
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextUnformatted(tr(example.about));
                ImGui::PopTextWrapPos();
                ImGui::TableNextColumn();
                if (ImGui::Button(tr("Open"))) {
                    openExampleGraph(s, example);
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    ImGui::End();
}

}
