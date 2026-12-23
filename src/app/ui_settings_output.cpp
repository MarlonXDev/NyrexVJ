#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "core/frame_pacer.hpp"

#include <imgui.h>

#include <cstdio>

namespace nvj {

void App::drawFrameRateLimit() {
    char current[32];
    if (settings_.fpsLimit > 0) {
        std::snprintf(current, sizeof(current), "%d FPS", settings_.fpsLimit);
    } else {
        std::snprintf(current, sizeof(current), "%s", tr("Unlimited"));
    }
    if (ui::beginCombo(trId("Frame rate limit", "optFpsLimit"), current)) {
        for (const int fps : kFpsLimits) {
            char label[32];
            if (fps > 0) {
                std::snprintf(label, sizeof(label), "%d FPS", fps);
            } else {
                std::snprintf(label, sizeof(label), "%s", tr("Unlimited"));
            }
            if (ImGui::Selectable(label, settings_.fpsLimit == fps)) {
                settings_.fpsLimit = fps;
                saveSettings(settings_);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Caps how often the program draws a frame, with or without VSync. A lower limit leaves more graphics and processor time for VRChat."));
}

void App::drawPictureSection() {
    drawPictureSizeChoice(trId("Resolution", "resolution"));
    ImGui::SetItemTooltip("%s", tr("The size of the finished picture. It belongs to the show and is saved with it."));
    drawFrameRateLimit();
    if (ImGui::Checkbox(trId("Sync to display refresh (VSync)", "optVsync"), &settings_.vsync)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Turn this off to let the program render as fast as possible."));
}

void App::drawOutputPage() {
    if (ui::section(tr("Picture"))) {
        drawPictureSection();
    }
    drawCoverSettings();
    drawOutputControls();
}

void App::drawStreamPage() {
    drawSpoutControls();
    drawStreamOutControls();
    drawNdiControls();
    drawOmtControls();
    drawVideoIoStatus();
}

}
