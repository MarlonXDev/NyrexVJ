#include "app/app.hpp"
#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/i18n.hpp"

#include <imgui.h>

#include <algorithm>
#include <string>

namespace nvj {

bool drawEnvelopeEditorShared(ParamAnimation& anim, int id);

bool App::drawAnimationEditor(ParamAnimation& anim) {
    bool changed = false;
    ImGui::SetNextItemWidth(ui::px(150.0f));
    if (ui::beginCombo("##targetAnimSource", tr(animSourceLabel(anim.source)))) {
        for (int src = 0; src < AnimSourceCount; ++src) {
            if (ImGui::Selectable(tr(animSourceLabel(src)), anim.source == src)) {
                anim.source = src;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    if (!anim.active()) {
        return changed;
    }
    changed |= ImGui::DragFloatRange2(trId("Range", "targetAnimRange"), &anim.low, &anim.high, 0.005f, 0.0f, 1.0f, "%.2f", "%.2f", ImGuiSliderFlags_AlwaysClamp);
    if (anim.source == AnimTime || anim.source == AnimMusicSpeed) {
        changed |= ui::sliderFloat(tr("Seconds per cycle"), &anim.seconds, kMinAnimSeconds, 60.0f, "%.2f s");
    } else if (anim.source == AnimBeats) {
        changed |= ui::sliderFloat(tr("Beats per cycle"), &anim.beats, kMinAnimBeats, 64.0f, "%.2f");
    }
    if (anim.source == AnimMusic || anim.source == AnimMusicSpeed) {
        changed |= ImGui::Checkbox(tr("Own range"), &anim.useRange);
        if (anim.useRange) {
            ImGui::SetNextItemWidth(ui::px(260.0f));
            changed |= ImGui::DragFloatRange2("##targetAnimSpectrum", &anim.rangeLow, &anim.rangeHigh, 0.002f, 0.0f, 1.0f, tr("from %.3f"), tr("to %.3f"), ImGuiSliderFlags_AlwaysClamp);
        } else {
            const char* bands[] = {tr("Bass"), tr("Mid"), tr("High"), tr("Level")};
            int band = std::clamp(anim.band - BandBass, 0, 3);
            ImGui::SetNextItemWidth(ui::px(130.0f));
            if (ImGui::Combo(tr("Band"), &band, bands, 4)) {
                anim.band = BandBass + band;
                changed = true;
            }
        }
        changed |= ui::sliderFloat(tr("Gain"), &anim.gain, 0.0f, kMaxAnimGain, "%.2f");
        if (anim.source == AnimMusic) {
            changed |= ui::sliderFloat(tr("Fall"), &anim.fall, 0.0f, kMaxAnimFall, anim.fall > 0.0f ? "%.2f s" : tr("off"));
        }
    }
    if (anim.source == AnimTime || anim.source == AnimBeats || anim.source == AnimMusicSpeed) {
        ImGui::SetNextItemWidth(ui::px(130.0f));
        if (ui::beginCombo("##targetAnimPlay", tr(animPlayLabel(anim.play)))) {
            for (int m = 0; m < AnimPlayCount; ++m) {
                if (ImGui::Selectable(tr(animPlayLabel(m)), anim.play == m)) {
                    anim.play = m;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        const char* startLabels[AnimStartCount] = {tr("Runs all the time"), tr("Starts with the clip"), tr("Starts when the show is loaded"), tr("Starts when a column is triggered")};
        ImGui::SetNextItemWidth(ui::px(190.0f));
        if (ui::beginCombo("##targetAnimStart", startLabels[std::clamp(anim.start, 0, AnimStartCount - 1)])) {
            for (int m = 0; m < AnimStartCount; ++m) {
                if (ImGui::Selectable(startLabels[m], anim.start == m)) {
                    anim.start = m;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        changed |= ImGui::Checkbox(tr("Reverse"), &anim.reverse);
        if (anim.source == AnimBeats) {
            ImGui::SameLine();
            changed |= ImGui::Checkbox(tr("Phase lock"), &anim.phaseLock);
        }
        changed |= drawEnvelopeEditorShared(anim, 0);
    }
    return changed;
}

void App::drawAnimationsWindow() {
    if (!animationsOpen_) {
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(ui::px(520.0f), ui::px(520.0f)), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(trId("Animations", "targetAnimations"), &animationsOpen_)) {
        ImGui::End();
        return;
    }
    std::vector<TargetAnimation>& list = engine_.comp.animations;
    ImGui::TextWrapped("%s", tr("Animate any control: opacity, speed, colour, transform, switches, the crossfader and more. The animation writes the control every frame, like a hand on the knob."));
    static char filter[64] = {};
    ImGui::SetNextItemWidth(ui::px(260.0f));
    ImGui::InputTextWithHint("##animTargetFilter", tr("Add an animation: search a control"), filter, sizeof(filter));
    if (filter[0] != '\0' && list.size() < kMaxTargetAnimations) {
        int shown = 0;
        for (const int index : targetsMatching(filter)) {
            const ControlTarget& target = controlTargets()[static_cast<size_t>(index)];
            if (target.kind == ControlKind::Trigger) {
                continue;
            }
            if (++shown > 15) {
                break;
            }
            ImGui::PushID(index);
            if (ImGui::Selectable(targetName(index).c_str())) {
                EditHistory::Transaction batch(history_, engine_.comp);
                TargetAnimation item;
                item.target = target.id;
                item.anim.source = AnimBeats;
                list.push_back(item);
                filter[0] = '\0';
            }
            ImGui::PopID();
        }
    }
    ImGui::Separator();
    if (list.empty()) {
        ImGui::TextDisabled("%s", tr("No animations yet."));
    }
    int remove = -1;
    for (size_t i = 0; i < list.size(); ++i) {
        TargetAnimation& item = list[i];
        ImGui::PushID(static_cast<int>(i));
        const std::string title = targetLabelById(item.target) + "###targetAnim";
        const bool open = ImGui::TreeNodeEx(title.c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth);
        ImGui::SameLine(ImGui::GetContentRegionMax().x - ui::px(70.0f));
        if (ImGui::SmallButton(tr("Remove"))) {
            remove = static_cast<int>(i);
        }
        if (open) {
            ParamAnimation edited = item.anim;
            if (drawAnimationEditor(edited)) {
                EditHistory::Transaction batch(history_, engine_.comp);
                item.anim = clampedAnimation(edited);
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    if (remove >= 0) {
        EditHistory::Transaction batch(history_, engine_.comp);
        list.erase(list.begin() + remove);
    }
    ImGui::End();
}

}
