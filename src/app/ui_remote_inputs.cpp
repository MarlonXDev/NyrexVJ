#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/modulation.hpp"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.45f, 0.35f, 1.0f);

std::string pointName(const std::string& point) {
    const std::pair<const char*, const char*> names[] = {{"head", "Head"}, {"chest", "Chest"}, {"hips", "Hips"}, {"left-hand", "Left hand"}, {"right-hand", "Right hand"}, {"left-foot", "Left foot"}, {"right-foot", "Right foot"}};
    for (const auto& [key, label] : names) {
        if (point == key) {
            return tr(label);
        }
    }
    const std::string prefix = kTrackerPrefix;
    return point.compare(0, prefix.size(), prefix) == 0 ? std::string(tr("Tracker")) + " " + point.substr(prefix.size()) : point;
}

const char* valueName(BodyValue value) {
    switch (value) {
    case BodyValue::Side:
        return tr("Left and right");
    case BodyValue::Depth:
        return tr("Forward and back");
    case BodyValue::Speed:
        return tr("Movement speed");
    case BodyValue::Height:
        break;
    }
    return tr("Height");
}

bool sourceFields(RemoteInput& input, const BodyMotion& body) {
    bool changed = false;
    if (input.kind == RemoteKind::Osc) {
        char address[kMaxRemoteText + 1] = {};
        std::snprintf(address, sizeof(address), "%s", input.address.c_str());
        ImGui::SetNextItemWidth(ui::px(250.0f));
        if (ImGui::InputTextWithHint("##address", "/avatar/parameters/Name", address, sizeof(address))) {
            input.address = address;
            changed = true;
        }
        ui::sameLineIfRoom(ui::px(60.0f));
        int argument = input.argument + 1;
        ImGui::SetNextItemWidth(ui::px(60.0f));
        if (ImGui::DragInt("##argument", &argument, 0.1f, 1, 32, "#%d", ImGuiSliderFlags_AlwaysClamp)) {
            input.argument = std::clamp(argument, 1, 32) - 1;
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("Which value of the message, when it carries several"));
        return changed;
    }
    ImGui::SetNextItemWidth(ui::px(150.0f));
    if (ui::beginCombo("##point", pointName(input.point).c_str())) {
        std::vector<std::string> points = BodyMotion::bodyPoints();
        for (const std::string& tracker : body.trackers()) {
            points.push_back(kTrackerPrefix + tracker);
        }
        for (const std::string& point : points) {
            if (ImGui::Selectable(pointName(point).c_str(), input.point == point)) {
                input.point = point;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ui::sameLineIfRoom(ui::px(160.0f));
    ImGui::SetNextItemWidth(ui::px(160.0f));
    if (ui::beginCombo("##value", valueName(input.value))) {
        for (int v = 0; v < kBodyValueCount; ++v) {
            const BodyValue choice = static_cast<BodyValue>(v);
            if (ImGui::Selectable(valueName(choice), input.value == choice)) {
                input.value = choice;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

bool targetField(RemoteInput& input) {
    bool changed = false;
    static char filter[64] = {};
    const std::string shown = input.target.empty() ? std::string(tr("Only as a source")) : targetLabelById(input.target);
    ImGui::SetNextItemWidth(ui::px(220.0f));
    if (!ui::beginCombo("##target", shown.c_str())) {
        return false;
    }
    if (ImGui::IsWindowAppearing()) {
        filter[0] = '\0';
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##targetFilter", tr("Search"), filter, sizeof(filter));
    if (ImGui::Selectable(tr("Only as a source"), input.target.empty())) {
        input.target.clear();
        changed = true;
    }
    const std::vector<int>& listed = targetsMatching(filter);
    for (size_t row = 0; row < listed.size() && row < 200; ++row) {
        const ControlTarget& target = controlTargets()[static_cast<size_t>(listed[row])];
        ImGui::PushID(target.id.c_str());
        if (ImGui::Selectable(targetName(listed[row]).c_str(), input.target == target.id)) {
            input.target = target.id;
            changed = true;
        }
        ImGui::PopID();
    }
    ImGui::EndCombo();
    return changed;
}

}

void App::drawRemoteInputsSection() {
    auto persist = [this]() { saveSettings(settings_); };
    RemoteInputConfig& config = settings_.remoteInputs;
    RemoteInputs& remote = control_.remoteInputs();
    ImGui::TextWrapped("%s", tr("Eight sources, OSC 1 to OSC 8, that follow any OSC address or a part of your body. Choose them like an audio band or an LFO, or let one move a control directly."));
    if (ImGui::Checkbox(trId("Receive body motion (VMC, for example from SlimeVR)", "motionOn"), &config.motion)) {
        persist();
    }
    if (config.motion) {
        int port = config.motionPort;
        ImGui::SetNextItemWidth(ui::px(120.0f));
        ui::inputInt(trId("Port", "motionPort"), &port, 0, 0);
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            config.motionPort = std::clamp(port, 1, 65535);
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("The same number as the VMC output port in SlimeVR. Other OSC messages on this port are read as well."));
        if (ImGui::Checkbox(trId("Accept messages from other computers", "motionRemote"), &config.motionRemote)) {
            persist();
        }
        if (!remote.error().empty()) {
            ImGui::TextColored(kBad, "%s", trMessage(remote.error()).c_str());
        } else if (remote.bodySeen()) {
            ImGui::TextColored(kGood, "%s", tr("Body motion arrives"));
        } else {
            ImGui::TextDisabled("%s", tr("Nothing received yet"));
        }
    }
    if (!settings_.oscEnabled && !config.motion) {
        ImGui::TextDisabled("%s", tr("Turn on Receive OSC messages or body motion first."));
    }

    bool changed = false;
    int shown = 1;
    for (int i = 0; i < kRemoteInputs; ++i) {
        if (config.inputs[static_cast<size_t>(i)].kind != RemoteKind::Off) {
            shown = std::min(i + 2, kRemoteInputs);
        }
    }
    for (int i = 0; i < shown; ++i) {
        RemoteInput& input = config.inputs[static_cast<size_t>(i)];
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr(audioBandName(BandRemote1 + i)));
        ImGui::SameLine(ui::px(70.0f));
        const char* kinds[] = {tr("Off"), tr("OSC address"), tr("Body")};
        int kind = static_cast<int>(input.kind);
        ImGui::SetNextItemWidth(ui::px(130.0f));
        if (ui::combo("##kind", &kind, kinds, 3)) {
            input.kind = static_cast<RemoteKind>(std::clamp(kind, 0, 2));
            if (input.kind == RemoteKind::Body && input.high <= 1.0f) {
                input.high = 1.8f;
            }
            changed = true;
        }
        if (input.kind == RemoteKind::Off) {
            ImGui::PopID();
            continue;
        }
        ui::sameLineIfRoom(ui::px(input.kind == RemoteKind::Osc ? 250.0f : 150.0f));
        changed |= sourceFields(input, remote.body());
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
        ImGui::SameLine(ui::px(70.0f));
        ImGui::SetNextItemWidth(ui::px(150.0f));
        float range[2] = {input.low, input.high};
        if (ImGui::DragFloat2("##range", range, 0.01f, 0.0f, 0.0f, "%.2f")) {
            input.low = range[0];
            input.high = range[1];
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("The incoming values that count as 0 and as 1. Swap them to turn the direction around."));
        ui::sameLineIfRoom(ui::buttonWidth(remote.learnSlot() == i ? trId("Done", "remoteDone") : trId("Learn", "remoteLearn")));
        if (remote.learnSlot() == i) {
            RemoteLearned best;
            const bool found = remote.learned(best);
            ImGui::BeginDisabled(!found);
            if (ImGui::Button(trId("Done", "remoteDone"))) {
                if (input.kind == RemoteKind::Osc) {
                    input.address = best.address;
                    input.argument = best.argument;
                }
                input.low = best.low;
                input.high = best.high;
                remote.cancelLearn();
                changed = true;
            }
            ImGui::EndDisabled();
            ui::sameLineIfRoom(ui::buttonWidth(trId("Cancel", "remoteCancel")));
            if (ImGui::Button(trId("Cancel", "remoteCancel"))) {
                remote.cancelLearn();
            }
            ImGui::SameLine();
            if (found) {
                ImGui::TextColored(ui::kAccent, "%s  %.2f - %.2f", input.kind == RemoteKind::Osc ? best.address.c_str() : "", static_cast<double>(best.low), static_cast<double>(best.high));
            } else {
                ImGui::TextColored(ui::kAccent, "%s", tr("Move it through its whole range..."));
            }
        } else {
            if (ImGui::Button(trId("Learn", "remoteLearn"))) {
                remote.startLearn(i);
            }
            ImGui::SetItemTooltip("%s", tr("Move the control or the body part from one end to the other, then press Done. Address and range are filled in."));
            ui::sameLineIfRoom(ui::px(110.0f));
            ImGui::SetNextItemWidth(ui::px(110.0f));
            changed |= ImGui::SliderFloat("##smooth", &input.smooth, 0.0f, 1.0f, tr("Smooth %.2f s"));
            ui::sameLineIfRoom(ui::px(220.0f));
            changed |= targetField(input);
            ui::sameLineIfRoom(ui::px(110.0f));
            float raw = 0.0f;
            char text[32] = "-";
            if (remote.raw(i, raw)) {
                std::snprintf(text, sizeof(text), "%.2f", static_cast<double>(raw));
            }
            ImGui::ProgressBar(remote.values()[static_cast<size_t>(i)], ImVec2(ui::px(110.0f), 0.0f), text);
        }
        ImGui::PopID();
    }
    if (changed) {
        remoteInputsDirty_ = true;
    }
    if (remoteInputsDirty_ && !ImGui::IsAnyItemActive()) {
        remoteInputsDirty_ = false;
        persist();
    }
}

}
