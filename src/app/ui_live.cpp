#include "app/app.hpp"

#include "app/help_text.hpp"
#include "app/ui_common.hpp"
#include "core/ndi_receiver.hpp"
#include "core/ndi_runtime.hpp"
#include "core/omt_runtime.hpp"
#include "core/stream_url.hpp"
#include "core/utf.hpp"
#include "media/stream_capture.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

namespace nvj {

namespace {

struct ModeChoice {
    int width;
    int height;
    const char* label;
};

constexpr ModeChoice kCameraModes[] = {
    {0, 0, "Auto"},
    {640, 480, "640 x 480"},
    {1280, 720, "1280 x 720"},
    {1920, 1080, "1920 x 1080"},
    {2560, 1440, "2560 x 1440"},
    {3840, 2160, "3840 x 2160"},
};

constexpr int kFrameRates[] = {0, 24, 25, 30, 50, 60, 120};

const char* stateText(LiveState state) {
    switch (state) {
    case LiveState::Searching:
        return tr("Searching");
    case LiveState::Connecting:
        return tr("Connecting");
    case LiveState::Live:
        return tr("Live");
    case LiveState::SignalLost:
        return tr("Signal lost");
    case LiveState::Reconnecting:
        return tr("Reconnecting");
    default:
        return tr("Idle");
    }
}

std::string cameraLabel(const std::string& name) {
    if (name.rfind("Window: ", 0) == 0) {
        return tr("Window") + name.substr(6);
    }
    return name.rfind("Screen: ", 0) == 0 ? trMessage(name) : name;
}

ImVec4 stateColor(LiveState state) {
    switch (state) {
    case LiveState::Live:
        return ui::kAccent;
    case LiveState::SignalLost:
    case LiveState::Reconnecting:
        return ImVec4(1.0f, 0.55f, 0.2f, 1.0f);
    default:
        return ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
    }
}

void drawStatus(const LiveInputInfo& info) {
    const LiveStatus& status = info.status;
    if (!info.active) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Idle: the source is opened when a layer shows this clip."));
        ImGui::PopTextWrapPos();
        if (!info.startError.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.35f, 1.0f));
            ImGui::TextWrapped("%s", trMessage(info.startError).c_str());
            ImGui::PopStyleColor();
        }
        return;
    }
    ImGui::TextColored(stateColor(status.state), "%s", stateText(status.state));
    if (!status.source.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", status.source.c_str());
    }
    if (status.state == LiveState::Live) {
        ImGui::TextDisabled("%d x %d, %.0f fps", status.width, status.height, status.fps);
        ImGui::TextDisabled("%s %.0f ms (%s %.0f ms)", tr("Latency"), info.latencyMs, tr("worst"), info.latencyMaxMs);
        ImGui::TextDisabled("%s %.1f ms, %s %llu", tr("Upload"), info.uploadMs, tr("skipped"), status.dropped);
        if (status.jitterMs > 0.0 || status.resyncs > 0) {
            ImGui::TextDisabled("%s %.1f ms, %s %llu", tr("Jitter"), status.jitterMs, tr("catch-ups"), status.resyncs);
        }
        if (!status.detail.empty()) {
            ImGui::TextDisabled("%s", trMessage(status.detail).c_str());
        }
    } else if (status.attempts > 0) {
        ImGui::TextDisabled("%s %d", tr("Attempt"), status.attempts);
    }
    if (!status.error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.55f, 0.2f, 1.0f));
        ImGui::TextWrapped("%s", trMessage(status.error).c_str());
        ImGui::PopStyleColor();
    }
}

}

void App::serviceLiveBrowse() {
    if (ndiBrowsing_ && steadyNowSeconds() - ndiBrowseTouch_ > 4.0) {
        NdiFinder::instance().release();
        ndiBrowsing_ = false;
    }
}

void App::drawOmtInput(int slot) {
    const size_t index = static_cast<size_t>(slot);
    std::string& stored = settings_.streamInputs[index];
    const bool using_ = omt::isOmtSource(stored);
    if (!ui::collapsingHeader((std::string(tr("OMT source")) + "###omtInput").c_str(), using_ ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    if (!omt::available()) {
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("OMT library not found"));
        ImGui::TextDisabled("%s", tr("Open Media Transport needs libomt and libvmx from the OMT release page. Put them next to NyrexVJ or into the omt folder in the data folder, then press Look again."));
        ImGui::TextDisabled("%s", trMessage(omt::loadError()).c_str());
        ImGui::PopTextWrapPos();
        if (ImGui::SmallButton(tr("OMT release page"))) {
            platform::openUrl("https://github.com/openmediatransport/libomtnet/releases");
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Look again"))) {
            omt::recheck();
        }
        return;
    }
    ImGui::PopTextWrapPos();
    if (omtSources_.empty() || ImGui::GetTime() - omtSourcesAt_ > 3.0) {
        omtSources_ = omt::discover();
        omtSourcesAt_ = ImGui::GetTime();
    }
    const std::string current = using_ ? omt::omtAddress(stored) : std::string(tr("Not used"));
    ImGui::SetNextItemWidth(ui::px(-90.0f));
    if (ui::beginCombo(trId("OMT source", "omtPick"), current.c_str())) {
        if (ImGui::Selectable(tr("Not used"), !using_)) {
            stored.clear();
            streamTyping_[index] = false;
            saveSettings(settings_);
        }
        for (const std::string& address : omtSources_) {
            if (ImGui::Selectable(address.c_str(), using_ && omt::omtAddress(stored) == address)) {
                stored = omt::omtSourceFromAddress(address);
                streamTyping_[index] = false;
                saveSettings(settings_);
            }
        }
        if (omtSources_.empty()) {
            ImGui::TextDisabled("%s", tr("No OMT sources found"));
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Receives this input over Open Media Transport instead of a stream address. You can also type omt://host:port in the address field."));
    if (using_) {
        const LiveInputInfo info = engine_.liveInfo(LiveKind::Stream, slot);
        const LiveStatus& status = info.status;
        if (!info.startError.empty()) {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "%s", trMessage(info.startError).c_str());
        }
        ImGui::TextDisabled("%s %s, %d x %d, %.1f fps", tr("OMT:"), trMessage(liveStateName(status.state)).c_str(), status.width, status.height, status.fps);
        if (!status.error.empty()) {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "%s", trMessage(status.error).c_str());
        }
    }
}

void App::drawStreamControls(int slot) {
    auto persist = [this]() { saveSettings(settings_); };
    if (ImGui::Checkbox(trId("Allow network stream inputs", "streamAllow"), &settings_.streamInputEnabled)) {
        persist();
    }
    ImGui::PushTextWrapPos(0.0f);
    if (!settings_.streamInputEnabled) {
        ImGui::TextDisabled("%s", tr("Off: the four stream clips stay empty and no network connection is made. Turn this on only if you want to receive RTSP, SRT or UDP video."));
        ImGui::PopTextWrapPos();
        return;
    }
    ImGui::PopTextWrapPos();
    drawOmtInput(slot);
    if (omt::isOmtSource(settings_.streamInputs[static_cast<size_t>(slot)])) {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    const StreamSupport support = streamSupport();
    if (!support.compiled || !support.ffmpeg) {
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("Network streams are not available"));
        ImGui::TextDisabled("%s", tr("Streams need the FFmpeg libraries. See Settings, Video, for the files and the folder."));
        if (!support.problem.empty()) {
            ImGui::TextDisabled("%s", trMessage(support.problem).c_str());
        }
        ImGui::PopTextWrapPos();
        return;
    }
    ImGui::TextDisabled("%s", tr("Streams from the network are untrusted data. Only open addresses you know. Allowed: rtsp://, rtspt://, srt://, udp://, http:// and https:// (HLS or MPEG-TS)."));
    ImGui::PopTextWrapPos();
    if (ImGui::Checkbox(trId("Listen on all network addresses", "streamAnyAddress"), &settings_.streamListenAnyAddress)) {
        persist();
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Off: a listener (udp://, or srt:// with mode=listener) has to name the address of one network card, for example udp://@192.168.1.5:5000. On: an address without a host listens on every network card of this computer, so anyone who can reach it on the port can send a picture."));
    ImGui::PopTextWrapPos();

    const size_t index = static_cast<size_t>(slot);
    auto persistAddress = [this]() {
        std::string problem;
        if (!saveSettings(settings_, &problem) && !problem.empty()) {
            warn(trMessage(problem));
        }
    };
    char* buffer = streamText_[index].data();
    if (!streamTyping_[index]) {
        const std::string& stored = settings_.streamInputs[index];
        utf::copyTo(buffer, streamText_[index].size(), stored);
    }
    const bool hidden = stream::maskUrl(buffer) != buffer;
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue;
    if (hidden) {
        flags |= ImGuiInputTextFlags_Password;
    }
    ImGui::SetNextItemWidth(ui::px(-90.0f));
    const bool entered = ImGui::InputText(trId("Address", "streamUrl"), buffer, streamText_[index].size(), flags);
    const bool active = ImGui::IsItemActive();
    const bool finished = entered || ImGui::IsItemDeactivatedAfterEdit();
    streamTyping_[index] = active && !finished;
    if (ImGui::IsItemHovered()) {
        showHelpText(tr("Examples: rtspt://server/live/name, rtsp://192.168.1.20:8554/live, https://server/live/name.ts, srt://host:9000, udp://@192.168.1.5:5000"));
    }
    if (finished) {
        const std::string text = buffer;
        const stream::ParseResult parsed = stream::parseUrl(text);
        if (text.empty()) {
            settings_.streamInputs[index].clear();
            streamProblem_[index].clear();
            persistAddress();
        } else if (omt::isOmtSource(text) && text.size() > 4 && text.size() <= 512) {
            settings_.streamInputs[index] = text;
            streamProblem_[index].clear();
            persistAddress();
        } else if (parsed.ok) {
            settings_.streamInputs[index] = text;
            streamProblem_[index].clear();
            persistAddress();
        } else {
            streamProblem_[index] = parsed.error;
        }
    }
    if (!streamProblem_[index].empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.35f, 1.0f));
        ImGui::TextWrapped("%s", trMessage(streamProblem_[index]).c_str());
        ImGui::PopStyleColor();
    }
    const std::string& stored = settings_.streamInputs[index];
    if (!stored.empty()) {
        ImGui::TextDisabled("%s %s", tr("In use:"), stream::maskUrl(stored).c_str());
        const stream::ParseResult parsed = stream::parseUrl(stored);
        if (parsed.ok) {
            const std::string refusal = stream::listenRefusal(parsed.url, settings_.streamListenAnyAddress);
            const stream::ListenScope scope = stream::listenerScope(parsed.url);
            ImGui::PushTextWrapPos(0.0f);
            if (!refusal.empty()) {
                ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "%s", trMessage(refusal).c_str());
                ImGui::PopTextWrapPos();
                if (ImGui::Button(trId("Only this computer", "streamLoopback"))) {
                    settings_.streamInputs[index] = stream::withLoopbackHost(stored);
                    streamTyping_[index] = false;
                    persistAddress();
                }
                ImGui::SetItemTooltip("%s", tr("Changes the address to 127.0.0.1, so only programs on this computer can send to it."));
            } else if (scope == stream::ListenScope::Loopback) {
                ImGui::TextDisabled("%s", tr("Only programs on this computer can send to this port."));
                ImGui::PopTextWrapPos();
            } else if (scope != stream::ListenScope::None) {
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s %d. %s", tr("This opens port"), parsed.url.port, tr("Anyone who can reach this computer on that port can send a picture. Use it only on networks you trust and allow the port in your firewall on purpose."));
                ImGui::PopTextWrapPos();
            } else {
                ImGui::PopTextWrapPos();
            }
        }
    }

    const char* const profileNames[] = {tr("Low latency"), tr("Balanced"), tr("Smooth")};
    const int profile = std::clamp(settings_.streamProfile, 0, 2);
    ImGui::SetNextItemWidth(ui::px(-90.0f));
    if (ui::beginCombo(trId("Profile", "streamProfile"), profileNames[profile])) {
        for (int i = 0; i < 3; ++i) {
            if (ImGui::Selectable(profileNames[i], profile == i)) {
                settings_.streamProfile = i;
                persist();
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) {
        showHelpText(tr("Low latency keeps almost no buffer and may stutter on a bad network. Smooth buffers about a second and rides out bursts. Balanced sits between."));
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("The sound of the stream can drive the visuals: choose it as Source in the Audio window, under Live source. When the sender stops, the picture freezes and the input reconnects by itself."));
    ImGui::PopTextWrapPos();
}

void App::drawLiveInputControls(const ClipDef& def) {
    const int slot = def.sceneIndex;
    if (slot < 0 || slot >= kLiveInputSlots) {
        return;
    }
    const bool ndi = def.kind == ClipKind::NdiSource;
    const bool plugin = def.kind == ClipKind::PluginSource;
    const bool network = def.kind == ClipKind::StreamSource;
    if (ui::section(network ? tr("Network stream input") : (plugin ? tr("Plugin source") : (ndi ? tr("NDI input") : tr("Camera or capture card"))))) {
        auto persist = [this]() { saveSettings(settings_); };

        if (network) {
            drawStreamControls(slot);
        } else if (plugin) {
            drawPluginFrameSlot(slot);
        } else if (ndi) {
            if (!ndi::available()) {
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("NDI runtime not found"));
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextDisabled("%s", tr("Install the free NDI Tools or the NDI Runtime from ndi.video. NyrexVJ does not ship the NDI library."));
                ImGui::TextDisabled("%s", trMessage(ndi::loadError()).c_str());
                ImGui::PopTextWrapPos();
                if (ImGui::SmallButton(tr("Download NDI Tools"))) {
                    platform::openUrl("https://ndi.video/tools/");
                }
                return;
            }
            ndiBrowseTouch_ = steadyNowSeconds();
            if (!ndiBrowsing_ && NdiFinder::instance().acquire()) {
                ndiBrowsing_ = true;
            }
            std::string& wanted = settings_.ndiInputs[static_cast<size_t>(slot)];
            const std::vector<NdiSourceInfo> sources = NdiFinder::instance().sources();
            const std::string preview = wanted.empty() ? std::string(tr("Automatic")) : wanted;
            ImGui::SetNextItemWidth(ui::px(-90.0f));
            if (ui::beginCombo(trId("NDI source", "ndiPick"), preview.c_str())) {
                if (ImGui::Selectable(tr("Automatic"), wanted.empty())) {
                    wanted.clear();
                    persist();
                }
                if (ImGui::IsItemHovered()) {
                    showHelpText(tr("Uses the first NDI source found that is not the NyrexVJ output."));
                }
                for (const NdiSourceInfo& source : sources) {
                    if (ImGui::Selectable(source.name.c_str(), wanted == source.name)) {
                        wanted = source.name;
                        persist();
                    }
                }
                if (!wanted.empty()) {
                    bool listed = false;
                    for (const NdiSourceInfo& source : sources) {
                        listed = listed || source.name == wanted;
                    }
                    if (!listed) {
                        ImGui::Selectable(wanted.c_str(), true, ImGuiSelectableFlags_Disabled);
                    }
                }
                if (sources.empty()) {
                    ImGui::TextDisabled("%s", tr("No NDI sources found"));
                }
                ImGui::EndCombo();
            }
            ImGui::TextDisabled("%s %zu", tr("Sources on the network:"), sources.size());
            if (ImGui::Checkbox(tr("Take 16 bit pictures"), &settings_.ndiReceive16)) {
                NdiReceiver::setHighBitDepth(settings_.ndiReceive16);
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("Asks NDI for P216 when a source sends 16 bit. Applies when the inputs connect again."));
        } else {
            const CameraSupport support = cameraSupport();
            if (!support.compiled || !support.ffmpeg || !support.devices) {
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("Camera support is not available"));
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextDisabled("%s", tr("Cameras need the FFmpeg libraries including the device library. See Settings, Video, for the files and the folder."));
                ImGui::PopTextWrapPos();
                if (!support.problem.empty()) {
                    ImGui::TextDisabled("%s", trMessage(support.problem).c_str());
                }
                return;
            }
            if (ImGui::GetTime() - cameraListedAt_ > 30.0 || (cameraList_.empty() && ImGui::GetTime() - cameraListedAt_ > 5.0)) {
                cameraList_ = listCameras();
                cameraListedAt_ = ImGui::GetTime();
            }
            std::string& wanted = settings_.cameraInputs[static_cast<size_t>(slot)];
            std::string preview = tr("None");
            for (const CameraDevice& device : cameraList_) {
                if (device.id == wanted) {
                    preview = cameraLabel(device.name);
                }
            }
            if (!wanted.empty() && preview == tr("None")) {
                preview = wanted;
            }
            ImGui::SetNextItemWidth(ui::px(-90.0f));
            if (ui::beginCombo(trId("Camera", "cameraPick"), preview.c_str())) {
                if (ImGui::Selectable(tr("None"), wanted.empty())) {
                    wanted.clear();
                    persist();
                }
                for (const CameraDevice& device : cameraList_) {
                    if (ImGui::Selectable(cameraLabel(device.name).c_str(), wanted == device.id)) {
                        wanted = device.id;
                        persist();
                    }
                }
                if (cameraList_.empty()) {
                    ImGui::TextDisabled("%s", tr("No cameras found"));
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(trId("Refresh", "cameraRefresh"))) {
                cameraList_ = listCameras();
                cameraListedAt_ = ImGui::GetTime();
            }

            std::string resolutionLabel = tr("Auto");
            for (const ModeChoice& choice : kCameraModes) {
                if (choice.width == settings_.cameraWidth && choice.height == settings_.cameraHeight) {
                    resolutionLabel = choice.width == 0 ? std::string(tr("Auto")) : std::string(choice.label);
                }
            }
            ImGui::SetNextItemWidth(ui::px(-90.0f));
            if (ui::beginCombo(trId("Resolution", "cameraResolution"), resolutionLabel.c_str())) {
                for (const ModeChoice& choice : kCameraModes) {
                    const bool selected = choice.width == settings_.cameraWidth && choice.height == settings_.cameraHeight;
                    if (ImGui::Selectable(choice.width == 0 ? tr("Auto") : choice.label, selected)) {
                        settings_.cameraWidth = choice.width;
                        settings_.cameraHeight = choice.height;
                        persist();
                    }
                }
                ImGui::EndCombo();
            }
            char rate[24];
            if (settings_.cameraFps <= 0) {
                std::snprintf(rate, sizeof(rate), "%s", tr("Auto"));
            } else {
                std::snprintf(rate, sizeof(rate), "%d fps", settings_.cameraFps);
            }
            ImGui::SetNextItemWidth(ui::px(-90.0f));
            if (ui::beginCombo(trId("Frame rate", "cameraRate"), rate)) {
                for (const int fps : kFrameRates) {
                    char label[24];
                    if (fps == 0) {
                        std::snprintf(label, sizeof(label), "%s", tr("Auto"));
                    } else {
                        std::snprintf(label, sizeof(label), "%d fps", fps);
                    }
                    if (ImGui::Selectable(label, settings_.cameraFps == fps)) {
                        settings_.cameraFps = fps;
                        persist();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("The resolution and frame rate are requested from the device. Cameras offer fixed modes, so the closest one is used."));
            ImGui::PopTextWrapPos();
            LivePictureOptions picture = livePictureFromBits(settings_.cameraPicture[static_cast<size_t>(slot)]);
            bool pictureChanged = ImGui::Checkbox(tr("Deinterlace"), &picture.deinterlace);
            ImGui::SetItemTooltip("%s", tr("For capture cards that send interlaced video (1080i, 576i): blends the two fields so the comb lines on moving edges go away."));
            const char* matrices[] = {tr("Automatic"), "Rec.601", "Rec.709"};
            ImGui::SetNextItemWidth(ui::px(-90.0f));
            pictureChanged |= ImGui::Combo(tr("Color matrix"), &picture.matrix, matrices, 3);
            ImGui::SetItemTooltip("%s", tr("Automatic takes Rec.709 from 720 lines up and Rec.601 below. Set it by hand when the colours look slightly off."));
            const char* ranges[] = {tr("Automatic"), tr("Limited (16-235)"), tr("Full (0-255)")};
            ImGui::SetNextItemWidth(ui::px(-90.0f));
            pictureChanged |= ImGui::Combo(tr("Color range"), &picture.range, ranges, 3);
            ImGui::SetItemTooltip("%s", tr("Choose Full when blacks look grey and whites look dull, Limited when dark and bright parts are clipped."));
            if (pictureChanged) {
                settings_.cameraPicture[static_cast<size_t>(slot)] = livePictureBits(picture);
                persist();
            }
        }

        drawStatus(engine_.liveInfo(network ? LiveKind::Stream : (plugin ? LiveKind::Plugin : (ndi ? LiveKind::Ndi : LiveKind::Camera)), slot));
        if (ndi) {
            const LiveInput* input = engine_.liveInput(LiveKind::Ndi, slot);
            const int support = input != nullptr ? input->ptzSupport() : 0;
            if (support == 1 && ImGui::TreeNode(tr("Camera control (PTZ)"))) {
                static float pan = 0.0f;
                static float tilt = 0.0f;
                static float zoom = 0.0f;
                ImGui::SetNextItemWidth(ui::px(220.0f));
                bool moved = ImGui::SliderFloat(tr("Camera pan"), &pan, -1.0f, 1.0f, "%.2f");
                ImGui::SetNextItemWidth(ui::px(220.0f));
                moved |= ImGui::SliderFloat(tr("Tilt"), &tilt, -1.0f, 1.0f, "%.2f");
                if (moved) {
                    engine_.livePtz(LiveKind::Ndi, slot, PtzCommand{PtzKind::PanTilt, pan, tilt, 0});
                }
                ImGui::SetNextItemWidth(ui::px(220.0f));
                if (ImGui::SliderFloat(tr("Zoom"), &zoom, 0.0f, 1.0f, "%.2f")) {
                    engine_.livePtz(LiveKind::Ndi, slot, PtzCommand{PtzKind::Zoom, zoom, 0.0f, 0});
                }
                if (ImGui::SmallButton(tr("Auto focus"))) {
                    engine_.livePtz(LiveKind::Ndi, slot, PtzCommand{PtzKind::AutoFocus, 0.0f, 0.0f, 0});
                }
                ImGui::TextUnformatted(tr("Presets"));
                for (int preset = 0; preset < 8; ++preset) {
                    ImGui::SameLine();
                    ImGui::PushID(preset);
                    const std::string label = std::to_string(preset + 1);
                    if (ImGui::SmallButton(label.c_str())) {
                        engine_.livePtz(LiveKind::Ndi, slot, PtzCommand{PtzKind::Recall, 1.0f, 0.0f, preset});
                    }
                    if (ImGui::BeginPopupContextItem("##ptzPreset")) {
                        if (ImGui::MenuItem(tr("Save the camera position here"))) {
                            engine_.livePtz(LiveKind::Ndi, slot, PtzCommand{PtzKind::Store, 0.0f, 0.0f, preset});
                        }
                        ImGui::EndPopup();
                    }
                    ImGui::PopID();
                }
                ImGui::TextDisabled("%s", tr("Click a preset to drive the camera there, right click to save the current position."));
                ImGui::TreePop();
            } else if (support != 1 && input != nullptr && input->active()) {
                ImGui::TextDisabled("%s", tr("This NDI source does not offer camera control."));
            }
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("The source is closed three seconds after no layer shows this clip, so it costs nothing while unused."));
        ImGui::PopTextWrapPos();
    }
}

}
