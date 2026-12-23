#include "app/app.hpp"
#include "nyrexvj_build_info.h"

#include "app/ui_changelog.hpp"
#include "app/ui_common.hpp"
#include "platform/platform.hpp"
#include "update/update_logic.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace nvj {

namespace {

std::string releaseLabel(const ReleaseInfo& release) {
    std::string label;
    if (release.version.valid) {
        label = "v" + versionToString(release.version);
    } else if (!release.name.empty()) {
        label = release.name;
    } else {
        label = release.tag;
    }
    if (release.buildNumber > 0) {
        label += "  build " + std::to_string(release.buildNumber);
    }
    return label;
}

}

void App::drawRestartButton(const char* id, bool accent) {
    const bool live = liveWorkRunning();
    const char* label = live ? trId("Install when closing", id) : trId("Restart now", id);
    if (accent ? ui::accentButton(label, true) : ImGui::Button(label)) {
        requestUpdateRestart();
    }
    if (live) {
        ImGui::SetItemTooltip("%s: %s", tr("No restart now, because this is running"), liveWorkText().c_str());
    }
}

void App::drawUpdateSection() {
    auto persist = [this]() { saveSettings(settings_); };
    if (ui::section(tr("Status"))) {
        UpdateStatus update = updater_.status();
        ImGui::BeginDisabled(updater_.busy());
        if (ImGui::Button(trId("Check now", "updCheck"))) {
            updater_.checkAsync();
            updateCardCollapsed_ = false;
        }
        ImGui::EndDisabled();
        if (update.state == UpdateState::Available) {
            ui::sameLineIfRoom(ui::buttonWidth(trId("Download and install", "updInstall")));
            if (ImGui::Button(trId("Download and install", "updInstall"))) {
                updater_.installAsync();
            }
        }
        if (update.state == UpdateState::ReadyToRestart) {
            ImGui::SameLine();
            drawRestartButton("updRestart", false);
        }
        if (update.state == UpdateState::Downloading) {
            ImGui::ProgressBar(update.progress, ImVec2(-FLT_MIN, 0.0f));
        }
        if (!update.message.empty()) {
            ImGui::TextWrapped("%s", trMessage(update.message).c_str());
        }
        if (update.state == UpdateState::Failed) {
            if (ImGui::Button(trId("Open download page", "updDownloadPage"))) {
                const std::string base = ui::kReleasesUrl;
                platform::openUrl(settings_.channel == UpdateChannel::Nightly ? base + "/tag/nightly" : base + "/latest");
            }
        }
        if (update.state == UpdateState::Available && !update.release.notes.empty()) {
            ImGui::BeginChild("notes", ImVec2(0.0f, ui::px(170.0f)), ImGuiChildFlags_Borders);
            const std::vector<ChangelogItem> noteItems = parseChangelogItems(update.release.notes);
            if (noteItems.empty()) {
                ImGui::TextWrapped("%s", update.release.notes.c_str());
            } else {
                drawChangelogLegend(false);
                ImGui::Spacing();
                drawChangelogItems(noteItems, false);
            }
            ImGui::EndChild();
        }
    }
    if (ui::section(tr("Channel"))) {
        int channel = settings_.channel == UpdateChannel::Nightly ? 0 : 1;
        const char* channelNames[2] = {tr("Latest build (every commit)"), tr("Stable releases")};
        if (ui::beginCombo(trId("Channel", "optChannel"), channelNames[channel])) {
            for (int i = 0; i < 2; ++i) {
                if (ImGui::Selectable(channelNames[i], channel == i)) {
                    settings_.channel = i == 0 ? UpdateChannel::Nightly : UpdateChannel::Stable;
                    updater_.setChannel(settings_.channel);
                    persist();
                }
            }
            ImGui::EndCombo();
        }
    }
    if (ui::section(tr("Automatic updates"))) {
        if (ImGui::Checkbox(trId("Check for updates on start", "optCheck"), &settings_.checkUpdates)) {
            persist();
        }
        ImGui::BeginDisabled(!settings_.checkUpdates);
        if (ImGui::Checkbox(trId("Download updates automatically", "optAutoInstall"), &settings_.autoInstall)) {
            persist();
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("The new version is prepared in the background. You decide when to restart."));
    }
    drawVersionSection();
}

void App::drawVersionSection() {
    if (!ui::section(tr("Versions"), false)) {
        return;
    }
    ui::helpText(tr("Go back to an older version, for example when a new one has a bug, and forward again later."));
    const VersionList list = updater_.versions();
    const UpdateStatus update = updater_.status();
    const CurrentBuild current = currentBuild();

    ImGui::BeginDisabled(updater_.busy());
    if (ImGui::Button(trId("Load version list", "verLoad"))) {
        updater_.listVersionsAsync();
    }
    ImGui::EndDisabled();
    if (list.state == VersionListState::Loading) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", tr("Loading the versions"));
    }
    if (!list.message.empty() && list.state != VersionListState::Loading) {
        ImGui::TextWrapped("%s", trMessage(list.message).c_str());
    }

    if (list.state == VersionListState::Ready && !list.releases.empty()) {
        auto isNightly = [](const ReleaseInfo& release) { return release.tag == "nightly"; };
        auto isCurrent = [&](const ReleaseInfo& release) {
            if (isNightly(release)) {
                return release.buildNumber > 0 && release.buildNumber == current.buildNumber;
            }
            return release.version.valid && current.version.valid && !current.version.dev && compareVersions(release.version, current.version) == 0;
        };
        auto isOlder = [&](const ReleaseInfo& release) {
            return !isNightly(release) && release.version.valid && current.version.valid && compareVersions(release.version, current.version) < 0;
        };
        auto labelOf = [&](const ReleaseInfo& release) {
            std::string label = isNightly(release) ? std::string(tr("Newest build")) + ": " + release.name : versionToString(release.version);
            if (isCurrent(release)) {
                label += std::string("  (") + tr("current") + ")";
            }
            return label;
        };

        const ReleaseInfo* picked = nullptr;
        for (const ReleaseInfo& release : list.releases) {
            if (release.tag == versionPickTag_) {
                picked = &release;
                break;
            }
        }
        if (picked == nullptr) {
            for (const ReleaseInfo& release : list.releases) {
                if (isOlder(release)) {
                    picked = &release;
                    break;
                }
            }
            if (picked == nullptr) {
                picked = &list.releases.front();
            }
            versionPickTag_ = picked->tag;
        }

        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.1f);
        const float rowHeight = std::ceil(ImGui::GetFontSize() * 1.5f);
        const int shownRows = std::clamp(static_cast<int>(list.releases.size()), 3, 6);
        const float listHeight = (rowHeight + ImGui::GetStyle().ItemSpacing.y) * static_cast<float>(shownRows) - ImGui::GetStyle().ItemSpacing.y + ImGui::GetStyle().WindowPadding.y * 2.0f;
        ImGui::BeginChild("versionList", ImVec2(0.0f, listHeight), ImGuiChildFlags_Borders);
        ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
        for (const ReleaseInfo& release : list.releases) {
            ImGui::PushID(release.tag.c_str());
            const bool current = isCurrent(release);
            if (current) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetColorU32(ui::kAccentHover));
            }
            if (ImGui::Selectable(labelOf(release).c_str(), release.tag == versionPickTag_, 0, ImVec2(0.0f, rowHeight))) {
                versionPickTag_ = release.tag;
            }
            if (current) {
                ImGui::PopStyleColor();
            }
            if (release.tag == versionPickTag_ && ImGui::IsWindowAppearing()) {
                ImGui::SetScrollHereY(0.5f);
            }
            ImGui::PopID();
        }
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::PopFont();

        if (!isNightly(*picked) && !picked->notes.empty()) {
            ImGui::BeginChild("versionNotes", ImVec2(0.0f, ui::px(230.0f)), ImGuiChildFlags_Borders);
            const std::vector<ChangelogItem> noteItems = parseChangelogItems(picked->notes);
            if (noteItems.empty()) {
                ImGui::TextWrapped("%s", picked->notes.c_str());
            } else {
                drawChangelogItems(noteItems, false);
            }
            ImGui::EndChild();
        }

        const bool older = isOlder(*picked);
        char buffer[192];
        if (isNightly(*picked)) {
            std::snprintf(buffer, sizeof(buffer), "%s", tr("Install the newest build"));
        } else {
            std::snprintf(buffer, sizeof(buffer), older ? tr("Go back to version %s") : tr("Switch to version %s"), versionToString(picked->version).c_str());
        }
        const std::string buttonLabel = std::string(buffer) + "###verSwitch";
        ImGui::BeginDisabled(updater_.busy() || isCurrent(*picked));
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.1f);
        const bool switchPressed = ImGui::Button(buttonLabel.c_str(), ImVec2(std::max(ui::px(260.0f), ImGui::CalcTextSize(buffer).x + ImGui::GetStyle().FramePadding.x * 4.0f), std::ceil(ImGui::GetFontSize() * 2.0f)));
        ImGui::PopFont();
        if (switchPressed) {
            std::string backupName;
            const std::string backupLabel = isNightly(*picked) ? std::string("newest") : versionToString(current.version);
            if (!backupSettingsForVersion(backupLabel, backupName)) {
                versionNote_ = tr("The settings could not be saved, so the version was not switched.");
                versionSwitchPending_ = false;
            } else {
                versionNote_.clear();
                versionBackupName_ = backupName;
                versionChecksOff_ = older;
                if (older) {
                    settings_.checkUpdates = false;
                    settings_.autoInstall = false;
                    saveSettings(settings_);
                }
                versionSwitchPending_ = true;
                updater_.installVersionAsync(picked->tag);
            }
        }
        ImGui::EndDisabled();
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        if (older) {
            ImGui::TextWrapped("%s", tr("An older version may not know settings, scenes or files that a newer version saved. Your settings are copied to a backup file first, and automatic update checks are switched off so that the older version stays."));
        } else {
            ImGui::TextWrapped("%s", tr("Your settings are copied to a backup file first."));
        }
        ImGui::PopStyleColor();
    }

    if (!versionNote_.empty()) {
        ImGui::TextWrapped("%s", versionNote_.c_str());
    }
    if (versionSwitchPending_ && update.state == UpdateState::Downloading) {
        ImGui::ProgressBar(update.progress, ImVec2(-FLT_MIN, 0.0f));
    }
    if (versionSwitchPending_ && update.state == UpdateState::ReadyToRestart) {
        if (!versionBackupName_.empty()) {
            char note[256];
            std::snprintf(note, sizeof(note), tr("Your settings were saved as %s in the data folder."), versionBackupName_.c_str());
            ImGui::TextWrapped("%s", note);
        }
        if (versionChecksOff_) {
            ImGui::TextWrapped("%s", tr("Automatic update checks are switched off. Turn them on again under Updates when you want the newest version."));
        }
        drawRestartButton("verRestart", false);
    }
    if (versionSwitchPending_ && update.state == UpdateState::Failed) {
        ImGui::TextWrapped("%s", trMessage(update.message).c_str());
    }
}

void App::drawUpdateCard() {
    const UpdateStatus update = updater_.status();
    const bool visible = update.state == UpdateState::Available || update.state == UpdateState::Downloading || update.state == UpdateState::ReadyToRestart;
    if (!visible) {
        updateCardCollapsed_ = false;
        return;
    }

    if (update.state == UpdateState::Available && settings_.autoInstall && !updater_.busy()) {
        const std::string key = update.release.tag + "#" + std::to_string(update.release.buildNumber);
        if (key != autoInstallKey_) {
            autoInstallKey_ = key;
            updater_.installAsync();
        }
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - ui::px(14.0f), viewport->WorkPos.y + ui::px(14.0f)), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.97f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ui::px(14.0f), ui::px(10.0f)));
    ImGui::PushStyleColor(ImGuiCol_Border, ui::kAccent);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove;
    if (ImGui::Begin("##updatecard", nullptr, flags)) {
        const bool ready = update.state == UpdateState::ReadyToRestart;
        const bool downloading = update.state == UpdateState::Downloading;
        const bool live = liveWorkRunning();
        const std::string version = releaseLabel(update.release);
        const float pulse = 0.65f + 0.35f * std::sin(static_cast<float>(ImGui::GetTime()) * 3.2f);
        ImDrawList* draw = ImGui::GetWindowDrawList();

        if (updateCardCollapsed_ && ready) {
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            draw->AddCircleFilled(ImVec2(origin.x + ui::px(6.0f), origin.y + ImGui::GetTextLineHeight() * 0.5f), ui::px(5.0f), ImGui::GetColorU32(ImVec4(ui::kAccent.x, ui::kAccent.y, ui::kAccent.z, pulse)));
            ImGui::Dummy(ImVec2(ui::px(16.0f), ImGui::GetTextLineHeight()));
            ImGui::SameLine();
            ImGui::TextUnformatted(tr("Update ready"));
            ImGui::SameLine();
            drawRestartButton("cardRestartMini", false);
            ui::sameLineIfRoom(ui::buttonWidth(trId("Details", "cardExpand")));
            if (ImGui::SmallButton(trId("Details", "cardExpand"))) {
                updateCardCollapsed_ = false;
            }
        } else {
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            draw->AddCircleFilled(ImVec2(origin.x + ui::px(6.0f), origin.y + ImGui::GetTextLineHeight() * 0.5f), ui::px(5.0f), ImGui::GetColorU32(ImVec4(ui::kAccent.x, ui::kAccent.y, ui::kAccent.z, pulse)));
            ImGui::Dummy(ImVec2(ui::px(16.0f), ImGui::GetTextLineHeight()));
            ImGui::SameLine();
            ImGui::PushFont(nullptr, 17.0f);
            ImGui::TextColored(ui::kAccent, "%s", ready ? tr("Update installed") : downloading ? tr("Downloading update") : tr("Update available"));
            ImGui::PopFont();
            ImGui::TextDisabled("%s", version.c_str());
            if (downloading) {
                ImGui::ProgressBar(update.progress, ImVec2(ui::px(240.0f), ui::px(8.0f)), "");
            } else if (ready) {
                ImGui::TextUnformatted(live ? tr("The new version starts the next time you open NyrexVJ.") : tr("Restart to start the new version."));
                drawRestartButton("cardRestart", true);
                if (!live) {
                    ui::sameLineIfRoom(ui::buttonWidth(trId("Later", "cardLater")));
                    if (ImGui::Button(trId("Later", "cardLater"))) {
                        updateCardCollapsed_ = true;
                    }
                }
            } else {
                ImGui::TextUnformatted(tr("A newer version is ready to download."));
                if (ui::accentButton(trId("Download and install", "cardInstall"), true)) {
                    updater_.installAsync();
                }
                ui::sameLineIfRoom(ui::buttonWidth(trId("Later", "cardLater")));
                if (ImGui::Button(trId("Later", "cardLater"))) {
                    updateCardCollapsed_ = true;
                }
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);

    if (ImGuiWindow* card = ImGui::FindWindowByName("##updatecard")) {
        ImGui::BringWindowToDisplayFront(card);
    }
}

}
