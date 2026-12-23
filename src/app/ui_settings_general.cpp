#include "app/app.hpp"
#include "nyrexvj_build_info.h"

#include "app/settings_reset.hpp"
#include "app/theme.hpp"
#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/log.hpp"
#include "platform/platform.hpp"
#include "media/depth_model.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <system_error>

namespace nvj {

void App::drawLanguageSection() {
    if (ui::beginCombo(trId("Language", "optLanguage"), languageLabel(currentLanguage()), ImGuiComboFlags_HeightLargest)) {
        drawLanguageChoices();
        ImGui::EndCombo();
    }
    const ImVec4 warnColor(1.0f, 0.72f, 0.30f, 1.0f);
    const FontScript script = languageScript(currentLanguage());
    ImGui::PushStyleColor(ImGuiCol_Text, warnColor);
    if (languageNeedsCjkFont(currentLanguage()) && scriptTried_[static_cast<int>(script)] && !scriptAvailable(script)) {
        ImGui::TextWrapped("%s", "No system font for this language was found. Install one, for example Noto Sans CJK, to see the text of this language.");
    } else if (script == FontScript::Extended && !scriptAvailable(script)) {
        ImGui::TextWrapped("%s", "No system font with the letters of this language was found. Install one, for example DejaVu Sans or Noto Sans, to see the text of this language.");
    }
    if (isMachineTranslated(currentLanguage())) {
        ImGui::TextWrapped("%s", tr("This language was translated with AI and may not be completely correct. Corrections are welcome on GitHub."));
        if (isPartialLanguage(currentLanguage())) {
            ImGui::TextWrapped("%s", tr("Only part of the program is translated into this language so far. Everything else is shown in English."));
        }
    }
    ImGui::PopStyleColor();
    if (ImGui::Button(tr("Open languages folder"))) {
        std::error_code languageError;
        std::filesystem::create_directories(userLanguageDirectory(), languageError);
        platform::openFolder(userLanguageDirectory());
    }
    ImGui::SetItemTooltip("%s", tr("Your own languages: put .json files into this folder and press Reload languages. docs/LANGUAGES.md explains the format."));
    ui::sameLineIfRoom(ui::buttonWidth(tr("Export translation template")));
    if (ImGui::Button(tr("Export translation template"))) {
        std::string written;
        if (writeLanguageTemplate(userLanguageDirectory(), written)) {
            toast(std::string(tr("Created: ")) + written);
        } else {
            warn(tr("The template could not be written"));
        }
    }
    ImGui::SetItemTooltip("%s", tr("Writes template.json into the languages folder. Copy it, set a code and a name, then translate the texts."));
    ui::sameLineIfRoom(ui::buttonWidth(tr("Reload languages")));
    if (ImGui::Button(tr("Reload languages"))) {
        const UserLanguageReport report = loadUserLanguages(userLanguageDirectory());
        forgetTargetNames();
        std::string message = std::string(tr("Languages loaded: ")) + std::to_string(report.loaded);
        if (report.skipped > 0) {
            message += "  " + std::string(tr("Skipped: ")) + report.firstProblem;
        } else if (report.skippedTexts > 0) {
            message += "  " + std::to_string(report.skippedTexts) + " " + tr("texts skipped (characters the font cannot show)");
        }
        toast(message);
    }
}

void App::drawGeneralPage() {
    auto persist = [this]() { saveSettings(settings_); };
    if (ui::section(tr("Language"))) {
        drawLanguageSection();
    }
    if (ui::section(tr("Startup"))) {
        if (ImGui::Checkbox(trId("Restore last session on start", "optRestore"), &settings_.restoreSession)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Opens the decks and layers exactly as you left them."));
        if (ImGui::Checkbox(trId("Open the output window on start", "optOpenOutput"), &settings_.openOutputOnStart)) {
            persist();
        }
        if (ImGui::Checkbox(trId("Start again by itself after a crash", "optAutoRestart"), &settings_.autoRestart)) {
            persist();
            armCrashRestart();
        }
        ImGui::SetItemTooltip("%s", tr("After a crash NyrexVJ starts again after the waiting time and loads the last autosave without asking. After 5 crashes in a row it stops trying."));
        if (settings_.autoRestart) {
            ui::sliderInt(trId("Waiting time", "optAutoRestartDelay"), &settings_.autoRestartDelay, 0, 60, tr("%d s"));
            if (ui::editCommitted()) {
                persist();
                armCrashRestart();
            }
        }
        if (ImGui::Checkbox(trId("Ask before quitting", "optConfirmQuit"), &settings_.confirmQuit)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Off: the program closes at once, for fixed installations."));
    }
    if (ui::section(tr("Defaults"))) {
        ui::helpText(tr("These values are used for every clip you put into an empty cell and for new layers. Cells that are already filled keep their settings."));
        const char* loops[kLoopModeCount] = {tr("Loop"), tr("Ping-pong"), tr("Once, hold last frame"), tr("Once, then disappear"), tr("Random jumps")};
        int loop = static_cast<int>(loopModeFromName(settings_.defaultLoop));
        if (ui::combo(tr("Loop mode for new clips"), &loop, loops, kLoopModeCount)) {
            settings_.defaultLoop = loopModeName(static_cast<LoopMode>(loop));
            applyCellDefaults();
            persist();
        }
        const char* starts[kStartModeCount] = {tr("Restart"), tr("Continue"), tr("Pick up"), tr("Relative pick up")};
        int start = static_cast<int>(startModeFromName(settings_.defaultStart));
        if (ui::combo(tr("Start mode for new clips"), &start, starts, kStartModeCount)) {
            settings_.defaultStart = startModeName(static_cast<StartMode>(start));
            applyCellDefaults();
            persist();
        }
        const char* triggers[kTriggerModeCount] = {tr("Normal"), tr("Toggle"), tr("Piano")};
        int trigger = static_cast<int>(triggerModeFromName(settings_.defaultTrigger));
        if (ui::combo(tr("Trigger style for new clips"), &trigger, triggers, kTriggerModeCount)) {
            settings_.defaultTrigger = triggerModeName(static_cast<TriggerMode>(trigger));
            applyCellDefaults();
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Normal plays on a click. Toggle stops on the second click. Piano plays only while the key or the mouse is held."));
        const char* targets[kClipTargetCount] = {tr("Its own layer"), tr("The selected layer"), tr("The first free layer")};
        int target = static_cast<int>(clipTargetFromName(settings_.defaultTarget));
        if (ui::combo(tr("New clips play on"), &target, targets, kClipTargetCount)) {
            settings_.defaultTarget = clipTargetName(static_cast<ClipTarget>(target));
            applyCellDefaults();
            persist();
        }
        if (ui::sliderInt(tr("Clip start delay"), &settings_.clipStartDelayMs, 0, 500, "%d ms")) {
            settings_.clipStartDelayMs = std::clamp(settings_.clipStartDelayMs, 0, 1000);
        }
        if (ui::editCommitted()) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Every clip starts this far into its own timeline. Makes up for a slow MIDI controller or long cables, so picture and beat stay together."));
        const int blend = blendFromName(settings_.defaultLayerBlend);
        if (ui::beginCombo(tr("Blend mode for new layers"), tr(blendName(blend)))) {
            for (int b = 0; b < BlendModeCount; ++b) {
                if (ImGui::Selectable(tr(blendName(b)), b == blend)) {
                    settings_.defaultLayerBlend = blendName(b);
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        if (ui::sliderFloat(tr("Tempo nudge"), &settings_.nudgePercent, 1.0f, 25.0f, "%.0f %%")) {
            settings_.nudgePercent = std::clamp(settings_.nudgePercent, 1.0f, 25.0f);
        }
        if (ui::editCommitted()) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("How much faster or slower the beat clock runs while you hold the nudge buttons."));
    }
}

void App::drawThemePicker() {
    ui::rowLabel(tr("Theme"));
    const int current = themeIndex(settings_.theme);
    const ImVec2 size(ui::px(30.0f), ImGui::GetFrameHeight());
    const float gap = ui::px(4.0f);
    const float left = ImGui::GetCursorPosX();
    const float right = left + ImGui::GetContentRegionAvail().x;
    ImGui::BeginGroup();
    for (int i = 0; i < themeCount(); ++i) {
        if (i > 0) {
            ImGui::SameLine(0.0f, gap);
            if (ImGui::GetCursorPosX() + size.x > right) {
                ImGui::NewLine();
            }
        }
        const ThemeInfo& theme = themeInfo(i);
        ImGui::PushID(i);
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton("theme", size);
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 max(pos.x + size.x, pos.y + size.y);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(ImVec2(pos.x + 2.0f, pos.y + 2.0f), ImVec2(max.x - 2.0f, max.y - 2.0f), ImGui::GetColorU32(ImVec4(theme.r, theme.g, theme.b, 1.0f)));
        if (i == current || hovered) {
            draw->AddRect(pos, max, ImGui::GetColorU32(i == current ? ImGuiCol_Text : ImGuiCol_TextDisabled), 0.0f, 0, std::max(1.0f, ui::px(1.0f)));
        }
        ImGui::SetItemTooltip("%s", tr(theme.name));
        if (clicked) {
            settings_.theme = theme.id;
            saveSettings(settings_);
        }
        ImGui::PopID();
    }
    ImGui::EndGroup();
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr(themeInfo(current).name));
}

void App::drawAppearancePage() {
    if (ui::section(tr("Interface"))) {
        drawThemePicker();
        drawInterfaceOptions();
        if (ImGui::Checkbox(trId("Show status bar", "optStatusBar"), &settings_.showStatusBar)) {
            saveSettings(settings_);
        }
    }
    if (ui::section(tr("Layout"))) {
        if (ImGui::Button(trId("Reset window layout", "optLayoutReset"))) {
            resetWindowLayout();
        }
        ImGui::SetItemTooltip("%s", tr("Puts all panels back to their default places."));
    }
    if (ui::section(tr("Workspaces"))) {
        drawWorkspacePanel();
    }
}

void App::drawAboutPage() {
    ImGui::Text("NyrexVJ %s", NYREXVJ_VERSION);
    if (NYREXVJ_BUILD_NUMBER > 0) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s %d", tr("build"), NYREXVJ_BUILD_NUMBER);
    }
    ImGui::TextDisabled("%s", tr("Made by MarlonXDev"));
    ImGui::Spacing();
    if (ImGui::Button(trId("What's new", "linkNews"))) {
        openWelcome(false);
    }
    ui::sameLineIfRoom(ui::buttonWidth(trId("User manual", "linkManual")));
    if (ImGui::Button(trId("User manual", "linkManual"))) {
        openManual(std::string());
    }
    ui::sameLineIfRoom(ui::buttonWidth("GitHub"));
    if (ImGui::Button("GitHub")) {
        platform::openUrl(ui::kRepoUrl);
    }
    ui::sameLineIfRoom(ui::buttonWidth(trId("Releases", "linkReleases")));
    if (ImGui::Button(trId("Releases", "linkReleases"))) {
        platform::openUrl(ui::kReleasesUrl);
    }
    ui::sameLineIfRoom(ui::buttonWidth(trId("Data folder", "linkData")));
    if (ImGui::Button(trId("Data folder", "linkData"))) {
        platform::openFolder(userDataDir());
    }
    ImGui::Spacing();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", userDataDir().c_str());
    ImGui::PopTextWrapPos();
}

void App::resetSettingsPage(int page) {
    if (page == SettingsShortcuts) {
        shortcuts_.resetAll();
        shortcutCapture_ = -1;
        shortcutMessage_.clear();
        saveShortcuts();
        return;
    }
    const UpdateChannel channelBefore = settings_.channel;
    resetSettingsValues(settings_, page);
    switch (page) {
    case SettingsGeneral:
        applyCellDefaults();
        armCrashRestart();
        break;
    case SettingsAppearance:
        settings_.uiScale = recommendedInterfaceScale();
        uiScaleEdit_ = settings_.uiScale;
        break;
    case SettingsRecording:
        recordSizeChoice_ = -1;
        break;
    case SettingsVideo:
        applyConvertSettings();
        depth::Estimator::instance().setEnabled(settings_.depthMode == "model", settings_.depthRate);
        break;
    case SettingsPerformance:
        engine_.setParticleLimit(settings_.particleLimit);
        engine_.setGpuParticles(settings_.gpuParticles, settings_.gpuParticleBudgetMb);
        break;
    case SettingsControl:
        streamDeckKeySig_.fill(0);
        break;
    case SettingsUpdates:
        if (settings_.channel != channelBefore) {
            updater_.setChannel(settings_.channel);
        }
        break;
    default:
        break;
    }
    saveSettings(settings_);
}

}
