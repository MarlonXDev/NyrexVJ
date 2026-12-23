#include "app/app.hpp"
#include "app/deck_bar_probe.hpp"
#include "app/help_text.hpp"

#include "app/label_colors.hpp"
#include "app/prepared_scope.hpp"
#include "app/transition_window.hpp"
#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "render/media_player.hpp"
#include "audio/clip_audio_types.hpp"
#include "control/control_targets.hpp"
#include "core/clip_transport.hpp"
#include "core/composition_shape.hpp"
#include "core/utf.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace nvj {

std::string layerDisplayName(const Layer& layer, int row) {
    if (layer.name.empty()) {
        return "L" + std::to_string(row + 1);
    }
    std::string out;
    for (const char c : layer.name) {
        if (c == '#') {
            out += std::to_string(row + 1);
        } else {
            out += c;
        }
    }
    return out;
}


namespace {

constexpr double kLearnSeconds = 20.0;
const ImVec4 kBusA(0.20f, 0.68f, 0.88f, 1.0f);
const ImVec4 kBusB(0.88f, 0.32f, 0.68f, 1.0f);
const ImVec4 kMasterTint(0.62f, 0.64f, 0.68f, 1.0f);
const ImVec4 kAudioTint(0.92f, 0.46f, 0.70f, 1.0f);
const ImVec4 kVideoTint(0.45f, 0.82f, 0.52f, 1.0f);
const ImVec4 kStopTint(0.90f, 0.35f, 0.30f, 1.0f);
const ImVec4 kSoloTint(0.95f, 0.82f, 0.25f, 1.0f);

struct StripStyle {
    float scale = 1.0f;
    float unit = 1.0f;
    float gap = 2.0f;
    float rowHeight = 18.0f;
};

void pushStripStyle(const StripStyle& style) {
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * style.scale);
    const float pad = std::max(0.0f, (style.rowHeight - ImGui::GetFontSize()) * 0.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(3.0f * style.unit, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.gap, style.gap));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 2.0f);
}

void popStripStyle() {
    ImGui::PopStyleVar(3);
    ImGui::PopFont();
}

bool tintedButton(const char* label, const ImVec4& tint, bool lit, const ImVec2& size) {
    if (lit) {
        ImGui::PushStyleColor(ImGuiCol_Button, tint);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(std::min(1.0f, tint.x + 0.12f), std::min(1.0f, tint.y + 0.12f), std::min(1.0f, tint.z + 0.12f), 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, ui::kBlack);
    }
    const bool pressed = ImGui::Button(label, size);
    if (lit) {
        ImGui::PopStyleColor(3);
    }
    return pressed;
}

bool textFits(const char* text, float width) {
    return ImGui::CalcTextSize(text).x + ImGui::GetStyle().FramePadding.x * 2.0f <= width;
}

const char* followLabel(FollowKind kind) {
    switch (kind) {
    case FollowKind::Next:
        return "Next";
    case FollowKind::Previous:
        return "Previous";
    case FollowKind::Random:
        return "Random";
    case FollowKind::Bag:
        return "Shuffle, every clip once";
    default:
        return "Off";
    }
}

bool autopilotActive(const Layer& layer) {
    return layer.autopilot.kind == FollowKind::Next || layer.autopilot.kind == FollowKind::Previous || layer.autopilot.kind == FollowKind::Random || layer.autopilot.kind == FollowKind::Bag;
}

ImGuiSettingsHandler stripHandler;

}

bool App::stripFader(const char* id, const char* letter, float* value, float low, float high, const ImVec2& size, const ImVec4& tint, float resetValue, const char* format, const char* tip, const std::string& learnId) {
    ImGui::PushID(id);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float capHeight = std::ceil(ImGui::GetFontSize() * 0.95f);
    const ImVec2 sliderSize(size.x, std::max(capHeight + ui::px(8.0f), size.y));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, capHeight);
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    bool changed = ImGui::VSliderFloat("##fader", sliderSize, value, low, high, "", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoInput);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    const float span = high - low;
    const float fraction = span > 0.0f ? std::clamp((*value - low) / span, 0.0f, 1.0f) : 0.0f;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float travel = std::max(0.0f, (max.y - min.y) - capHeight);
    const float capTop = std::round(min.y + travel * (1.0f - fraction));
    ImVec4 fill = tint;
    fill.w = 0.30f;
    draw->AddRectFilled(ImVec2(min.x + 1.0f, capTop + capHeight * 0.5f), ImVec2(max.x - 1.0f, max.y - 1.0f), ImGui::GetColorU32(fill));
    const float shade = active ? 1.0f : (hovered ? 0.85f : 0.70f);
    draw->AddRectFilled(ImVec2(min.x, capTop), ImVec2(max.x, capTop + capHeight), ImGui::GetColorU32(ImVec4(tint.x * shade, tint.y * shade, tint.z * shade, 1.0f)), 2.0f);
    const float letterSize = ImGui::GetFontSize() * 0.85f;
    const ImVec2 textSize = ImGui::CalcTextSize(letter);
    draw->AddText(ImGui::GetFont(), letterSize, ImVec2(min.x + (size.x - textSize.x * 0.85f) * 0.5f, capTop + (capHeight - letterSize) * 0.5f), IM_COL32(240, 240, 240, 255), letter);
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + size.y));
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        *value = resetValue;
    }
    if (hovered || ImGui::IsItemActive()) {
        char shown[48];
        std::snprintf(shown, sizeof(shown), format, static_cast<double>(*value));
        showHelpText((std::string(tip) + "\n" + shown + "\n" + tr("Double-click resets. Right click for more.")).c_str());
    }
    bool openEntry = false;
    if (ImGui::BeginPopupContextItem("faderMenu")) {
        if (ImGui::MenuItem(tr("Enter a value..."))) {
            openEntry = true;
        }
        if (ImGui::MenuItem(tr("Reset"))) {
            *value = resetValue;
        }
        if (!learnId.empty() && controlTargetIndex(learnId) >= 0) {
            if (ImGui::MenuItem(tr("MIDI learn"))) {
                learnTarget(learnId);
            }
        }
        ImGui::EndPopup();
    }
    if (openEntry) {
        ImGui::OpenPopup("faderEntry");
    }
    if (ImGui::BeginPopup("faderEntry")) {
        ImGuiStorage* store = ImGui::GetStateStorage();
        const ImGuiID entryKey = ImGui::GetID("entryValue");
        if (ImGui::IsWindowAppearing()) {
            store->SetFloat(entryKey, *value);
            ImGui::SetKeyboardFocusHere();
        }
        float entry = store->GetFloat(entryKey, *value);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0f);
        if (ImGui::InputFloat("##entry", &entry, 0.0f, 0.0f, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
            *value = std::clamp(entry, low, high);
            changed = true;
            ImGui::CloseCurrentPopup();
        }
        store->SetFloat(entryKey, entry);
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return changed;
}

void App::learnTarget(const std::string& id) {
    if (controlTargetIndex(id) < 0) {
        return;
    }
    control_.startLearn(-1, id, kLearnSeconds);
    toast(std::string(tr("Waiting for a MIDI control. Move it now: ")) + targetLabelById(id));
}

void App::drawLayerStrip(int row, float height) {
    Composition& comp = engine_.comp;
    Layer& layer = comp.layers[static_cast<size_t>(row)];
    if (layer.folded) {
        ImGui::PushID(row);
        const std::string name = layerDisplayName(layer, row);
        const bool selected = row == selectedLayer_;
        const float buttonWidth = ImGui::GetFrameHeight();
        const float nameWidth = std::max(30.0f, ImGui::GetContentRegionAvail().x - (buttonWidth + ImGui::GetStyle().ItemSpacing.x) * 2.0f);
        if (ImGui::Selectable((name + "##folded").c_str(), selected, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(nameWidth, height - 2.0f))) {
            selectedLayer_ = row;
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                layer.folded = false;
            }
        }
        ImGui::SetItemTooltip("%s", tr("Folded layer. Double click to unfold it, right click for its menu."));
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            ImGui::OpenPopup("stripMenu");
        }
        ImGui::SameLine();
        ui::toggleButton("B##foldedBypass", layer.bypass, ImVec2(buttonWidth, height - 2.0f));
        ImGui::SameLine();
        ui::toggleButton("S##foldedSolo", layer.solo, ImVec2(buttonWidth, height - 2.0f));
        if (ImGui::BeginPopup("stripMenu")) {
            drawLayerStripMenu(row);
            ImGui::EndPopup();
        }
        ImGui::PopID();
        return;
    }
    const LayerStripState strip = sanitizeLayerStrip(layerStrip_);
    StripStyle style;
    style.scale = strip.scale;
    style.unit = ui::scale();
    style.gap = 2.0f * style.unit;
    style.rowHeight = std::max(std::ceil(ImGui::GetFontSize() * style.scale) + 3.0f * style.unit, std::floor((height - style.gap * 2.0f) / 3.0f));
    const StripLayout layout = layoutLayerStrip(strip, style.gap, style.unit);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const bool live = engine_.layerLive(row);
    const bool selected = row == selectedLayer_;

    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImU32 edge = IM_COL32(0, 0, 0, 0);
    if (layer.bypass) {
        edge = ImGui::GetColorU32(kStopTint);
    } else if (layer.solo) {
        edge = ImGui::GetColorU32(kSoloTint);
    } else if (live) {
        edge = ImGui::GetColorU32(ui::kAccent);
    }
    draw->AddRectFilled(origin, ImVec2(origin.x + 3.0f * style.unit, origin.y + height), edge);
    unsigned char stripRgb[3];
    if (resolvedLabelColor(layer.color, layer.colorRgb, stripRgb)) {
        const unsigned char* c = stripRgb;
        draw->AddRectFilled(ImVec2(origin.x + 3.0f * style.unit, origin.y), ImVec2(origin.x + 5.0f * style.unit, origin.y + height), IM_COL32(c[0], c[1], c[2], 255));
    }

    pushStripStyle(style);
    g_deckGridProbe.stripRow = style.rowHeight;
    g_deckGridProbe.stripFont = ImGui::GetFontSize();
    ImGui::PushID(row);
    bool openMenu = false;
    const float indent = 5.0f * style.unit;
    const float inner = std::max(40.0f * style.unit, layout.leftWidth - indent);
    const float rowStep = style.rowHeight + style.gap;
    ImGui::SetCursorScreenPos(ImVec2(origin.x + indent, origin.y));
    ImGui::BeginGroup();

    const std::string fullName = layerDisplayName(layer, row);
    std::string tag = "L" + std::to_string(row + 1);
    if (!layer.name.empty() && !layout.faders) {
        tag = fullName;
    }
    const float tagWidth = layout.faders ? std::ceil(ImGui::CalcTextSize("L4").x) + 8.0f * style.unit : inner;
    if (selected) {
        ImGui::PushStyleColor(ImGuiCol_Header, ui::kAccentHover);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ui::kAccentHover);
        ImGui::PushStyleColor(ImGuiCol_Text, ui::kBlack);
    } else if (!live) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.62f, 0.62f, 0.62f, 1.0f));
    }
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.5f, 0.5f));
    if (ImGui::Selectable(tag.c_str(), selected, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(tagWidth, style.rowHeight))) {
        selectedLayer_ = row;
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            layer.folded = !layer.folded;
        }
    }
    ImGui::PopStyleVar();
    if (selected) {
        ImGui::PopStyleColor(3);
    } else if (!live) {
        ImGui::PopStyleColor();
    }
    if (layer.locked || layer.faderStart) {
        const ImVec2 tagMax = ImGui::GetItemRectMax();
        const ImVec2 tagMin = ImGui::GetItemRectMin();
        const float u = style.unit;
        if (layer.locked) {
            const ImVec2 body(tagMax.x - 9.0f * u, tagMin.y + 6.0f * u);
            draw->AddRectFilled(body, ImVec2(body.x + 7.0f * u, body.y + 5.0f * u), IM_COL32(255, 170, 40, 255), 1.0f * u);
            draw->PathArcTo(ImVec2(body.x + 3.5f * u, body.y), 2.4f * u, 3.14159f, 6.28318f, 8);
            draw->PathStroke(IM_COL32(255, 170, 40, 255), 0, 1.4f * u);
        }
        if (layer.faderStart) {
            draw->AddTriangleFilled(ImVec2(tagMin.x + 3.0f * u, tagMax.y - 3.0f * u), ImVec2(tagMin.x + 9.0f * u, tagMax.y - 3.0f * u), ImVec2(tagMin.x + 6.0f * u, tagMax.y - 8.0f * u), IM_COL32(120, 220, 120, 230));
        }
    }
    if (ImGui::BeginDragDropSource()) {
        ImGui::SetDragDropPayload("NVJ_LAYER_MOVE", &row, sizeof(int));
        ImGui::TextUnformatted(fullName.c_str());
        ImGui::EndDragDropSource();
    }
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_LAYER_MOVE")) {
            int from = 0;
            std::memcpy(&from, payload->Data, sizeof(int));
            if (from != row) {
                EditHistory::Transaction batch(history_, engine_.comp);
                if (moveLayer(comp, from, row)) {
                    selectedLayer_ = row;
                }
            }
        }
        ImGui::EndDragDropTarget();
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        openMenu = true;
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
        std::string status = std::string(tr("Layer ")) + std::to_string(row + 1);
        if (!layer.name.empty()) {
            status += "  " + fullName;
        }
        if (layer.locked) {
            status += std::string("\n") + tr("Content locked");
        }
        if (layer.faderStart) {
            status += std::string("\n") + tr("Fader start is on");
        }
        if (layer.maskMode == MaskAllBelow) {
            status += std::string("\n") + tr("Masks the layers below");
        } else if (layer.maskMode == MaskOneBelow) {
            status += std::string("\n") + tr("Masks only the layer below");
        }
        status += std::string("\n") + tr("Blend") + ": " + tr(blendName(layer.blend));
        status += std::string("\n") + tr("Crossfader bus") + ": " + (layer.bus == MixBus::Neutral ? tr("Neutral") : (layer.bus == MixBus::A ? "A" : "B"));
        status += std::string("\n") + tr("Auto Pilot") + ": " + tr(followLabel(layer.autopilot.kind));
        if (layer.transitionSeconds > 0.0f) {
            char seconds[24];
            std::snprintf(seconds, sizeof(seconds), " %.1f s", static_cast<double>(layer.transitionSeconds));
            status += std::string("\n") + tr("Transition") + ": " + (layer.transitionRandom ? std::string(tr("Random transition")) : transitionLabel(layer.transitionType)) + seconds;
        }
        status += std::string("\n") + tr("Right click for more");
        showHelpText(status.c_str());
    }
    if (layout.faders) {
        ImGui::SameLine(0.0f, style.gap);
        ImGui::SetNextItemWidth(std::max(20.0f, inner - tagWidth - style.gap));
        drawLayerBlendCombo("##blend", layer);
        ImGui::SetItemTooltip("%s", tr("Blend mode of this layer"));
    }

    const float buttonWidth = std::floor((inner - style.gap * 2.0f) / 3.0f);
    const ImVec2 buttonSize(buttonWidth, style.rowHeight);
    ImGui::SetCursorScreenPos(ImVec2(origin.x + indent, origin.y + rowStep));
    if (ImGui::Button("X", buttonSize)) {
        engine_.clearLayer(row);
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        openMenu = true;
    }
    ImGui::SetItemTooltip("%s", tr("Stop the clip of this layer"));
    ImGui::SameLine(0.0f, style.gap);
    if (tintedButton("B", kStopTint, layer.bypass, buttonSize)) {
        layer.bypass = !layer.bypass;
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        openMenu = true;
    }
    ImGui::SetItemTooltip("%s", tr("Bypass: hides this layer and keeps its clip"));
    ImGui::SameLine(0.0f, style.gap);
    if (tintedButton("S", kSoloTint, layer.solo, buttonSize)) {
        layer.solo = !layer.solo;
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        openMenu = true;
    }
    ImGui::SetItemTooltip("%s", tr("Solo: shows only the soloed layers"));

    ImGui::SetCursorScreenPos(ImVec2(origin.x + indent, origin.y + rowStep * 2.0f));
    if (!layout.faders) {
        ImGui::SetNextItemWidth(inner);
        ImGui::SliderFloat("##narrowOpacity", &layer.opacity, 0.0f, 1.0f, "");
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            openMenu = true;
        }
        ImGui::SetItemTooltip("%s", tr("V: video opacity of this layer"));
    } else {
        const float stepWidth = std::floor((inner - style.gap) * 0.5f);
        const bool backLit = layer.autopilot.kind == FollowKind::Previous || layer.autopilot.kind == FollowKind::Random || layer.autopilot.kind == FollowKind::Bag;
        const bool forwardLit = layer.autopilot.kind == FollowKind::Next || layer.autopilot.kind == FollowKind::Random || layer.autopilot.kind == FollowKind::Bag;
        if (tintedButton("<", ui::kAccent, backLit, ImVec2(stepWidth, style.rowHeight))) {
            engine_.stepClip(row, -1);
            selectedLayer_ = row;
        }
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            openMenu = true;
        }
        ImGui::SetItemTooltip("%s", tr("Previous clip of this layer. Lit when the Auto Pilot goes backwards."));
        ImGui::SameLine(0.0f, style.gap);
        if (tintedButton(">", ui::kAccent, forwardLit, ImVec2(stepWidth, style.rowHeight))) {
            engine_.stepClip(row, 1);
            selectedLayer_ = row;
        }
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            openMenu = true;
        }
        ImGui::SetItemTooltip("%s", tr("Next clip of this layer. Lit when the Auto Pilot goes forwards."));
    }
    ImGui::EndGroup();

    if (layout.faders) {
        const ImVec2 faderSize(layout.master.width, rowStep * 2.0f - style.gap);
        ImGui::SetCursorScreenPos(ImVec2(origin.x + layout.master.x, origin.y));
        const std::string base = "layer/" + std::to_string(row + 1) + "/";
        stripFader("M", "M", &layer.mix, 0.0f, 1.0f, faderSize, kMasterTint, 1.0f, "%.2f", tr("M: audio and video fader of this layer"), base + "mix");
        ImGui::SetCursorScreenPos(ImVec2(origin.x + layout.audio.x, origin.y));
        float gain = comp.audioMix.layers[static_cast<size_t>(row)].gainDb;
        ImGui::BeginDisabled(engine_.viewingPreparedDeck());
        if (stripFader("A", "A", &gain, kMinStripDb, kMaxStripDb, faderSize, kAudioTint, 0.0f, "%.1f dB", tr("A: audio fader of this layer"), "sound/layer/" + std::to_string(row + 1) + "/level")) {
            comp.audioMix.layers[static_cast<size_t>(row)].gainDb = gain;
        } else if (gain != comp.audioMix.layers[static_cast<size_t>(row)].gainDb) {
            comp.audioMix.layers[static_cast<size_t>(row)].gainDb = gain;
        }
        ImGui::EndDisabled();
        ImGui::SetCursorScreenPos(ImVec2(origin.x + layout.video.x, origin.y));
        stripFader("V", "V", &layer.opacity, 0.0f, 1.0f, faderSize, kVideoTint, 1.0f, "%.2f", tr("V: video opacity of this layer"), base + "opacity");

        const float busBlock = layout.video.x + layout.video.width - layout.master.x;
        const ImVec2 busSize(std::floor((busBlock - style.gap) * 0.5f), style.rowHeight);
        ImGui::SetCursorScreenPos(ImVec2(origin.x + layout.master.x, origin.y + rowStep * 2.0f));
        if (tintedButton("A##busA", kBusA, layer.bus == MixBus::A, busSize)) {
            layer.bus = layer.bus == MixBus::A ? MixBus::Neutral : MixBus::A;
        }
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            openMenu = true;
        }
        ImGui::SetItemTooltip("%s", tr("Crossfader bus A. Click again for Neutral. Neutral layers ignore the crossfader."));
        ImGui::SameLine(0.0f, style.gap);
        if (tintedButton("B##busB", kBusB, layer.bus == MixBus::B, busSize)) {
            layer.bus = layer.bus == MixBus::B ? MixBus::Neutral : MixBus::B;
        }
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            openMenu = true;
        }
        ImGui::SetItemTooltip("%s", tr("Crossfader bus B. Click again for Neutral. Neutral layers ignore the crossfader."));
    }

    if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount) {
        const int clip = layer.cells[static_cast<size_t>(layer.activeColumn)];
        MediaPlayer* player = clip >= 0 ? engine_.mediaPlayer(clip) : nullptr;
        if (player != nullptr && player->controllable()) {
            const double duration = player->videoInfo().duration;
            const float barHeight = 3.0f * style.unit;
            const ImVec2 barMin(origin.x + indent, origin.y + height - barHeight - 1.0f);
            const float barWidth = std::max(10.0f, layout.leftWidth - indent - style.gap);
            ImGui::SetCursorScreenPos(ImVec2(barMin.x, barMin.y - 1.0f * style.unit));
            ImGui::InvisibleButton("##stripScrub", ImVec2(barWidth, barHeight + 2.0f * style.unit));
            if (ImGui::IsItemActive() && !(engine_.viewingPreparedDeck() && engine_.clipOnAir(clip))) {
                const float t = std::clamp((ImGui::GetIO().MousePos.x - barMin.x) / barWidth, 0.0f, 1.0f);
                player->scrubTo(static_cast<double>(t) * duration);
            }
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                openMenu = true;
            }
            ImGui::SetItemTooltip("%s", tr("Where the clip is. Drag to scratch through it."));
            const float progress = static_cast<float>(std::clamp(player->position() / duration, 0.0, 1.0));
            draw->AddRectFilled(barMin, ImVec2(barMin.x + barWidth, barMin.y + barHeight), IM_COL32(25, 25, 30, 230), 1.0f);
            draw->AddRectFilled(barMin, ImVec2(barMin.x + barWidth * progress, barMin.y + barHeight), ImGui::GetColorU32(ui::kAccent), 1.0f);
        }
    }
    if (openMenu) {
        ImGui::OpenPopup("stripMenu");
    }
    if (ImGui::BeginPopup("stripMenu")) {
        drawLayerStripMenu(row);
        ImGui::EndPopup();
    }
    ImGui::PopID();
    popStripStyle();
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + height));
    ImGui::Dummy(ImVec2(layerStripWidth(strip, style.unit) - 4.0f * style.unit, 0.0f));
}

void App::drawLayerStripMenu(int row) {
    Layer& layer = engine_.comp.layers[static_cast<size_t>(row)];
    ImGui::TextDisabled("%s %d", tr("Layer"), row + 1);
    if (!layer.name.empty()) {
        ImGui::SameLine();
        ImGui::TextUnformatted(layerDisplayName(layer, row).c_str());
    }
    ImGui::SetNextItemWidth(ui::px(200.0f));
    char nameBuffer[64];
    utf::copyTo(nameBuffer, layer.name);
    if (ImGui::InputTextWithHint("##layerName", tr("Name of the layer"), nameBuffer, sizeof(nameBuffer))) {
        layer.name = utf::cut(std::string(nameBuffer), kMaxLayerName);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        history_.checkpoint(engine_.comp);
    }
    ImGui::SetItemTooltip("%s", tr("A # in the name becomes the number of the layer. Leave it empty for L and the number."));
    if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount && layer.cells[static_cast<size_t>(layer.activeColumn)] >= 0) {
        ClipPlayback& playback = layer.playback[static_cast<size_t>(layer.activeColumn)];
        ImGui::SeparatorText(tr("Playing clip"));
        ImGui::SetNextItemWidth(ui::px(200.0f));
        ui::speedSlider(tr("Clip speed"), &playback.speed, kMinPlaySpeed, kMaxPlaySpeed);
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            history_.checkpoint(engine_.comp);
        }
        bool backwards = playback.speed < 0.0f;
        if (ImGui::Checkbox(tr("Play backwards"), &backwards)) {
            playback.speed = backwards ? -std::fabs(playback.speed) : std::fabs(playback.speed);
            history_.checkpoint(engine_.comp);
        }
        const char* loops[kLoopModeCount] = {tr("Loop"), tr("Ping-pong"), tr("Once, hold last frame"), tr("Once, then disappear"), tr("Random jumps")};
        int loop = static_cast<int>(playback.loop);
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ImGui::Combo(tr("Loop mode"), &loop, loops, kLoopModeCount)) {
            playback.loop = static_cast<LoopMode>(loop);
            history_.checkpoint(engine_.comp);
        }
        ImGui::Separator();
    }
    if (ImGui::BeginMenu(tr("Colour"))) {
        for (int k = 0; k < kCellColorCount; ++k) {
            if (ImGui::MenuItem(tr(labelColorName(k)), nullptr, !customColorSet(layer.colorRgb) && layer.color == k)) {
                history_.checkpoint(engine_.comp);
                layer.color = static_cast<std::uint8_t>(k);
                layer.colorRgb = 0;
            }
        }
        ImGui::Separator();
        if (ImGui::BeginMenu(tr("Any colour"))) {
            unsigned char now[3] = {128, 128, 128};
            resolvedLabelColor(layer.color, layer.colorRgb, now);
            float pick[3] = {now[0] / 255.0f, now[1] / 255.0f, now[2] / 255.0f};
            if (ImGui::ColorPicker3("##layerAnyColour", pick, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_DisplayHex)) {
                if (!customColorSet(layer.colorRgb)) {
                    history_.checkpoint(engine_.comp);
                }
                layer.colorRgb = packCustomColor(static_cast<int>(pick[0] * 255.0f + 0.5f), static_cast<int>(pick[1] * 255.0f + 0.5f), static_cast<int>(pick[2] * 255.0f + 0.5f));
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                history_.checkpoint(engine_.comp);
            }
            ImGui::EndMenu();
        }
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem(tr("Fold this layer"), nullptr, layer.folded)) {
        layer.folded = !layer.folded;
    }
    ImGui::SetItemTooltip("%s", tr("A folded layer takes less room in the grid. A double click on the layer name folds and unfolds it too."));
    {
        Composition& comp = engine_.comp;
        clampShape(comp);
        const bool room = comp.layerCount < kLayerCount;
        if (ImGui::MenuItem(tr("Insert a layer above"), nullptr, false, room)) {
            EditHistory::Transaction batch(history_, engine_.comp);
            if (insertLayer(comp, row + 1)) {
                selectedLayer_ = row + 1;
            }
        }
        if (ImGui::MenuItem(tr("Insert a layer below"), nullptr, false, room)) {
            EditHistory::Transaction batch(history_, engine_.comp);
            if (insertLayer(comp, row)) {
                selectedLayer_ = row;
            }
        }
        if (ImGui::MenuItem(tr("Duplicate this layer"), nullptr, false, room)) {
            EditHistory::Transaction batch(history_, engine_.comp);
            if (duplicateLayer(comp, row)) {
                selectedLayer_ = row + 1;
            }
        }
        if (ImGui::MenuItem(tr("Move up"), nullptr, false, row + 1 < comp.layerCount)) {
            EditHistory::Transaction batch(history_, engine_.comp);
            if (moveLayer(comp, row, row + 1)) {
                selectedLayer_ = row + 1;
            }
        }
        if (ImGui::MenuItem(tr("Move down"), nullptr, false, row > 0)) {
            EditHistory::Transaction batch(history_, engine_.comp);
            if (moveLayer(comp, row, row - 1)) {
                selectedLayer_ = row - 1;
            }
        }
        const bool layerOnAir = playsBehindTheView(engine_, row, -1);
        if (ImGui::MenuItem(tr("Remove this layer"), nullptr, false, comp.layerCount > 1 && !layerOnAir)) {
            EditHistory::Transaction batch(history_, engine_.comp);
            engine_.clearLayer(row);
            if (removeLayer(comp, row)) {
                selectedLayer_ = std::clamp(selectedLayer_, 0, comp.layerCount - 1);
            }
        }
        if (!layerOnAir) {
            ImGui::SetItemTooltip(tr("A composition has 1 to %d layers. Controllers and shortcuts follow the position, so Layer 2 is always the second layer from the bottom."), kLayerCount);
        }
        explainWhyItStays(layerOnAir);
    }
    ImGui::Separator();
    if (ImGui::MenuItem(tr("Stop clip"))) {
        engine_.clearLayer(row);
    }
    if (ImGui::MenuItem(tr("Previous clip"))) {
        engine_.stepClip(row, -1);
    }
    if (ImGui::MenuItem(tr("Next clip"))) {
        engine_.stepClip(row, 1);
    }
    ImGui::Separator();
    ImGui::MenuItem(tr("Lock content"), nullptr, &layer.locked);
    ImGui::SetItemTooltip("%s", tr("While locked, this layer keeps its clip: no other clip starts here and the clip cannot be stopped."));
    ImGui::MenuItem(tr("Keep when switching decks"), nullptr, &layer.keepOnDeckSwitch);
    ImGui::SetItemTooltip("%s", tr("This layer stays as it is when you switch to another deck: same clips, same clip playing, same effects. Good for a logo, an overlay or a camera."));
    if (const int home = engine_.comp.keptHome[static_cast<size_t>(row)]; home >= 0) {
        ImGui::TextDisabled("%s: %s", tr("Belongs to"), deckDisplayName(engine_.comp, home).c_str());
    }
    ImGui::MenuItem(tr("Fader start"), nullptr, &layer.faderStart);
    ImGui::SetItemTooltip("%s", tr("Starts the clip from the beginning each time the layer fader comes up from zero."));
    ImGui::MenuItem(tr("Fader stop"), nullptr, &layer.faderStop);
    ImGui::SetItemTooltip("%s", tr("The clip pauses while the layer fader is at zero and plays on from the same spot when it comes up."));
    if (ImGui::BeginMenu(tr("Resolution"))) {
        const char* sizes[] = {tr("Like the project"), "100 %", "75 %", "50 %", "25 %", tr("Own size")};
        for (int r = 0; r < 6; ++r) {
            if (ImGui::MenuItem(sizes[r], nullptr, layer.resolution == r)) {
                layer.resolution = r;
            }
        }
        if (layer.resolution == 5) {
            int size[2] = {layer.customWidth, layer.customHeight};
            ImGui::SetNextItemWidth(ui::px(160.0f));
            if (ImGui::InputInt2("##layerOwnSize", size)) {
                layer.customWidth = std::clamp(size[0], 16, 8192);
                layer.customHeight = std::clamp(size[1], 16, 8192);
            }
            const char* fits[3] = {tr("Stretch"), tr("Fit"), tr("Fill")};
            for (int f = 0; f < 3; ++f) {
                if (f > 0) {
                    ImGui::SameLine();
                }
                if (ImGui::RadioButton(fits[f], layer.sizeFit == f)) {
                    layer.sizeFit = f;
                }
            }
            ImGui::TextDisabled("%s", tr("Stretch may distort, Fit shows all of it with bars, Fill cuts off the edges."));
        }
        ImGui::EndMenu();
    }
    ImGui::SetItemTooltip("%s", tr("A smaller size saves graphics power, for example for soft backgrounds. The effects of the layer run at this size too."));
    ImGui::MenuItem(tr("Ignore column triggers"), nullptr, &layer.ignoreColumn);
    ImGui::SetItemTooltip("%s", tr("Clicking a column button does not start clips on this layer. A click on a cell still does."));
    {
        bool mask = layer.maskMode == MaskAllBelow;
        if (ImGui::MenuItem(tr("Mask the layers below"), nullptr, &mask)) {
            layer.maskMode = mask ? MaskAllBelow : MaskOff;
        }
        ImGui::SetItemTooltip("%s", tr("This layer is not shown itself. Its brightness cuts out everything below it: white keeps the picture, black hides it."));
        bool maskOne = layer.maskMode == MaskOneBelow;
        if (ImGui::MenuItem(tr("Mask only the layer below"), nullptr, &maskOne, row > 0)) {
            layer.maskMode = maskOne ? MaskOneBelow : MaskOff;
        }
        ImGui::SetItemTooltip("%s", tr("This layer is not shown itself. Its brightness cuts out only the layer directly below it, which becomes see-through where the mask is dark. The layers further down stay."));
    }
    ImGui::MenuItem(tr("Start the first clip on load"), nullptr, &layer.triggerFirst);
    ImGui::SetItemTooltip("%s", tr("When a composition or deck is loaded, this layer starts its first clip by itself."));
    ImGui::Separator();
    if (ImGui::BeginMenu(tr("Crossfader bus"))) {
        for (int b = 0; b < kMixBusCount; ++b) {
            const MixBus bus = static_cast<MixBus>(b);
            const char* name = bus == MixBus::Neutral ? tr("Neutral") : (bus == MixBus::A ? "A" : "B");
            if (ImGui::MenuItem(name, nullptr, layer.bus == bus)) {
                layer.bus = bus;
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(tr("Auto Pilot"))) {
        const FollowKind kinds[5] = {FollowKind::Hold, FollowKind::Next, FollowKind::Previous, FollowKind::Random, FollowKind::Bag};
        for (const FollowKind kind : kinds) {
            const bool current = kind == FollowKind::Hold ? !autopilotActive(layer) : layer.autopilot.kind == kind;
            if (ImGui::MenuItem(tr(followLabel(kind)), nullptr, current)) {
                layer.autopilot.kind = kind;
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(tr("Transition"))) {
        const bool off = layer.transitionSeconds <= 0.0f;
        if (ImGui::MenuItem(tr("Off"), nullptr, off)) {
            layer.transitionSeconds = 0.0f;
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Random transition"), nullptr, !off && layer.transitionRandom)) {
            layer.transitionRandom = true;
            if (layer.transitionSeconds <= 0.0f) {
                layer.transitionSeconds = 1.0f;
            }
        }
        ImGui::SetItemTooltip("%s", tr("Each clip change picks one of the transitions by chance."));
        drawTransitionChoices(off || layer.transitionRandom ? std::string() : transitionKey(layer.transitionType), row, -1, [&layer](int type) {
            layer.transitionType = type;
            layer.transitionRandom = false;
            layer.transitionSeconds = layer.transitionSeconds > 0.0f ? layer.transitionSeconds : 1.0f;
        });
        ImGui::Separator();
        ImGui::SetNextItemWidth(ui::px(150.0f));
        ImGui::SliderFloat("##transitionSeconds", &layer.transitionSeconds, 0.0f, kMaxLayerTransitionSeconds, "%.1f s", ImGuiSliderFlags_Logarithmic);
        ImGui::SetItemTooltip("%s", tr("Length of the change between two clips of this layer. 0 switches at once."));
        ImGui::MenuItem(tr("Auto Pilot starts the next clip early"), nullptr, &layer.pilotEarly, !off);
        ImGui::SetItemTooltip("%s", tr("Starts the next clip one transition length before the end."));
        ImGui::EndMenu();
    }
    ImGui::Separator();
    if (ImGui::BeginMenu(tr("MIDI learn"))) {
        const std::string base = "layer/" + std::to_string(row + 1) + "/";
        struct Entry {
            const char* label;
            std::string id;
        };
        const Entry entries[] = {
            {tr("Fader M"), base + "mix"},
            {tr("Fader A"), "sound/layer/" + std::to_string(row + 1) + "/level"},
            {tr("Fader V"), base + "opacity"},
            {tr("Stop clip"), base + "clear"},
            {tr("Bypass"), base + "bypass"},
            {tr("Solo"), base + "solo"},
            {tr("Previous clip"), base + "previous"},
            {tr("Next clip"), base + "next"},
            {tr("Bus A"), base + "bus-a"},
            {tr("Bus B"), base + "bus-b"},
            {tr("Auto Pilot next"), base + "autopilot-next"},
            {tr("Auto Pilot previous"), base + "autopilot-previous"},
            {tr("Auto Pilot random"), base + "autopilot-random"},
            {tr("Transition length"), base + "transition-time"},
        };
        for (const Entry& entry : entries) {
            if (controlTargetIndex(entry.id) >= 0 && ImGui::MenuItem(entry.label)) {
                learnTarget(entry.id);
            }
        }
        ImGui::EndMenu();
    }
    ImGui::Separator();
    if (ImGui::MenuItem(tr("Reset fader and transition"))) {
        layer.mix = 1.0f;
        layer.opacity = 1.0f;
        layer.transitionSeconds = 0.0f;
        float& gain = engine_.comp.audioMix.layers[static_cast<size_t>(row)].gainDb;
        gain = engine_.viewingPreparedDeck() ? gain : 0.0f;
    }
    drawLayerMenu(row);
}

void App::drawCompositionTransitionMenu() {
    DeckSettings& settings = engine_.comp.deckSettings;
    ImGui::TextDisabled("%s", tr("Transition between decks"));
    ImGui::SetNextItemWidth(ui::px(170.0f));
    drawDeckTransitionCombo("##compTransition");
    ImGui::Checkbox(trId("Beat sync", "compTransSync"), &settings.syncBeats);
    ImGui::SetNextItemWidth(ui::px(170.0f));
    if (settings.syncBeats) {
        ImGui::SliderInt("##compTransBeats", &settings.beats, 1, 32, tr("%d beats"));
    } else {
        ImGui::SliderFloat("##compTransSeconds", &settings.seconds, 0.0f, 10.0f, "%.1f s");
    }
}

void App::drawCompositionStripMenu() {
    ImGui::TextDisabled("%s", tr("Composition"));
    ImGui::Separator();
    if (ImGui::MenuItem(tr("Stop all clips"))) {
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
    }
    if (ImGui::MenuItem(tr("Blackout"), nullptr, engine_.blackout)) {
        engine_.blackout = !engine_.blackout;
    }
    if (ImGui::BeginMenu(tr("Crossfader"))) {
        Crossfader& fader = engine_.comp.crossfader;
        if (ImGui::MenuItem(tr("To A"))) {
            crossfaderJump(0.0f);
        }
        if (ImGui::MenuItem(tr("Center"))) {
            crossfaderJump(0.5f);
        }
        if (ImGui::MenuItem(tr("To B"))) {
            crossfaderJump(1.0f);
        }
        ImGui::Separator();
        ImGui::TextDisabled("%s", tr("How A and B are mixed"));
        if (ImGui::MenuItem(tr("Crossfade"), nullptr, fader.blend < 0)) {
            fader.blend = -1;
        }
        ImGui::SetItemTooltip("%s", tr("A fades out while B fades in, with the curve above."));
        if (ImGui::BeginMenu(tr("Blend mode"))) {
            for (int b = 1; b < kEffectBlendModeCount; ++b) {
                if (ImGui::MenuItem(tr(blendName(b)), nullptr, fader.blend == b)) {
                    fader.blend = b;
                }
            }
            ImGui::EndMenu();
        }
        ImGui::SetItemTooltip("%s", tr("B is laid over A with this blend mode, the crossfader sets how strong."));
        ImGui::Separator();
        ImGui::TextDisabled("%s", tr("The A, - and B buttons"));
        if (ImGui::MenuItem(tr("Jump"), nullptr, fader.behavior == CrossfaderBehavior::Jump)) {
            fader.behavior = CrossfaderBehavior::Jump;
        }
        ImGui::SetItemTooltip("%s", tr("The crossfader jumps to the button at once."));
        if (ImGui::MenuItem(tr("Jump and return"), nullptr, fader.behavior == CrossfaderBehavior::JumpReturn)) {
            fader.behavior = CrossfaderBehavior::JumpReturn;
        }
        ImGui::SetItemTooltip("%s", tr("The crossfader stays at the button while you hold it and goes back when you let go."));
        if (ImGui::MenuItem(tr("Jump, second click goes back"), nullptr, fader.behavior == CrossfaderBehavior::JumpBack)) {
            fader.behavior = CrossfaderBehavior::JumpBack;
        }
        ImGui::SetItemTooltip("%s", tr("The first click jumps to the button, a second click on the same button goes back to where the crossfader was."));
        if (ImGui::MenuItem(trId("Fade", "crossfaderFade"), nullptr, fader.behavior == CrossfaderBehavior::Fade)) {
            fader.behavior = CrossfaderBehavior::Fade;
        }
        ImGui::SetItemTooltip("%s", tr("The crossfader slides to the button over the fade time."));
        if (fader.behavior == CrossfaderBehavior::Fade) {
            ImGui::SetNextItemWidth(ui::px(160.0f));
            ImGui::SliderFloat(trId("Fade time", "xfFadeTime"), &fader.fadeSeconds, 0.05f, 30.0f, "%.2f s", ImGuiSliderFlags_Logarithmic);
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(tr("Transition"))) {
        drawCompositionTransitionMenu();
        ImGui::EndMenu();
    }
    if (layerStrip_.showSpeed && ImGui::BeginMenu(tr("Speed of all clips"))) {
        Composition& comp = engine_.comp;
        const auto directionButton = [&](const char* label, int direction, const char* tip) {
            const bool on = comp.clipDirection == direction;
            if (on) {
                ImGui::PushStyleColor(ImGuiCol_Button, ui::kAccent);
                ImGui::PushStyleColor(ImGuiCol_Text, ui::kBlack);
            }
            if (ImGui::Button(label, ImVec2(ui::px(44.0f), 0.0f))) {
                comp.clipDirection = direction;
            }
            if (on) {
                ImGui::PopStyleColor(2);
            }
            ImGui::SetItemTooltip("%s", tip);
        };
        directionButton("<<##clipsBack", -1, tr("All clips play backwards"));
        ImGui::SameLine();
        directionButton("||##clipsPause", 0, tr("All clips pause"));
        ImGui::SameLine();
        directionButton(">>##clipsForward", 1, tr("All clips play forwards"));
        ImGui::SetNextItemWidth(ui::px(180.0f));
        ImGui::SliderFloat(trId("Speed", "clipSpeedAll"), &comp.clipSpeed, kMinClipSpeed, kMaxClipSpeed, "%.2fx");
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            comp.clipSpeed = std::clamp(comp.clipSpeed, kMinClipSpeed, kMaxClipSpeed);
        }
        if (ImGui::SmallButton(trId("Normal", "clipSpeedReset"))) {
            comp.clipSpeed = 1.0f;
            comp.clipDirection = 1;
        }
        ImGui::TextDisabled("%s", tr("Works on top of the speed of each layer and clip."));
        ImGui::EndMenu();
    }
    ImGui::Separator();
    if (ImGui::BeginMenu(tr("MIDI learn"))) {
        struct Entry {
            const char* label;
            const char* id;
        };
        const Entry entries[] = {
            {tr("Fader M"), "master/mix"},
            {tr("Fader A"), "sound/master/level"},
            {tr("Fader V"), "master/level"},
            {tr("Stop all clips"), "master/stop"},
            {tr("Blackout"), "master/blackout"},
            {tr("Crossfader"), "mixer/crossfader"},
        };
        for (const Entry& entry : entries) {
            if (controlTargetIndex(entry.id) >= 0 && ImGui::MenuItem(entry.label)) {
                learnTarget(entry.id);
            }
        }
        ImGui::EndMenu();
    }
    ImGui::Separator();
    if (ImGui::MenuItem(tr("Reset faders"))) {
        engine_.comp.master.mix = 1.0f;
        engine_.comp.master.level = 1.0f;
        engine_.comp.audioMix.master.gainDb = 0.0f;
    }
}

void App::drawCompositionStrip(float height) {
    Composition& comp = engine_.comp;
    const LayerStripState strip = sanitizeLayerStrip(layerStrip_);
    StripStyle style;
    style.scale = strip.scale;
    style.unit = ui::scale();
    style.gap = 2.0f * style.unit;
    style.rowHeight = std::max(std::ceil(ImGui::GetFontSize() * style.scale) + 3.0f * style.unit, std::floor((height - style.gap * 2.0f) / 3.0f));
    const StripLayout layout = layoutLayerStrip(strip, style.gap, style.unit);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + 3.0f * style.unit, origin.y + height), engine_.blackout ? ImGui::GetColorU32(kStopTint) : ImGui::GetColorU32(ImVec4(0.45f, 0.45f, 0.45f, 1.0f)));

    pushStripStyle(style);
    g_deckGridProbe.compRow = style.rowHeight;
    g_deckGridProbe.compFont = ImGui::GetFontSize();
    ImGui::PushID("composition");
    bool openMenu = false;
    bool openTransition = false;
    const float indent = 5.0f * style.unit;
    const float inner = std::max(40.0f * style.unit, layout.leftWidth - indent);
    const float rowStep = style.rowHeight + style.gap;
    ImGui::SetCursorScreenPos(ImVec2(origin.x + indent, origin.y));
    ImGui::BeginGroup();
    const float tagWidth = std::ceil(ImGui::CalcTextSize("Comp").x) + 8.0f * style.unit;
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Comp"));
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        openMenu = true;
    }
    if (globalClipRate(comp) != 1.0f) {
        const ImVec2 tagMin = ImGui::GetItemRectMin();
        const ImVec2 tagMax = ImGui::GetItemRectMax();
        draw->AddRectFilled(ImVec2(tagMin.x, tagMax.y - 2.0f * style.unit), tagMax, comp.clipDirection == 0 ? IM_COL32(230, 80, 60, 255) : IM_COL32(255, 180, 40, 255));
    }
    ImGui::SetItemTooltip("%s", globalClipRate(comp) != 1.0f ? tr("Composition: global controls. Right click for more. The speed of all clips is changed.") : tr("Composition: global controls. Right click for more."));
    ImGui::SameLine(0.0f, style.gap);
    ImGui::SetNextItemWidth(std::max(20.0f, inner - tagWidth - style.gap));
    ImGui::SliderFloat("##xfade", &comp.crossfader.position, 0.0f, 1.0f, "");
    if (ImGui::IsItemActive()) {
        engine_.cancelCrossfade();
    }
    ImGui::SetItemTooltip("%s", tr("Global crossfader. Left is bus A, right is bus B."));

    const float buttonWidth = std::floor((inner - style.gap * 2.0f) / 3.0f);
    const ImVec2 buttonSize(buttonWidth, style.rowHeight);
    ImGui::SetCursorScreenPos(ImVec2(origin.x + indent, origin.y + rowStep));
    const bool stopFits = textFits(tr("Stop"), buttonWidth);
    if (ImGui::Button(stopFits ? trId("Stop", "compStop") : "###compStop", buttonSize)) {
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
    }
    if (!stopFits) {
        const ImVec2 low = ImGui::GetItemRectMin();
        const ImVec2 high = ImGui::GetItemRectMax();
        const float half = std::floor(std::min(high.x - low.x, high.y - low.y) * 0.24f);
        const ImVec2 middle(std::floor((low.x + high.x) * 0.5f), std::floor((low.y + high.y) * 0.5f));
        draw->AddRectFilled(ImVec2(middle.x - half, middle.y - half), ImVec2(middle.x + half, middle.y + half), ImGui::GetColorU32(ImGuiCol_Text));
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        openMenu = true;
    }
    ImGui::SetItemTooltip("%s", tr("Stop all clips"));
    ImGui::SameLine(0.0f, style.gap);
    if (tintedButton(textFits(tr("Black"), buttonWidth) ? trId("Black", "compBlack") : "BO###compBlack", kStopTint, engine_.blackout, buttonSize)) {
        engine_.blackout = !engine_.blackout;
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        openMenu = true;
    }
    ImGui::SetItemTooltip("%s", tr("Blackout: the output turns black, all clips keep running"));
    ImGui::SameLine(0.0f, style.gap);
    if (ImGui::Button("T", buttonSize)) {
        openTransition = true;
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        openMenu = true;
    }
    ImGui::SetItemTooltip("%s", tr("Global transition settings"));

    ImGui::SetCursorScreenPos(ImVec2(origin.x + indent, origin.y + rowStep * 2.0f));
    if (layout.faders) {
        crossfaderButton(0.5f, ImGui::Button("-", ImVec2(inner, style.rowHeight)));
        ImGui::SetItemTooltip("%s", tr("Crossfader to the center"));
    } else {
        crossfaderButton(0.0f, tintedButton("A", kBusA, comp.crossfader.position <= 0.001f, buttonSize));
        ImGui::SetItemTooltip("%s", tr("Crossfader fully to bus A"));
        ImGui::SameLine(0.0f, style.gap);
        crossfaderButton(0.5f, ImGui::Button("-", buttonSize));
        ImGui::SetItemTooltip("%s", tr("Crossfader to the center"));
        ImGui::SameLine(0.0f, style.gap);
        crossfaderButton(1.0f, tintedButton("B##xfB", kBusB, comp.crossfader.position >= 0.999f, buttonSize));
        ImGui::SetItemTooltip("%s", tr("Crossfader fully to bus B"));
    }
    ImGui::EndGroup();

    if (layout.faders) {
        const ImVec2 faderSize(layout.master.width, rowStep * 2.0f - style.gap);
        ImGui::SetCursorScreenPos(ImVec2(origin.x + layout.master.x, origin.y));
        stripFader("M", "M", &comp.master.mix, 0.0f, 1.0f, faderSize, kMasterTint, 1.0f, "%.2f", tr("M: audio and video fader of the whole composition"), "master/mix");
        ImGui::SetCursorScreenPos(ImVec2(origin.x + layout.audio.x, origin.y));
        stripFader("A", "A", &comp.audioMix.master.gainDb, kMinStripDb, kMaxStripDb, faderSize, kAudioTint, 0.0f, "%.1f dB", tr("A: audio fader of the whole composition"), "sound/master/level");
        ImGui::SetCursorScreenPos(ImVec2(origin.x + layout.video.x, origin.y));
        stripFader("V", "V", &comp.master.level, 0.0f, 1.0f, faderSize, kVideoTint, 1.0f, "%.2f", tr("V: video level of the whole composition"), "master/level");

        const float busBlock = layout.video.x + layout.video.width - layout.master.x;
        const ImVec2 busSize(std::floor((busBlock - style.gap) * 0.5f), style.rowHeight);
        ImGui::SetCursorScreenPos(ImVec2(origin.x + layout.master.x, origin.y + rowStep * 2.0f));
        crossfaderButton(0.0f, tintedButton("A##xfA", kBusA, comp.crossfader.position <= 0.001f, busSize));
        ImGui::SetItemTooltip("%s", tr("Crossfader fully to bus A"));
        ImGui::SameLine(0.0f, style.gap);
        crossfaderButton(1.0f, tintedButton("B##xfB", kBusB, comp.crossfader.position >= 0.999f, busSize));
        ImGui::SetItemTooltip("%s", tr("Crossfader fully to bus B"));
    }

    if (openMenu) {
        ImGui::OpenPopup("compMenu");
    }
    if (openTransition) {
        ImGui::OpenPopup("compTransition");
    }
    if (ImGui::BeginPopup("compMenu")) {
        drawCompositionStripMenu();
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("compTransition")) {
        drawCompositionTransitionMenu();
        ImGui::EndPopup();
    }
    ImGui::PopID();
    popStripStyle();
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + height));
    ImGui::Dummy(ImVec2(layerStripWidth(strip, style.unit) - 4.0f * style.unit, 0.0f));
}

void App::crossfaderJump(float target) {
    if (engine_.comp.crossfader.behavior == CrossfaderBehavior::Fade) {
        engine_.fadeCrossfaderTo(target);
    } else {
        engine_.cancelCrossfade();
        engine_.comp.crossfader.position = target;
    }
}

void App::crossfaderButton(float target, bool clicked) {
    Crossfader& fader = engine_.comp.crossfader;
    if (fader.behavior == CrossfaderBehavior::JumpReturn) {
        if (ImGui::IsItemActivated()) {
            engine_.cancelCrossfade();
            crossfaderReturn_ = fader.position;
            fader.position = target;
        }
        if (ImGui::IsItemDeactivated() && crossfaderReturn_ >= 0.0f) {
            fader.position = crossfaderReturn_;
            crossfaderReturn_ = -1.0f;
        }
        return;
    }
    if (fader.behavior == CrossfaderBehavior::JumpBack) {
        if (clicked) {
            engine_.cancelCrossfade();
            if (std::fabs(fader.position - target) < 0.001f && crossfaderBack_ >= 0.0f) {
                fader.position = crossfaderBack_;
                crossfaderBack_ = -1.0f;
            } else {
                crossfaderBack_ = fader.position;
                fader.position = target;
            }
        }
        return;
    }
    if (clicked) {
        crossfaderJump(target);
    }
}

void App::drawLayerStripOptions() {
    LayerStripState next = layerStrip_;
    ImGui::TextDisabled("%s", tr("Layer strip"));
    ImGui::Separator();
    ImGui::Checkbox(trId("Narrow strip", "stripCollapsed"), &next.collapsed);
    ImGui::SetItemTooltip("%s", tr("Shows only the layer name, X, B, S and a thin opacity bar."));
    ImGui::Checkbox(trId("Show composition row", "stripComposition"), &next.showComposition);
    ImGui::Checkbox(trId("Show speed sliders", "stripSpeed"), &next.showSpeed);
    ImGui::SetItemTooltip("%s", tr("Off hides the speed sliders so they are not moved by accident."));
    ImGui::Checkbox(trId("Time left on playing cells", "stripCountdown"), &next.cellCountdown);
    ImGui::SetItemTooltip("%s", tr("A ring on a playing video shrinks until its end."));
    ImGui::SetNextItemWidth(ui::px(160.0f));
    ImGui::SliderFloat(trId("Width", "stripWidth"), &next.width, kLayerStripMinWidth, kLayerStripMaxWidth, "%.0f px");
    ImGui::SetNextItemWidth(ui::px(160.0f));
    ImGui::SliderFloat(trId("Size", "stripScale"), &next.scale, kLayerStripMinScale, kLayerStripMaxScale, "%.2f");
    if (ImGui::MenuItem(tr("Reset layer strip"))) {
        next = LayerStripState{};
    }
    next = sanitizeLayerStrip(next);
    if (!(next == layerStrip_)) {
        layerStrip_ = next;
        ImGui::MarkIniSettingsDirty();
    }
}

void App::drawLayerStripHeader(float width) {
    const std::string& activeName = engine_.comp.deckNames[static_cast<size_t>(engine_.comp.activeDeck)];
    const std::string title = activeName.empty() ? engine_.comp.name : activeName;
    const float buttonWidth = std::ceil(ImGui::GetFrameHeight() * 1.2f);
    const float textWidth = std::max(10.0f, width - buttonWidth * 2.0f - 12.0f);
    ImGui::AlignTextToFramePadding();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    ImGui::PushClipRect(start, ImVec2(start.x + textWidth, start.y + ImGui::GetFrameHeight()), true);
    ImGui::TextDisabled("%s", title.c_str());
    ImGui::PopClipRect();
    ImGui::SetCursorScreenPos(ImVec2(start.x + textWidth + 2.0f, start.y));
    if (ImGui::Button(layerStrip_.collapsed ? ">" : "<", ImVec2(buttonWidth, 0.0f))) {
        layerStrip_.collapsed = !layerStrip_.collapsed;
        ImGui::MarkIniSettingsDirty();
    }
    ImGui::SetItemTooltip("%s", layerStrip_.collapsed ? tr("Widen the layer strip") : tr("Narrow the layer strip"));
    ImGui::SameLine(0.0f, 2.0f);
    if (ImGui::Button("...##stripOptions", ImVec2(buttonWidth, 0.0f))) {
        ImGui::OpenPopup("stripOptions");
    }
    ImGui::SetItemTooltip("%s", tr("Layer strip: width, size and composition row"));
    if (ImGui::BeginPopup("stripOptions")) {
        drawLayerStripOptions();
        ImGui::EndPopup();
    }
}

void App::registerLayerStripSettings() {
    stripHandler = ImGuiSettingsHandler();
    stripHandler.TypeName = "NyrexLayerStrip";
    stripHandler.TypeHash = ImHashStr(stripHandler.TypeName);
    stripHandler.UserData = &layerStrip_;
    stripHandler.ReadInitFn = [](ImGuiContext*, ImGuiSettingsHandler* handler) {
        *static_cast<LayerStripState*>(handler->UserData) = LayerStripState{};
    };
    stripHandler.ReadOpenFn = [](ImGuiContext*, ImGuiSettingsHandler* handler, const char* name) -> void* {
        return std::strcmp(name, "Strip") == 0 ? handler->UserData : nullptr;
    };
    stripHandler.ReadLineFn = [](ImGuiContext*, ImGuiSettingsHandler*, void* entry, const char* line) {
        if (entry == nullptr || line == nullptr) {
            return;
        }
        const char* equals = std::strchr(line, '=');
        if (equals == nullptr || equals == line) {
            return;
        }
        applyLayerStripSetting(*static_cast<LayerStripState*>(entry), std::string(line, static_cast<size_t>(equals - line)), std::string(equals + 1));
    };
    stripHandler.WriteAllFn = [](ImGuiContext*, ImGuiSettingsHandler* handler, ImGuiTextBuffer* buffer) {
        buffer->appendf("[%s][Strip]\n", handler->TypeName);
        buffer->append(formatLayerStrip(*static_cast<LayerStripState*>(handler->UserData)).c_str());
        buffer->append("\n");
    };
    ImGui::AddSettingsHandler(&stripHandler);
}

}
