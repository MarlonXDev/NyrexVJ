#include "app/app.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"
#include "core/ndi_runtime.hpp"
#include "core/ndi_sender.hpp"
#include "core/stream_output.hpp"
#include "media/sdi_probe.hpp"
#include "media/video_recorder.hpp"
#include "platform/platform.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);

struct OutSize {
    int width;
    int height;
    const char* label;
};

constexpr OutSize kOutSizes[] = {
    {640, 360, "640 x 360"},
    {854, 480, "854 x 480"},
    {1280, 720, "1280 x 720"},
    {1920, 1080, "1920 x 1080"},
};

constexpr int kOutRates[] = {24, 25, 30, 50, 60};

streamout::Settings settingsFrom(const Settings& stored) {
    streamout::Settings settings;
    settings.url = stored.streamOutUrl;
    settings.profile = stored.streamOutProfile;
    settings.codec = stored.streamOutCodec;
    settings.width = stored.streamOutWidth;
    settings.height = stored.streamOutHeight;
    settings.fps = stored.streamOutFps;
    settings.quality = stored.streamOutQuality;
    return streamout::normalize(settings);
}

const char* profileName(int profile) {
    switch (profile) {
    case 0:
        return "Low latency";
    case 2:
        return "Smooth";
    default:
        return "Balanced";
    }
}

std::string bytesText(uint64_t bytes) {
    char text[48];
    const double value = static_cast<double>(bytes);
    if (bytes >= 1024ull * 1024ull * 1024ull) {
        std::snprintf(text, sizeof(text), "%.2f GB", value / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes >= 1024ull * 1024ull) {
        std::snprintf(text, sizeof(text), "%.1f MB", value / (1024.0 * 1024.0));
    } else {
        std::snprintf(text, sizeof(text), "%.0f KB", value / 1024.0);
    }
    return text;
}

std::string linkText(const RecordStatus& status) {
    char text[160];
    switch (status.link) {
    case LinkState::Connected:
        std::snprintf(text, sizeof(text), "%s", tr("Sending"));
        break;
    case LinkState::Waiting:
        std::snprintf(text, sizeof(text), "%s", tr("Waiting for a receiver to connect..."));
        break;
    case LinkState::Retrying:
        if (status.retryInSeconds > 0.05) {
            std::snprintf(text, sizeof(text), "%s %.0f s", tr("Connection failed, trying again in"), status.retryInSeconds);
        } else {
            std::snprintf(text, sizeof(text), "%s", tr("Connecting..."));
        }
        break;
    case LinkState::Connecting:
        std::snprintf(text, sizeof(text), "%s", tr("Connecting..."));
        break;
    default:
        std::snprintf(text, sizeof(text), "%s", tr("Stopped"));
        break;
    }
    return text;
}

}

bool App::startStreamOut() {
    if (streamOut_.active()) {
        return false;
    }
    const streamout::Settings settings = settingsFrom(settings_);
    const streamout::Check check = streamout::checkTarget(settings.url, stream::profileFromInt(settings.profile));
    if (!check.ok) {
        streamOutFailed_ = true;
        streamOutNote_ = trMessage(check.error);
        toast(streamOutNote_);
        return false;
    }
    const RecordSettings record = streamout::toRecordSettings(settings, check.target);
    std::string error;
    std::string detail;
    if (!streamOut_.startNetwork(record, check.target, engine_.width(), engine_.height(), error, detail)) {
        streamOutFailed_ = true;
        streamOutNote_ = trMessage(error);
        if (!detail.empty()) {
            streamOutNote_ += ": " + detail;
        }
        toast(std::string(tr("Network output could not be started")) + ". " + streamOutNote_);
        logLine("Network output could not be started: " + error + (detail.empty() ? std::string() : " (" + detail + ")"));
        return false;
    }
    streamOutFailed_ = false;
    streamOutNote_.clear();
    toast(tr("Network output started"));
    logLine("Network output started: " + check.target.display + " (" + streamout::roleName(check.target.role) + ")");
    return true;
}

void App::stopStreamOut() {
    if (!streamOut_.active()) {
        return;
    }
    if (streamOut_.recording()) {
        streamOut_.stop(steadyNowSeconds());
    } else {
        streamOut_.cancel();
    }
}

void App::serviceStreamOut() {
    const RecordEvent event = streamOut_.service();
    if (event == RecordEvent::None) {
        return;
    }
    const RecordStatus status = streamOut_.status();
    if (event == RecordEvent::Failed) {
        streamOutFailed_ = true;
        streamOutNote_ = trMessage(status.error);
        if (!status.detail.empty()) {
            streamOutNote_ += ": " + status.detail;
        }
        toast(std::string(tr("Network output failed")) + ". " + streamOutNote_);
        logLine("Network output failed: " + status.error + (status.detail.empty() ? std::string() : " (" + status.detail + ")"));
    } else {
        streamOutFailed_ = false;
        streamOutNote_.clear();
        logLine("Network output stopped (" + std::to_string(status.frames) + " pictures, " + std::to_string(status.reconnects) + " reconnects)");
    }
}

void App::drawStreamOutStatusBar() {
    if (!streamOut_.active()) {
        return;
    }
    const RecordStatus status = streamOut_.status();
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    const bool good = status.link == LinkState::Connected;
    ImGui::TextColored(good ? kGood : kWarn, "%s: %s", tr("Network"), linkText(status).c_str());
}

void App::drawStreamOutControls() {
    if (ui::section(tr("Network output (SRT, RTSP)"))) {
        auto persist = [this]() {
            settings_.streamOutUrl = streamOutUrl_;
            std::string problem;
            if (!saveSettings(settings_, &problem) && !problem.empty()) {
                toast(trMessage(problem));
            }
        };
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Sends the picture of the main output as video to another computer or to a streaming server. It stays off until you start it."));
        ImGui::PopTextWrapPos();
        if (!recordCapsKnown_ && !recordProbe_.valid()) {
            startRecordProbe();
        }
        if (!recordCapsKnown_) {
            ImGui::TextDisabled("%s", tr("Checking which formats work on this computer..."));
            return;
        }
        if (!recordCaps_.ffmpegLoaded) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kWarn, "%s", tr("FFmpeg is needed for network output and was not found."));
            ImGui::PopTextWrapPos();
            return;
        }
        const bool running = streamOut_.active();
        ImGui::BeginDisabled(running);
        if (!streamOutTyping_ && streamOutProblem_.empty()) {
            std::snprintf(streamOutUrl_, sizeof(streamOutUrl_), "%s", settings_.streamOutUrl.c_str());
        }
        const bool hidden = stream::maskUrl(streamOutUrl_) != streamOutUrl_;
        ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue;
        if (hidden) {
            flags |= ImGuiInputTextFlags_Password;
        }
        ImGui::SetNextItemWidth(ui::px(-90.0f));
        const bool entered = ImGui::InputText(trId("Address", "streamOutUrl"), streamOutUrl_, sizeof(streamOutUrl_), flags);
        const bool typing = ImGui::IsItemActive();
        const bool finished = entered || ImGui::IsItemDeactivatedAfterEdit();
        streamOutTyping_ = typing && !finished;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", tr("Examples: srt://receiver:9000 (NyrexVJ connects to the receiver), srt://:9000?mode=listener (a receiver connects to NyrexVJ), rtsp://server:8554/live (NyrexVJ publishes to an RTSP server)"));
        }
        if (finished) {
            const std::string text = streamOutUrl_;
            const streamout::Check check = streamout::checkTarget(text, stream::profileFromInt(settings_.streamOutProfile));
            if (text.empty()) {
                settings_.streamOutUrl.clear();
                streamOutProblem_.clear();
                persist();
            } else if (check.ok) {
                settings_.streamOutUrl = text;
                streamOutProblem_.clear();
                persist();
            } else {
                streamOutProblem_ = check.error;
            }
        }
        if (!streamOutProblem_.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kBad);
            ImGui::TextWrapped("%s", trMessage(streamOutProblem_).c_str());
            ImGui::PopStyleColor();
        } else if (!settings_.streamOutUrl.empty()) {
            const streamout::Check check = streamout::checkTarget(settings_.streamOutUrl, stream::profileFromInt(settings_.streamOutProfile));
            if (check.ok) {
                ImGui::TextDisabled("%s", tr(streamout::roleLabel(check.target.role)));
                const stream::ParseResult parsed = stream::parseUrl(settings_.streamOutUrl);
                if (check.target.opensPort && parsed.ok && stream::listenerScope(parsed.url) != stream::ListenScope::Loopback) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(kWarn, "%s %d. %s", tr("This opens port"), parsed.url.port, tr("Anyone who can reach this computer on that port can connect and receive the picture. Name the address of one network card, use a passphrase and allow the port in your firewall on purpose."));
                    ImGui::PopTextWrapPos();
                }
            }
        }

        const int profile = std::clamp(settings_.streamOutProfile, 0, 2);
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(trId("Profile", "streamOutProfile"), tr(profileName(profile)))) {
            for (int i = 0; i < 3; ++i) {
                if (ImGui::Selectable(tr(profileName(i)), i == profile)) {
                    settings_.streamOutProfile = i;
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Low latency keeps the delay short and may drop pictures on a weak connection. Smooth waits longer and tolerates more loss."));

        std::array<RecordProfile, streamout::kMaxCodecs> choices{};
        int choiceCount = 0;
        const char* ids[streamout::kMaxCodecs] = {"h264", "h264-gpu", "hevc-gpu"};
        for (const char* id : ids) {
            RecordProfile mapped = RecordProfile::H264Software;
            if (streamout::codecProfile(id, mapped) && recordCaps_.available(mapped)) {
                choices[static_cast<size_t>(choiceCount++)] = mapped;
            }
        }
        if (choiceCount == 0) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kWarn, "%s", tr("No video encoder works on this computer with this FFmpeg."));
            ImGui::PopTextWrapPos();
            ImGui::EndDisabled();
            return;
        }
        RecordProfile current = RecordProfile::H264Software;
        streamout::codecProfile(settings_.streamOutCodec, current);
        if (!recordCaps_.available(current)) {
            current = choices[0];
            settings_.streamOutCodec = streamout::codecId(current);
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(trId("Codec", "streamOutCodec"), tr(streamout::codecLabel(streamout::codecId(current))))) {
            for (int i = 0; i < choiceCount; ++i) {
                const RecordProfile option = choices[static_cast<size_t>(i)];
                if (ImGui::Selectable(tr(streamout::codecLabel(streamout::codecId(option))), option == current)) {
                    settings_.streamOutCodec = streamout::codecId(option);
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        const RecordProbe& probe = recordCaps_.profiles[static_cast<size_t>(current)];
        if (!probe.encoder.empty()) {
            ImGui::TextDisabled("%s: %s", tr("Encoder"), probe.encoder.c_str());
        }

        char sizeLabel[40];
        std::snprintf(sizeLabel, sizeof(sizeLabel), "%d x %d", settings_.streamOutWidth, settings_.streamOutHeight);
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(trId("Size", "streamOutSize"), sizeLabel)) {
            for (const OutSize& size : kOutSizes) {
                if (ImGui::Selectable(size.label, size.width == settings_.streamOutWidth && size.height == settings_.streamOutHeight)) {
                    settings_.streamOutWidth = size.width;
                    settings_.streamOutHeight = size.height;
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        char rateLabel[24];
        std::snprintf(rateLabel, sizeof(rateLabel), "%d", settings_.streamOutFps);
        ImGui::SetNextItemWidth(ui::px(120.0f));
        if (ui::beginCombo(trId("Frame rate", "streamOutFps"), rateLabel)) {
            for (int rate : kOutRates) {
                std::snprintf(rateLabel, sizeof(rateLabel), "%d", rate);
                if (ImGui::Selectable(rateLabel, rate == settings_.streamOutFps)) {
                    settings_.streamOutFps = rate;
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetNextItemWidth(ui::px(260.0f));
        ui::sliderInt(trId("Quality", "streamOutQuality"), &settings_.streamOutQuality, 0, 100, "%d");
        if (ui::editCommitted()) {
            persist();
        }
        {
            const streamout::Settings clean = settingsFrom(settings_);
            char rate[64];
            std::snprintf(rate, sizeof(rate), "%.1f Mbit/s", static_cast<double>(streamout::estimatedBitrate(clean)) / 1.0e6);
            ImGui::TextDisabled("%s: %s", tr("About"), rate);
        }
        ImGui::EndDisabled();

        ImGui::BeginDisabled((settings_.streamOutUrl.empty() || !streamOutProblem_.empty()) && !running);
        if (running) {
            if (ImGui::Button(trId("Stop network output", "streamOutStop"))) {
                stopStreamOut();
            }
        } else if (ImGui::Button(trId("Start network output", "streamOutStart"))) {
            startStreamOut();
        }
        ImGui::EndDisabled();

        if (streamOut_.active() || streamOut_.status().state != RecordState::Idle) {
            const RecordStatus status = streamOut_.status();
            const bool good = status.link == LinkState::Connected;
            ImGui::TextColored(good ? kGood : kWarn, "%s", linkText(status).c_str());
            if (status.network) {
                ImGui::TextDisabled("%s: %s | %s: %llu | %s: %s", tr("Pictures"), std::to_string(status.frames).c_str(), tr("Reconnects"), static_cast<unsigned long long>(status.reconnects), tr("Sent"), bytesText(status.bytes).c_str());
                if (status.framesStale + status.framesAway > 0) {
                    ImGui::TextDisabled("%s: %llu", tr("Pictures not sent"), static_cast<unsigned long long>(status.framesStale + status.framesAway));
                }
                if (!status.lastError.empty() && status.link != LinkState::Connected) {
                    ImGui::TextDisabled("%s", trMessage(status.lastError).c_str());
                }
            }
        }
        if (streamOutFailed_ && !streamOutNote_.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kBad);
            ImGui::TextWrapped("%s", streamOutNote_.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("NyrexVJ does not run an RTSP server. An RTSP address publishes to a server that is already running, for example MediaMTX. Only the picture is sent, no sound."));
        ImGui::PopTextWrapPos();
    }
}

void App::drawVideoIoStatus() {
    if (ui::section(tr("Video connections"))) {
        ImGui::PushTextWrapPos(0.0f);

        ImGui::TextUnformatted(tr("Network (SRT, RTSP)"));
        if (!recordCapsKnown_) {
            ImGui::TextDisabled("%s", tr("Checking which formats work on this computer..."));
        } else if (!recordCaps_.ffmpegLoaded) {
            ImGui::TextColored(kWarn, "%s", tr("FFmpeg not found"));
        } else if (streamOut_.active()) {
            ImGui::TextColored(streamOut_.status().link == LinkState::Connected ? kGood : kWarn, "%s", linkText(streamOut_.status()).c_str());
        } else {
            ImGui::TextDisabled("%s", tr("Ready, not started"));
        }

        ImGui::Spacing();
        ImGui::TextUnformatted(tr("NDI"));
        const ndi::RuntimeInfo runtime = ndi::runtimeInfo();
        if (!NdiSender::available()) {
            ImGui::TextColored(kWarn, "%s", tr("NDI runtime not found"));
            ImGui::TextDisabled("%s", trMessage(NdiSender::loadError()).c_str());
        } else {
            const std::string version = runtime.version.empty() ? std::string(tr("version not reported")) : runtime.version;
            ImGui::TextDisabled("%s %s", tr("NDI runtime:"), version.c_str());
        }
        ImGui::TextDisabled("%s", tr("The NDI code was checked against a stand-in library, not against the real NDI runtime and not with a second NDI computer."));

        ImGui::Spacing();
        ImGui::TextUnformatted(tr("SDI (Blackmagic DeckLink)"));
        if (!sdiStatus_.known()) {
            sdiStatus_.refresh(ImGui::GetTime(), 1.0, []() { return describeSdi(probeSdi()); });
        }
        const SdiStatus sdi = sdiStatus_.value();
        ImGui::TextColored(kWarn, "%s", tr(sdi.headline));
        ImGui::TextDisabled("%s", tr(sdi.detail));
        if (sdi.outputAvailable) {
            if (!sdiListed_ || ImGui::SmallButton(tr("Look for SDI devices"))) {
                sdiListed_ = sdiLookup_.refresh(ImGui::GetTime(), 0.0, []() { return listSdiDevices(); }) || sdiListed_;
                sdiLooking_ = true;
            }
            if (sdiLooking_ && !sdiLookup_.busy() && sdiLookup_.known()) {
                sdiLooking_ = false;
                sdiDevices_ = sdiLookup_.value();
                if (sdiDevice_ >= static_cast<int>(sdiDevices_.devices.size())) {
                    sdiDevice_ = -1;
                }
                if (sdiDevice_ < 0 && !sdiDevices_.devices.empty()) {
                    sdiDevice_ = 0;
                }
            }
            if (!sdiDevices_.problem.empty()) {
                ImGui::TextColored(kWarn, "%s", sdiDevices_.problem.c_str());
            }
            const bool running = sdi_.active();
            ImGui::BeginDisabled(running);
            const char* deviceLabel = sdiDevice_ >= 0 && sdiDevice_ < static_cast<int>(sdiDevices_.devices.size()) ? sdiDevices_.devices[static_cast<size_t>(sdiDevice_)].description.c_str() : tr("No device");
            ImGui::SetNextItemWidth(260.0f);
            if (ui::beginCombo(tr("SDI device"), deviceLabel)) {
                for (size_t i = 0; i < sdiDevices_.devices.size(); ++i) {
                    if (ImGui::Selectable(sdiDevices_.devices[i].description.c_str(), static_cast<int>(i) == sdiDevice_)) {
                        sdiDevice_ = static_cast<int>(i);
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetNextItemWidth(260.0f);
            if (ui::beginCombo(tr("SDI mode"), sdi::modeAt(sdiMode_).label)) {
                for (int i = 0; i < sdi::kModeCount; ++i) {
                    if (ImGui::Selectable(sdi::modeAt(i).label, i == sdiMode_)) {
                        sdiMode_ = i;
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("The picture is scaled to the size of the mode when it differs. The card has to offer the mode; if it does not, the output says so and tries again every two seconds."));
            ImGui::EndDisabled();
            if (!running) {
                ImGui::BeginDisabled(sdiDevice_ < 0);
                if (ImGui::Button(tr("Start SDI output"))) {
                    sdiError_.clear();
                    if (!sdi_.start(sdiDevices_.devices[static_cast<size_t>(sdiDevice_)].name, sdiMode_, sdiError_)) {
                        logLine("SDI output could not start: " + sdiError_);
                    }
                }
                ImGui::EndDisabled();
            } else if (ImGui::Button(tr("Stop SDI output"))) {
                sdi_.stop();
            }
            if (!sdiError_.empty()) {
                ImGui::TextColored(kWarn, "%s", sdiError_.c_str());
            }
            if (running) {
                const SdiOutputStatus st = sdi_.status();
                ImGui::TextDisabled("%s: %s, %s, %s", tr("SDI"), st.device.c_str(), st.mode.c_str(), tr(sdiStateName(st.state)));
                ImGui::TextDisabled(tr("Pictures sent %llu, repeated %llu, skipped %llu, tries again %llu"), st.framesWritten, st.framesRepeated, st.framesDropped, st.reconnects);
                ImGui::TextDisabled("%s", tr("8 bit 4:2:2, Rec. 709, limited range, SDR. No sound over SDI."));
                if (st.scaled) {
                    ImGui::TextDisabled("%s", tr("The picture is scaled to the size of the mode."));
                }
                if (!st.error.empty()) {
                    ImGui::TextColored(kWarn, "%s", st.error.c_str());
                }
            }
        }
        drawWebcamOutput();
        ImGui::PopTextWrapPos();
    }
}

void App::drawWebcamOutput() {
    ImGui::Spacing();
    ImGui::TextUnformatted(tr("Virtual webcam"));
#if defined(__linux__)
    ImGui::TextDisabled("%s", tr("The output appears as a webcam in other programs. It needs the v4l2loopback module: sudo modprobe v4l2loopback video_nr=10 exclusive_caps=1"));
    const bool running = webcam_.active();
    ImGui::BeginDisabled(running);
    ImGui::SetNextItemWidth(260.0f);
    ImGui::InputText(tr("Webcam device"), webcamDevice_, sizeof(webcamDevice_));
    ImGui::SetNextItemWidth(260.0f);
    if (ui::beginCombo(tr("Webcam mode"), sdi::modeAt(webcamMode_).label)) {
        for (int i = 0; i < sdi::kModeCount; ++i) {
            if (sdi::modeAt(i).interlaced) {
                continue;
            }
            if (ImGui::Selectable(sdi::modeAt(i).label, i == webcamMode_)) {
                webcamMode_ = i;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (!running) {
        ImGui::BeginDisabled(webcamDevice_[0] == '\0');
        if (ImGui::Button(tr("Start the virtual webcam"))) {
            webcamError_.clear();
            if (!webcam_.start(webcamDevice_, webcamMode_, webcamError_, "v4l2")) {
                logLine("The virtual webcam could not start: " + webcamError_);
            }
        }
        ImGui::EndDisabled();
    } else if (ImGui::Button(tr("Stop the virtual webcam"))) {
        webcam_.stop();
    }
    if (!webcamError_.empty()) {
        ImGui::TextColored(kWarn, "%s", webcamError_.c_str());
    }
    if (running) {
        const SdiOutputStatus st = webcam_.status();
        ImGui::TextDisabled("%s: %s, %s, %s", tr("Webcam"), st.device.c_str(), st.mode.c_str(), tr(sdiStateName(st.state)));
        ImGui::TextDisabled(tr("Pictures sent %llu, repeated %llu, skipped %llu, tries again %llu"), st.framesWritten, st.framesRepeated, st.framesDropped, st.reconnects);
        if (!st.error.empty()) {
            ImGui::TextColored(kWarn, "%s", st.error.c_str());
        }
    }
#else
    ImGui::TextDisabled("%s", tr("On Windows and macOS use the OBS Virtual Camera: send the output with Spout, Syphon or NDI into OBS and start its virtual camera."));
#endif
}

}
