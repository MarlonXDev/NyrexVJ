#include "app/blend_menu.hpp"
#include "app/app.hpp"
#include "core/omt_runtime.hpp"
#include "core/effect_chain.hpp"
#include "core/transform_control.hpp"
#include "core/edit_clipboard.hpp"
#include "core/text_bitmap.hpp"
#include "app/color_tools.hpp"
#include "core/mask_images.hpp"
#include "scene3d/scene_pack.hpp"
#include "core/log.hpp"
#include "core/modulation.hpp"
#include "core/effect_presets.hpp"
#include "core/color_lut.hpp"

#include "app/label_colors.hpp"
#include "app/prepared_scope.hpp"
#include "app/ui_common.hpp"
#include "app/ui_scene_look.hpp"

#include "core/ndi_runtime.hpp"
#include "core/node_graph.hpp"
#include "core/person_mask.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

bool holdTrigger(float& value) {
    if (ImGui::IsItemActivated()) {
        value = 1.0f;
        return true;
    }
    if (ImGui::IsItemDeactivated()) {
        value = 0.0f;
        return true;
    }
    return false;
}

bool pluginBandVisible(const PluginHost* plugins, int band, int current, bool personOn) {
    if ((band >= BandPersonPresent && band <= BandPersonCount) || (band >= BandBodyTopX && band <= BandBodyRightY)) {
        return personOn || band == current;
    }
    if (band < BandPlugin1 || band > BandPlugin8 || band == current) {
        return true;
    }
    return plugins != nullptr && !plugins->config().modulation[static_cast<size_t>(band - BandPlugin1)].empty();
}

bool inputBandVisible(unsigned inputMask, int band, int current) {
    const int offset = audioInputBandOffset(band);
    if (offset < 0 || band == current) {
        return true;
    }
    return ((inputMask >> static_cast<unsigned>(offset / kInputBandCount)) & 1u) != 0u;
}

bool mixxxBandVisible(bool mixxxOn, int band, int current) {
    if (band < BandMixxxCrossfader || band > BandMixxxCue || band == current) {
        return true;
    }
    return mixxxOn;
}

bool bandCombo(const char* id, int& band, float width, const PluginHost* plugins, bool personOn, unsigned inputMask, bool mixxxOn) {
    bool changed = false;
    width = ui::fitComboWidth(width, tr(audioBandName(band)));
    width = ui::fitComboWidth(width, tr(audioBandName(BandOff)));
    ImGui::SetNextItemWidth(width);
    if (ui::beginCombo(id, tr(audioBandName(band)))) {
        for (int b = 0; b < AudioBandCount; ++b) {
            if (!pluginBandVisible(plugins, b, band, personOn) || !inputBandVisible(inputMask, b, band) || !mixxxBandVisible(mixxxOn, b, band) || !remoteBandVisible(b, band)) {
                continue;
            }
            if (isAudioInputBandStart(b) || b == BandLfo1 || b == BandMacro1 || b == BandBeat || b == BandTimecodeSecond || b == BandPlugin1 || b == BandPersonPresent || b == BandBodyTopX || b == BandMixxxCrossfader || b == BandCrossfader || b == BandGroupSound1 || b == BandPitch || b == BandRemote1 || b == BandSnare) {
                ImGui::Separator();
            }
            if (ImGui::Selectable(tr(audioBandName(b)), band == b)) {
                band = b;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

}

namespace {

bool drawEnvelopeEditor(ParamAnimation& anim, int id) {
    bool changed = false;
    ImGui::PushID(id);
    const float width = std::max(ui::px(120.0f), ImGui::GetContentRegionAvail().x);
    const float height = ui::px(84.0f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##envelope", ImVec2(width, height), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + width, origin.y + height);
    draw->AddRectFilled(origin, end, IM_COL32(18, 18, 22, 255), ui::px(3.0f));
    for (int g = 1; g < 4; ++g) {
        const float x = origin.x + width * static_cast<float>(g) / 4.0f;
        const float y = origin.y + height * static_cast<float>(g) / 4.0f;
        draw->AddLine(ImVec2(x, origin.y), ImVec2(x, end.y), IM_COL32(48, 48, 56, 255));
        draw->AddLine(ImVec2(origin.x, y), ImVec2(end.x, y), IM_COL32(48, 48, 56, 255));
    }
    const auto toScreen = [&](float x, float y) { return ImVec2(origin.x + x * width, end.y - y * height); };
    ImVec2 last = toScreen(0.0f, envelopeAt(anim.envelope, 0.0f));
    for (int i = 1; i <= 64; ++i) {
        const float x = static_cast<float>(i) / 64.0f;
        const ImVec2 point = toScreen(x, envelopeAt(anim.envelope, x));
        draw->AddLine(last, point, ImGui::GetColorU32(ui::kAccent), ui::px(2.0f));
        last = point;
    }
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int hot = -1;
    for (size_t k = 0; k < anim.envelope.size(); ++k) {
        const ImVec2 p = toScreen(anim.envelope[k].x, anim.envelope[k].y);
        if (std::hypot(mouse.x - p.x, mouse.y - p.y) < ui::px(7.0f)) {
            hot = static_cast<int>(k);
        }
    }
    static int dragging = -1;
    static ImGuiID draggingOwner = 0;
    const ImGuiID owner = ImGui::GetItemID();
    for (size_t k = 0; k < anim.envelope.size(); ++k) {
        const ImVec2 p = toScreen(anim.envelope[k].x, anim.envelope[k].y);
        const bool lit = static_cast<int>(k) == hot || (dragging == static_cast<int>(k) && draggingOwner == owner);
        draw->AddCircleFilled(p, ui::px(lit ? 5.5f : 4.0f), lit ? IM_COL32(255, 255, 255, 255) : IM_COL32(220, 220, 230, 255));
    }
    const auto unitAt = [&](ImVec2 m) { return ImVec2(std::clamp((m.x - origin.x) / width, 0.0f, 1.0f), std::clamp((end.y - m.y) / height, 0.0f, 1.0f)); };
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (hot >= 0) {
            dragging = hot;
            draggingOwner = owner;
        } else if (anim.envelope.size() < static_cast<size_t>(kMaxEnvelopeKeys)) {
            if (anim.envelope.empty()) {
                anim.envelope.push_back(EnvelopeKey{0.0f, 0.0f, EaseLinear});
                anim.envelope.push_back(EnvelopeKey{1.0f, 1.0f, EaseLinear});
            }
            const ImVec2 u = unitAt(mouse);
            anim.envelope.push_back(EnvelopeKey{u.x, u.y, EaseSmooth});
            sortEnvelope(anim.envelope);
            changed = true;
        }
    }
    if (dragging >= 0 && draggingOwner == owner) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && dragging < static_cast<int>(anim.envelope.size())) {
            const ImVec2 u = unitAt(mouse);
            EnvelopeKey& key = anim.envelope[static_cast<size_t>(dragging)];
            if (key.x != u.x || key.y != u.y) {
                key.x = u.x;
                key.y = u.y;
                changed = true;
            }
        } else {
            sortEnvelope(anim.envelope);
            dragging = -1;
            draggingOwner = 0;
        }
    }
    static int menuKey = -1;
    if (hovered && hot >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        menuKey = hot;
        ImGui::OpenPopup("##envelopeKey");
    }
    if (ImGui::BeginPopup("##envelopeKey")) {
        if (menuKey >= 0 && menuKey < static_cast<int>(anim.envelope.size())) {
            EnvelopeKey& key = anim.envelope[static_cast<size_t>(menuKey)];
            ImGui::TextDisabled("%s", tr("Curve to this point"));
            for (const int e : {static_cast<int>(EaseLinear), static_cast<int>(EaseSmooth), static_cast<int>(EaseHold)}) {
                if (ImGui::MenuItem(tr(easeLabel(e)), nullptr, key.ease == e)) {
                    key.ease = e;
                    changed = true;
                }
            }
            struct EaseFamily {
                const char* name;
                int in;
                int out;
                int inOut;
            };
            const EaseFamily families[] = {
                {"Sine", EaseSineIn, EaseSineOut, EaseSine},
                {"Quadratic", EaseQuadIn, EaseQuadOut, EaseQuadInOut},
                {"Circular", EaseCircIn, EaseCircOut, EaseCircInOut},
                {"Exponential", EaseExpoIn, EaseExpoOut, EaseExpoInOut},
                {"Overshoot", EaseBackIn, EaseBackOut, EaseBackInOut},
                {"Elastic", EaseElasticIn, EaseElastic, EaseElasticInOut},
                {"Bounce", EaseBounceIn, EaseBounce, EaseBounceInOut},
            };
            for (const EaseFamily& family : families) {
                const bool current = key.ease == family.in || key.ease == family.out || key.ease == family.inOut;
                if (ImGui::BeginMenu(tr(family.name))) {
                    const std::pair<const char*, int> variants[] = {{"In", family.in}, {"Out", family.out}, {"In/Out", family.inOut}};
                    for (const auto& [label, ease] : variants) {
                        if (ImGui::MenuItem(tr(label), nullptr, key.ease == ease)) {
                            key.ease = ease;
                            changed = true;
                        }
                    }
                    ImGui::EndMenu();
                }
                if (current) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("*");
                }
            }
            ImGui::Separator();
            const bool edgePoint = menuKey == 0 || menuKey + 1 == static_cast<int>(anim.envelope.size());
            float position = key.x;
            ImGui::SetNextItemWidth(ui::px(140.0f));
            ImGui::BeginDisabled(edgePoint);
            const float lowest = edgePoint ? 0.0f : anim.envelope[static_cast<size_t>(menuKey - 1)].x;
            const float highest = edgePoint ? 1.0f : anim.envelope[static_cast<size_t>(menuKey + 1)].x;
            if (ImGui::DragFloat(tr("Position"), &position, 0.002f, lowest, highest, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
                anim.envelope[static_cast<size_t>(menuKey)].x = std::clamp(position, lowest, highest);
                changed = true;
            }
            ImGui::EndDisabled();
            float level = key.y;
            ImGui::SetNextItemWidth(ui::px(140.0f));
            if (ImGui::DragFloat(tr("Value"), &level, 0.002f, 0.0f, 1.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
                anim.envelope[static_cast<size_t>(menuKey)].y = level;
                changed = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Delete point"))) {
                anim.envelope.erase(anim.envelope.begin() + menuKey);
                if (anim.envelope.size() == 1) {
                    anim.envelope.clear();
                }
                menuKey = -1;
                changed = true;
            }
        }
        ImGui::EndPopup();
    }
    if (hovered && hot < 0) {
        ImGui::SetTooltip("%s", tr("The curve shapes the animation from left to right. Click to add a point, drag a point to move it, right click a point for its curve or to delete it."));
    }
    ImGui::PopID();
    return changed;
}

}

void App::drawGrade(ColorGrade& grade) {
    ui::sliderFloat(trId("Hue", "gradeHue"), &grade.hue, -0.5f, 0.5f, "%.2f");
    ui::sliderFloat(trId("Saturation", "gradeSat"), &grade.saturation, 0.0f, 2.0f, "%.2f");
    ui::sliderFloat(trId("Brightness", "gradeBri"), &grade.brightness, -0.5f, 0.5f, "%.2f");
    ui::sliderFloat(trId("Contrast", "gradeCon"), &grade.contrast, 0.5f, 2.0f, "%.2f");
    if (!grade.isIdentity() && ImGui::SmallButton(trId("Reset grade", "gradeReset"))) {
        grade = ColorGrade{};
    }
}

void App::drawMods(std::array<AudioMod, kModSlots>& mods, bool master) {
    for (int i = 0; i < kModSlots; ++i) {
        AudioMod& mod = mods[static_cast<size_t>(i)];
        ImGui::PushID(i);
        bandCombo("##band", mod.band, 84.0f, plugins_.get(), person::modeFromName(settings_.personMode, person::Mode::Off) != person::Mode::Off, audioInputMask(), settings_.mixxxEnabled);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(104.0f));
        const bool level = master && mod.target == TargetOpacity;
        const char* preview = level ? tr("Level") : tr(modTargetName(mod.target));
        if (ui::beginCombo("##target", preview)) {
            for (int t = 0; t < ModTargetCount; ++t) {
                if (master && (t == TargetScale || t == TargetSpeed)) {
                    continue;
                }
                const char* label = (master && t == TargetOpacity) ? tr("Level") : tr(modTargetName(t));
                if (ImGui::Selectable(label, mod.target == t)) {
                    mod.target = t;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(mod.band == BandOff);
        ImGui::SetNextItemWidth(-FLT_MIN);
        ui::sliderFloat("##amount", &mod.amount, 0.0f, 1.0f, "%.2f");
        ImGui::EndDisabled();
        if (mod.band >= BandLfo1 && mod.band <= BandLfo4) {
            ImGui::Indent(ui::px(12.0f));
            ImGui::SetNextItemWidth(ui::px(120.0f));
            ui::sliderFloat(trId("Delay", "modDelay"), &mod.delay, 0.0f, 1.0f, "%.2f");
            ImGui::SetItemTooltip("%s", tr("Runs this LFO a bit later here, as a part of its cycle. Different delays on several layers make a wave that runs across them."));
            if (!master) {
                ImGui::SameLine();
                if (ImGui::SmallButton(tr("Spread over the layers"))) {
                    std::vector<std::pair<int, int>> users;
                    for (int l = 0; l < engine_.comp.layerCount && l < kLayerCount; ++l) {
                        std::array<AudioMod, kModSlots>& other = engine_.comp.layers[static_cast<size_t>(l)].mods;
                        for (int k = 0; k < kModSlots; ++k) {
                            if (other[static_cast<size_t>(k)].band == mod.band && other[static_cast<size_t>(k)].target == mod.target) {
                                users.emplace_back(l, k);
                                break;
                            }
                        }
                    }
                    for (size_t n = 0; n < users.size(); ++n) {
                        engine_.comp.layers[static_cast<size_t>(users[n].first)].mods[static_cast<size_t>(users[n].second)].delay = static_cast<float>(n) / static_cast<float>(users.size());
                    }
                    char spread[96];
                    std::snprintf(spread, sizeof(spread), tr("Delay spread over %zu layers"), users.size());
                    toast(spread);
                }
                ImGui::SetItemTooltip("%s", tr("Every layer that uses this LFO for the same thing gets an even delay, from top to bottom."));
            }
            ImGui::Unindent(ui::px(12.0f));
        }
        ImGui::PopID();
    }
}

void App::drawLfoSteps(Lfo& lfo, double beat) {
    ImGui::Indent(ui::px(52.0f));
    int count = lfo.stepCount;
    ImGui::SetNextItemWidth(ui::px(84.0f));
    const char* counts[] = {"4", "8", "16"};
    int pick = count <= 4 ? 0 : count <= 8 ? 1 : 2;
    if (ImGui::Combo(trId("Steps", "lfoStepCount"), &pick, counts, 3)) {
        lfo.stepCount = pick == 0 ? 4 : pick == 1 ? 8 : 16;
    }
    count = std::clamp(lfo.stepCount, 1, kMaxLfoSteps);
    const float width = std::max(ImGui::GetContentRegionAvail().x, ui::px(120.0f));
    const float height = ui::px(46.0f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##lfoSteps", ImVec2(width, height));
    const float cell = width / static_cast<float>(count);
    if (ImGui::IsItemActive()) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const int step = std::clamp(static_cast<int>((mouse.x - origin.x) / cell), 0, count - 1);
        const float value = std::clamp(1.0f - (mouse.y - origin.y) / height, 0.0f, 1.0f);
        lfo.steps[static_cast<size_t>(step)] = std::round(value * 20.0f) / 20.0f;
    }
    ImGui::SetItemTooltip("%s", tr("Click or drag to set the height of each step. The LFO plays the steps in order over one cycle."));
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), ImGui::GetColorU32(ImGuiCol_FrameBg));
    const double position = beat / static_cast<double>(lfoCycleBeats(lfo)) + static_cast<double>(lfo.phase);
    const int playing = std::clamp(static_cast<int>((position - std::floor(position)) * static_cast<double>(count)), 0, count - 1);
    for (int s = 0; s < count; ++s) {
        const float value = std::clamp(lfo.steps[static_cast<size_t>(s)], 0.0f, 1.0f);
        const float x0 = origin.x + cell * static_cast<float>(s) + 1.0f;
        const float x1 = origin.x + cell * static_cast<float>(s + 1) - 1.0f;
        ImVec4 tint = s == playing ? ui::kAccentHover : ui::kAccent;
        tint.w *= s == playing ? 1.0f : 0.7f;
        const ImU32 colour = ImGui::GetColorU32(tint);
        draw->AddRectFilled(ImVec2(x0, origin.y + height * (1.0f - value)), ImVec2(x1, origin.y + height), colour);
    }
    ImGui::Unindent(ui::px(52.0f));
}

void App::drawModulators(Modulators& modulators) {
    ImGui::TextDisabled("%s", tr("Macros"));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Pick a macro as the source of any audio reactivity slot, then one knob moves everything that uses it. Map the knobs to a MIDI controller in Settings, Control."));
    ImGui::PopTextWrapPos();
    for (int i = 0; i < kMacroCount; ++i) {
        char label[32];
        std::snprintf(label, sizeof(label), "%s %d###macro%d", tr("Macro"), i + 1, i);
        ui::sliderFloat(label, &modulators.macros[static_cast<size_t>(i)], 0.0f, 1.0f, "%.2f");
    }
    if (ImGui::SmallButton(trId("Reset macros", "macroReset"))) {
        modulators.macros.fill(0.0f);
    }
    ImGui::Spacing();
    ImGui::TextDisabled("%s", tr("LFOs"));
    for (int i = 0; i < kLfoCount; ++i) {
        Lfo& lfo = modulators.lfos[static_cast<size_t>(i)];
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("LFO %d", i + 1);
        ImGui::SameLine(52.0f);
        ImGui::SetNextItemWidth(ui::px(84.0f));
        if (ui::beginCombo("##shape", tr(lfoShapeName(lfo.shape)))) {
            for (int s = 0; s < LfoShapeCount; ++s) {
                if (ImGui::Selectable(tr(lfoShapeName(s)), lfo.shape == s)) {
                    lfo.shape = s;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(92.0f));
        if (ui::beginCombo("##rate", tr(lfoRateName(lfo.rate)))) {
            for (int r = 0; r < kLfoRateCount; ++r) {
                if (ImGui::Selectable(tr(lfoRateName(r)), lfo.rate == r)) {
                    lfo.rate = r;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(50.0f));
        ui::sliderFloat("##phase", &lfo.phase, 0.0f, 1.0f, "%.2f");
        ImGui::SetItemTooltip("%s", tr("Phase: where in its cycle the LFO starts"));
        ImGui::SameLine();
        const float now = engine_.sourceValue(BandLfo1 + i);
        ImGui::ProgressBar(now, ImVec2(-FLT_MIN, 0.0f), "");
        if (lfo.shape == LfoSteps) {
            drawLfoSteps(lfo, engine_.beat());
        }
        ImGui::PopID();
    }
    ImGui::Spacing();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("The sources Beat and Bar rise from 0 to 1 over one beat and over one bar."));
    ImGui::PopTextWrapPos();
}

namespace {

const char* mixBusLabel(MixBus bus) {
    switch (bus) {
    case MixBus::A:
        return "Bus A";
    case MixBus::B:
        return "Bus B";
    default:
        return "Neutral";
    }
}

const char* crossfaderCurveLabel(CrossfaderCurve curve) {
    switch (curve) {
    case CrossfaderCurve::ConstantPower:
        return "Constant power";
    case CrossfaderCurve::BothInMiddle:
        return "Both in the middle";
    case CrossfaderCurve::Cut:
        return "Hard cut";
    default:
        return "Linear";
    }
}

}

namespace {

struct SlotDrag {
    const void* rack;
    int index;
};

}

void App::drawEffectRack(EffectChain& slots) {
    const std::vector<EffectDef>& library = effectLibrary();
    {
        const editclip::Kind kind = clipboardKind();
        const bool canPaste = kind == editclip::Kind::Chain || kind == editclip::Kind::Layer || kind == editclip::Kind::Effect;
        bool any = false;
        for (const EffectSlot& slot : slots) {
            any = any || slot.effect >= 0;
        }
        ImGui::BeginDisabled(!any);
        if (ImGui::SmallButton(tr("Copy effects"))) {
            ImGui::SetClipboardText(editclip::copyChain(slots).c_str());
            clipboardKindTime_ = -1.0;
            toast(tr("Effects copied with their animations"));
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Copies all effects of this chain with values, names, colours and animations. Paste them on a layer, a group or the master."));
        ImGui::SameLine();
        ImGui::BeginDisabled(!canPaste);
        if (ImGui::SmallButton(tr("Paste effects"))) {
            const char* text = ImGui::GetClipboardText();
            const editclip::Pasted pasted = editclip::parse(text ? text : "");
            EditHistory::Transaction batch(history_, engine_.comp);
            if (editclip::pasteChain(slots, pasted)) {
                toast(tr("Effects pasted"));
            } else {
                toast(pasted.ok() ? tr("The clipboard holds a different kind of item") : trMessage(pasted.error));
            }
        }
        ImGui::SetItemTooltip("%s", tr("Replaces the effects of this chain with the copied ones."));
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Add effects"))) {
            const char* text = ImGui::GetClipboardText();
            const editclip::Pasted pasted = editclip::parse(text ? text : "");
            EditHistory::Transaction batch(history_, engine_.comp);
            const int added = editclip::appendChain(slots, pasted);
            if (added < 0) {
                toast(pasted.ok() ? tr("The clipboard holds a different kind of item") : trMessage(pasted.error));
            } else if (added == 0) {
                toast(tr("All effect slots are in use"));
            } else {
                toast(std::string(tr("Effects added: ")) + std::to_string(added));
            }
        }
        ImGui::SetItemTooltip("%s", tr("Puts the copied effects into the free slots of this chain and keeps the ones already there."));
        ImGui::EndDisabled();
    }
    int moveFrom = -1;
    int moveTo = -1;
    const auto slotDragSource = [&slots](int index, const EffectSlot& item) {
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            const SlotDrag drag{slots.data(), index};
            ImGui::SetDragDropPayload("NVJ_FXSLOT", &drag, sizeof(drag));
            ImGui::TextUnformatted(item.effect >= 0 ? effectLibrary()[static_cast<size_t>(item.effect)].name.c_str() : tr("- empty -"));
            ImGui::TextDisabled("%s", tr("Drop on another slot to change the order"));
            ImGui::EndDragDropSource();
        }
    };
    int insertAt = -1;
    int removeAt = -1;
    int rackRemove = -1;
    int rackMake = -1;
    int rackMakeCount = 0;
    for (int s = 0; s < static_cast<int>(slots.size()); ++s) {
        EffectSlot& slot = slots[static_cast<size_t>(s)];
        ImGui::PushID(s);
        if (slot.rackSize > 0) {
            ImGui::PushID("rackHead");
            bool on = !slot.rackBypass;
            if (ImGui::Checkbox("##rackOn", &on)) {
                history_.checkpoint(engine_.comp);
                slot.rackBypass = !on;
            }
            ImGui::SetItemTooltip("%s", tr("Turns the whole rack on or off. Off lets the picture pass without these effects."));
            ImGui::SameLine();
            char rackName[kMaxRackName + 1];
            utf::copyTo(rackName, slot.rackName);
            ImGui::SetNextItemWidth(ui::px(110.0f));
            if (ImGui::InputTextWithHint("##rackName", tr("Rack"), rackName, sizeof(rackName))) {
                slot.rackName = rackName;
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ui::px(90.0f));
            float rackOpacity = slot.rackOpacity;
            if (ImGui::SliderFloat("##rackOpacity", &rackOpacity, 0.0f, 1.0f, "%.2f")) {
                slot.rackOpacity = rackOpacity;
            }
            ImGui::SetItemTooltip("%s", tr("How much of the rack is mixed over the picture that goes into it."));
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ui::px(110.0f));
            if (ui::beginCombo("##rackBlend", tr(blendName(slot.rackBlend)))) {
                int blend = slot.rackBlend;
                if (ui::blendSelectables(blend)) {
                    history_.checkpoint(engine_.comp);
                    slot.rackBlend = blend;
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("How the result of the rack is mixed over the picture that goes into it."));
            ImGui::SameLine();
            if (ImGui::SmallButton("...")) {
                ImGui::OpenPopup("##rackMenu");
            }
            if (ImGui::BeginPopup("##rackMenu")) {
                ImGui::SetNextItemWidth(ui::px(170.0f));
                ImGui::InputTextWithHint("##rackSaveName", tr("Name"), rackSaveName_, sizeof(rackSaveName_));
                ImGui::SameLine();
                if (ImGui::Button(tr("Save as a chain")) && rackSaveName_[0] != '\0') {
                    std::string error;
                    if (chain::saveChain(rackSaveName_, chain::rackSlots(slots, s), slot.rackName, error)) {
                        toast(tr("The chain was saved."));
                        ImGui::CloseCurrentPopup();
                    } else {
                        warn(trMessage(error));
                    }
                }
                if (ImGui::MenuItem(tr("Undo the rack, keep the effects"))) {
                    rackRemove = s;
                }
                ImGui::EndPopup();
            }
            ImGui::PopID();
        }
        const bool rackMember = chain::rackHeadOf(slots, s) >= 0;
        if (rackMember) {
            ImGui::Indent(ui::px(14.0f));
        }
        const bool flatRow = ui::kFlatLook;
        const ImGuiID openId = ImGui::GetID("##fxopen");
        ImGuiStorage* openStore = ImGui::GetStateStorage();
        const bool expanded = !flatRow || openStore->GetInt(openId, 1) != 0;
        int bandColors = 0;
        if (flatRow) {
            const ImGuiStyle& rowStyle = ImGui::GetStyle();
            const float rowHeight = ImGui::GetFrameHeight();
            const ImVec2 rowPos = ImGui::GetCursorScreenPos();
            const float rowWidth = ImGui::GetContentRegionAvail().x;
            const ImVec4 band(ui::kAccentDim.x * 0.62f + 0.05f, ui::kAccentDim.y * 0.62f + 0.05f, ui::kAccentDim.z * 0.62f + 0.05f, 1.0f);
            const ImVec4 cell(band.x + 0.09f, band.y + 0.09f, band.z + 0.09f, 1.0f);
            const ImVec4 cellHover(band.x + 0.17f, band.y + 0.17f, band.z + 0.17f, 1.0f);
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(rowPos.x - rowStyle.WindowPadding.x, rowPos.y), ImVec2(rowPos.x + rowWidth + rowStyle.WindowPadding.x, rowPos.y + rowHeight), ImGui::GetColorU32(band));
            ImGui::PushStyleColor(ImGuiCol_FrameBg, band);
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, cell);
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, cell);
            ImGui::PushStyleColor(ImGuiCol_Button, cell);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, cellHover);
            bandColors = 5;
            ImGui::InvisibleButton("##fxopen", ImVec2(rowHeight * 0.8f, rowHeight));
            if (ImGui::IsItemClicked()) {
                openStore->SetInt(openId, expanded ? 0 : 1);
            }
            slotDragSource(s, slot);
            const ImVec2 arrowMin = ImGui::GetItemRectMin();
            const float arrowSize = std::max(3.0f, rowHeight * 0.17f);
            const float arrowX = arrowMin.x + rowHeight * 0.4f;
            const float arrowY = arrowMin.y + rowHeight * 0.5f;
            const ImU32 arrowColor = ImGui::GetColorU32(ImVec4(0.80f, 0.80f, 0.80f, 1.0f));
            if (expanded) {
                ImGui::GetWindowDrawList()->AddTriangleFilled(ImVec2(arrowX - arrowSize, arrowY - arrowSize * 0.6f), ImVec2(arrowX + arrowSize, arrowY - arrowSize * 0.6f), ImVec2(arrowX, arrowY + arrowSize * 0.7f), arrowColor);
            } else {
                ImGui::GetWindowDrawList()->AddTriangleFilled(ImVec2(arrowX - arrowSize * 0.6f, arrowY - arrowSize), ImVec2(arrowX - arrowSize * 0.6f, arrowY + arrowSize), ImVec2(arrowX + arrowSize * 0.7f, arrowY), arrowColor);
            }
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::SetNextItemWidth(-(rowHeight * 2.0f + rowStyle.ItemSpacing.x * 2.0f));
        } else {
            ImGui::Checkbox("##enabled", &slot.enabled);
            slotDragSource(s, slot);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-FLT_MIN);
        }
        const char* preview = slot.effect >= 0 ? (slot.label.empty() ? library[static_cast<size_t>(slot.effect)].name.c_str() : slot.label.c_str()) : tr("- empty -");
        if (slot.color > 0 && slot.effect >= 0) {
            const unsigned char* c = labelColorRgb(slot.color);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const float h = ImGui::GetFrameHeight();
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(at.x - 4.0f, at.y + 2.0f), ImVec2(at.x - 1.0f, at.y + h - 2.0f), IM_COL32(c[0], c[1], c[2], 255));
        }
        {
            size_t characters = 0;
            for (const EffectDef& def : library) {
                characters += def.name.size() + (def.is3d ? 1 : 0);
            }
            EffectListWidth& known = effectListWidth_;
            if (known.count != library.size() || known.characters != characters || known.fontSize != ImGui::GetFontSize() || known.font != ImGui::GetFont()) {
                float widest = ImGui::CalcTextSize(tr("- empty -")).x;
                for (const EffectDef& def : library) {
                    const std::string label = def.is3d ? def.name + "  [3D]" : def.name;
                    widest = std::max(widest, ImGui::CalcTextSize(label.c_str()).x);
                }
                known = {library.size(), characters, ImGui::GetFontSize(), ImGui::GetFont(), widest};
            }
            const ImGuiStyle& listStyle = ImGui::GetStyle();
            const float listWidth = std::max(ImGui::CalcItemWidth(), known.widest + listStyle.WindowPadding.x * 2.0f + listStyle.ScrollbarSize);
            const float listHeight = (ImGui::GetFontSize() + listStyle.ItemSpacing.y) * 8.0f - listStyle.ItemSpacing.y + listStyle.WindowPadding.y * 2.0f;
            ImGui::SetNextWindowSizeConstraints(ImVec2(listWidth, 0.0f), ImVec2(listWidth, listHeight));
        }
        if (interfaceTest_.active && !ImGui::GetCurrentWindow()->SkipItems) {
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const float comboWidth = ImGui::CalcItemWidth();
            const float comboHeight = ImGui::GetFrameHeight();
            if (ImGui::IsRectVisible(at, ImVec2(at.x + comboWidth, at.y + comboHeight))) {
                effectComboProbe_ = {ImGui::GetID("##effect"), at.x, at.y, comboWidth, comboHeight};
            }
        }
        if (ui::beginCombo("##effect", preview)) {
            if (ImGui::IsWindowAppearing()) {
                effectPickFilter_[0] = '\0';
                ImGui::SetKeyboardFocusHere();
            }
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputTextWithHint("##effectfilter", tr("Search"), effectPickFilter_, sizeof(effectPickFilter_));
            std::string needle = effectPickFilter_;
            std::transform(needle.begin(), needle.end(), needle.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            if (needle.empty() && ImGui::Selectable(tr("- empty -"), slot.effect < 0)) {
                setEffect(slot, -1);
            }
            for (int i = 0; i < static_cast<int>(library.size()); ++i) {
                const EffectDef& def = library[static_cast<size_t>(i)];
                if (def.hidden) {
                    continue;
                }
                if (!needle.empty()) {
                    std::string lowered = def.name;
                    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                    if (lowered.find(needle) == std::string::npos) {
                        continue;
                    }
                }
                std::string label = def.is3d ? def.name + "  [3D]" : def.name;
                if (ImGui::Selectable(label.c_str(), slot.effect == i)) {
                    setEffect(slot, i);
                }
            }
            ImGui::EndCombo();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_EFFECT")) {
                history_.checkpoint(engine_.comp);
                setEffect(slot, *static_cast<const int*>(payload->Data));
                if (ImGui::GetIO().KeyAlt) {
                    slot.opacity = 0.0f;
                }
            }
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_EFFECT_PRESET")) {
                const EffectPresetDrag drag = *static_cast<const EffectPresetDrag*>(payload->Data);
                EditHistory::Transaction batch(history_, engine_.comp);
                if (loadEffectPreset(slot, drag.effect, drag.name) && ImGui::GetIO().KeyAlt) {
                    slot.opacity = 0.0f;
                }
            }
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_FXSLOT")) {
                const SlotDrag drag = *static_cast<const SlotDrag*>(payload->Data);
                if (drag.rack == slots.data() && drag.index != s) {
                    moveFrom = drag.index;
                    moveTo = s;
                }
            }
            ImGui::EndDragDropTarget();
        }
        bool openRename = false;
        if (ImGui::BeginPopupContextItem("##fxmenu")) {
            if (ImGui::MenuItem(tr("Copy effect"), nullptr, false, slot.effect >= 0)) {
                copyEffectSlot(slot);
            }
            if (ImGui::MenuItem(tr("Rename..."), nullptr, false, slot.effect >= 0)) {
                openRename = true;
                utf::copyTo(effectRenameBuffer_, slot.label);
            }
            if (ImGui::BeginMenu(tr("Colour"), slot.effect >= 0)) {
                for (int k = 0; k < kCellColorCount; ++k) {
                    if (ImGui::MenuItem(tr(labelColorName(k)), nullptr, slot.color == k)) {
                        history_.checkpoint(engine_.comp);
                        slot.color = static_cast<std::uint8_t>(k);
                    }
                }
                ImGui::EndMenu();
            }
            if (ImGui::MenuItem(tr("Paste effect"), nullptr, false, clipboardKind() == editclip::Kind::Effect)) {
                pasteEffectInto(slot);
            }
            if (ImGui::BeginMenu(tr("Make a rack from here"), slot.effect >= 0 && chain::rackHeadOf(slots, s) < 0)) {
                for (int count = 1; count <= 8 && s + count <= static_cast<int>(slots.size()); ++count) {
                    if (!chain::canMakeRack(slots, s, count)) {
                        break;
                    }
                    char item[64];
                    std::snprintf(item, sizeof(item), tr("%d effects"), count);
                    if (ImGui::MenuItem(item)) {
                        rackMake = s;
                        rackMakeCount = count;
                    }
                }
                ImGui::EndMenu();
            }
            if (slot.effect >= 0 && slot.effect < static_cast<int>(library.size())) {
                const std::string& effectName = library[static_cast<size_t>(slot.effect)].name;
                const std::filesystem::path presetRoot = std::filesystem::path(userDataDir()) / "effect_presets";
                const std::vector<std::string> presets = effectpresets::list(presetRoot, effectName);
                if (ImGui::BeginMenu(tr("Presets of this effect"), true)) {
                    if (presets.empty()) {
                        ImGui::TextDisabled("%s", tr("No presets saved yet"));
                    }
                    for (const std::string& name : presets) {
                        ImGui::PushID(name.c_str());
                        if (ImGui::MenuItem(name.c_str())) {
                            std::string text;
                            if (effectpresets::load(presetRoot, effectName, name, text)) {
                                const editclip::Pasted pasted = editclip::parse(text);
                                if (pasted.ok() && pasted.kind == editclip::Kind::Effect && pasted.effect.effect == slot.effect) {
                                    EditHistory::Transaction batch(history_, engine_.comp);
                                    editclip::pasteEffect(slot, pasted);
                                    toast(std::string(tr("Preset loaded: ")) + name);
                                } else {
                                    warn(tr("This preset could not be read"));
                                }
                            }
                        }
                        if (ImGui::BeginPopupContextItem("##presetRow")) {
                            if (ImGui::MenuItem(tr("Delete this preset"))) {
                                effectpresets::remove(presetRoot, effectName, name);
                            }
                            ImGui::EndPopup();
                        }
                        ImGui::PopID();
                    }
                    ImGui::Separator();
                    ImGui::TextDisabled("%s", tr("Save the current values as a preset"));
                    ImGui::SetNextItemWidth(ui::px(170.0f));
                    const bool enter = ImGui::InputTextWithHint("##effectPresetName", tr("Name"), effectPresetName_, sizeof(effectPresetName_), ImGuiInputTextFlags_EnterReturnsTrue);
                    ImGui::SameLine();
                    if (ImGui::Button(tr("Save")) || enter) {
                        std::string error;
                        if (effectpresets::save(presetRoot, effectName, effectPresetName_, editclip::copyEffect(slot), error)) {
                            toast(std::string(tr("Preset saved: ")) + effectPresetName_);
                            effectPresetName_[0] = '\0';
                            effectPresetMessage_.clear();
                        } else {
                            effectPresetMessage_ = trMessage(error);
                        }
                    }
                    if (!effectPresetMessage_.empty()) {
                        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", effectPresetMessage_.c_str());
                    }
                    ImGui::EndMenu();
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Move up"), nullptr, false, s > 0)) {
                moveFrom = s;
                moveTo = s - 1;
            }
            if (ImGui::MenuItem(tr("Move down"), nullptr, false, s + 1 < static_cast<int>(slots.size()))) {
                moveFrom = s;
                moveTo = s + 1;
            }
            if (ImGui::MenuItem(tr("Insert an empty slot above"), nullptr, false, slots.canGrow())) {
                insertAt = s;
            }
            if (ImGui::MenuItem(tr("Remove this slot"), nullptr, false, slots.size() > slots.minimum())) {
                removeAt = s;
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Remove this effect"), nullptr, false, slot.effect >= 0)) {
                setEffect(slot, -1);
                slot.enabled = true;
            }
            ImGui::EndPopup();
        }
        if (openRename) {
            ImGui::OpenPopup("##fxrename");
        }
        if (ImGui::BeginPopup("##fxrename")) {
            ImGui::TextUnformatted(tr("Name of this effect"));
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ImGui::IsWindowAppearing()) {
                ImGui::SetKeyboardFocusHere();
            }
            const bool entered = ImGui::InputText("##fxname", effectRenameBuffer_, sizeof(effectRenameBuffer_), ImGuiInputTextFlags_EnterReturnsTrue);
            if (entered || ImGui::Button(tr("OK"))) {
                history_.checkpoint(engine_.comp);
                slot.label = utf::cut(std::string(effectRenameBuffer_), kMaxEffectLabel);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel"))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::TextDisabled("%s", tr("Leave it empty to show the name of the effect again."));
            ImGui::EndPopup();
        }
        if (flatRow) {
            const float rowHeight = ImGui::GetFrameHeight();
            ImGui::SameLine();
            bool bypassed = !slot.enabled;
            ui::toggleButton("B", bypassed, ImVec2(rowHeight, rowHeight));
            slot.enabled = !bypassed;
            ImGui::SetItemTooltip("%s", tr("Bypass: skip this effect"));
            ImGui::SameLine();
            if (ImGui::Button("X", ImVec2(rowHeight, rowHeight))) {
                setEffect(slot, -1);
                slot.enabled = true;
            }
            ImGui::SetItemTooltip("%s", tr("Remove this effect"));
            ImGui::PopStyleColor(bandColors);
        }
        if (slot.effect >= 0 && expanded) {
            const EffectDef& def = library[static_cast<size_t>(slot.effect)];
            if (def.isIsf) {
                const std::string problem = engine_.effectError(slot.effect);
                if (!problem.empty()) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", trMessage(problem).c_str());
                    ImGui::PopTextWrapPos();
                }
                if (def.plan && !def.plan->info.notes.empty()) {
                    ImGui::TextDisabled("%s", tr("Notes about this file"));
                    if (ImGui::BeginItemTooltip()) {
                        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.0f);
                        for (const std::string& note : def.plan->info.notes) {
                            ImGui::BulletText("%s", note.c_str());
                        }
                        ImGui::PopTextWrapPos();
                        ImGui::EndTooltip();
                    }
                }
            }
            if (def.isPlugin) {
                std::string problem = def.error;
                if (problem.empty()) {
                    problem = engine_.pluginEffectUse(def.pluginKey).error;
                }
                ImGui::PushTextWrapPos(0.0f);
                if (!problem.empty()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", trMessage(problem).c_str());
                } else {
                    ImGui::TextDisabled("%s", tr("Plugin effect: the result is shown one to three frames late. The first four number parameters are the sliders."));
                }
                ImGui::PopTextWrapPos();
            }
            if (def.isFfgl && !def.error.empty()) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", trMessage(def.error).c_str());
                ImGui::PopTextWrapPos();
            }
            if (def.name == "Text") {
                char textBuffer[text::kMaxEffectTextBytes + 1] = {};
                utf::copyTo(textBuffer, slot.resource);
                ImGui::SetNextItemWidth(ui::px(260.0f));
                if (ImGui::InputTextWithHint("##fxText", tr("Text to show"), textBuffer, sizeof(textBuffer))) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    slot.resource = textBuffer;
                }
                ImGui::SetItemTooltip("%s", tr("A | starts a new line. Size, position and colour are the four values below. Colour 0 is white, 1 is black."));
            }
            if (def.name == "LUT") {
                const std::vector<std::string> cubes = listCubeFiles(lutDirectory());
                ImGui::SetNextItemWidth(ui::px(200.0f));
                if (ui::beginCombo("##lutFile", slot.resource.empty() ? tr("Choose a .cube file") : slot.resource.c_str())) {
                    if (cubes.empty()) {
                        ImGui::TextDisabled("%s", tr("No .cube files in the LUT folder yet"));
                    }
                    for (const std::string& cube : cubes) {
                        if (ImGui::Selectable(cube.c_str(), cube == slot.resource)) {
                            EditHistory::Transaction batch(history_, engine_.comp);
                            slot.resource = cube;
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
                ImGui::SetItemTooltip("%s", tr("Put .cube files from your grading program into this folder. They show up in the list right away."));
                if (!slot.resource.empty() && std::find(cubes.begin(), cubes.end(), slot.resource) == cubes.end()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", tr("This .cube file is not in the LUT folder"));
                }
            }
            if (effectReadsMaskImage(def.name)) {
                const bool brush = def.name == "Strokes";
                const bool picture = def.name == "Displace Map" || def.name == "Colour Match" || def.name == "Image Mosaic";
                static BackgroundValue<std::vector<std::string>> maskImages;
                maskImages.refresh(ImGui::GetTime(), 2.0, [folder = MaskImages::instance().folder()]() {
                    std::vector<std::string> images;
                    std::error_code listError;
                    for (std::filesystem::directory_iterator it(folder, listError), end; !listError && it != end; it.increment(listError)) {
                        if (!it->is_regular_file(listError)) {
                            continue;
                        }
                        std::string ext = pathToUtf8(it->path().extension());
                        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga" || ext == ".svg") {
                            images.push_back(pathToUtf8(it->path().filename()));
                        }
                        if (images.size() >= 500) {
                            break;
                        }
                    }
                    std::sort(images.begin(), images.end());
                    return images;
                });
                const std::vector<std::string> images = maskImages.value();
                ImGui::SetNextItemWidth(ui::px(200.0f));
                if (ui::beginCombo("##maskBlendImage", slot.resource.empty() ? (brush ? tr("Built-in brush") : (picture ? tr("Choose an image") : tr("Choose a mask image"))) : slot.resource.c_str())) {
                    if (brush && ImGui::Selectable(tr("Built-in brush"), slot.resource.empty())) {
                        EditHistory::Transaction batch(history_, engine_.comp);
                        slot.resource.clear();
                    }
                    if (images.empty()) {
                        ImGui::TextDisabled("%s", tr("No images in the masks folder yet"));
                    }
                    for (const std::string& image : images) {
                        if (ImGui::Selectable(image.c_str(), image == slot.resource)) {
                            EditHistory::Transaction batch(history_, engine_.comp);
                            slot.resource = image;
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                if (ImGui::SmallButton(tr("Masks folder"))) {
                    std::error_code maskError;
                    std::filesystem::create_directories(MaskImages::instance().folder(), maskError);
                    platform::openFolder(pathToUtf8(MaskImages::instance().folder()));
                }
                ImGui::SetItemTooltip("%s", brush ? tr("Put black and white PNG or JPEG images into this folder. White is where the brush paints, black where it does not. The image is stretched along each stroke.") : (picture ? tr("Put PNG or JPEG images into this folder. The effect reads the chosen image: as a map that moves the pixels, as the colours to match, or as the picture of every tile.") : tr("Put black and white PNG or JPEG images into this folder. White keeps the picture, black makes it see-through.")));
                if (!slot.resource.empty()) {
                    const std::string problem = MaskImages::instance().error(slot.resource);
                    if (std::find(images.begin(), images.end(), slot.resource) == images.end()) {
                        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", tr("This image is not in the masks folder"));
                    } else if (!problem.empty()) {
                        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", trMessage(problem).c_str());
                    }
                }
            }
            if (def.isGraph) {
                if (!def.error.empty()) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", trMessage(def.error).c_str());
                    ImGui::PopTextWrapPos();
                }
                std::string stem;
                if (graphStemFromEffectName(def.name, stem) && ImGui::SmallButton(tr("Edit nodes"))) {
                    openNodeEditor(stem);
                }
            }
            ImGui::BeginDisabled(!slot.enabled);
            const bool placing = def.transformKind != 0;
            if (placing) {
                if (def.transformKind == kSliceTransformEffect) {
                    drawSliceTarget(slot);
                }
                if (def.transformKind == kSmoothTransformEffect) {
                    const bool animated = slot.animations[0].active();
                    ImGui::PushID("glide");
                    ImGui::BeginDisabled(animated);
                    ui::sliderFloat((std::string(tr(def.paramNames[0])) + (animated ? " ~" : "")).c_str(), &slot.params[0], 0.0f, 1.0f, "%.2f");
                    ImGui::EndDisabled();
                    if (!animated && ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                        slot.params[0] = def.defaults[0];
                    }
                    ImGui::SetItemTooltip("%s", tr("How long the picture takes to cover half of the way to the values below. 0 follows at once. Right click sets the default."));
                    ImGui::PopID();
                }
                TransformFields fields;
                fields.fit = def.transformKind == kSliceTransformEffect;
                fields.learn = effectLearn(slots, s);
                for (int p = 0; p < kParamCount; ++p) {
                    const int part = transformEffectPart(def.transformKind, p);
                    fields.animated |= part >= 0 && slot.animations[static_cast<size_t>(p)].active() ? 1u << static_cast<unsigned>(part) : 0u;
                }
                drawTransformFields(slot.transform, fields);
            }
            std::string lastGroup;
            for (int p = 0; p < kParamCount && !placing; ++p) {
                if (!def.paramNames[static_cast<size_t>(p)]) {
                    continue;
                }
                ImGui::PushID(p);
                const ParamDisplay& shown = def.display[static_cast<size_t>(p)];
                if (shown.group != lastGroup) {
                    if (!shown.group.empty()) {
                        ImGui::SeparatorText(shown.group.c_str());
                    }
                    lastGroup = shown.group;
                }
                const bool animated = slot.animations[static_cast<size_t>(p)].active();
                const std::string sliderLabel = animated ? std::string(tr(def.paramNames[static_cast<size_t>(p)])) + " ~" : std::string(tr(def.paramNames[static_cast<size_t>(p)]));
                float& value = slot.params[static_cast<size_t>(p)];
                ImGui::BeginDisabled(animated);
                if (shown.kind == 1) {
                    bool on = value >= 0.5f;
                    if (ImGui::Checkbox(sliderLabel.c_str(), &on)) {
                        value = on ? 1.0f : 0.0f;
                    }
                } else if (shown.kind == 2) {
                    ImGui::Button(sliderLabel.c_str());
                    holdTrigger(value);
                } else if (shown.whole) {
                    const float span = std::max(shown.high - shown.low, 1.0f);
                    int number = static_cast<int>(std::lround(shown.low + value * span));
                    if (ui::sliderInt(sliderLabel.c_str(), &number, static_cast<int>(shown.low), static_cast<int>(shown.high))) {
                        value = std::clamp((static_cast<float>(number) - shown.low) / span, 0.0f, 1.0f);
                    }
                } else if (shown.unit != 0 || shown.low != 0.0f || shown.high != 1.0f) {
                    GraphControl control;
                    control.unit = shown.unit;
                    control.low = shown.low;
                    control.high = shown.high;
                    std::string text;
                    for (const char c : formatControlValue(control, value)) {
                        text += c;
                        if (c == '%') {
                            text += '%';
                        }
                    }
                    ui::sliderFloat(sliderLabel.c_str(), &value, 0.0f, 1.0f, text.c_str());
                } else {
                    ui::sliderFloat(sliderLabel.c_str(), &value, 0.0f, 1.0f, "%.2f");
                }
                ImGui::EndDisabled();
                if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && !animated) {
                    slot.params[static_cast<size_t>(p)] = def.defaults[static_cast<size_t>(p)];
                }
                if (animated) {
                    ImGui::SetItemTooltip("%s", tr("This value is animated. Change it under Animation below."));
                }
                ImGui::PopID();
            }
            if (def.paramCount() > 0) {
                if (!placing) {
                    if (ImGui::SmallButton(tr("Random values"))) {
                        static std::mt19937 random{std::random_device{}()};
                        std::uniform_real_distribution<float> pick(0.0f, 1.0f);
                        for (int p = 0; p < kParamCount; ++p) {
                            if (def.paramNames[static_cast<size_t>(p)] && !slot.animations[static_cast<size_t>(p)].active()) {
                                slot.params[static_cast<size_t>(p)] = pick(random);
                            }
                        }
                    }
                    ImGui::SetItemTooltip("%s", tr("Gives every value of this effect that is not animated a random setting. Right-click a value to put it back to its default."));
                    ImGui::SameLine();
                    if (ImGui::SmallButton(tr("Default values"))) {
                        for (int p = 0; p < kParamCount; ++p) {
                            if (def.paramNames[static_cast<size_t>(p)] && !slot.animations[static_cast<size_t>(p)].active()) {
                                slot.params[static_cast<size_t>(p)] = def.defaults[static_cast<size_t>(p)];
                            }
                        }
                    }
                    drawLearnButton("fxLearn", effectLearn(slots, s));
                }
                ImGui::PushID("anim");
                int animatedCount = 0;
                for (const ParamAnimation& anim : slot.animations) {
                    animatedCount += anim.active() ? 1 : 0;
                }
                const std::string animHeader = std::string(tr("Animation")) + (animatedCount > 0 ? " (" + std::to_string(animatedCount) + ")" : std::string()) + "###fxAnimation";
                if (ImGui::TreeNodeEx(animHeader.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth)) {
                    for (int p = 0; p < kParamCount; ++p) {
                        if (!def.paramNames[static_cast<size_t>(p)]) {
                            continue;
                        }
                        ImGui::PushID(p);
                        ParamAnimation& anim = slot.animations[static_cast<size_t>(p)];
                        ui::fieldLabel(tr(def.paramNames[static_cast<size_t>(p)]));
                        ImGui::SetNextItemWidth(ui::px(130.0f));
                        if (ui::beginCombo("##animSource", tr(animSourceLabel(anim.source)))) {
                            for (int src = 0; src < AnimSourceCount; ++src) {
                                if (ImGui::Selectable(tr(animSourceLabel(src)), anim.source == src)) {
                                    EditHistory::Transaction batch(history_, engine_.comp);
                                    if (anim.source == AnimOff && src != AnimOff) {
                                        anim.low = 0.0f;
                                        anim.high = 1.0f;
                                    }
                                    anim.source = src;
                                }
                            }
                            ImGui::EndCombo();
                        }
                        ImGui::SetItemTooltip("%s", tr("Time and Beats run in a cycle, Clip position follows the play head, Music follows a band, Crossfader follows the crossfader."));
                        if (anim.active()) {
                            ImGui::SameLine();
                            if (ImGui::SmallButton(tr("Presets"))) {
                                ImGui::OpenPopup("##animPresets");
                            }
                            if (ImGui::BeginPopup("##animPresets")) {
                                const std::filesystem::path animRoot = std::filesystem::path(userDataDir()) / "animation_presets";
                                const std::vector<std::string> names = effectpresets::list(animRoot, "Animation");
                                if (names.empty()) {
                                    ImGui::TextDisabled("%s", tr("No presets saved yet"));
                                }
                                for (const std::string& name : names) {
                                    ImGui::PushID(name.c_str());
                                    if (ImGui::MenuItem(name.c_str())) {
                                        std::string text;
                                        ParamAnimation loaded;
                                        if (effectpresets::load(animRoot, "Animation", name, text) && animationFromJson(text, loaded) && loaded.active()) {
                                            EditHistory::Transaction batch(history_, engine_.comp);
                                            anim = loaded;
                                            toast(std::string(tr("Preset loaded: ")) + name);
                                        } else {
                                            warn(tr("This preset could not be read"));
                                        }
                                    }
                                    if (ImGui::BeginPopupContextItem("##animPresetRow")) {
                                        if (ImGui::MenuItem(tr("Delete this preset"))) {
                                            effectpresets::remove(animRoot, "Animation", name);
                                        }
                                        ImGui::EndPopup();
                                    }
                                    ImGui::PopID();
                                }
                                ImGui::Separator();
                                ImGui::TextDisabled("%s", tr("Save this animation as a preset"));
                                ImGui::SetNextItemWidth(ui::px(170.0f));
                                const bool enter = ImGui::InputTextWithHint("##animPresetName", tr("Name"), animPresetName_, sizeof(animPresetName_), ImGuiInputTextFlags_EnterReturnsTrue);
                                ImGui::SameLine();
                                if (ImGui::Button(tr("Save")) || enter) {
                                    std::string error;
                                    if (effectpresets::save(animRoot, "Animation", animPresetName_, animationToJson(anim), error)) {
                                        toast(std::string(tr("Preset saved: ")) + animPresetName_);
                                        animPresetName_[0] = '\0';
                                    } else {
                                        warn(trMessage(error));
                                    }
                                }
                                ImGui::EndPopup();
                            }
                            ImGui::SameLine();
                            if (ImGui::SmallButton(tr("Off"))) {
                                EditHistory::Transaction batch(history_, engine_.comp);
                                anim.source = AnimOff;
                            }
                        }
                        if (anim.active()) {
                            ImGui::Indent(ui::px(10.0f));
                            ImGui::DragFloatRange2(trId("Range", "animRange"), &anim.low, &anim.high, 0.005f, 0.0f, 1.0f, "%.2f", "%.2f", ImGuiSliderFlags_AlwaysClamp);
                            ImGui::SetItemTooltip("%s", tr("The value moves between these two numbers. Reverse runs the animation the other way."));
                            if (anim.source == AnimTime || anim.source == AnimMusicSpeed) {
                                ui::sliderFloat(tr("Seconds per cycle"), &anim.seconds, kMinAnimSeconds, 60.0f, "%.2f s");
                                if (anim.source == AnimMusicSpeed) {
                                    ImGui::SetItemTooltip("%s", tr("One cycle at full level. Quiet music slows it down."));
                                }
                            } else if (anim.source == AnimBeats) {
                                ui::sliderFloat(tr("Beats per cycle"), &anim.beats, kMinAnimBeats, 64.0f, "%.2f");
                            }
                            if (anim.source == AnimMusic || anim.source == AnimMusicSpeed) {
                                if (!anim.useRange) {
                                    bandCombo("##animBand", anim.band, 120.0f, plugins_.get(), person::modeFromName(settings_.personMode, person::Mode::Off) != person::Mode::Off, audioInputMask(), settings_.mixxxEnabled);
                                    if (anim.band <= BandOff) {
                                        anim.band = BandBass;
                                    }
                                    ImGui::SameLine();
                                }
                                ImGui::Checkbox(tr("Own range"), &anim.useRange);
                                ImGui::SetItemTooltip("%s", tr("Takes the level of a part of the spectrum that you choose, instead of a band."));
                                if (anim.useRange) {
                                    const AudioFeatures& features = engine_.audio();
                                    const ImVec2 plotSize(ui::px(260.0f), ui::px(46.0f));
                                    const ImVec2 plotAt = ImGui::GetCursorScreenPos();
                                    ImGui::PlotHistogram("##animSpectrum", features.spectrum.data(), kSpectrumBins, 0, nullptr, 0.0f, 1.0f, plotSize);
                                    ImDrawList* draw = ImGui::GetWindowDrawList();
                                    const float x0 = plotAt.x + plotSize.x * anim.rangeLow;
                                    const float x1 = plotAt.x + plotSize.x * std::max(anim.rangeHigh, anim.rangeLow + 1.0f / static_cast<float>(kSpectrumBins));
                                    draw->AddRectFilled(ImVec2(x0, plotAt.y), ImVec2(x1, plotAt.y + plotSize.y), ImGui::GetColorU32(ImVec4(ui::kAccent.x, ui::kAccent.y, ui::kAccent.z, 0.28f)));
                                    draw->AddRect(ImVec2(x0, plotAt.y), ImVec2(x1, plotAt.y + plotSize.y), ImGui::GetColorU32(ui::kAccent));
                                    ImGui::SetNextItemWidth(plotSize.x);
                                    ImGui::DragFloatRange2("##animRange", &anim.rangeLow, &anim.rangeHigh, 0.002f, 0.0f, 1.0f, tr("from %.3f"), tr("to %.3f"), ImGuiSliderFlags_AlwaysClamp);
                                    ImGui::SetItemTooltip("%s", tr("Left is the lowest sound, right the highest."));
                                }
                                ui::sliderFloat(tr("Gain"), &anim.gain, 0.0f, kMaxAnimGain, "%.2f");
                                if (anim.source == AnimMusic) {
                                    ui::sliderFloat(tr("Fall"), &anim.fall, 0.0f, kMaxAnimFall, anim.fall > 0.0f ? "%.2f s" : tr("off"));
                                    ImGui::SetItemTooltip("%s", tr("How slowly the value sinks after a peak. Off follows the music at once."));
                                }
                            }
                            if (anim.source == AnimTime || anim.source == AnimBeats || anim.source == AnimMusicSpeed) {
                                ImGui::SetNextItemWidth(ui::px(130.0f));
                                if (ui::beginCombo("##animPlay", tr(animPlayLabel(anim.play)))) {
                                    for (int m = 0; m < AnimPlayCount; ++m) {
                                        if (ImGui::Selectable(tr(animPlayLabel(m)), anim.play == m)) {
                                            anim.play = m;
                                        }
                                    }
                                    ImGui::EndCombo();
                                }
                                ImGui::SameLine();
                                const char* startLabels[AnimStartCount] = {tr("Runs all the time"), tr("Starts with the clip"), tr("Starts when the show is loaded"), tr("Starts when a column is triggered")};
                                ImGui::SetNextItemWidth(ui::px(170.0f));
                                if (ui::beginCombo("##animStart", startLabels[std::clamp(anim.start, 0, AnimStartCount - 1)])) {
                                    for (int m = 0; m < AnimStartCount; ++m) {
                                        if (ImGui::Selectable(startLabels[m], anim.start == m)) {
                                            anim.start = m;
                                        }
                                    }
                                    ImGui::EndCombo();
                                }
                                ImGui::SetItemTooltip("%s", tr("Where the animation counts from. With the clip it begins again each time a clip of this layer starts, with the show each time a show or deck is loaded, with a column each time a column is triggered."));
                                ImGui::SameLine();
                                if (anim.source == AnimBeats && anim.start != AnimStartFree) {
                                    ImGui::Checkbox(tr("Phase lock"), &anim.phaseLock);
                                    ImGui::SetItemTooltip("%s", tr("On: the animation keeps to the beat grid, so it starts on the beat before the start. Off: it starts at the exact moment and keeps only the tempo."));
                                    ImGui::SameLine();
                                }
                            }
                            ImGui::Checkbox(tr("Reverse"), &anim.reverse);
                            drawEnvelopeEditor(anim, p);
                            if (!anim.envelope.empty() && ImGui::SmallButton(tr("Straight line"))) {
                                EditHistory::Transaction batch(history_, engine_.comp);
                                anim.envelope.clear();
                            }
                            ImGui::Unindent(ui::px(10.0f));
                        }
                        ImGui::PopID();
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            ImGui::PushID("fxmix");
            ui::sliderFloat(tr("Opacity"), &slot.opacity, 0.0f, 1.0f, "%.2f");
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                slot.opacity = 1.0f;
            }
            ImGui::SetItemTooltip("%s", tr("How much of this effect shows over the picture before it. Right click sets 1."));
            ui::fieldLabel(tr("Blend"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ui::beginCombo("##fxBlendMode", tr(blendName(slot.blend)))) {
                ui::blendSelectables(slot.blend);
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("How the effect is laid over the picture before it. Normal shows the effect alone."));
            ImGui::PopID();
            slot.reactParam = std::clamp(slot.reactParam, 0, std::max(0, def.paramCount() - 1));
            ImGui::PushID("react");
            bandCombo("##band", slot.reactBand, 78.0f, plugins_.get(), person::modeFromName(settings_.personMode, person::Mode::Off) != person::Mode::Off, audioInputMask(), settings_.mixxxEnabled);
            if (slot.reactBand != BandOff) {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(92.0f));
                if (ui::beginCombo("##mode", tr(reactModeName(slot.reactMode)))) {
                    for (int m = 0; m < EffectReactModeCount; ++m) {
                        if (ImGui::Selectable(tr(reactModeName(m)), slot.reactMode == m)) {
                            slot.reactMode = m;
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SetItemTooltip("%s", tr("Parameter: the band moves one value. Gate: the effect only shows while the band is loud."));
                if (slot.reactMode == ReactParameter) {
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    const char* paramPreview = def.paramNames[static_cast<size_t>(slot.reactParam)] ? tr(def.paramNames[static_cast<size_t>(slot.reactParam)]) : "-";
                    if (ui::beginCombo("##param", paramPreview)) {
                        for (int p = 0; p < kParamCount; ++p) {
                            if (!def.paramNames[static_cast<size_t>(p)]) {
                                continue;
                            }
                            ImGui::PushID(p);
                            if (ImGui::Selectable(tr(def.paramNames[static_cast<size_t>(p)]), slot.reactParam == p)) {
                                slot.reactParam = p;
                            }
                            ImGui::PopID();
                        }
                        ImGui::EndCombo();
                    }
                }
                ImGui::SetNextItemWidth(-FLT_MIN);
                ui::sliderFloat("##amount", &slot.reactAmount, 0.0f, 1.0f, slot.reactMode == ReactGate ? tr("Sensitivity %.2f") : tr("Amount %.2f"));
            } else {
                ImGui::SameLine();
                ImGui::TextDisabled("%s", tr("Audio reaction"));
            }
            ImGui::PopID();
            ImGui::EndDisabled();
        }
        if (rackMember) {
            ImGui::Unindent(ui::px(14.0f));
        }
        ImGui::PopID();
        if (s + 1 < static_cast<int>(slots.size())) {
            ImGui::Separator();
        }
    }
    if (slots.canGrow()) {
        if (ImGui::SmallButton(tr("+ Effect slot"))) {
            EditHistory::Transaction batch(history_, engine_.comp);
            slots.grow();
        }
        ImGui::SetItemTooltip("%s", tr("Adds one more empty slot to this chain. A chain can hold up to 32 effects."));
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_EFFECT")) {
                const int effect = *static_cast<const int*>(payload->Data);
                EditHistory::Transaction batch(history_, engine_.comp);
                if (slots.grow()) {
                    setEffect(slots[slots.size() - 1], effect);
                    if (ImGui::GetIO().KeyAlt) {
                        slots[slots.size() - 1].opacity = 0.0f;
                    }
                }
            }
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_EFFECT_PRESET")) {
                const EffectPresetDrag drag = *static_cast<const EffectPresetDrag*>(payload->Data);
                EditHistory::Transaction batch(history_, engine_.comp);
                if (slots.grow() && loadEffectPreset(slots[slots.size() - 1], drag.effect, drag.name) && ImGui::GetIO().KeyAlt) {
                    slots[slots.size() - 1].opacity = 0.0f;
                }
            }
            ImGui::EndDragDropTarget();
        }
    }
    if (insertAt >= 0) {
        EditHistory::Transaction batch(history_, engine_.comp);
        chain::rackBeforeInsert(slots, insertAt);
        slots.insert(static_cast<size_t>(insertAt));
    }
    if (removeAt >= 0) {
        EditHistory::Transaction batch(history_, engine_.comp);
        chain::rackBeforeErase(slots, removeAt);
        slots.erase(static_cast<size_t>(removeAt));
    }
    if (rackRemove >= 0) {
        EditHistory::Transaction batch(history_, engine_.comp);
        chain::removeRack(slots, rackRemove);
    }
    if (rackMake >= 0) {
        EditHistory::Transaction batch(history_, engine_.comp);
        if (chain::makeRack(slots, rackMake, rackMakeCount, tr("Rack"))) {
            toast(tr("Rack made: its row has the opacity, blend mode and bypass of the whole group."));
        }
    }
    if (moveFrom >= 0 && moveTo >= 0 && moveFrom != moveTo && moveFrom < static_cast<int>(slots.size()) && moveTo < static_cast<int>(slots.size())) {
        EditHistory::Transaction batch(history_, engine_.comp);
        const auto first = slots.begin();
        if (moveFrom < moveTo) {
            std::rotate(first + moveFrom, first + moveFrom + 1, first + moveTo + 1);
        } else {
            std::rotate(first + moveTo, first + moveFrom, first + moveFrom + 1);
        }
        chain::tidyRacks(slots);
    }
    bool feedbackInChain = false;
    for (const EffectSlot& slot : slots) {
        feedbackInChain = feedbackInChain || (slot.enabled && slot.effect >= 0 && slot.effect < static_cast<int>(library.size()) && library[static_cast<size_t>(slot.effect)].usesPrevious);
    }
    if (feedbackInChain) {
        ImGui::Separator();
        ImGui::BeginDisabled(engine_.viewingPreparedDeck());
        bool frozen = engine_.feedbackFrozen();
        if (ImGui::Checkbox(trId("Freeze feedback", "fbFreezeRack"), &frozen)) {
            engine_.setFeedbackFrozen(frozen);
        }
        ImGui::SetItemTooltip("%s", tr("Holds the feedback pictures where they are. Applies to all feedback effects."));
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Reset feedback", "fbResetRack"))) {
            engine_.resetFeedback();
        }
        ImGui::SetItemTooltip("%s", tr("Clears all feedback pictures."));
        ImGui::EndDisabled();
    }
    ImGui::Separator();
    drawChainButtons(slots);
}

void App::drawLayer() {
    ImGui::Begin(trId("Layer", "layer"));
    const PreparedDeckScope preparedView(engine_);
    drawPreparedHint();
    Composition& comp = engine_.comp;
    selectedLayer_ = std::clamp(selectedLayer_, 0, std::clamp(comp.layerCount, 1, kLayerCount) - 1);
    Layer& layer = comp.layers[static_cast<size_t>(selectedLayer_)];
    const std::vector<ClipDef>& library = clipLibrary();

    for (int i = 0; i < std::clamp(comp.layerCount, 1, kLayerCount); ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        ImGui::PushID(i);
        if (ui::accentButton(std::to_string(i + 1).c_str(), i == selectedLayer_, ImVec2(28.0f, 0.0f))) {
            selectedLayer_ = i;
        }
        ImGui::PopID();
    }
    ImGui::SameLine();
    int activeClip = layer.activeColumn >= 0 ? layer.cells[static_cast<size_t>(layer.activeColumn)] : -1;
    ImGui::TextDisabled("%s", activeClip >= 0 ? library[static_cast<size_t>(activeClip)].name.c_str() : tr("no clip"));
    drawScopedKnobs(KnobScope::Layer, selectedLayer_);

    if (ui::section(tr("Video"))) {
        ui::sliderFloat(trId("Opacity", "layerOpacity"), &layer.opacity, 0.0f, 1.0f, "%.2f");
        ui::fieldLabel(tr("Blend"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        drawLayerBlendCombo("##layerBlendMode", layer);
        ui::fieldLabel(tr("Group"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##layerGroup", layer.group == 0 ? tr("No group") : (std::string(tr("Group")) + " " + std::to_string(layer.group)).c_str())) {
            if (ImGui::Selectable(tr("No group"), layer.group == 0)) {
                layer.group = 0;
            }
            for (int g = 1; g <= kGroupCount; ++g) {
                if (ImGui::Selectable((std::string(tr("Group")) + " " + std::to_string(g)).c_str(), layer.group == g)) {
                    layer.group = g;
                }
            }
            ImGui::EndCombo();
        }
        ui::fieldLabel(tr("Bus"));
        ImGui::BeginDisabled(layer.group != 0);
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##layerBus", tr(mixBusLabel(layer.group != 0 ? comp.groups[static_cast<size_t>(layer.group - 1)].bus : layer.bus)))) {
            for (int b = 0; b < kMixBusCount; ++b) {
                if (ImGui::Selectable(tr(mixBusLabel(static_cast<MixBus>(b))), layer.bus == static_cast<MixBus>(b))) {
                    layer.bus = static_cast<MixBus>(b);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if (layer.group != 0) {
            ImGui::SetItemTooltip("%s", tr("The bus of the group applies to this layer."));
        }
        ui::fieldLabel("");
        ui::toggleButton("B", layer.bypass);
        ImGui::SetItemTooltip("%s", tr("Bypass: skip this layer"));
        ImGui::SameLine();
        ui::toggleButton("S", layer.solo);
        ImGui::SetItemTooltip("%s", tr("Solo: show only this layer"));
        ImGui::SameLine();
        ui::toggleButton(trId("Cue", "layerCue"), layer.cue);
        ImGui::SetItemTooltip("%s", tr("Cue: plays the sound of this layer on the cue output."));

        if (ui::collapsingHeader(trId("Audio reactivity", "hdrMods"), ImGuiTreeNodeFlags_DefaultOpen)) {
            drawMods(layer.mods, false);
        }
        if (ui::collapsingHeader(trId("Effects", "hdrEffects"), ImGuiTreeNodeFlags_DefaultOpen)) {
            drawEffectRack(layer.fx);
        }
        drawTransformSection(layer.transform, trId("Transform", "hdrTransform"), "layerTransform", {false, 0, layerTransformLearn(selectedLayer_)});
    }
    ImGui::End();
}

void App::drawSceneControls(ScenePlayer& player) {
    drawSceneDetails(player);
    ImGui::PushID("scenecontrols");
    if (player.state() == SceneState::Loading) {
        if (ImGui::SmallButton(trId("Cancel loading", "sceneCancel"))) {
            player.cancel();
        }
    } else if (player.state() == SceneState::Failed) {
        if (ImGui::SmallButton(trId("Try again", "sceneRetry"))) {
            player.retry();
        }
    }
    ImGui::PopID();
}


static void drawShaderNotes(const ShaderPlan& plan) {
    const ShaderInfo& info = plan.info;
    if (!info.description.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", info.description.c_str());
        ImGui::PopTextWrapPos();
    }
    if (!info.credit.empty()) {
        ImGui::TextDisabled("%s", info.credit.c_str());
    }
    if (!info.notes.empty() && ImGui::TreeNode(tr("Notes about this file"))) {
        ImGui::PushTextWrapPos(0.0f);
        for (const std::string& note : info.notes) {
            ImGui::BulletText("%s", note.c_str());
        }
        ImGui::PopTextWrapPos();
        ImGui::TreePop();
    }
}

void drawShaderControlValues(const ShaderPlan& plan, ShaderValues& values, const std::function<void()>& more, bool translated) {
    const auto shown = [translated](const std::string& text) { return translated ? tr(text.c_str()) : text.c_str(); };
    if (plan.params.empty()) {
        return;
    }
    if (ui::section(tr("Shader controls"))) {
        const ShaderValues resolved = resolveShaderValues(plan, values);
        for (const ShaderParam& param : plan.params) {
            ImGui::PushID(param.name.c_str());
            const size_t slot = static_cast<size_t>(param.slot);
            bool changed = false;
            float value[4] = {resolved[slot], resolved[std::min<size_t>(slot + 1, resolved.size() - 1)], resolved[std::min<size_t>(slot + 2, resolved.size() - 1)], resolved[std::min<size_t>(slot + 3, resolved.size() - 1)]};
            switch (param.kind) {
            case ShaderParamKind::Float:
                changed = ui::sliderFloat(shown(param.label), &value[0], param.min[0], param.max[0], "%.3f");
                break;
            case ShaderParamKind::Int: {
                int number = static_cast<int>(std::lround(value[0]));
                changed = ImGui::SliderInt(shown(param.label), &number, static_cast<int>(param.min[0]), static_cast<int>(param.max[0]));
                value[0] = static_cast<float>(number);
                break;
            }
            case ShaderParamKind::Bool: {
                if (param.event) {
                    ImGui::Button(param.label.c_str(), ImVec2(ui::px(160.0f), 0.0f));
                    changed = holdTrigger(value[0]);
                    break;
                }
                bool on = value[0] >= 0.5f;
                changed = ImGui::Checkbox(shown(param.label), &on);
                value[0] = on ? 1.0f : 0.0f;
                break;
            }
            case ShaderParamKind::Point:
                changed = ImGui::SliderFloat2(shown(param.label), value, std::min(param.min[0], param.min[1]), std::max(param.max[0], param.max[1]), "%.1f");
                break;
            case ShaderParamKind::Color:
                changed = colortools::edit4(shown(param.label), value);
                break;
            case ShaderParamKind::List: {
                int index = static_cast<int>(std::lround(value[0]));
                const char* preview = index >= 0 && index < static_cast<int>(param.labels.size()) ? shown(param.labels[static_cast<size_t>(index)]) : "-";
                if (ui::beginCombo(shown(param.label), preview)) {
                    for (int i = 0; i < static_cast<int>(param.labels.size()); ++i) {
                        if (ImGui::Selectable(shown(param.labels[static_cast<size_t>(i)]), i == index)) {
                            index = i;
                            changed = true;
                        }
                    }
                    ImGui::EndCombo();
                }
                value[0] = static_cast<float>(index);
                break;
            }
            }
            if (changed) {
                for (int c = 0; c < param.count; ++c) {
                    values[slot + static_cast<size_t>(c)] = shaderValueClamp(param, c, value[c]);
                }
            }
            ImGui::SetItemTooltip("%s", tr("Right click resets this control to the default of the file"));
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                for (int c = 0; c < param.count; ++c) {
                    values[slot + static_cast<size_t>(c)] = kClipValueUnset;
                }
            }
            ImGui::PopID();
        }
        ImGui::BeginDisabled(shaderValuesUnset(values));
        if (ImGui::SmallButton(tr("Reset controls"))) {
            values = unsetShaderValues();
        }
        ImGui::EndDisabled();
        if (more) {
            more();
        }
    }
}

void App::drawClipPanel() {
    ImGui::Begin(trId("Clip", "clip"));
    const PreparedDeckScope preparedView(engine_);
    drawPreparedHint();
    selectedLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    selectedColumn_ = std::clamp(selectedColumn_, 0, kColumnCount - 1);
    Layer& layer = engine_.comp.layers[static_cast<size_t>(selectedLayer_)];
    const std::vector<ClipDef>& library = clipLibrary();
    int clip = layer.cells[static_cast<size_t>(selectedColumn_)];
    int clipColumn = selectedColumn_;
    if (clip < 0 && layer.activeColumn >= 0) {
        clipColumn = layer.activeColumn;
        clip = layer.cells[static_cast<size_t>(clipColumn)];
    }

    if (clip < 0) {
        ImGui::TextWrapped("%s", tr("Select a clip in the deck, or drag one from the Library onto a cell."));
        ImGui::End();
        return;
    }

    const ClipDef& def = library[static_cast<size_t>(clip)];
    std::string officialName;
    drawScopedKnobs(KnobScope::Clip, selectedLayer_ * kColumnCount + clipColumn);
    ImGui::Image(ui::texId(clipThumbnailTexture(clip, &officialName)), ImVec2(112.0f, 63.0f), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::TextUnformatted(def.name.c_str());
    if (!officialName.empty()) {
        ImGui::TextColored(ui::kAccent, "%s · %s", officialName.c_str(), tr("Official plugin"));
    }
    ImGui::TextDisabled("%s", ui::cellLabel(selectedLayer_, selectedColumn_).c_str());
    if (def.kind == ClipKind::SpoutSource) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Spout input"));
    } else if (def.kind == ClipKind::NdiSource) {
        ImGui::TextColored(ui::kAccent, "%s", tr("NDI input"));
    } else if (def.kind == ClipKind::CameraSource) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Camera or capture card"));
    } else if (def.kind == ClipKind::PluginSource) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Plugin source"));
    } else if (def.kind == ClipKind::StreamSource) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Network stream input"));
    } else if (engine_.isSceneClip(clip)) {
        ImGui::TextColored(ui::kAccent, "%s", def.kind == ClipKind::ModelFile ? tr("3D model file") : tr("3D scene"));
    } else if (def.kind == ClipKind::VideoFile) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Video file"));
    } else if (def.kind == ClipKind::ImageFile) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Image file"));
    } else if (def.kind == ClipKind::TextFile) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Text clip"));
    } else if (def.kind == ClipKind::ParticleClip) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Particle clip"));
    } else if (def.isShaderFile()) {
        const bool multipass = def.isAdvancedShader() && def.plan->bufferCount() > 0;
        ImGui::TextColored(ui::kAccent, "%s", multipass ? tr("Shader file (multipass)") : (def.shadertoy ? tr("Shader file (Shadertoy style)") : tr("Shader file")));
        if (multipass) {
            ImGui::TextDisabled("%s: %d", tr("Buffers"), def.plan->bufferCount());
        }
        if (def.isAdvancedShader() && def.plan->alpha) {
            ImGui::TextDisabled("%s", tr("Alpha output"));
        }
        if (def.isAdvancedShader() && !def.plan->info.format.empty()) {
            ImGui::TextDisabled("%s", def.plan->info.format.c_str());
        }
    } else if (def.is3d) {
        ImGui::TextColored(ui::kAccent, "3D");
    }
    ImGui::EndGroup();

    if (MediaPlayer* media = engine_.mediaPlayer(clip)) {
        media->touch();
        ImGui::Spacing();
        drawMediaControls(*media);
        if (media->isVideo()) {
            drawPlaybackControls(*media, layer.playback[static_cast<size_t>(clipColumn)]);
        }
    }

    drawTransformSection(layer.clipTransform[static_cast<size_t>(clipColumn)], trId("Clip transform", "hdrClipTransform"), "clipTransform", {true, 0, clipTransformLearn(selectedLayer_)});

    {
        ClipChain& clipChain = layer.clipFx[static_cast<size_t>(clipColumn)];
        int used = 0;
        for (const EffectSlot& slot : clipChain) {
            used += slot.effect >= 0 ? 1 : 0;
        }
        const std::string header = std::string(tr("Clip effects")) + (used > 0 ? " (" + std::to_string(used) + ")" : std::string()) + "###hdrClipEffects";
        if (ui::section(header.c_str(), used > 0)) {
            ImGui::PushID("clipfx");
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("These effects belong to this clip and travel with it. They run before the transform and the effects of the layer. Drop an effect from the Library here or on the cell."));
            ImGui::PopTextWrapPos();
            float opacity = layer.clipOpacity[static_cast<size_t>(clipColumn)];
            if (ui::sliderFloat(trId("Clip opacity", "clipOpacity"), &opacity, 0.0f, 1.0f, "%.2f")) {
                layer.clipOpacity[static_cast<size_t>(clipColumn)] = opacity;
            }
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                layer.clipOpacity[static_cast<size_t>(clipColumn)] = 1.0f;
            }
            ImGui::SetItemTooltip("%s", tr("Fades this clip on its layer, on top of the opacity of the layer. Right click resets."));
            drawEffectRack(clipChain);
            ImGui::PopID();
        }
    }

    drawTransportControls(layer, clipColumn);

    if (def.isGenerator()) {
        ImGui::Spacing();
        drawGeneratorClipInfo(def, clip);
    }

    if (def.missing) {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.65f, 0.2f, 1.0f));
        ImGui::TextWrapped("%s", tr("The file of this clip is missing. The clip stays in the project and plays again as soon as the file is back."));
        ImGui::PopStyleColor();
        if (!def.path.empty()) {
            ImGui::TextDisabled("%s", def.path.c_str());
        }
        if (ImGui::SmallButton(tr("Open media manager"))) {
            mediaManagerOpen_ = true;
            mediaUi_.tab = 0;
            mediaUi_.requestTab = true;
            mediaUi_.selected = clip;
        }
    }

    if (def.isShaderFile()) {
        ImGui::Spacing();
        const std::string shaderError = engine_.clipError(clip);
        if (!shaderError.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.35f, 1.0f));
            ImGui::TextWrapped("%s", tr("This shader does not compile. Fix the file and save it, NyrexVJ reloads it."));
            ImGui::PopStyleColor();
            ImGui::BeginChild("shaderError", ImVec2(0.0f, 110.0f), ImGuiChildFlags_Borders);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(trMessage(shaderError).c_str());
            ImGui::PopTextWrapPos();
            ImGui::EndChild();
        } else {
            const std::string runtimeError = engine_.shaderRuntimeError(clip);
            if (!runtimeError.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.35f, 1.0f));
                ImGui::TextWrapped("%s", tr("This shader cannot run right now."));
                ImGui::PopStyleColor();
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextUnformatted(trMessage(runtimeError).c_str());
                ImGui::PopTextWrapPos();
            } else {
                ImGui::TextDisabled("%s", tr("Saving the file reloads the shader."));
                const std::string note = engine_.shaderNote(clip);
                if (!note.empty()) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "%s", trMessage(note).c_str());
                    ImGui::PopTextWrapPos();
                }
            }
        }
        if (def.isAdvancedShader() && shaderError.empty()) {
            drawShaderNotes(*def.plan);
            drawShaderControlValues(*def.plan, layer.playback[static_cast<size_t>(clipColumn)].values, [&]() { drawLearnButton("sourceLearn", sourceLearn(selectedLayer_, def.plan)); }, !def.isShaderFile());
        }
        ImGui::TextDisabled("%s", def.path.c_str());
        if (ImGui::SmallButton(tr("Edit in shader editor"))) {
            openShaderEditor(utf::fromPath(utf::toPath(def.path).filename()));
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Open shaders folder"))) {
            platform::openFolder(shaderDirectory());
        }
    }

    if (def.kind == ClipKind::SpoutSource) {
        ImGui::Spacing();
        drawSpoutInputControls(def.sceneIndex);
    }

    if (def.isLive()) {
        ImGui::Spacing();
        drawLiveInputControls(def);
    }

    if (engine_.isSceneClip(clip)) {
        ImGui::Spacing();
        drawSceneControls(*engine_.scenePlayer(clip));
        for (const PictureSource& source : engine_.scenePlayer(clip)->scene().pictures) {
            if (const char* problem = engine_.scenePictureProblem(source, selectedLayer_)) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s: %s", source.kind == PictureKind::Below ? tr("Layers below") : source.clip.c_str(), trMessage(problem).c_str());
                ImGui::PopTextWrapPos();
            }
        }
        if (ui::section(tr("Camera"))) {
            const char* cameraHint = tr("Moves the camera of the 3D scene on top of its own camera. Zero leaves it alone. Turn the switch Camera moves in 3D scenes off in the settings to ignore these.");
            ui::sliderFloat(trId("Camera orbit", "layerCameraOrbit"), &layer.cameraOrbit, -180.0f, 180.0f, "%.0f");
            ImGui::SetItemTooltip("%s", cameraHint);
            ui::sliderFloat(trId("Camera tilt", "layerCameraTilt"), &layer.cameraTilt, -60.0f, 60.0f, "%.0f");
            ImGui::SetItemTooltip("%s", cameraHint);
            ui::sliderFloat(trId("Camera field of view", "layerCameraFov"), &layer.cameraFov, -30.0f, 30.0f, "%.0f");
            ImGui::SetItemTooltip("%s", cameraHint);
        }
        if (ui::section(tr("Glass"))) {
            const char* glassHint = tr("Multiplies the refraction and the dispersion of every glass material in this 3D scene. 1 leaves the material as it is. MIDI, OSC, DMX and the timeline can move these.");
            ui::sliderFloat(trId("Glass refraction", "layerGlassRefraction"), &layer.glassRefraction, 0.0f, kLayerGlassMax, "%.2f");
            ImGui::SetItemTooltip("%s", glassHint);
            ui::sliderFloat(trId("Glass dispersion", "layerGlassDispersion"), &layer.glassDispersion, 0.0f, kLayerGlassMax, "%.2f");
            ImGui::SetItemTooltip("%s", glassHint);
        }
        if (ui::section(tr("Light, glow and fog"))) {
            sceneui::layerLook(layer.sceneLook);
        }

        if (ui::section(tr("Shared 3D world"))) {
            const std::string worldNames[kWorldCount + 1] = {tr("Own scene"), std::string(tr("World")) + " 1", std::string(tr("World")) + " 2", std::string(tr("World")) + " 3", std::string(tr("World")) + " 4"};
            if (ui::beginCombo(trId("3D world", "layerWorld"), worldNames[std::clamp(layer.world, 0, kWorldCount)].c_str())) {
                for (int w = 0; w <= kWorldCount; ++w) {
                    if (ImGui::Selectable(worldNames[w].c_str(), layer.world == w)) {
                        layer.world = w;
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("Layers set to the same world are drawn into one space with one depth buffer, so their objects hide each other where they overlap. The lowest visible layer of the world sets the camera, lights and sky; the other layers are placed relative to it. Layers of one world must have the same resolution."));
            if (layer.world > 0) {
                const char* placeHint = tr("Where this layer sits in the shared world, in units of the size of the lowest layer of the world. The lowest layer itself moves too, relative to the camera.");
                ui::sliderFloat(trId("World position X", "layerWorldX"), &layer.worldX, -4.0f, 4.0f, "%.2f");
                ImGui::SetItemTooltip("%s", placeHint);
                ui::sliderFloat(trId("World position Y", "layerWorldY"), &layer.worldY, -4.0f, 4.0f, "%.2f");
                ImGui::SetItemTooltip("%s", placeHint);
                ui::sliderFloat(trId("World position Z", "layerWorldZ"), &layer.worldZ, -4.0f, 4.0f, "%.2f");
                ImGui::SetItemTooltip("%s", placeHint);
                ui::sliderFloat(trId("World turn", "layerWorldYaw"), &layer.worldYaw, -180.0f, 180.0f, "%.0f");
                ImGui::SetItemTooltip("%s", placeHint);
                ui::sliderFloat(trId("World size", "layerWorldScale"), &layer.worldScale, 0.1f, 4.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
                ImGui::SetItemTooltip("%s", placeHint);
            }
        }
    }

    if (ui::section(tr("Look"))) {
        if (layerStrip_.showSpeed) {
            ui::sliderFloat(trId("Speed", "layerSpeed"), &layer.speed, 0.1f, 4.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
        }
        ui::sliderFloat(trId("Scale", "layerScale"), &layer.scale, 0.25f, 4.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
    }

    if (ui::section(tr("Color"))) {
        colortools::edit3(trId("Color A", "colorA"), layer.colorA.data(), ImGuiColorEditFlags_NoInputs);
        ImGui::SameLine();
        colortools::edit3(trId("Color B", "colorB"), layer.colorB.data(), ImGuiColorEditFlags_NoInputs);
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Swap", "colorSwap"))) {
            std::swap(layer.colorA, layer.colorB);
        }
        ImGui::Checkbox(trId("Rainbow", "rainbow"), &layer.rainbow);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##palette", tr("Palette"))) {
            for (const ui::Palette& palette : ui::kPalettes) {
                if (ImGui::Selectable(palette.name)) {
                    layer.colorA = palette.a;
                    layer.colorB = palette.b;
                    layer.rainbow = false;
                }
            }
            ImGui::EndCombo();
        }
        bool cycling = layer.paletteBeats > 0.0f;
        if (ImGui::Checkbox(trId("Run through your colours", "paletteCycle"), &cycling)) {
            layer.paletteBeats = cycling ? 4.0f : 0.0f;
        }
        ImGui::SetItemTooltip("%s", tr("Colour A and B step through your saved colours with the beat."));
        if (cycling) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ui::px(110.0f));
            ui::sliderFloat(trId("Beats per colour", "paletteBeats"), &layer.paletteBeats, 0.25f, 64.0f, "%.2f");
            ImGui::Checkbox(trId("Blend between colours", "paletteBlend"), &layer.paletteBlend);
        }

        if (ui::collapsingHeader(trId("Grade", "hdrGrade"), ImGuiTreeNodeFlags_DefaultOpen)) {
            drawGrade(layer.grade);
        }
    }
    ImGui::End();
}

void App::drawSpoutInputControls(int slot) {
    if (slot < 0 || slot >= kSpoutInputSlots) {
        return;
    }
    if (ui::section(tr("Spout input"))) {
        if (!SpoutInput::supported() && !SpoutInput::testPattern()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("Spout input only works on Windows."));
            ImGui::PopTextWrapPos();
            return;
        }
        auto persist = [this]() { saveSettings(settings_); };
        std::string& wanted = settings_.spoutInputs[static_cast<size_t>(slot)];
        const std::vector<std::string>& senders = engine_.spoutSenders();
        const std::string preview = wanted.empty() ? std::string(tr("Automatic")) : wanted;
        ImGui::SetNextItemWidth(ui::px(-90.0f));
        if (ui::beginCombo(trId("Spout sender", "spoutPick"), preview.c_str())) {
            if (ImGui::Selectable(tr("Automatic"), wanted.empty())) {
                wanted.clear();
                persist();
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", tr("Uses the first sender found that is not the NyrexVJ output."));
            }
            for (const std::string& name : senders) {
                if (ImGui::Selectable(name.c_str(), wanted == name)) {
                    wanted = name;
                    persist();
                }
            }
            if (senders.empty()) {
                ImGui::TextDisabled("%s", tr("No Spout senders found"));
            }
            ImGui::EndCombo();
        }
        const SpoutReceiveStatus& status = engine_.spoutStatus(slot);
        if (status.hasFrame) {
            ImGui::TextColored(ui::kAccent, "%s%s", tr("Connected to "), status.sender.c_str());
            ImGui::TextDisabled("%d x %d, %.0f fps", status.width, status.height, status.fps);
        } else if (status.connected) {
            ImGui::TextDisabled("%s", tr("Connecting..."));
        } else {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("Waiting for a sender. The clip shows a placeholder until one arrives."));
            ImGui::PopTextWrapPos();
        }
        if (ImGui::Checkbox(trId("Flip the image vertically", "spoutFlip"), &settings_.spoutInputFlip)) {
            persist();
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Use this if the image arrives upside down."));
        ImGui::PopTextWrapPos();
    }
}

void App::drawSpoutControls() {
    if (ui::section(tr("Spout (OBS)"))) {
        if (!SpoutOutput::supported()) {
            ImGui::TextDisabled("%s", tr("Spout is only available on Windows."));
            return;
        }
        bool active = spout_.active();
        if (ImGui::Checkbox(trId("Send to OBS via Spout", "spoutToggle"), &active)) {
            if (active) {
                spout_.start(spoutName_);
            } else {
                spout_.stop();
            }
        }
        ImGui::SetNextItemWidth(ui::px(-90.0f));
        if (ui::inputText(trId("Sender name", "spoutName"), spoutName_, sizeof(spoutName_), ImGuiInputTextFlags_EnterReturnsTrue)) {
            if (spout_.active()) {
                spout_.start(spoutName_);
            }
        }
        if (active) {
            if (spout_.connected()) {
                ImGui::TextColored(ui::kAccent, "%s '%s'", tr("Sending as"), spout_.name().c_str());
            } else {
                ImGui::TextDisabled("%s", tr("Starting sender..."));
            }
        }
        ImGui::TextWrapped("%s", tr("In OBS add the source \"Spout2 Capture\" and choose this sender."));
#ifndef __APPLE__
        if (ImGui::SmallButton(trId("OBS Spout plugin", "obsPlugin"))) {
            platform::openUrl(ui::kObsPluginUrl);
        }
#endif
    }
}

void App::drawOmtControls() {
    if (!ui::section(tr("OMT"))) {
        return;
    }
    const bool available = OmtSender::available();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Open Media Transport is an open way to send video over the network, like NDI. NyrexVJ sends the same picture as NDI."));
    ImGui::PopTextWrapPos();
    bool active = omt_.active();
    ImGui::BeginDisabled(!available);
    if (ImGui::Checkbox(trId("Send via OMT", "omtToggle"), &active)) {
        if (active) {
            if (!omt_.start(omtName_[0] != '\0' ? std::string(omtName_) : std::string("NyrexVJ"))) {
                warn(tr("OMT sender could not be started"));
            }
        } else {
            omt_.stop();
        }
    }
    ImGui::SetNextItemWidth(ui::px(-90.0f));
    if (ui::inputTextWithHint(trId("OMT name", "omtName"), "NyrexVJ", omtName_, sizeof(omtName_), ImGuiInputTextFlags_EnterReturnsTrue)) {
        if (omt_.active()) {
            omt_.start(omtName_[0] != '\0' ? std::string(omtName_) : std::string("NyrexVJ"));
        }
    }
    ImGui::EndDisabled();
    if (omt_.active()) {
        const std::string address = omt_.address();
        ImGui::TextDisabled("%s %s, %s: %d", tr("OMT address:"), address.empty() ? omt_.name().c_str() : address.c_str(), tr("Receivers connected"), omt_.connections());
    }
    if (!available) {
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("OMT library not found"));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Open Media Transport needs libomt and libvmx from the OMT release page. Put them next to NyrexVJ or into the omt folder in the data folder, then press Look again."));
        ImGui::TextDisabled("%s", trMessage(OmtSender::loadError()).c_str());
        ImGui::PopTextWrapPos();
        if (ImGui::SmallButton(tr("OMT release page"))) {
            platform::openUrl("https://github.com/openmediatransport/libomtnet/releases");
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Look again"))) {
            omt::recheck();
        }
    }
}

void App::drawNdiControls() {
    if (ui::section(tr("NDI"))) {
        const bool available = NdiSender::available();
        bool active = ndi_.active();
        ImGui::BeginDisabled(!available);
        if (ImGui::Checkbox(trId("Send via NDI", "ndiToggle"), &active)) {
            if (active) {
                if (!ndi_.start(ndiName_)) {
                    warn(tr("NDI sender could not be started"));
                }
            } else {
                ndi_.stop();
            }
        }
        ImGui::SetNextItemWidth(ui::px(-90.0f));
        if (ui::inputText(trId("NDI name", "ndiName"), ndiName_, sizeof(ndiName_), ImGuiInputTextFlags_EnterReturnsTrue)) {
            if (ndi_.active()) {
                ndi_.start(ndiName_);
            }
        }
        ImGui::EndDisabled();
        if (!available) {
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("NDI runtime not found"));
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("Install the free NDI Tools or the NDI Runtime from ndi.video. NyrexVJ does not ship the NDI library."));
            ImGui::TextDisabled("%s", trMessage(NdiSender::loadError()).c_str());
            ImGui::PopTextWrapPos();
            if (ImGui::SmallButton(tr("Download NDI Tools"))) {
                platform::openUrl("https://ndi.video/tools/");
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Search again"))) {
                NdiSender::recheck();
            }
            return;
        }
        {
            const ndi::RuntimeInfo runtime = ndi::runtimeInfo();
            const std::string line = std::string(tr("NDI runtime:")) + " " + (runtime.version.empty() ? std::string(tr("version not reported")) : runtime.version);
            ImGui::TextDisabled("%s", line.c_str());
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s\n%s", runtime.library.c_str(), runtime.captureV3 ? tr("This runtime has no NDIlib_recv_capture_v2, so NyrexVJ receives through NDIlib_recv_capture_v3.") : tr("NyrexVJ calls NDIlib_send_send_video_v2, NDIlib_find_create_v2, NDIlib_recv_create_v3 and NDIlib_recv_capture_v2."));
            }
        }
        if (active) {
            if (ndi_.connections() > 0) {
                ImGui::TextColored(ui::kAccent, "%s '%s' (%d)", tr("Sending as"), ndi_.name().c_str(), ndi_.connections());
            } else {
                ImGui::TextDisabled("%s '%s' - %s", tr("Sending as"), ndi_.name().c_str(), tr("no receiver connected, nothing is read back"));
            }
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("The picture of the main output is sent over the network. Receivers: OBS with the NDI plugin, Resolume, vMix, NDI Studio Monitor."));
        ImGui::PopTextWrapPos();
    }
}

void App::drawMixer() {
    Composition& comp = engine_.comp;
    Crossfader& fader = comp.crossfader;
    ui::sliderFloat(trId("Crossfader", "crossfader"), &fader.position, 0.0f, 1.0f, "%.2f");
    ImGui::SetItemTooltip("%s", tr("Left is bus A, right is bus B. Layers on the neutral bus are not affected."));
    ui::fieldLabel("");
    if (ImGui::SmallButton(trId("To A", "crossfaderToA"))) {
        fader.position = 0.0f;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(trId("To B", "crossfaderToB"))) {
        fader.position = 1.0f;
    }
    if (ui::beginCombo(trId("Curve", "crossfaderCurve"), tr(crossfaderCurveLabel(fader.curve)))) {
        for (int c = 0; c < kCrossfaderCurveCount; ++c) {
            if (ImGui::Selectable(tr(crossfaderCurveLabel(static_cast<CrossfaderCurve>(c))), fader.curve == static_cast<CrossfaderCurve>(c))) {
                fader.curve = static_cast<CrossfaderCurve>(c);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Checkbox(trId("Neutral layers under A and B", "crossfaderNeutralBelow"), &fader.neutralBelow);
    ImGui::Checkbox(trId("Monitor", "mixMonitor"), &mixMonitor_);
    engine_.setMixPreviewsWanted(mixMonitor_ || monitorsWantMix());
    if (mixMonitor_) {
        if (!engine_.mixActive()) {
            ImGui::TextDisabled("%s", tr("Assign layers to bus A or B to see the monitor."));
        } else {
            const float width = std::max(48.0f, (ImGui::GetContentRegionAvail().x - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f);
            const float height = width / engine_.pictureAspect();
            const char* names[3] = {"A", "B", tr("Mix")};
            for (int i = 0; i < 3; ++i) {
                if (i > 0) {
                    ImGui::SameLine();
                }
                ImGui::BeginGroup();
                ImGui::Image(ui::texId(engine_.mixPreviewTexture(i)), ImVec2(width, height), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
                ImGui::TextDisabled("%s", names[i]);
                ImGui::EndGroup();
            }
        }
    }
}

void App::drawGroups() {
    Composition& comp = engine_.comp;
    for (int g = 0; g < kGroupCount; ++g) {
        LayerGroup& group = comp.groups[static_cast<size_t>(g)];
        ImGui::PushID(g);
        const std::string title = std::string(tr("Group")) + " " + std::to_string(g + 1);
        if (ui::collapsingHeader(title.c_str())) {
            if (ui::beginCombo(trId("Bus", "groupBus"), tr(mixBusLabel(group.bus)))) {
                for (int b = 0; b < kMixBusCount; ++b) {
                    if (ImGui::Selectable(tr(mixBusLabel(static_cast<MixBus>(b))), group.bus == static_cast<MixBus>(b))) {
                        group.bus = static_cast<MixBus>(b);
                    }
                }
                ImGui::EndCombo();
            }
            ui::sliderFloat(trId("Opacity", "groupOpacity"), &group.opacity, 0.0f, 1.0f, "%.2f");
            ui::fieldLabel(tr("Blend"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ui::beginCombo("##groupBlend", tr(blendName(group.blend)))) {
                ui::blendSelectables(group.blend);
                ImGui::EndCombo();
            }
            ui::fieldLabel("");
            ui::toggleButton("B", group.bypass);
            ImGui::SetItemTooltip("%s", tr("Bypass: skip this group"));
            ImGui::SameLine();
            ui::toggleButton("S", group.solo);
            ImGui::SetItemTooltip("%s", tr("Solo: only soloed groups are shown"));
            ImGui::SameLine();
            if (ImGui::SmallButton(trId("Eject", "groupEject"))) {
                for (int l = 0; l < kLayerCount; ++l) {
                    if (comp.layers[static_cast<size_t>(l)].group == g + 1) {
                        engine_.clearLayer(l);
                    }
                }
            }
            ImGui::SetItemTooltip("%s", tr("Stops the clips of every layer in this group."));
            if (layerStrip_.showSpeed) {
                ui::sliderFloat(trId("Speed", "groupSpeed"), &group.speed, 0.1f, 4.0f, "%.2fx");
                ImGui::SetItemTooltip("%s", tr("Multiplies the speed of every layer in this group."));
            }
            ImGui::Checkbox(trId("Ignore column triggers", "groupIgnoreColumn"), &group.ignoreColumn);
            ImGui::SetItemTooltip("%s", tr("A column button of the deck does not start clips in this group. The Play column buttons here still do."));
            ImGui::TextUnformatted(tr("Play column"));
            ImGui::BeginDisabled(engine_.viewingPreparedDeck());
            for (int c = 0; c < std::clamp(comp.columnCount, 1, kColumnCount); ++c) {
                ImGui::SameLine();
                ImGui::PushID(c);
                if (ImGui::SmallButton(std::to_string(c + 1).c_str())) {
                    engine_.triggerGroupColumnNow(g, c);
                }
                ImGui::PopID();
            }
            ImGui::EndDisabled();
            drawEffectRack(group.fx);
            drawTransformSection(group.transform, trId("Transform", "hdrGroupTransform"), "groupTransform", {false, 0, groupTransformLearn(g)});
            drawScopedKnobs(KnobScope::Group, g);
            if (ui::section(tr("Column autopilot"))) {
                ImGui::PushID("groupPilot");
                drawColumnPilot(group.pilot, true);
                ImGui::PopID();
            }
        }
        ImGui::PopID();
    }
}

void App::drawMaster() {
    if (focusTab_ == 3) {
        ImGui::SetNextWindowFocus();
    }
    ImGui::Begin(trId("Master", "master"));
    Composition& comp = engine_.comp;
    if (engine_.preparedDeck() >= 0) {
        ImGui::TextColored(ui::kOnAir, "%s  %s", tr("ON AIR"), deckDisplayName(comp, comp.activeDeck).c_str());
    }
    drawScopedKnobs(KnobScope::Master, 0);
    ui::sliderFloat(trId("Level", "masterLevel"), &comp.master.level, 0.0f, 1.0f, "%.2f");
    ui::fieldLabel("");
    ui::toggleButton(trId("Blackout", "blackout"), engine_.blackout);
    drawCoverButtons();
    drawLightMaster();

    drawPictureSizeChoice(trId("Resolution", "resolution"));

    if (ui::collapsingHeader(trId("Mixer", "hdrMixer"))) {
        drawMixer();
    }
    std::optional<PreparedDeckScope> preparedView(std::in_place, engine_);
    drawPreparedHint();
    if (ui::collapsingHeader(trId("Groups", "hdrGroups"))) {
        drawGroups();
    }
    if (ui::collapsingHeader(trId("Grade", "hdrGrade"))) {
        drawGrade(comp.master.grade);
    }
    if (ui::collapsingHeader(trId("Audio reactivity", "hdrMods"), ImGuiTreeNodeFlags_DefaultOpen)) {
        drawMods(comp.master.mods, true);
    }
    preparedView.reset();
    if (ui::collapsingHeader(trId("Macros and LFOs", "hdrModulators"))) {
        drawModulators(comp.modulators);
    }
    preparedView.emplace(engine_);
    if (ui::collapsingHeader(trId("Effects", "hdrEffects"), ImGuiTreeNodeFlags_DefaultOpen)) {
        drawEffectRack(comp.master.fx);
    }
    drawTransformSection(comp.master.transform, trId("Transform", "hdrMasterTransform"), "masterTransform", {false, 0, masterTransformLearn()});
    ImGui::End();
}

bool drawEnvelopeEditorShared(ParamAnimation& anim, int id) {
    return drawEnvelopeEditor(anim, id);
}

}
