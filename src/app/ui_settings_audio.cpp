#include "app/app.hpp"

#include "app/ui_common.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr float kQuietLevel = 0.012f;
constexpr float kLoudLevel = 0.95f;

}

void App::drawAudioMeterRow() {
    const AudioFeatures& features = audio_.features();
    const ImVec4 goodColor(0.45f, 0.85f, 0.45f, 1.0f);
    const float level = features.active ? std::clamp(features.level, 0.0f, 1.0f) : 0.0f;
    const bool silent = features.active && (audio_.noSignal() || level < kQuietLevel);
    const char* state = !features.active ? tr("Off") : (silent ? tr("No signal") : tr("Sound arrives"));
    ui::fieldLabel(tr("Level"));
    const float stateWidth = ImGui::CalcTextSize(state).x + ImGui::GetStyle().ItemSpacing.x;
    const float width = std::max(ui::px(60.0f), std::min(ui::rowFieldWidth(), ImGui::GetContentRegionAvail().x - stateWidth));
    const float height = ImGui::GetFrameHeight();
    const float bar = std::floor(height * 0.5f);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float top = std::floor(pos.y + (height - bar) * 0.5f);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(ImVec2(pos.x, top), ImVec2(pos.x + width, top + bar), ImGui::GetColorU32(ImGuiCol_FrameBg));
    if (level > 0.0f) {
        draw->AddRectFilled(ImVec2(pos.x, top), ImVec2(pos.x + width * level, top + bar), ImGui::GetColorU32(level > kLoudLevel ? ui::kWarn : goodColor));
    }
    ImGui::Dummy(ImVec2(width, height));
    ImGui::SetItemTooltip("%s", tr("The level after Gain. It should move with the music and only touch the right end on loud hits."));
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(!features.active ? ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled) : (silent ? ui::kWarn : goodColor), "%s", state);
}

void App::drawAudioPage() {
    if (ui::section(tr("Audio source"))) {
        drawAudioSource();
        drawAudioMeterRow();
    }
    if (ui::section(tr("Analysis"))) {
        drawAudioAutoGain();
        ui::sliderFloat(trId("Gain", "audioGain"), &settings_.audioGain, 0.1f, 8.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
        ImGui::SetItemTooltip("%s", tr("Makes the sound louder or quieter for the analysis only."));
        ui::sliderFloat(trId("Smoothing", "audioSmoothing"), &settings_.audioSmoothing, 0.0f, 1.0f, "%.2f");
        ui::sliderFloat(trId("Beat sensitivity", "audioSensitivity"), &settings_.audioBeatSensitivity, 0.0f, 1.0f, "%.2f");
        const char* names[3] = {"log", "linear", "mel"};
        const char* labels[3] = {tr("Logarithmic"), tr("Linear"), tr("Mel")};
        int scale = settings_.audioSpectrum == "linear" ? 1 : (settings_.audioSpectrum == "mel" ? 2 : 0);
        if (ui::combo(trId("Spectrum scale", "audioSpectrum"), &scale, labels, 3)) {
            settings_.audioSpectrum = names[scale];
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Logarithmic gives bass and mids most room, Linear spreads evenly in hertz, Mel follows the ear."));
        if (ImGui::Checkbox(trId("Sync BPM to audio", "audioSyncBpm"), &settings_.audioSyncBpm)) {
            saveSettings(settings_);
        }
    }
    drawAudioTracking();
    drawAudioInputs();
}

}
