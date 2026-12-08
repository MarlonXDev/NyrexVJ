#include "app/app.hpp"

#include "app/link_adapter_blob.hpp"
#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "core/plugin_manifest.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);
constexpr float kLabelColumn = 170.0f;
constexpr const char* kAdapterId = "nyrexvj-link-bridge";

void warnLine(const std::string& text) {
    ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
}

void labelRow(const char* label, const std::string& value, const ImVec4* color = nullptr) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", label);
    ImGui::SameLine(kLabelColumn);
    if (color != nullptr) {
        ImGui::TextColored(*color, "%s", value.c_str());
    } else {
        ImGui::TextUnformatted(value.c_str());
    }
}

const char* stageText(linkbridge::SetupStage stage) {
    switch (stage) {
    case linkbridge::SetupStage::Downloading:
        return tr("Downloading the Link bridge");
    case linkbridge::SetupStage::Verifying:
        return tr("Checking the download");
    case linkbridge::SetupStage::Unpacking:
        return tr("Unpacking the Link bridge");
    default:
        return "";
    }
}

}

std::filesystem::path App::linkBridgeFolder() const {
    return linkbridge::installFolder(userDataDir());
}

bool App::installLinkBridgeAdapter(std::string& error) {
    error.clear();
    const std::filesystem::path target = pluginsFolder(userDataDir()) / kAdapterId;
    const std::string manifest(reinterpret_cast<const char*>(linkbridge::kAdapterManifest));
    const std::string library(reinterpret_cast<const char*>(linkbridge::kAdapterLibrary), linkbridge::kAdapterLibrarySize);
    std::error_code ec;
    std::filesystem::create_directories(target, ec);
    const auto writeIfDifferent = [](const std::filesystem::path& path, const std::string& data) {
        std::ifstream in(path, std::ios::binary);
        if (in) {
            const std::string current((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (current == data) {
                return true;
            }
        }
        in.close();
        const std::filesystem::path part = std::filesystem::path(path).concat(".part");
        {
            std::ofstream out(part, std::ios::binary | std::ios::trunc);
            out.write(data.data(), static_cast<std::streamsize>(data.size()));
            if (!out) {
                return false;
            }
        }
        std::error_code renameEc;
        std::filesystem::rename(part, path, renameEc);
        if (renameEc) {
            std::filesystem::remove(part, renameEc);
            return false;
        }
        return true;
    };
    if (!writeIfDifferent(target / linkbridge::kAdapterLibraryName, library) || !writeIfDifferent(target / "plugin.json", manifest)) {
        error = "The Link adapter cannot be written to the plugins folder. Close NyrexVJ and start it again.";
        return false;
    }
    return true;
}

void App::selectLinkBridgeSource() {
    if (!plugins_) {
        return;
    }
    const PluginInfo* info = plugins_->find(kAdapterId);
    if (info == nullptr && linkBridgeSelectPending_ && linkBridgeRescans_ < 3) {
        ++linkBridgeRescans_;
        plugins_->rescan();
        info = plugins_->find(kAdapterId);
    }
    if (info == nullptr) {
        return;
    }
    if (info->state == PluginState::NotEnabled) {
        plugins_->setEnabled(kAdapterId, true);
        return;
    }
    if (info->state != PluginState::Loaded) {
        return;
    }
    for (const PluginSourceDesc& source : info->sources) {
        if (source.kind == kPluginSourceKindSync) {
            PluginSyncConfig choice = plugins_->config().sync;
            if (choice.source != source.key) {
                choice.source = source.key;
                plugins_->setSyncChoice(choice);
                plugins_->saveConfig();
            }
            linkBridgeSelectPending_ = false;
            return;
        }
    }
}

void App::releaseLinkBridgeSource() {
    if (!plugins_) {
        return;
    }
    PluginSyncConfig choice = plugins_->config().sync;
    const PluginInfo* info = plugins_->find(kAdapterId);
    if (info == nullptr || choice.source.empty()) {
        return;
    }
    for (const PluginSourceDesc& source : info->sources) {
        if (source.key == choice.source) {
            choice.source.clear();
            plugins_->setSyncChoice(choice);
            plugins_->saveConfig();
            return;
        }
    }
}

void App::updateLinkBridge(double now) {
    if (linkBridgeSetup_ && !linkBridgeSetup_->running()) {
        const linkbridge::SetupState state = linkBridgeSetup_->state();
        if (state.stage == linkbridge::SetupStage::Done) {
            settings_.linkBridgeEnabled = true;
            saveSettings(settings_);
            linkBridgeSelectPending_ = true;
            linkBridgeRescans_ = 0;
            linkBridgeFailures_ = 0;
            linkBridgeError_.clear();
            std::string error;
            if (!installLinkBridgeAdapter(error)) {
                linkBridgeError_ = error;
            }
        } else if (state.stage == linkbridge::SetupStage::Failed) {
            linkBridgeError_ = state.message + (state.detail.empty() ? std::string() : ": " + state.detail);
        }
        linkBridgeSetup_.reset();
        linkBridgeCheckedAt_ = 0.0;
    }
    if (now - linkBridgeCheckedAt_ > 2.0 || linkBridgeCheckedAt_ == 0.0) {
        linkBridgeCheckedAt_ = now;
        linkBridgeProgram_ = linkbridge::locate(linkBridgeFolder(), linkBridgeVersion_);
    }
    const bool consent = settings_.linkBridgeConsent == linkbridge::consentKey();
    const bool want = settings_.linkBridgeEnabled && consent && !linkBridgeProgram_.empty() && !linkBridgeSetup_ && plugins_ && plugins_->allowLoading();
    if (!want) {
        if (linkBridgeRunner_.started()) {
            linkBridgeRunner_.stop();
        }
        linkBridgeArguments_.clear();
        return;
    }
    if (linkBridgeSelectPending_ || plugins_->config().sync.source.empty()) {
        selectLinkBridgeSource();
    }
    const PluginSyncConfig choice = plugins_->config().sync;
    const std::vector<std::string> arguments = linkbridge::bridgeArguments(linkbridge::kDefaultPort, choice.sendTempo, choice.transport);
    std::string key;
    for (const std::string& part : arguments) {
        key += part + " ";
    }
    if (linkBridgeRunner_.started() && linkBridgeRunner_.ended()) {
        const std::string line = linkBridgeRunner_.lastLine();
        linkBridgeRunner_.stop();
        ++linkBridgeFailures_;
        linkBridgeError_ = "The Link bridge stopped" + (line.empty() ? std::string(".") : ": " + line);
        linkBridgeRetryAt_ = now + std::min(30.0, 2.0 * linkBridgeFailures_);
        linkBridgeArguments_.clear();
    }
    if (linkBridgeRunner_.started() && key != linkBridgeArguments_) {
        linkBridgeRunner_.stop();
        linkBridgeArguments_.clear();
    }
    if (!linkBridgeRunner_.started() && now >= linkBridgeRetryAt_ && linkBridgeFailures_ < 5) {
        std::string error;
        if (linkBridgeRunner_.start(linkBridgeProgram_, arguments, error)) {
            linkBridgeArguments_ = key;
            linkBridgeStartedAt_ = now;
        } else {
            ++linkBridgeFailures_;
            linkBridgeError_ = "The Link bridge cannot be started: " + error;
            linkBridgeRetryAt_ = now + std::min(30.0, 2.0 * linkBridgeFailures_);
        }
    }
    if (linkBridgeRunner_.started() && now - linkBridgeStartedAt_ > 10.0 && linkBridgeFailures_ > 0) {
        linkBridgeFailures_ = 0;
        linkBridgeError_.clear();
    }
}

void App::shutdownLinkBridge() {
    if (linkBridgeSetup_) {
        linkBridgeSetup_->cancel();
    }
    linkBridgeSetup_.reset();
    linkBridgeRunner_.stop();
}

void App::startLinkBridgeInstall() {
    if (linkBridgeSetup_) {
        return;
    }
    linkBridgeRunner_.stop();
    linkBridgeError_.clear();
    linkBridgeSetup_ = std::make_unique<linkbridge::Setup>(linkBridgeFolder());
    if (!linkBridgeSetup_->start()) {
        linkBridgeSetup_.reset();
    }
}

void App::drawSyncLinkBridge() {
    if (linkBridgeConsentCommand_ == 1) {
        linkBridgeConsentCommand_ = 0;
        linkBridgeConsentChecked_ = false;
        ImGui::OpenPopup("##linkBridgeConsent");
    }
    const bool consent = settings_.linkBridgeConsent == linkbridge::consentKey();
    const bool installed = !linkBridgeProgram_.empty();
    if (linkBridgeSetup_) {
        const linkbridge::SetupState state = linkBridgeSetup_->state();
        ImGui::TextUnformatted(stageText(state.stage));
        const float fraction = state.total > 0 ? static_cast<float>(static_cast<double>(state.received) / static_cast<double>(state.total)) : 0.0f;
        ImGui::ProgressBar(std::clamp(fraction, 0.0f, 1.0f), ImVec2(ui::px(280.0f), 0.0f));
        if (ImGui::Button(tr("Cancel"))) {
            linkBridgeSetup_->cancel();
        }
    } else if (!installed || !consent) {
        ImGui::TextWrapped("%s", tr("Ableton Link comes as a separate program, the Link bridge, under the GNU GPL. NyrexVJ downloads it only when you ask and shows its license first."));
        if (linkbridge::platformKey().empty()) {
            warnLine(tr("There is no ready made Link bridge for this system."));
        } else if (ImGui::Button(trId("Install Ableton Link...", "linkBridgeInstall"))) {
            linkBridgeConsentChecked_ = false;
            ImGui::OpenPopup("##linkBridgeConsent");
        }
    } else {
        if (ImGui::Checkbox(trId("Use Ableton Link", "linkBridgeEnable"), &settings_.linkBridgeEnabled)) {
            saveSettings(settings_);
            linkBridgeFailures_ = 0;
            linkBridgeRetryAt_ = 0.0;
            linkBridgeError_.clear();
            if (settings_.linkBridgeEnabled) {
                linkBridgeSelectPending_ = true;
                linkBridgeRescans_ = 0;
            } else {
                releaseLinkBridgeSource();
            }
        }
        ImGui::SetItemTooltip("%s", tr("Starts the Link bridge and follows the tempo and beat of the Link session through it. Nothing is sent to the other apps unless you turn on sending in the Plugin sync block."));
        const bool running = linkBridgeRunner_.started() && !linkBridgeRunner_.ended();
        const ImVec4 good = kGood;
        labelRow(tr("Link bridge"), linkBridgeVersion_ + ", " + (running ? tr("Running") : tr("Stopped")), running ? &good : nullptr);
        if (ImGui::SmallButton(trId("Source and license", "linkBridgeSource"))) {
            platform::openUrl(linkbridge::sourceUrl());
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Remove the Link bridge", "linkBridgeRemove"))) {
            releaseLinkBridgeSource();
            linkBridgeRunner_.stop();
            settings_.linkBridgeEnabled = false;
            saveSettings(settings_);
            if (plugins_ && plugins_->find(kAdapterId) != nullptr) {
                plugins_->setEnabled(kAdapterId, false);
            }
            std::string error;
            if (!linkbridge::uninstall(linkBridgeFolder(), error)) {
                linkBridgeError_ = error;
            }
            linkBridgeCheckedAt_ = 0.0;
            linkBridgeProgram_.clear();
        }
    }
    if (!linkBridgeError_.empty()) {
        warnLine(linkBridgeError_);
    }
    drawLinkBridgeConsent();
}

void App::drawLinkBridgeConsent() {
    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(ui::px(640.0f), ui::px(520.0f)), ImGuiCond_Appearing);
    linkBridgeConsentVisible_ = false;
    if (!ImGui::BeginPopupModal("##linkBridgeConsent", nullptr, ImGuiWindowFlags_NoSavedSettings)) {
        return;
    }
    linkBridgeConsentVisible_ = true;
    if (linkBridgeConsentCommand_ == 2) {
        linkBridgeConsentCommand_ = 0;
        ImGui::CloseCurrentPopup();
    }
    ImGui::TextUnformatted(tr("Ableton Link: license"));
    ImGui::Separator();
    ImGui::TextWrapped("%s", tr("The Link bridge is a separate program that contains the Ableton Link SDK of Ableton AG. It is licensed under the GNU General Public License version 2 or later. NyrexVJ itself stays under the MIT license."));
    char line[256];
    std::snprintf(line, sizeof(line), "nyrexvj-link-bridge %s, %s", linkbridge::kBridgeVersion, linkbridge::kLicenseId);
    ImGui::TextDisabled("%s", line);
    ImGui::TextDisabled("%s", linkbridge::releaseUrl().c_str());
    if (ImGui::SmallButton(trId("Source and license", "linkBridgeConsentSource"))) {
        platform::openUrl(linkbridge::sourceUrl());
    }
    const float buttons = ImGui::GetFrameHeightWithSpacing() * 3.0f + ImGui::GetStyle().ItemSpacing.y * 2.0f;
    ImGui::BeginChild("##linkBridgeGpl", ImVec2(0.0f, std::max(ui::px(120.0f), ImGui::GetContentRegionAvail().y - buttons)), ImGuiChildFlags_Borders);
    ImGui::TextUnformatted(linkbridge::gplText());
    ImGui::EndChild();
    ImGui::TextDisabled("%s", tr("Ableton Link is a trademark of Ableton AG. The Link bridge is not affiliated with Ableton."));
    ImGui::Checkbox(trId("I accept the GNU GPL v2 or later for the Link bridge", "linkBridgeAccept"), &linkBridgeConsentChecked_);
    ImGui::BeginDisabled(!linkBridgeConsentChecked_);
    if (ImGui::Button(trId("Accept and install", "linkBridgeAcceptInstall"))) {
        settings_.linkBridgeConsent = linkbridge::consentKey();
        saveSettings(settings_);
        logLine("link bridge: license " + linkbridge::consentKey() + " accepted");
        startLinkBridgeInstall();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("Cancel"))) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}
