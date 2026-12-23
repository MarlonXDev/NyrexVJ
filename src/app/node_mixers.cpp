#include "app/blend_menu.hpp"
#include "app/app.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/node_compile.hpp"
#include "core/node_files.hpp"

#include <imgui.h>

#include <algorithm>
#include <set>

namespace nvj {

void App::syncMixers(bool force) {
    const std::vector<GraphFileInfo> files = scanGraphFiles(graphsFolder(), true);
    std::set<std::string> seen;
    for (const GraphFileInfo& file : files) {
        if (file.mode != GraphMode::Mixer) {
            continue;
        }
        seen.insert(file.stem);
        const auto known = mixerStamps_.find(file.stem);
        if (!force && known != mixerStamps_.end() && known->second.first == file.stamp && known->second.second == file.bytes) {
            continue;
        }
        mixerStamps_[file.stem] = {file.stamp, file.bytes};
        GraphDocument graph;
        std::string error;
        std::array<float, kParamCount> controls{};
        std::string body;
        NodeInputs inputs;
        if (readGraphFile(file.path, graph, error)) {
            for (size_t i = 0; i < controls.size(); ++i) {
                controls[i] = std::clamp(graph.controls[i].value, 0.0f, 1.0f);
            }
            const CompiledGraph compiled = compileGraph(graph);
            if (compiled.ok) {
                body = compiled.glsl;
                inputs = compiled.inputs;
            } else {
                error = compiled.firstError();
            }
        }
        engine_.setMixer(file.stem, body, controls, error, inputs);
    }
    for (auto it = mixerStamps_.begin(); it != mixerStamps_.end();) {
        if (seen.count(it->first) == 0) {
            engine_.removeMixer(it->first);
            it = mixerStamps_.erase(it);
        } else {
            ++it;
        }
    }
}

bool App::drawLayerBlendCombo(const char* id, Layer& layer) {
    bool changed = false;
    const std::string mixerLabel = std::string(tr("Mixer")) + ": " + layer.mixer;
    const char* chosen = layer.mixer.empty() ? tr(blendName(layer.blend)) : mixerLabel.c_str();
    const bool besideArrow = ImGui::GetStyle().FramePadding.x + ImGui::CalcTextSize(chosen).x <= ImGui::CalcItemWidth() - ui::px(15.0f);
    if (ui::beginCombo(id, chosen, besideArrow ? ImGuiComboFlags_None : ImGuiComboFlags_NoArrowButton)) {
        int blend = layer.blend;
        if (ui::blendSelectables(blend, layer.mixer.empty())) {
            layer.blend = blend;
            layer.mixer.clear();
            changed = true;
        }
        const std::vector<std::string> names = engine_.mixerNames();
        if (!names.empty()) {
            ImGui::SeparatorText(tr("Your mixers"));
            for (const std::string& name : names) {
                const std::string problem = engine_.mixerError(name);
                const std::string label = name + (problem.empty() ? std::string() : " (!)");
                if (ImGui::Selectable(label.c_str(), layer.mixer == name)) {
                    layer.mixer = name;
                    changed = true;
                }
                if (!problem.empty()) {
                    ImGui::SetItemTooltip("%s", trMessage(problem).c_str());
                }
            }
        }
        ImGui::EndCombo();
    }
    if (!layer.mixer.empty()) {
        const std::string problem = engine_.mixerError(layer.mixer);
        if (!problem.empty()) {
            ImGui::SetItemTooltip("%s: %s. %s", tr("The mixer does not work"), trMessage(problem).c_str(), tr("The layer uses its blend mode meanwhile."));
        }
    }
    return changed;
}

}
