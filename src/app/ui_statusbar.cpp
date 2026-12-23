#include "app/app.hpp"
#include "nyrexvj_build_info.h"

#include "app/ui_common.hpp"
#include "platform/platform.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <thread>

namespace nvj {

void App::drawStatusBar() {
    if (!settings_.showStatusBar) {
        return;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float height = ImGui::GetFrameHeight() + ui::px(6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ui::px(12.0f), ui::px(3.0f)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.045f, 0.045f, 0.052f, 1.0f));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav;
    if (ImGui::BeginViewportSideBar("##statusbar", const_cast<ImGuiViewport*>(viewport), ImGuiDir_Down, height, flags)) {
        ImGui::AlignTextToFramePadding();
        const float fps = ImGui::GetIO().Framerate;
        ImGui::TextColored(fps >= static_cast<float>(settings_.perfBudgetFps) * 0.92f ? ImVec4(0.45f, 0.85f, 0.45f, 1.0f) : ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%.0f FPS", fps);
        ImGui::SameLine();
        drawCoverSigns(false);
        if (settings_.diagWarnings && !diagMonitor_->tracker().active().empty()) {
            drawDiagnosticsBadge();
            ImGui::SameLine();
        }
        if (settings_.showTimings && perfCpuSummary_.count > 0) {
            if (engine_.gpuTimingAvailable() && perfGpuSummary_.count > 0) {
                ImGui::TextDisabled("CPU %.1f  GPU %.1f ms", perfCpuSummary_.avg, perfGpuSummary_.avg);
            } else {
                ImGui::TextDisabled("CPU %.1f ms", perfCpuSummary_.avg);
            }
            ImGui::SameLine();
        }
        if (settings_.showHardware) {
            const double wall = ImGui::GetTime();
            if (hardwareWall_ < 0.0 || wall - hardwareWall_ >= 0.5) {
                const double cpu = platform::processCpuSeconds();
                if (hardwareWall_ >= 0.0 && wall > hardwareWall_) {
                    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
                    hardwareCpu_ = static_cast<float>(std::clamp((cpu - hardwareCpuSeconds_) / (wall - hardwareWall_) / static_cast<double>(cores) * 100.0, 0.0, 100.0));
                }
                hardwareCpuSeconds_ = cpu;
                hardwareWall_ = wall;
                hardwareRam_ = static_cast<double>(platform::processMemoryBytes()) / (1024.0 * 1024.0);
            }
            ImGui::TextDisabled("%s %.0f%%  %s %.0f MB", tr("CPU"), static_cast<double>(hardwareCpu_), tr("RAM"), hardwareRam_);
            ImGui::SameLine();
        }
        ImGui::TextDisabled("%d x %d", engine_.width(), engine_.height());
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();
        ImGui::Text("%.1f BPM", engine_.comp.bpm);
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();
        ImGui::Text("%s %d", tr("Deck"), engine_.comp.activeDeck + 1);
        const std::string& deckName = engine_.comp.deckNames[static_cast<size_t>(engine_.comp.activeDeck)];
        if (!deckName.empty()) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", deckName.c_str());
        }
        if (engine_.transitioning()) {
            ImGui::SameLine();
            ImGui::TextColored(ui::kAccent, "%s %d  %d%%", tr("Transition"), engine_.transitionSource() + 1, static_cast<int>(engine_.transitionProgress() * 100.0f));
        }
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();
        const int mainRoute = audioHub_.mainRoute();
        if (!audioHub_.mainFeatures().active) {
            ImGui::TextDisabled("%s: %s", tr("Audio"), tr("Off"));
        } else if (mainRoute < kAudioRouteMix && audioHub_.input(mainRoute).noSignal()) {
            ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.2f, 1.0f), "%s: %s", tr("Audio"), tr("No signal"));
        } else {
            const float level = std::clamp(engine_.audio().level, 0.0f, 1.0f);
            ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "%s", tr("Audio"));
            ImGui::SameLine();
            const float meterWidth = ui::px(70.0f);
            const float meterHeight = ui::px(8.0f);
            const ImVec2 meterAt = ImGui::GetCursorScreenPos();
            const float lineHeight = ImGui::GetFrameHeight();
            ImGui::Dummy(ImVec2(meterWidth, lineHeight));
            const float meterTop = std::floor(meterAt.y + (lineHeight - meterHeight) * 0.5f);
            ImDrawList* meterList = ImGui::GetWindowDrawList();
            const float meterRounding = ImGui::GetStyle().FrameRounding;
            meterList->AddRectFilled(ImVec2(meterAt.x, meterTop), ImVec2(meterAt.x + meterWidth, meterTop + meterHeight), ImGui::GetColorU32(ImGuiCol_FrameBg), meterRounding);
            if (level > 0.0f) {
                meterList->AddRectFilled(ImVec2(meterAt.x, meterTop), ImVec2(meterAt.x + meterWidth * level, meterTop + meterHeight), ImGui::GetColorU32(ui::kAccent), meterRounding);
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%s", audioSourceLabel().c_str());
        }
        drawRecordingStatusBar();
        drawStreamOutStatusBar();
        if (spout_.active()) {
            ImGui::SameLine();
            ImGui::TextDisabled("|");
            ImGui::SameLine();
            ImGui::TextColored(ui::kAccent, "Spout");
        }
        if (outputs_.anyOpen()) {
            ImGui::SameLine();
            ImGui::TextDisabled("|");
            ImGui::SameLine();
            if (outputs_.openCount() > 1) {
                ImGui::TextDisabled("%s: %d", tr("Outputs open"), outputs_.openCount());
            } else {
                ImGui::TextDisabled("%s", outputs_.anyFullscreen() ? tr("Output fullscreen") : tr("Output open"));
            }
        }
        if (outputs_.anyDisplayLost()) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("Output display missing"));
        }

        const UpdateStatus update = updater_.status();
        std::string right = std::string("NyrexVJ ") + NYREXVJ_VERSION;
        if (NYREXVJ_BUILD_NUMBER > 0) {
            right += "  build " + std::to_string(NYREXVJ_BUILD_NUMBER);
        }
        const bool pending = update.state == UpdateState::Available || update.state == UpdateState::ReadyToRestart;
        const char* pendingLabel = update.state == UpdateState::ReadyToRestart ? tr("Update ready") : tr("Update available");
        float width = ImGui::CalcTextSize(right.c_str()).x;
        if (pending) {
            width += ImGui::CalcTextSize(pendingLabel).x + ImGui::GetStyle().ItemSpacing.x + ui::px(12.0f);
        }
        ImGui::SameLine(std::max(ImGui::GetCursorPosX() + ui::px(16.0f), ImGui::GetWindowWidth() - width - ui::px(16.0f)));
        if (pending) {
            ImGui::TextColored(ui::kAccent, "%s", pendingLabel);
            ImGui::SameLine(0.0f, ui::px(12.0f));
        }
        ImGui::TextDisabled("%s", right.c_str());
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

}
