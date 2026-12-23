#include "app/app.hpp"

#include "app/ui_common.hpp"

#include <imgui.h>

#include <cstdio>
#include <string>

namespace nvj {

namespace {

const ImVec4 kRecordingRed(1.0f, 0.3f, 0.25f, 1.0f);
const ImVec4 kRecordingWarn(1.0f, 0.65f, 0.2f, 1.0f);

std::string elapsedText(double seconds) {
    const long long whole = static_cast<long long>(seconds);
    char text[32];
    std::snprintf(text, sizeof(text), "%02lld:%02lld:%02lld", whole / 3600, whole / 60 % 60, whole % 60);
    return text;
}

}

void App::drawRecordingTransport() {
    if (!recordCapsKnown_ || !recordCaps_.ffmpegLoaded) {
        return;
    }
    const std::string shortcut = shortcuts::format(shortcuts_.get(shortcuts::Action::Record));
    const ImVec2 size(ui::px(190.0f), ImGui::GetFrameHeight() * 1.4f);
    const RecordStatus status = recorder_.status();
    if (!recorder_.active()) {
        if (recordArmed_) {
            if (ImGui::Button(settings_.recordStartAt == 3 ? trId("Waiting for a clip, cancel", "recDisarmClip") : trId("Waiting for the beat, cancel", "recDisarm"), ImVec2(0.0f, size.y))) {
                recordArmed_ = false;
            }
        } else if (ui::accentButton(trId("Start recording", "recStart"), true, size)) {
            requestRecording();
        }
        if (!shortcut.empty()) {
            ImGui::SetItemTooltip("%s", shortcut.c_str());
        }
        ImGui::Spacing();
        return;
    }
    if (status.state == RecordState::Starting) {
        ImGui::TextColored(kRecordingWarn, "%s...", tr("Starting"));
        ui::sameLineIfRoom(ui::buttonWidth(trId("Cancel", "recCancelStart")));
        if (ImGui::Button(trId("Cancel", "recCancelStart"))) {
            cancelRecording();
        }
        ImGui::Spacing();
        return;
    }
    if (status.state == RecordState::Recording) {
        if (ui::accentButton(trId("Stop recording", "recStop"), true, size)) {
            stopRecording();
        }
        if (!shortcut.empty()) {
            ImGui::SetItemTooltip("%s", shortcut.c_str());
        }
        ui::sameLineIfRoom(ui::buttonWidth(trId("Cancel and delete", "recCancel")));
        if (ImGui::Button(trId("Cancel and delete", "recCancel"), ImVec2(0.0f, size.y))) {
            requestCancelRecording();
        }
        ImGui::SetItemTooltip("%s", tr("Stops the recording and deletes the file."));
        ImGui::SameLine();
        const float drop = (size.y - ImGui::GetTextLineHeight()) * 0.5f - ImGui::GetStyle().FramePadding.y;
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + drop);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(kRecordingRed, "REC  %s", elapsedText(status.seconds).c_str());
    } else {
        ImGui::TextColored(kRecordingWarn, "%s", tr("Saving the recording..."));
    }
    ImGui::Spacing();
}

}
