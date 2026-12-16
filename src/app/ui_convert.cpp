#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "media/hap_convert.hpp"
#include "media/media_image.hpp"
#include "media/video_decoder.hpp"
#include "media/video_redirect.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "scene3d/scene_pack.hpp"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

std::string sizeText(unsigned long long bytes) {
    char buffer[48];
    if (bytes >= 1024ull * 1024ull * 1024ull) {
        std::snprintf(buffer, sizeof(buffer), "%.2f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes >= 1024ull * 1024ull) {
        std::snprintf(buffer, sizeof(buffer), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else if (bytes >= 1024ull) {
        std::snprintf(buffer, sizeof(buffer), "%.0f KB", static_cast<double>(bytes) / 1024.0);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%llu B", bytes);
    }
    return buffer;
}

const char* stateLabel(hapjobs::JobState state) {
    switch (state) {
    case hapjobs::JobState::Queued:
        return tr("Queued");
    case hapjobs::JobState::Probing:
        return tr("Checking");
    case hapjobs::JobState::Waiting:
        return tr("Waiting for your answer");
    case hapjobs::JobState::Converting:
        return tr("Converting");
    case hapjobs::JobState::Done:
        return tr("Done");
    case hapjobs::JobState::Cached:
        return tr("Already converted");
    case hapjobs::JobState::Failed:
        return tr("Failed");
    case hapjobs::JobState::Cancelled:
        return tr("Cancelled");
    }
    return "";
}

float progressOf(const hapjobs::JobInfo& job) {
    if (job.framesTotal <= 0) {
        return 0.0f;
    }
    return std::clamp(static_cast<float>(job.framesDone) / static_cast<float>(job.framesTotal), 0.0f, 1.0f);
}

void beginCard(float offset) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 14.0f, viewport->WorkPos.y + viewport->WorkSize.y - 14.0f - offset), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.97f);
    ui::setNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(ImGui::GetFontSize() * 26.0f, FLT_MAX));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 10.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ui::kAccent);
}

void endCard() {
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

constexpr ImGuiWindowFlags kCardFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove;

}

void App::startFfmpegCheck() {
    if (ffmpegCheck_.valid()) {
        return;
    }
    ffmpegCheck_ = std::async(std::launch::async, [] { return ffmpeg_setup::checkCapabilities(); });
}

void App::applyConvertSettings() {
    if (!convert_) {
        return;
    }
    hapjobs::Config config;
    config.mode = hapjobs::importModeFromName(settings_.convertMode);
    config.format = hapconv::targetFromName(settings_.convertFormat);
    config.snappy = true;
    config.cacheLimitBytes = static_cast<unsigned long long>(std::max(settings_.convertCacheMb, 256)) * 1024ull * 1024ull;
    convert_->configure(config);
    applyProxySettings();
}

void App::applyProxySettings() {
    if (!proxies_) {
        return;
    }
    hapjobs::Config config;
    config.mode = hapjobs::ImportMode::Off;
    config.format = hapconv::TargetFormat::Auto;
    config.snappy = true;
    config.targetWidth = std::clamp(settings_.proxyWidth, 320, 1920);
    config.anyCodec = true;
    config.cacheLimitBytes = static_cast<unsigned long long>(std::max(settings_.convertCacheMb, 256)) * 1024ull * 1024ull;
    proxies_->configure(config);
    if (proxiesOn_.exchange(settings_.useProxies) != settings_.useProxies) {
        ++proxyToggles_;
    }
}

void App::drawProxySection() {
    if (!proxies_) {
        return;
    }
    if (!ui::section(tr("Proxy copies"))) {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Small HAP copies of your videos for preparing a show on a weak laptop. Switch them off on the show computer to play the originals."));
    ImGui::PopTextWrapPos();
    if (ImGui::Checkbox(trId("Play the proxy copies", "optUseProxies"), &settings_.useProxies)) {
        saveSettings(settings_);
        applyProxySettings();
    }
    ImGui::SetNextItemWidth(ui::px(160.0f));
    if (ImGui::SliderInt(trId("Width of the copies", "optProxyWidth"), &settings_.proxyWidth, 320, 1920, "%d px")) {
        settings_.proxyWidth = std::clamp(settings_.proxyWidth, 320, 1920);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        saveSettings(settings_);
        applyProxySettings();
    }
    ImGui::BeginDisabled(!proxies_->ready());
    if (ImGui::Button(trId("Make proxy copies of all videos", "proxyMakeAll"))) {
        int queued = 0;
        for (const ClipDef& clip : clipLibrary()) {
            if (clip.kind == ClipKind::VideoFile && !clip.path.empty() && !clip.isFilePlaceholder()) {
                proxies_->request(clip.path);
                ++queued;
            }
        }
        toast(std::to_string(queued) + " " + tr("videos are queued for proxy copies"));
    }
    ImGui::EndDisabled();
    if (!proxies_->ready()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", tr("Needs FFmpeg, see below."));
    }
    int done = 0;
    int running = 0;
    int failed = 0;
    for (const hapjobs::JobInfo& job : proxies_->jobs()) {
        if (job.state == hapjobs::JobState::Done || job.state == hapjobs::JobState::Cached) {
            ++done;
        } else if (job.state == hapjobs::JobState::Failed) {
            ++failed;
        } else if (!hapjobs::jobIsFinished(job.state)) {
            ++running;
        }
    }
    const hapjobs::CacheStats stats = proxies_->cacheStats();
    ImGui::TextDisabled(tr("Ready: %d, working: %d, failed: %d, %d copies on disk"), done, running, failed, stats.entries);
    if (running > 0 && ImGui::SmallButton(trId("Cancel", "proxyCancel"))) {
        proxies_->cancelAll();
    }
    if (ImGui::SmallButton(trId("Delete the proxy copies", "proxyClear"))) {
        proxies_->clearCache();
        ++proxyToggles_;
    }
}

void App::offerLibraryVideos(bool manual) {
    if (!convert_ || !convert_->ready()) {
        return;
    }
    for (const ClipDef& clip : clipLibrary()) {
        if (clip.kind == ClipKind::VideoFile && !clip.path.empty()) {
            convert_->offer(clip.path, manual);
        }
    }
}

void App::initConversion() {
    const std::filesystem::path directory = std::filesystem::path(userDataDir()) / "cache" / "hap";
    convert_ = std::make_unique<hapjobs::Manager>(directory);
    proxies_ = std::make_unique<hapjobs::Manager>(std::filesystem::path(userDataDir()) / "cache" / "proxy");
    applyConvertSettings();
    hapjobs::Manager* manager = convert_.get();
    hapjobs::Manager* proxies = proxies_.get();
    std::atomic<bool>* proxiesOn = &proxiesOn_;
    std::atomic<std::uint64_t>* toggles = &proxyToggles_;
    redirect::Hooks hooks;
    hooks.lookup = [manager, proxies, proxiesOn](const std::string& path) {
        if (proxiesOn->load()) {
            const std::string proxy = proxies->convertedPathFor(path);
            if (!proxy.empty()) {
                return proxy;
            }
        }
        return manager->convertedPathFor(path);
    };
    hooks.markBad = [manager, proxies](const std::string& path, const std::string& reason) {
        manager->markBad(path, reason);
        proxies->markBad(path, reason);
    };
    hooks.generation = [manager, proxies, toggles]() { return manager->generation() + proxies->generation() + toggles->load() * 1000003ull; };
    redirect::install(hooks);
    startFfmpegCheck();
}

void App::shutdownConversion() {
    redirect::uninstall();
    ffmpegInstaller_.cancel();
    ffmpegInstaller_.join();
    if (ffmpegCheck_.valid()) {
        ffmpegCheck_.wait();
    }
    if (convert_) {
        convert_->cancelAll();
    }
    if (proxies_) {
        proxies_->cancelAll();
    }
    convert_.reset();
    proxies_.reset();
}

void App::startFfmpegInstall() {
    if (ffmpegInstaller_.running()) {
        return;
    }
    if (!ffmpegPackageKnown_) {
        ffmpegPackageKnown_ = ffmpeg_setup::choosePackage(ffmpeg_setup::compiledAvcodecMajor(), ffmpeg_setup::platformKey(), ffmpegPackage_, ffmpegPackageReason_);
        if (!ffmpegPackageKnown_) {
            return;
        }
    }
    ffmpegInstallSeen_ = ffmpegInstaller_.start(ffmpegPackage_, pathFromUtf8(ffmpegDirectory()));
}

void App::serviceConversion() {
    if (!convert_) {
        return;
    }
    if (ffmpegCheck_.valid() && ffmpegCheck_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        ffmpegCaps_ = ffmpegCheck_.get();
        ffmpegCapsKnown_ = true;
        const bool ready = ffmpegCaps_.ready();
        convert_->setReady(ready);
        if (proxies_) {
            proxies_->setReady(ready);
        }
        if (ready) {
            offerLibraryVideos(false);
        } else {
            logLine("DXV conversion is not available: " + (ffmpegCaps_.missing.empty() ? std::string("unknown reason") : ffmpegCaps_.missing.front()));
        }
    }
    if (ffmpegInstallSeen_ && !ffmpegInstaller_.running()) {
        ffmpegInstallSeen_ = false;
        const ffmpeg_setup::Status status = ffmpegInstaller_.status();
        if (status.ok) {
            retryVideoSupport();
            startFfmpegCheck();
            toast(tr("FFmpeg is ready. Press Try again on a video that did not load."));
        }
    }
    if (convertScanPending_) {
        convertScanPending_ = false;
        offerLibraryVideos(false);
    }
}

void App::drawConversionCards() {
    if (!convert_) {
        return;
    }
    float offset = 0.0f;

    const int waiting = convert_->waitingCount();
    if (waiting > 0) {
        const std::vector<hapjobs::JobInfo> jobs = convert_->jobs();
        beginCard(offset);
        if (ImGui::Begin("##convertask", nullptr, kCardFlags)) {
            ImGui::PushFont(nullptr, 17.0f);
            ImGui::TextColored(ui::kAccent, "%s", tr("DXV videos found"));
            ImGui::PopFont();
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.0f);
            ImGui::TextUnformatted(tr("These videos use the DXV codec, which needs a lot of processor time. NyrexVJ can make HAP copies in the background. Your original files stay untouched."));
            ImGui::PopTextWrapPos();
            int shown = 0;
            for (const hapjobs::JobInfo& job : jobs) {
                if (job.state != hapjobs::JobState::Waiting) {
                    continue;
                }
                if (shown < 4) {
                    ImGui::BulletText("%s", job.name.c_str());
                }
                ++shown;
            }
            if (shown > 4) {
                ImGui::TextDisabled(tr("and %d more"), shown - 4);
            }
            if (ui::accentButton(trId("Convert", "convertApprove"), true)) {
                convert_->approveAll();
            }
            ImGui::SameLine();
            if (ImGui::Button(trId("Not now", "convertDismiss"))) {
                convert_->dismissAll();
            }
            ImGui::SetItemTooltip("%s", tr("These videos are not offered again. You can still convert them under Settings, Performance."));
            offset += ImGui::GetWindowHeight() + 10.0f;
        }
        ImGui::End();
        endCard();
    }

    const int active = convert_->activeCount();
    if (active > 0) {
        const std::vector<hapjobs::JobInfo> jobs = convert_->jobs();
        beginCard(offset);
        if (ImGui::Begin("##convertbusy", nullptr, kCardFlags)) {
            ImGui::PushFont(nullptr, 17.0f);
            ImGui::TextColored(ui::kAccent, "%s", tr("Converting to HAP"));
            ImGui::PopFont();
            int shown = 0;
            for (const hapjobs::JobInfo& job : jobs) {
                const bool running = job.state == hapjobs::JobState::Queued || job.state == hapjobs::JobState::Probing || job.state == hapjobs::JobState::Converting;
                if (!running) {
                    continue;
                }
                if (shown >= 3) {
                    ++shown;
                    continue;
                }
                ++shown;
                ImGui::PushID(job.id);
                ImGui::TextUnformatted(job.name.c_str());
                char overlay[48];
                if (job.state == hapjobs::JobState::Converting) {
                    std::snprintf(overlay, sizeof(overlay), "%d %%", static_cast<int>(progressOf(job) * 100.0f));
                } else {
                    std::snprintf(overlay, sizeof(overlay), "%s", stateLabel(job.state));
                }
                ImGui::ProgressBar(progressOf(job), ImVec2(ImGui::GetFontSize() * 14.0f, 0.0f), overlay);
                ImGui::SameLine();
                if (ImGui::SmallButton(tr("Cancel"))) {
                    convert_->cancel(job.id);
                }
                ImGui::PopID();
            }
            if (shown > 3) {
                ImGui::TextDisabled(tr("and %d more"), shown - 3);
            }
            ImGui::TextDisabled("%s", tr("The video keeps playing as it is until the copy is ready."));
            offset += ImGui::GetWindowHeight() + 10.0f;
        }
        ImGui::End();
        endCard();
    }

    const bool hintWanted = ffmpegCapsKnown_ && !ffmpegCaps_.ready() && !settings_.ffmpegHintDismissed && !ffmpegInstaller_.running() && ffmpegCaps_.compiled;
    bool hasMov = false;
    if (hintWanted && ffmpegCaps_.loaded) {
        for (const ClipDef& clip : clipLibrary()) {
            if (clip.kind == ClipKind::VideoFile && hapjobs::isCandidatePath(clip.path)) {
                hasMov = true;
                break;
            }
        }
    }
    if (hintWanted && (!ffmpegCaps_.loaded || hasMov)) {
        beginCard(offset);
        if (ImGui::Begin("##ffmpeghint", nullptr, kCardFlags)) {
            ImGui::PushFont(nullptr, 17.0f);
            ImGui::TextColored(ui::kAccent, "%s", ffmpegCaps_.loaded ? tr("DXV conversion is not ready") : tr("FFmpeg is missing"));
            ImGui::PopFont();
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.0f);
            ImGui::TextUnformatted(tr("NyrexVJ needs FFmpeg to play videos and to convert DXV videos to HAP. It can set FFmpeg up for you. Nothing is downloaded until you press the button there."));
            ImGui::PopTextWrapPos();
            if (ui::accentButton(trId("Set up FFmpeg", "ffmpegHintOpen"), true)) {
                openSettings(SettingsPerformance);
            }
            ImGui::SameLine();
            if (ImGui::Button(trId("Not now", "ffmpegHintDismiss"))) {
                settings_.ffmpegHintDismissed = true;
                saveSettings(settings_);
            }
        }
        ImGui::End();
        endCard();
    }
}

void App::drawFfmpegSection() {
    if (ui::section("FFmpeg")) {
        if (!ffmpegCapsKnown_) {
            ImGui::TextDisabled("%s", tr("Checking FFmpeg..."));
            return;
        }
        const ffmpeg_setup::Capabilities& caps = ffmpegCaps_;
        const ffmpeg_setup::Status install = ffmpegInstaller_.status();
        ImGui::PushTextWrapPos(0.0f);
        if (!caps.compiled) {
            ImGui::TextDisabled("%s", tr("This build of NyrexVJ was made without video support."));
            ImGui::PopTextWrapPos();
            return;
        }
        if (caps.ready()) {
            ImGui::TextColored(kGood, "%s", tr("FFmpeg is ready for video playback and DXV conversion."));
        } else {
            ImGui::TextColored(kWarn, "%s", tr("FFmpeg is missing or incomplete."));
        }
        if (!caps.version.empty()) {
            ImGui::TextDisabled("%s: %s", tr("Version"), caps.version.c_str());
        }
        if (!caps.license.empty()) {
            ImGui::TextDisabled("%s: %s", tr("License"), caps.license.c_str());
        }
        if (!caps.loadedFrom.empty()) {
            ImGui::TextDisabled("%s: %s", tr("Loaded from"), caps.loadedFrom.c_str());
        }
        ImGui::PopTextWrapPos();

        struct Row {
            const char* label;
            bool ok;
        };
        const Row rows[] = {{tr("FFmpeg libraries"), caps.loaded}, {tr("DXV decoder"), caps.dxvDecoder}, {tr("HAP encoder"), caps.hapEncoderWorks}, {tr("QuickTime (MOV) writer"), caps.movMuxer}};
        for (const Row& row : rows) {
            ImGui::TextUnformatted(row.label);
            ImGui::SameLine(ImGui::GetFontSize() * 14.0f);
            ImGui::TextColored(row.ok ? kGood : kWarn, "%s", row.ok ? tr("Works") : tr("Missing"));
        }
        if (caps.loaded && !caps.problem.empty() && !caps.ready()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", trMessage(caps.problem).c_str());
            ImGui::PopTextWrapPos();
        }

        if (install.running) {
            ImGui::Spacing();
            ImGui::TextUnformatted(trMessage(ffmpeg_setup::describeStage(install.stage)).c_str());
            char overlay[64];
            if (install.stage == ffmpeg_setup::Stage::Download && install.total > 0) {
                std::snprintf(overlay, sizeof(overlay), "%s / %s", sizeText(install.done).c_str(), sizeText(install.total).c_str());
            } else {
                std::snprintf(overlay, sizeof(overlay), "%d %%", static_cast<int>(install.progress * 100.0));
            }
            ImGui::ProgressBar(static_cast<float>(install.progress), ImVec2(-FLT_MIN, 0.0f), overlay);
            if (ImGui::Button(trId("Cancel", "ffmpegCancel"))) {
                ffmpegInstaller_.cancel();
            }
            return;
        }

        if (!install.error.empty()) {
            ImGui::Spacing();
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kWarn, "%s", tr("The setup did not finish."));
            ImGui::TextDisabled("%s", trMessage(install.error).c_str());
            ImGui::PopTextWrapPos();
        } else if (install.cancelled) {
            ImGui::TextDisabled("%s", tr("The setup was cancelled. Nothing was changed."));
        } else if (install.ok && !install.version.empty()) {
            ImGui::TextColored(kGood, "%s %s (%s)", tr("FFmpeg was set up:"), install.version.c_str(), install.license.c_str());
        }

        if (caps.ready()) {
            return;
        }

        if (!ffmpegPackageKnown_) {
            ffmpegPackageKnown_ = ffmpeg_setup::choosePackage(ffmpeg_setup::compiledAvcodecMajor(), ffmpeg_setup::platformKey(), ffmpegPackage_, ffmpegPackageReason_);
        }
        ImGui::Spacing();
        ImGui::PushTextWrapPos(0.0f);
        if (ffmpegPackageKnown_) {
            ImGui::TextUnformatted(tr("NyrexVJ can download a ready-made FFmpeg for you. It comes from the BtbN FFmpeg-Builds project on GitHub. The download is checked against the published checksum and the licence (only LGPL builds are accepted) and is put into the NyrexVJ folder below. Programs that are already installed on your computer are not touched."));
            ImGui::TextDisabled("%s: %s", tr("Version"), ffmpegPackage_.version.c_str());
            ImGui::TextDisabled("%s: %s", tr("Download"), ffmpegPackage_.assetName.c_str());
            ImGui::TextDisabled("%s: %s", tr("Folder"), ffmpegDirectory().c_str());
            ImGui::TextDisabled(tr("Needs about %s of free disk space during setup."), sizeText(ffmpeg_setup::kRequiredFreeBytes).c_str());
        } else {
            ImGui::TextColored(kWarn, "%s", tr("No ready-made FFmpeg is available for this version of NyrexVJ."));
            ImGui::TextDisabled("%s", trMessage(ffmpegPackageReason_).c_str());
        }
        ImGui::PopTextWrapPos();
        ImGui::BeginDisabled(!ffmpegPackageKnown_);
        if (ui::accentButton(trId("Download and set up FFmpeg", "ffmpegInstall"), true)) {
            startFfmpegInstall();
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Pressing this button starts the download. It is the only thing that is downloaded."));
        ImGui::SameLine();
        if (ImGui::Button(trId("Set up by hand", "ffmpegManual"))) {
            ffmpegManualOpen_ = !ffmpegManualOpen_;
        }
        if (ffmpegManualOpen_) {
            const VideoSupport support = videoSupport();
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(tr("Get a shared LGPL build of FFmpeg that includes the HAP encoder and the DXV decoder, and copy these files into the folder below. Then press Check again."));
            for (const std::string& file : support.files) {
                ImGui::BulletText("%s", file.c_str());
            }
            ImGui::TextDisabled("%s", ffmpegDirectory().c_str());
            ImGui::PopTextWrapPos();
            if (ImGui::SmallButton(tr("Open FFmpeg folder"))) {
                std::error_code ec;
                std::filesystem::create_directories(pathFromUtf8(ffmpegDirectory()), ec);
                platform::openFolder(ffmpegDirectory());
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Check again"))) {
                retryVideoSupport();
                ffmpegCapsKnown_ = false;
                startFfmpegCheck();
            }
        }
    }
}

void App::drawConversionSettings() {
    if (!convert_) {
        return;
    }
    auto persist = [this]() {
        saveSettings(settings_);
        applyConvertSettings();
    };
    if (ImGui::Button(tr("Batch converter..."))) {
        batchOpen_ = true;
    }
    ImGui::SetItemTooltip("%s", tr("Converts many videos to HAP at once, with size, fit, start and end."));
    if (ui::section(tr("Convert DXV videos to HAP"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("DXV videos need much more processor time than HAP videos. NyrexVJ can make a HAP copy in the background and play that copy instead. Your original files are never changed."));
        ImGui::PopTextWrapPos();

        const hapjobs::ImportMode mode = hapjobs::importModeFromName(settings_.convertMode);
        const char* modeLabels[] = {tr("Off"), tr("Ask"), tr("Automatic")};
        const hapjobs::ImportMode modes[] = {hapjobs::ImportMode::Off, hapjobs::ImportMode::Ask, hapjobs::ImportMode::Automatic};
        int modeSelected = 0;
        for (int i = 0; i < 3; ++i) {
            if (modes[i] == mode) {
                modeSelected = i;
            }
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(trId("Import mode", "optConvertMode"), modeLabels[modeSelected])) {
            for (int i = 0; i < 3; ++i) {
                if (ImGui::Selectable(modeLabels[i], i == modeSelected)) {
                    settings_.convertMode = hapjobs::importModeName(modes[i]);
                    persist();
                    convertScanPending_ = modes[i] != hapjobs::ImportMode::Off;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Off never converts. Ask shows a notice and waits for your answer before it converts a DXV video. Automatic converts every DXV video it finds. The video keeps playing as it is until the copy is ready."));

        const hapconv::TargetFormat format = hapconv::targetFromName(settings_.convertFormat);
        const char* formatLabels[] = {tr("Automatic (recommended)"), "HAP", "HAP Alpha", "HAP Q"};
        const hapconv::TargetFormat formats[] = {hapconv::TargetFormat::Auto, hapconv::TargetFormat::Hap, hapconv::TargetFormat::HapAlpha, hapconv::TargetFormat::HapQ};
        int formatSelected = 0;
        for (int i = 0; i < 4; ++i) {
            if (formats[i] == format) {
                formatSelected = i;
            }
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(trId("HAP format", "optConvertFormat"), formatLabels[formatSelected])) {
            for (int i = 0; i < 4; ++i) {
                if (ImGui::Selectable(formatLabels[i], i == formatSelected)) {
                    settings_.convertFormat = hapconv::targetKey(formats[i]);
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Automatic picks HAP for videos without transparency, HAP Q for DXV High Quality and HAP Alpha for videos with transparency. HAP Q with transparency is not supported, so videos with transparency always become HAP Alpha. A format you choose here is only used when it can keep the picture as it is."));

        int cache = settings_.convertCacheMb;
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::sliderInt(trId("Cache size limit", "optConvertCache"), &cache, 256, 51200, "%d MB", ImGuiSliderFlags_Logarithmic)) {
            settings_.convertCacheMb = cache;
            persist();
            convert_->trimCache();
        }
        ImGui::SetItemTooltip("%s", tr("When the copies need more room, the ones used longest ago are deleted first. Copies that are playing are kept."));

        convertListRefresh_ += ImGui::GetIO().DeltaTime;
        if (convertCacheText_.empty() || convertListRefresh_ > 2.0) {
            convertListRefresh_ = 0.0;
            const hapjobs::CacheStats stats = convert_->cacheStats();
            char text[160];
            std::snprintf(text, sizeof(text), tr("Cache: %s in %d converted videos"), sizeText(stats.bytes).c_str(), stats.entries);
            convertCacheText_ = text;
        }
        ImGui::TextDisabled("%s", convertCacheText_.c_str());
        if (ImGui::SmallButton(tr("Open cache folder"))) {
            std::error_code ec;
            std::filesystem::create_directories(convert_->cacheDirectory(), ec);
            const std::u8string folder = convert_->cacheDirectory().u8string();
            platform::openFolder(std::string(folder.begin(), folder.end()));
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Clear cache"))) {
            const int removed = convert_->clearCache();
            convertCacheText_.clear();
            toast(std::string(tr("Converted copies deleted: ")) + std::to_string(removed));
        }
        ImGui::SetItemTooltip("%s", tr("Deletes all converted copies. The original videos are not touched. Videos that use a copy play from the original again once they are loaded again."));
        ImGui::SameLine();
        ImGui::BeginDisabled(!convert_->ready());
        if (ImGui::SmallButton(tr("Convert library now"))) {
            offerLibraryVideos(true);
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Looks for DXV videos in the library and converts them, whatever the import mode is."));

        const std::vector<hapjobs::JobInfo> jobs = convert_->jobs();
        if (!jobs.empty()) {
            ImGui::Spacing();
            if (ImGui::BeginTable("##convertjobs", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                ImGui::TableSetupColumn(tr("Video"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
                ImGui::TableSetupColumn(tr("State"), ImGuiTableColumnFlags_WidthStretch, 2.4f);
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 7.0f);
                ImGui::TableHeadersRow();
                for (const hapjobs::JobInfo& job : jobs) {
                    ImGui::PushID(job.id);
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(job.name.c_str());
                    if (ImGui::IsItemHovered()) {
                        ImGui::SetTooltip("%s", job.source.c_str());
                    }
                    ImGui::TableSetColumnIndex(1);
                    const bool failed = job.state == hapjobs::JobState::Failed;
                    const bool good = job.state == hapjobs::JobState::Done || job.state == hapjobs::JobState::Cached;
                    if (job.state == hapjobs::JobState::Converting) {
                        char overlay[32];
                        std::snprintf(overlay, sizeof(overlay), "%d %%", static_cast<int>(progressOf(job) * 100.0f));
                        ImGui::ProgressBar(progressOf(job), ImVec2(-FLT_MIN, 0.0f), overlay);
                    } else {
                        ImGui::TextColored(failed ? kWarn : good ? kGood : ImGui::GetStyleColorVec4(ImGuiCol_Text), "%s", stateLabel(job.state));
                        if (good && !job.format.empty()) {
                            ImGui::SameLine();
                            ImGui::TextDisabled("%s, %s", job.format.c_str(), sizeText(job.bytes).c_str());
                        }
                        if (failed && !job.error.empty()) {
                            ImGui::PushTextWrapPos(0.0f);
                            ImGui::TextDisabled("%s", trMessage(job.error).c_str());
                            ImGui::PopTextWrapPos();
                        }
                    }
                    ImGui::TableSetColumnIndex(2);
                    if (job.state == hapjobs::JobState::Waiting) {
                        if (ImGui::SmallButton(tr("Convert"))) {
                            convert_->approve(job.id);
                        }
                        ImGui::SameLine();
                        if (ImGui::SmallButton(tr("Not now"))) {
                            convert_->dismiss(job.id);
                        }
                    } else if (!hapjobs::jobIsFinished(job.state)) {
                        if (ImGui::SmallButton(tr("Cancel"))) {
                            convert_->cancel(job.id);
                        }
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            if (ImGui::SmallButton(tr("Clear list"))) {
                convert_->clearFinished();
            }
        }

        drawProxySection();
        drawFfmpegSection();
    }
}

convertpreset::Preset App::currentBatchPreset() const {
    convertpreset::Preset preset;
    preset.name = batchPresetName_;
    preset.size = batchPreset_;
    preset.width = batchWidth_;
    preset.height = batchHeight_;
    preset.fit = batchFit_;
    preset.format = batchFormat_;
    preset.trimIn = batchTrimIn_;
    preset.trimOut = batchTrimOut_;
    preset.folderMode = static_cast<convertpreset::FolderMode>(std::clamp(batchFolderMode_, 0, 2));
    preset.folder = batchFolder_;
    preset.pattern = batchPattern_;
    preset.sequenceFps = batchSequenceFps_;
    return preset;
}

void App::addBatchSource(const std::string& text, int& added) {
    namespace fs = std::filesystem;
    const fs::path path = fs::u8path(text);
    const convertpreset::Preset preset = currentBatchPreset();
    std::error_code ec;
    if (fs::is_directory(path, ec)) {
        std::vector<std::string> names;
        for (fs::directory_iterator it(path, ec), end; !ec && it != end && batchJobs_.size() < 500; it.increment(ec)) {
            const std::u8string name = it->path().filename().u8string();
            const std::string plain(name.begin(), name.end());
            names.push_back(plain);
            if (isVideoFileName(plain)) {
                const std::u8string full = it->path().u8string();
                BatchJob job;
                job.source = std::string(full.begin(), full.end());
                job.preset = preset;
                batchJobs_.push_back(job);
                ++added;
            }
        }
        convertpreset::Sequence sequence;
        if (added == 0 && convertpreset::findImageSequence(names, sequence) && batchJobs_.size() < 500) {
            const std::u8string full = (path / fs::u8path(sequence.pattern)).u8string();
            BatchJob job;
            job.source = std::string(full.begin(), full.end());
            job.preset = preset;
            job.sequenceStart = sequence.first;
            batchJobs_.push_back(job);
            ++added;
        }
    } else if (fs::is_regular_file(path, ec)) {
        BatchJob job;
        job.source = text;
        job.preset = preset;
        batchJobs_.push_back(job);
        added = 1;
    }
}

void App::drawBatchConverter() {
    if (batchRunning_ >= 0 && batchFuture_.valid() && batchFuture_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const hapconv::Result result = batchFuture_.get();
        BatchJob& job = batchJobs_[static_cast<size_t>(batchRunning_)];
        job.state = result.ok ? 2 : 3;
        job.message = result.ok ? std::to_string(result.width) + " x " + std::to_string(result.height) + ", " + sizeText(result.bytes) : (result.cancelled ? std::string(tr("Stopped")) : trMessage(result.error));
        batchRunning_ = -1;
    }
    if (batchRunning_ < 0 && !batchStop_->load()) {
        for (size_t i = 0; i < batchJobs_.size(); ++i) {
            if (batchJobs_[i].state != 1) {
                continue;
            }
            namespace fs = std::filesystem;
            const convertpreset::Preset& preset = batchJobs_[i].preset;
            const fs::path target = fs::u8path(convertpreset::targetPath(preset, batchJobs_[i].source));
            std::error_code ec;
            fs::create_directories(target.parent_path(), ec);
            hapconv::Options options;
            options.allowAnyCodec = true;
            options.threads = 2;
            options.preference = static_cast<hapconv::TargetFormat>(std::clamp(preset.format, 0, 3));
            if (preset.size != 0) {
                options.targetWidth = preset.width;
                options.targetHeight = preset.height;
                options.fit = preset.fit;
            }
            options.trimIn = preset.trimIn;
            options.trimOut = preset.trimOut;
            if (batchJobs_[i].sequenceStart >= 0) {
                options.sequenceStart = batchJobs_[i].sequenceStart;
                options.sequenceFps = preset.sequenceFps;
                options.keepAudio = false;
            }
            const std::string sourceText = batchJobs_[i].source;
            const std::u8string targetText = target.u8string();
            const std::string targetUtf8(targetText.begin(), targetText.end());
            std::shared_ptr<std::atomic<int>> done = batchDone_;
            std::shared_ptr<std::atomic<int>> total = batchTotal_;
            std::shared_ptr<std::atomic<bool>> stop = batchStop_;
            done->store(0);
            total->store(0);
            batchFuture_ = std::async(std::launch::async, [sourceText, targetUtf8, options, done, total, stop]() {
                return hapconv::convertFile(sourceText, targetUtf8, options, [done, total, stop](int framesDone, int framesTotal) {
                    done->store(framesDone);
                    total->store(framesTotal);
                    return !stop->load();
                });
            });
            batchJobs_[i].message = targetUtf8;
            batchRunning_ = static_cast<int>(i);
            break;
        }
    }
    if (!batchOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(620.0f, 520.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Batch converter")) + "###batchConverter";
    if (!ui::beginTool(title.c_str(), &batchOpen_)) {
        ImGui::End();
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Turns many videos into HAP at once, with one size for all. The originals are never changed. Needs FFmpeg with the HAP encoder."));
    ImGui::PopTextWrapPos();
    ImGui::SetNextItemWidth(ui::px(-150.0f));
    ImGui::InputTextWithHint("##batchAdd", tr("Video file or folder"), batchAdd_, sizeof(batchAdd_));
    ImGui::SameLine();
    browseButton("batchAddBrowse", batchAdd_, sizeof(batchAdd_), platform::PickKind::OpenFile, "Videos", "*.mp4;*.mov;*.m4v;*.mkv;*.avi;*.webm");
    ImGui::SameLine();
    if (ImGui::Button(tr("Add"))) {
        int added = 0;
        addBatchSource(batchAdd_, added);
        toast(added > 0 ? std::to_string(added) + " " + tr("videos added") : std::string(tr("No video or picture sequence found there")));
        batchAdd_[0] = '\0';
    }
    {
        const char* modes[] = {tr("Next to each video"), tr("In this folder"), tr("In a subfolder named after the preset")};
        ImGui::SetNextItemWidth(ui::px(260.0f));
        ImGui::Combo(tr("Save to"), &batchFolderMode_, modes, 3);
    }
    if (batchFolderMode_ == 1) {
        ImGui::SetNextItemWidth(ui::px(-100.0f));
        ImGui::InputTextWithHint("##batchFolder", tr("Target folder"), batchFolder_, sizeof(batchFolder_));
        ImGui::SameLine();
        browseButton("batchFolderBrowse", batchFolder_, sizeof(batchFolder_), platform::PickKind::Folder, nullptr, nullptr);
    }
    ImGui::SetNextItemWidth(ui::px(260.0f));
    ImGui::InputText(tr("File name"), batchPattern_, sizeof(batchPattern_));
    ImGui::SetItemTooltip("%s", tr("{name} is the name of the video, {preset} the name of the preset and {size} the size, for example {name}_{size}. The file always ends in .mov."));
    const char* presets[] = {tr("Keep the size"), "3840 x 2160", "1920 x 1080", "1280 x 720", tr("Own size")};
    const int presetSizes[][2] = {{0, 0}, {3840, 2160}, {1920, 1080}, {1280, 720}};
    ImGui::SetNextItemWidth(ui::px(160.0f));
    if (ImGui::Combo(tr("Size"), &batchPreset_, presets, 5) && batchPreset_ >= 1 && batchPreset_ <= 3) {
        batchWidth_ = presetSizes[batchPreset_][0];
        batchHeight_ = presetSizes[batchPreset_][1];
    }
    if (batchPreset_ == 4) {
        ImGui::SameLine();
        int size[2] = {batchWidth_, batchHeight_};
        ImGui::SetNextItemWidth(ui::px(150.0f));
        if (ImGui::InputInt2("##batchSize", size)) {
            batchWidth_ = std::clamp(size[0], 16, 8192);
            batchHeight_ = std::clamp(size[1], 16, 8192);
        }
    }
    if (batchPreset_ != 0) {
        ImGui::SameLine();
        const char* fits[] = {tr("Stretch"), tr("Fit"), tr("Fill")};
        ImGui::SetNextItemWidth(ui::px(110.0f));
        ImGui::Combo("##batchFit", &batchFit_, fits, 3);
        ImGui::SetItemTooltip("%s", tr("Fit keeps the whole picture and adds transparent bars. Fill covers the whole size and cuts the edges. Sizes are rounded to a multiple of 4."));
    }
    const char* formats[] = {tr("Automatic"), "HAP", "HAP Alpha", "HAP Q"};
    ImGui::SetNextItemWidth(ui::px(160.0f));
    ImGui::Combo(tr("Format"), &batchFormat_, formats, 4);
    ImGui::SetNextItemWidth(ui::px(160.0f));
    ImGui::DragFloat(tr("Start at"), &batchTrimIn_, 0.1f, 0.0f, 36000.0f, "%.1f s", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(160.0f));
    ImGui::DragFloat(tr("End at"), &batchTrimOut_, 0.1f, 0.0f, 36000.0f, batchTrimOut_ <= 0.0f ? tr("end") : "%.1f s", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SetNextItemWidth(ui::px(160.0f));
    ImGui::DragFloat(tr("Frame rate of picture sequences"), &batchSequenceFps_, 0.1f, 1.0f, 240.0f, "%.2f fps", ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextDisabled("%s", tr("The sound of the videos is not copied. HAP files carry only the picture."));
    if (!batchPresetsLoaded_) {
        batchPresetsLoaded_ = true;
        std::ifstream in(std::filesystem::path(userDataDir()) / "convert_presets.json", std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        batchPresets_ = convertpreset::presetsFromJson(text);
    }
    const auto savePresets = [this]() {
        std::ofstream out(std::filesystem::path(userDataDir()) / "convert_presets.json", std::ios::binary | std::ios::trunc);
        out << convertpreset::presetsToJson(batchPresets_);
    };
    ImGui::SeparatorText(tr("Presets"));
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ImGui::BeginCombo("##batchPresetPick", tr("Load a preset..."))) {
        for (const convertpreset::Preset& preset : batchPresets_) {
            if (ImGui::Selectable(preset.name.c_str())) {
                batchPreset_ = preset.size;
                batchWidth_ = preset.width;
                batchHeight_ = preset.height;
                batchFit_ = preset.fit;
                batchFormat_ = preset.format;
                batchTrimIn_ = preset.trimIn;
                batchTrimOut_ = preset.trimOut;
                batchFolderMode_ = static_cast<int>(preset.folderMode);
                std::snprintf(batchFolder_, sizeof(batchFolder_), "%s", preset.folder.c_str());
                std::snprintf(batchPattern_, sizeof(batchPattern_), "%s", preset.pattern.c_str());
                std::snprintf(batchPresetName_, sizeof(batchPresetName_), "%s", preset.name.c_str());
                batchSequenceFps_ = preset.sequenceFps;
            }
        }
        if (batchPresets_.empty()) {
            ImGui::TextDisabled("%s", tr("No presets saved yet"));
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(160.0f));
    ImGui::InputTextWithHint("##batchPresetName", tr("Preset name"), batchPresetName_, sizeof(batchPresetName_));
    ImGui::SameLine();
    ImGui::BeginDisabled(batchPresetName_[0] == '\0');
    if (ImGui::Button(tr("Save preset"))) {
        convertpreset::Preset preset = currentBatchPreset();
        bool replaced = false;
        for (convertpreset::Preset& existing : batchPresets_) {
            if (existing.name == preset.name) {
                existing = preset;
                replaced = true;
            }
        }
        if (!replaced && batchPresets_.size() < 64) {
            batchPresets_.push_back(preset);
        }
        savePresets();
        toast(std::string(tr("Preset saved")) + ": " + preset.name);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("Delete preset"))) {
        const std::string name = batchPresetName_;
        batchPresets_.erase(std::remove_if(batchPresets_.begin(), batchPresets_.end(), [&name](const convertpreset::Preset& p) { return p.name == name; }), batchPresets_.end());
        savePresets();
    }
    ImGui::TextDisabled("%s", tr("New videos in the list take the settings above. Right-click a video to convert it once more with another preset."));
    ImGui::Separator();
    const bool running = batchRunning_ >= 0;
    bool anyQueued = false;
    for (const BatchJob& job : batchJobs_) {
        anyQueued = anyQueued || job.state == 0;
    }
    ImGui::BeginDisabled(running || !anyQueued);
    if (ImGui::Button(tr("Start"))) {
        batchStop_->store(false);
        for (BatchJob& job : batchJobs_) {
            if (job.state == 0) {
                job.state = 1;
            }
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!running);
    if (ImGui::Button(tr("Stop"))) {
        batchStop_->store(true);
        for (BatchJob& job : batchJobs_) {
            if (job.state == 1 && &job != &batchJobs_[static_cast<size_t>(batchRunning_)]) {
                job.state = 0;
            }
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(running);
    if (ImGui::Button(tr("Clear the list"))) {
        batchJobs_.clear();
    }
    ImGui::EndDisabled();
    if (ImGui::BeginTable("##batchJobs", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp, ImVec2(0.0f, 0.0f))) {
        ImGui::TableSetupColumn(tr("Video"));
        ImGui::TableSetupColumn(tr("State"), ImGuiTableColumnFlags_WidthFixed, ui::px(130.0f));
        ImGui::TableSetupColumn(tr("Result"));
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < batchJobs_.size(); ++i) {
            const BatchJob& job = batchJobs_[i];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            const size_t slash = job.source.find_last_of("/\\");
            ImGui::TextUnformatted(slash == std::string::npos ? job.source.c_str() : job.source.c_str() + slash + 1);
            ImGui::SetItemTooltip("%s\n%s: %s", job.source.c_str(), tr("Preset"), job.preset.name.empty() ? tr("Own settings") : job.preset.name.c_str());
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::BeginPopupContextItem("##batchJobMenu")) {
                ImGui::TextDisabled("%s", tr("Convert once more with"));
                const auto again = [this, i](const convertpreset::Preset& preset) {
                    BatchJob copy = batchJobs_[i];
                    copy.state = 0;
                    copy.message.clear();
                    copy.preset = preset;
                    if (batchJobs_.size() < 500) {
                        batchJobs_.push_back(copy);
                    }
                };
                if (ImGui::MenuItem(tr("The settings above"))) {
                    again(currentBatchPreset());
                }
                for (const convertpreset::Preset& preset : batchPresets_) {
                    if (ImGui::MenuItem(preset.name.c_str())) {
                        again(preset);
                    }
                }
                ImGui::EndPopup();
            }
            ImGui::PopID();
            ImGui::TableNextColumn();
            if (static_cast<int>(i) == batchRunning_) {
                const int total = batchTotal_->load();
                const float part = total > 0 ? static_cast<float>(batchDone_->load()) / static_cast<float>(total) : 0.0f;
                ImGui::ProgressBar(part, ImVec2(-FLT_MIN, 0.0f));
            } else {
                const char* states[] = {tr("Waiting"), tr("Queued"), tr("Done"), tr("Failed")};
                ImGui::TextUnformatted(states[std::clamp(job.state, 0, 3)]);
            }
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(job.message.c_str());
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

}
