#include "app/app.hpp"
#include "app/deck_bar_probe.hpp"
#include "app/plugin_previews.hpp"

#include "app/ui_common.hpp"
#include "app/ui_hdr.hpp"
#include "app/ui_video_path.hpp"

#include "core/node_graph.hpp"
#include "core/library_kind.hpp"
#include "core/log.hpp"
#include "core/edit_clipboard.hpp"
#include "core/effect_presets.hpp"
#include "core/novelty.hpp"
#include "core/preset.hpp"
#include "core/routing.hpp"
#include "core/utf.hpp"
#include "media/media_image.hpp"
#include "audio/clip_audio_source.hpp"
#include "media/video_decoder.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "scene3d/builtin_docs.hpp"
#include "scene3d/scene_pack.hpp"

#include <memory>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>

namespace nvj {

namespace {

float buttonWidth(const char* label) {
    return ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f;
}

float checkboxWidth(const char* label) {
    return ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(label, nullptr, true).x;
}

void sameLineIfRoom(float width, float rightEdge) {
    if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + width < rightEdge) {
        ImGui::SameLine();
    }
}

}

void App::drawSingleClickOption() {
    if (ImGui::Checkbox(trId("One click is enough", "browserSingleClick"), &settings_.browserSingleClick)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("On: one click on a clip or a preset uses it at once. Off: one click only selects, a double click uses it."));
}

void App::drawPresetsTab() {
    drawSingleClickOption();
    ImGui::TextDisabled("%s", tr("Factory looks"));
    ImGui::SetItemTooltip("%s", settings_.browserSingleClick ? tr("A click loads the look into the current deck. Right click for more.") : tr("A double click loads the look into the current deck. Drag it onto a deck tab to load it there. Right click for more."));
    const std::vector<Composition>& factory = factoryPresets();
    for (int i = 0; i < static_cast<int>(factory.size()); ++i) {
        const Composition& preset = factory[static_cast<size_t>(i)];
        ImGui::PushID(i);
        const ImVec2 rowStart = ImGui::GetCursorScreenPos();
        g_browserProbe.factoryRow = i == 0 ? rowStart.y : g_browserProbe.factoryRow;
        if (ImGui::Selectable(preset.name.c_str(), factoryPicked_ == i, ImGuiSelectableFlags_AllowDoubleClick)) {
            factoryPicked_ = i;
            if (settings_.browserSingleClick || ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                fillDeckFromLook(engine_.comp.activeDeck, preset);
                toast(std::string(tr("Loaded ")) + preset.name);
            }
        }
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            ImGui::SetDragDropPayload("NVJ_LOOK", &i, sizeof(int));
            ImGui::TextUnformatted(preset.name.c_str());
            ImGui::EndDragDropSource();
        }
        if (isNewPreset(preset.name)) {
            ui::newTag(rowStart, preset.name.c_str(), ImGui::GetTextLineHeight());
        }
        if (ImGui::BeginPopupContextItem("factorymenu")) {
            if (ImGui::MenuItem(tr("Load into current deck"))) {
                fillDeckFromLook(engine_.comp.activeDeck, preset);
                toast(std::string(tr("Loaded ")) + preset.name);
            }
            if (ImGui::BeginMenu(tr("Load into deck"))) {
                for (int d = 0; d < kDeckCount; ++d) {
                    const std::string label = std::string(tr("Deck")) + " " + std::to_string(d + 1);
                    if (ImGui::MenuItem(label.c_str(), nullptr, d == engine_.comp.activeDeck)) {
                        fillDeckFromLook(d, preset);
                        toast(std::string(tr("Loaded ")) + preset.name);
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (ImGui::Button(trId("Fill the decks with factory looks", "presetBank"))) {
        ImGui::OpenPopup("##presetBankAsk");
    }
    ImGui::SetItemTooltip("%s", tr("Puts 16 factory looks into the 16 decks."));
    if (ImGui::BeginPopup("##presetBankAsk")) {
        ImGui::TextUnformatted(tr("Puts 16 factory looks into the 16 decks."));
        ImGui::TextDisabled("%s", tr("This replaces everything that is open now."));
        if (ImGui::Button(trId("Load", "presetBankLoad"))) {
            loadFactoryBank();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(trId("Cancel", "presetBankCancel"))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::Spacing();
    ImGui::TextDisabled("%s", tr("My presets"));
    ImGui::SameLine();
    if (ImGui::SmallButton(settings_.presetsNewestFirst ? tr("Newest first") : tr("A to Z"))) {
        settings_.presetsNewestFirst = !settings_.presetsNewestFirst;
        saveSettings(settings_);
        refreshUserPresets();
    }
    ImGui::SetItemTooltip("%s", tr("Sorts your presets by name or by the time they were last saved"));
    if (userPresets_.empty()) {
        ImGui::TextDisabled("%s", tr("Nothing saved yet"));
    }
    for (int i = 0; i < static_cast<int>(userPresets_.size()); ++i) {
        const std::string name = userPresets_[static_cast<size_t>(i)];
        ImGui::PushID(1000 + i);
        g_browserProbe.presetRow = i == 0 ? ImGui::GetCursorScreenPos().y : g_browserProbe.presetRow;
        bool load = false;
        if (ImGui::Selectable(name.c_str(), selectedUserPreset_ == name, ImGuiSelectableFlags_AllowDoubleClick)) {
            selectedUserPreset_ = name;
            load = settings_.browserSingleClick || ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        }
        if (!settings_.browserSingleClick) {
            ImGui::SetItemTooltip("%s\n%s", tr("A double click loads this show."), tr("This replaces everything that is open now."));
        }
        if (ImGui::BeginPopupContextItem("presetmenu")) {
            load = ImGui::MenuItem(tr("Load")) || load;
            if (ImGui::MenuItem(tr("Overwrite with current"))) {
                presetToOverwrite_ = name;
            }
            if (ImGui::MenuItem(tr("Delete"))) {
                presetToDelete_ = name;
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
        if (load) {
            loadPresetByName(name);
            break;
        }
    }
    if (ImGui::SmallButton(trId("Trash", "presetTrash"))) {
        presetTrash_ = listTrashedPresets();
        ImGui::OpenPopup("##presetTrashList");
    }
    ImGui::SetItemTooltip("%s", tr("Deleted presets. A click brings one back."));
    if (ImGui::BeginPopup("##presetTrashList")) {
        if (presetTrash_.empty()) {
            ImGui::TextDisabled("%s", tr("The trash is empty"));
        }
        for (const std::string& name : presetTrash_) {
            if (ImGui::MenuItem(name.c_str())) {
                std::string restored;
                toast(restoreTrashedPreset(name, restored) ? std::string(tr("Restored: ")) + restored : std::string(tr("Could not write the preset file")));
                refreshUserPresets();
            }
        }
        ImGui::EndPopup();
    }

    if (ui::section(tr("Save current look"))) {
        const char* saveLabel = tr("Save");
        const float saveWidth = ImGui::CalcTextSize(saveLabel).x + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().ItemSpacing.x + 4.0f;
        ImGui::SetNextItemWidth(-saveWidth);
        ImGui::InputText("##presetname", presetName_, sizeof(presetName_));
        ImGui::SameLine();
        if (ImGui::Button(trId("Save", "presetSave"))) {
            const std::string name = sanitizePresetName(presetName_);
            const bool exists = std::find(userPresets_.begin(), userPresets_.end(), name) != userPresets_.end();
            if (exists && name != loadedShow_) {
                presetToOverwrite_ = name;
            } else {
                saveCurrentPreset();
            }
        }
    }
    drawPresetPopups();
    drawMaterialPresetSection();
}

namespace {

std::string lowerText(const std::string& text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

bool matchesFilter(const std::string& name, const char* filter) {
    if (!filter || !*filter) {
        return true;
    }
    return lowerText(name).find(lowerText(filter)) != std::string::npos;
}

bool canEditInCreator(const ClipDef& clip) {
    if (clip.kind == ClipKind::ScenePack) {
        return true;
    }
    if (clip.kind == ClipKind::BuiltinScene) {
        for (const BuiltinDocInfo& info : builtinDocs()) {
            if (clip.name == info.name) {
                return true;
            }
        }
    }
    return false;
}

std::string formatBytes(unsigned long long bytes) {
    char buffer[48];
    if (bytes >= 1024ull * 1024ull) {
        std::snprintf(buffer, sizeof(buffer), "%.1f MiB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else if (bytes >= 1024ull) {
        std::snprintf(buffer, sizeof(buffer), "%.0f KiB", static_cast<double>(bytes) / 1024.0);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%llu B", bytes);
    }
    return buffer;
}

bool matchesKind(const ClipDef& clip, int kind) {
    switch (kind) {
    case 1:
        return !clip.is3d;
    case 2:
        return clip.is3d;
    case 3:
        return clip.kind == ClipKind::ModelFile;
    case 4:
        return clip.kind == ClipKind::ScenePack;
    case 5:
        return clip.kind == ClipKind::SpoutSource;
    case 6:
        return clip.isMedia();
    case 7:
        return clip.isShaderFile();
    case 8:
        return clip.isLive();
    case 9:
        return clip.isGenerator();
    case kLibraryKindRouting:
        return clip.isRoute();
    default:
        return true;
    }
}

}

void App::drawSceneDetails(const ScenePlayer& player) {
    switch (player.state()) {
    case SceneState::Idle:
        ImGui::TextDisabled("%s", tr("Not loaded yet"));
        break;
    case SceneState::Loading:
        ImGui::TextDisabled("%s", tr("Loading..."));
        break;
    case SceneState::Failed:
        ImGui::Text("%s: %s", tr("Load failed"), player.error().c_str());
        break;
    case SceneState::Ready:
        ImGui::Text("%s: %zu", tr("Vertices"), player.stats().vertices);
        ImGui::Text("%s: %zu", tr("Triangles"), player.stats().triangles);
        if (player.stats().skins > 0) {
            ImGui::Text("%s: %zu (%zu %s)", tr("Skins"), player.stats().skins, player.stats().joints, tr("Joints"));
        }
        if (player.stats().morphTargets > 0) {
            ImGui::Text("%s: %zu", tr("Morph targets"), player.stats().morphTargets);
        }
        if (player.stats().blendMaterials > 0) {
            ImGui::Text("%s: %zu", tr("Blended materials"), player.stats().blendMaterials);
        }
        if (!player.scene().fileLights.empty()) {
            ImGui::TextDisabled("%s: %zu", tr("Lights in the file (not used)"), player.scene().fileLights.size());
        }
        if (!player.scene().fileCameras.empty()) {
            ImGui::TextDisabled("%s: %zu", tr("Cameras in the file (usable in the Clip Creator)"), player.scene().fileCameras.size());
        }
        ImGui::Text("%s: %.2f MB", tr("GPU memory"), static_cast<double>(player.stats().gpuBytes) / (1024.0 * 1024.0));
        ImGui::Text("%s: %.0f ms", tr("Load time"), player.loadMilliseconds());
        break;
    }
}

void App::drawMediaDetails(const MediaPlayer& player, bool tooltip) {
    switch (player.state()) {
    case MediaState::Idle:
        ImGui::TextDisabled("%s", tr("Not loaded yet"));
        break;
    case MediaState::Loading:
        ImGui::TextDisabled("%s", tr("Loading..."));
        break;
    case MediaState::Failed:
        ImGui::PushTextWrapPos(tooltip ? ImGui::GetFontSize() * 26.0f : 0.0f);
        ImGui::Text("%s: %s", tr("Load failed"), player.error().c_str());
        ImGui::PopTextWrapPos();
        break;
    case MediaState::Ready: {
        ImGui::Text("%s: %d x %d", tr("Size"), player.width(), player.height());
        if (player.isVideo()) {
            const VideoInfo& info = player.videoInfo();
            if (info.width != info.decodedWidth || info.height != info.decodedHeight) {
                ImGui::Text("%s: %d x %d", tr("Original size"), info.width, info.height);
            }
            ImGui::Text("%s: %.2f", tr("Frame rate"), info.fps);
            ImGui::Text("%s: %.1f s", tr("Duration"), info.duration);
            ImGui::Text("%s: %s", tr("Codec"), info.codec.c_str());
            if (info.hasAlpha) {
                ImGui::Text("%s", tr("Has transparency"));
            }
            const VideoStatus status = player.status();
            if (status.path != DecodePath::None) {
                const bool hap = status.path == DecodePath::HapGpu || status.path == DecodePath::HapCpu;
                std::string decoder = status.decoder;
                if (status.path == DecodePath::Hardware && !status.backend.empty()) {
                    decoder += "  (" + hardwareBackendLabel(status.backend) + ")";
                }
                if (hap && !status.variant.empty()) {
                    decoder = status.variant + "  -  " + decoder;
                }
                ImGui::Text("%s: %s", tr("Decoder"), decoder.c_str());
                const char* path = tr("Software (processor)");
                if (status.path == DecodePath::Hardware) {
                    path = tr("Hardware (graphics card)");
                } else if (status.path == DecodePath::HapGpu) {
                    path = tr("HAP, compressed upload");
                } else if (status.path == DecodePath::HapCpu) {
                    path = tr("HAP, processor fallback");
                }
                ImGui::Text("%s: %s", tr("Decoding"), path);
                if (status.path == DecodePath::Hardware && !status.card.empty()) {
                    ImGui::Text("%s: %s", tr("Graphics card"), status.card.c_str());
                }
                if (!status.transfer.empty()) {
                    const float wrap = tooltip ? ImGui::GetFontSize() * 26.0f : 0.0f;
                    ImGui::PushTextWrapPos(wrap);
                    ImGui::TextDisabled("%s (%s)", tr("HDR video"), hdrHeadline(status).c_str());
                    ImGui::PopTextWrapPos();
                    drawHdrNote(makeHdrNote(status, player.uploadRoute(), engine_.hdrToSdr(), settings_.hdrPeakNits), wrap);
                }
                drawVideoColorNotes(status, engine_.hdrToSdr(), tooltip ? ImGui::GetFontSize() * 26.0f : 0.0f);
                if (!status.fallbackReason.empty()) {
                    ImGui::PushTextWrapPos(tooltip ? ImGui::GetFontSize() * 26.0f : 0.0f);
                    ImGui::TextDisabled("%s: %s", tr("Why"), trMessage(status.fallbackReason).c_str());
                    ImGui::PopTextWrapPos();
                    if (!tooltip && !status.fallbackDetail.empty()) {
                        size_t start = 0;
                        while (start < status.fallbackDetail.size()) {
                            size_t end = status.fallbackDetail.find("; ", start);
                            if (end == std::string::npos) {
                                end = status.fallbackDetail.size();
                            }
                            ImGui::PushTextWrapPos(0.0f);
                            ImGui::TextDisabled("%s", status.fallbackDetail.substr(start, end - start).c_str());
                            ImGui::PopTextWrapPos();
                            start = end + 2;
                        }
                    }
                }
                if (!tooltip) {
                    const VideoPathReport pathReport = videoPathReportOf(player);
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::Text("%s: %s", tr("Path"), pathKindLabel(pathReport.kind));
                    if (status.fallbackReason.empty() && !pathReport.reason.empty()) {
                        ImGui::TextDisabled("%s: %s", tr("Why"), trMessage(pathReport.reason).c_str());
                    }
                    ImGui::PopTextWrapPos();
                }
            }
        }
        ImGui::Text("%s: %.2f MB", tr("GPU memory"), static_cast<double>(player.gpuBytes()) / (1024.0 * 1024.0));
        break;
    }
    }
}

void App::drawMediaControls(MediaPlayer& player) {
    if (ui::section(player.isVideo() ? tr("Video") : tr("Image"))) {
        drawMediaDetails(player, false);
        if (player.state() == MediaState::Failed) {
            if (player.isVideo()) {
                const VideoSupport support = videoSupport();
                if (!support.compiled) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextDisabled("%s", tr("This build of NyrexVJ was made without video support."));
                    ImGui::PopTextWrapPos();
                } else if (!support.loaded) {
                    ImGui::Spacing();
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(ui::kAccent, "%s", tr("Video clips need the FFmpeg libraries"));
                    ImGui::TextDisabled("%s", tr("Get a shared FFmpeg 8.1 build (LGPL) and copy these files into the folder below:"));
                    for (const std::string& file : support.files) {
                        ImGui::BulletText("%s", file.c_str());
                    }
                    ImGui::TextDisabled("%s", support.folder.c_str());
                    ImGui::PopTextWrapPos();
                    if (ui::accentButton(trId("Set up FFmpeg", "mediaSetupFfmpeg"), true)) {
                        openSettings(SettingsPerformance);
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton(tr("Open FFmpeg folder"))) {
                        std::error_code ec;
                        std::filesystem::create_directories(pathFromUtf8(support.folder), ec);
                        platform::openFolder(support.folder);
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton(tr("Check again"))) {
                        retryVideoSupport();
                        player.retry();
                    }
                    return;
                }
            }
            if (ImGui::SmallButton(trId("Try again", "mediaRetry"))) {
                player.retry();
            }
        }
    }
}

namespace {

std::string timecodeText(double seconds) {
    const double clamped = std::max(seconds, 0.0);
    const int minutes = static_cast<int>(clamped / 60.0);
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%02d:%05.2f", minutes, clamped - minutes * 60.0);
    return buffer;
}

}

void App::drawPlaybackControls(MediaPlayer& player, ClipPlayback& playback) {
    if (!player.controllable()) {
        return;
    }
    const double duration = player.videoInfo().duration;
    const double period = player.framePeriod();
    const double position = player.position();
    if (ui::section(tr("Playback"))) {
        if (clipTimeRemaining_) {
            ImGui::Text("-%s / %s", timecodeText(std::max(duration - position, 0.0)).c_str(), timecodeText(duration).c_str());
        } else {
            ImGui::Text("%s / %s", timecodeText(position).c_str(), timecodeText(duration).c_str());
        }
        if (ImGui::IsItemClicked()) {
            clipTimeRemaining_ = !clipTimeRemaining_;
        }
        ImGui::SetItemTooltip("%s", tr("Click to switch between the time played and the time left"));
        ImGui::SameLine();
        ImGui::TextDisabled(tr("Frame %d"), static_cast<int>(std::lround(position / period)));

        float scrub = static_cast<float>(position);
        ImGui::SetNextItemWidth(ui::px(-1.0f));
        if (ui::sliderFloat("##scrub", &scrub, 0.0f, static_cast<float>(duration), "")) {
            player.scrubTo(static_cast<double>(scrub));
        }
        if (ImGui::ArrowButton("##playStepBack", ImGuiDir_Left)) {
            player.stepFrames(-1);
        }
        ImGui::SetItemTooltip("%s", tr("Step back one frame"));
        ImGui::SameLine();
        if (ImGui::ArrowButton("##playStepForward", ImGuiDir_Right)) {
            player.stepFrames(1);
        }
        ImGui::SetItemTooltip("%s", tr("Step forward one frame"));
        ImGui::SameLine();
        if (ImGui::SmallButton(playback.speed == 0.0f ? trId("Play", "playPlay") : trId("Pause", "playPause"))) {
            playback.speed = playback.speed == 0.0f ? 1.0f : 0.0f;
        }

        if (duration > 0.0) {
            const float width = ImGui::GetContentRegionAvail().x;
            const float height = ImGui::GetFrameHeight() * 0.8f;
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##playRange", ImVec2(std::max(width, 20.0f), height));
            const bool hovered = ImGui::IsItemHovered();
            const double outNow = playback.out > 0.0 ? std::min(playback.out, duration) : duration;
            const auto toX = [&](double t) { return at.x + static_cast<float>(t / duration) * width; };
            const auto toT = [&](float x) { return std::clamp(static_cast<double>((x - at.x) / width) * duration, 0.0, duration); };
            const float mx = ImGui::GetIO().MousePos.x;
            const float reach = ui::px(6.0f);
            if (ImGui::IsItemActivated()) {
                if (std::fabs(mx - toX(playback.in)) < reach) {
                    rangeDrag_ = 1;
                } else if (std::fabs(mx - toX(outNow)) < reach) {
                    rangeDrag_ = 2;
                } else if (mx > toX(playback.in) && mx < toX(outNow)) {
                    rangeDrag_ = 3;
                } else {
                    rangeDrag_ = 0;
                }
                rangeGrab_ = toT(mx) - playback.in;
            }
            if (ImGui::IsItemActive() && rangeDrag_ != 0) {
                const double t = toT(mx);
                const double length = outNow - playback.in;
                const bool together = rangeDrag_ == 3 || ImGui::GetIO().KeyShift;
                if (together) {
                    const double start = std::clamp(rangeDrag_ == 2 ? t - length : (rangeDrag_ == 1 ? t : t - rangeGrab_), 0.0, std::max(duration - length, 0.0));
                    playback.in = start;
                    const double end = start + length;
                    playback.out = end >= duration - period * 0.01 ? 0.0 : end;
                } else if (rangeDrag_ == 1) {
                    playback.in = std::clamp(t, 0.0, std::max(outNow - period, 0.0));
                } else {
                    const double end = std::clamp(t, playback.in + period, duration);
                    playback.out = end >= duration - period * 0.01 ? 0.0 : end;
                }
            }
            if (!ImGui::IsItemActive()) {
                rangeDrag_ = 0;
            }
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const float x0 = toX(playback.in);
            const float x1 = toX(playback.out > 0.0 ? std::min(playback.out, duration) : duration);
            draw->AddRectFilled(at, ImVec2(at.x + width, at.y + height), IM_COL32(30, 30, 34, 255), 3.0f);
            draw->AddRectFilled(ImVec2(x0, at.y), ImVec2(x1, at.y + height), ImGui::GetColorU32(ui::kAccentDim), 3.0f);
            draw->AddRectFilled(ImVec2(x0 - 2.0f, at.y), ImVec2(x0 + 2.0f, at.y + height), ImGui::GetColorU32(ui::kAccent));
            draw->AddRectFilled(ImVec2(x1 - 2.0f, at.y), ImVec2(x1 + 2.0f, at.y + height), ImGui::GetColorU32(ui::kAccent));
            const float px = toX(position);
            draw->AddLine(ImVec2(px, at.y - 1.0f), ImVec2(px, at.y + height + 1.0f), IM_COL32(255, 255, 255, 230), 2.0f);
            if (hovered && rangeDrag_ == 0) {
                ImGui::SetTooltip("%s", tr("Drag the edges to set In and Out. Drag the middle, or hold Shift, to move both together."));
            }
        }
        const double zero = 0.0;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        ImGui::DragScalar(trId("In point", "playIn"), ImGuiDataType_Double, &playback.in, 0.01f, &zero, &duration, "%.2f s");
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Set here", "playSetIn"))) {
            playback.in = position;
        }
        ImGui::SetItemTooltip("%s", tr("Set from position"));
        double outShown = playback.out > 0.0 ? std::min(playback.out, duration) : duration;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ImGui::DragScalar(trId("Out point", "playOut"), ImGuiDataType_Double, &outShown, 0.01f, &zero, &duration, "%.2f s")) {
            playback.out = outShown >= duration - period * 0.01 ? 0.0 : outShown;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Set here", "playSetOut"))) {
            playback.out = position >= duration - period * 0.01 ? 0.0 : position;
        }
        ImGui::SetItemTooltip("%s", tr("Set from position"));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Cue points"));
        ImGui::SetItemTooltip("%s", tr("Cue points can also be jumped to with MIDI, OSC and DMX as Layer / Cue point 1 to 8."));
        for (int cue = 0; cue < kCuePoints; ++cue) {
            ImGui::SameLine();
            ImGui::PushID(cue);
            double& at = playback.cues[static_cast<size_t>(cue)];
            const bool set = at >= 0.0;
            const bool pauseMark = set && (playback.pauseCues & (1u << cue)) != 0;
            if (set) {
                ImGui::PushStyleColor(ImGuiCol_Button, ui::kAccentDim);
            }
            char label[8];
            std::snprintf(label, sizeof(label), pauseMark ? "%d||" : "%d", cue + 1);
            if (ImGui::Button(label, ImVec2(ui::px(26.0f), 0.0f))) {
                if (set) {
                    player.scrubTo(std::min(at, duration));
                } else {
                    at = position;
                }
            }
            if (set) {
                ImGui::PopStyleColor();
                ImGui::SetItemTooltip(tr("Cue %d at %s. Click to jump there, right click to move or remove it."), cue + 1, timecodeText(at).c_str());
            } else {
                ImGui::SetItemTooltip("%s", tr("Empty cue point. Click to set it at the current spot."));
            }
            if (ImGui::BeginPopupContextItem("##cueMenu")) {
                if (ImGui::MenuItem(tr("Set here"))) {
                    at = position;
                }
                if (ImGui::MenuItem(tr("Pause here"), nullptr, pauseMark, set)) {
                    playback.pauseCues = static_cast<std::uint8_t>(playback.pauseCues ^ (1u << cue));
                }
                ImGui::SetItemTooltip("%s", tr("The clip stops at this cue point when it plays forward and waits until you press Continue or send Layer / Continue after a pause mark."));
                if (ImGui::MenuItem(tr("Remove"), nullptr, false, set)) {
                    at = kCueUnset;
                    playback.pauseCues = static_cast<std::uint8_t>(playback.pauseCues & ~(1u << cue));
                }
                ImGui::EndPopup();
            }
            ImGui::PopID();
        }
        if (player.heldAtPause()) {
            ImGui::TextColored(ui::kAccent, "%s", tr("Waiting at a pause mark"));
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Continue"))) {
                player.resumeFromPause();
            }
        }
        {
            const char* inputs[kClipTimecodeInputs + 1] = {tr("Off"), tr("Timecode 1"), tr("Timecode 2")};
            int input = std::clamp(playback.timecode, 0, kClipTimecodeInputs);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
            if (ImGui::Combo(trId("Follow timecode", "playTimecode"), &input, inputs, kClipTimecodeInputs + 1)) {
                playback.timecode = input;
            }
            ImGui::SetItemTooltip("%s", tr("Timecode 1 is the timecode of the Sync window (LTC, MTC or network). Timecode 2 is the second LTC input. The clip jumps to the spot that matches the timecode and plays on from there."));
            if (playback.timecode > 0) {
                const double maxOffset = kMaxTimecodeOffset;
                const double noOffset = 0.0;
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
                ImGui::DragScalar(trId("Starts at timecode", "playTcOffset"), ImGuiDataType_Double, &playback.timecodeOffset, 0.04f, &noOffset, &maxOffset, "%.2f s");
                ImGui::SameLine();
                const bool haveNow = playback.timecode == 1 ? sync_.timecodeActive() : sync_.ltc2Tracker().running();
                ImGui::BeginDisabled(!haveNow);
                if (ImGui::SmallButton(trId("Now", "playTcNow"))) {
                    playback.timecodeOffset = playback.timecode == 1 ? sync_.timecodeSeconds() : sync_.ltc2Tracker().position();
                }
                ImGui::EndDisabled();
                ImGui::SetItemTooltip("%s", tr("Takes the timecode that runs now as the start of the clip."));
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
                ImGui::SliderInt(trId("Delay in frames", "playTcDelay"), &playback.timecodeDelay, -kMaxTimecodeDelayFrames, kMaxTimecodeDelayFrames);
                ImGui::SetItemTooltip("%s", tr("Moves the clip against the timecode, for example to make up for the delay of a projector or LED processor."));
            }
        }
        playback.in = std::clamp(playback.in, 0.0, std::max(duration - period, 0.0));
        if (playback.out > 0.0 && playback.out < playback.in + period) {
            playback.out = std::min(playback.in + period, duration);
        }

        const char* loops[kLoopModeCount] = {tr("Loop"), tr("Ping-pong"), tr("Once, hold last frame"), tr("Once, then disappear"), tr("Random jumps")};
        int loop = static_cast<int>(playback.loop);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ImGui::Combo(trId("Loop mode", "playLoop"), &loop, loops, kLoopModeCount)) {
            playback.loop = static_cast<LoopMode>(std::clamp(loop, 0, kLoopModeCount - 1));
        }
        if (playback.loop == LoopMode::Loop) {
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
            ui::sliderFloat(trId("Loop crossfade", "playLoopFade"), &playback.loopFade, 0.0f, kMaxLoopFade, tr("%.1f s"));
            ImGui::SetItemTooltip("%s", tr("Blends the end of the clip into its start so the loop does not jump. For video files that play forward. 0 turns it off."));
        }
        if (playback.loop == LoopMode::Random) {
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
            ui::sliderFloat(trId("Jump every", "playRandomBeats"), &playback.randomBeats, kMinRandomBeats, kMaxRandomBeats, tr("%.2f beats"), ImGuiSliderFlags_Logarithmic);
            ImGui::SetItemTooltip("%s", tr("The play head jumps to a random place this often and plays on from there at the clip speed."));
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
            float distance = playback.randomDistance * 100.0f;
            if (ui::sliderFloat(trId("Jump distance", "playRandomDistance"), &distance, 0.0f, 100.0f, "%.0f %%")) {
                playback.randomDistance = std::clamp(distance / 100.0f, 0.0f, 1.0f);
            }
            ImGui::SetItemTooltip("%s", tr("How far a jump may go, as a share of the range from In to Out. At 100 percent it can land anywhere."));
        }

        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        ui::speedSlider(trId("Clip speed", "playSpeed"), &playback.speed, kMinPlaySpeed, kMaxPlaySpeed);
        ImGui::SetItemTooltip("%s", tr("Fine between 0 and 2, faster above that, up to 10 times. Double click sets 1."));
        ImGui::SetItemTooltip("%s", tr("Negative values play the clip backwards. Backwards playback decodes short pieces in advance, videos with long keyframe intervals need more processor time and memory for it. A clip that runs in several layers shares one decoder."));
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Reverse", "playReverse"))) {
            playback.speed = playback.speed == 0.0f ? -1.0f : -playback.speed;
        }

        std::array<std::string, kSyncBeatChoices> beatLabels;
        for (int i = 0; i < kSyncBeatChoices; ++i) {
            const float beats = syncBeatsChoice(i);
            char text[24];
            std::snprintf(text, sizeof(text), "%g", beats);
            beatLabels[static_cast<size_t>(i)] = i == 0 ? std::string(tr("Off")) : std::string(text);
        }
        const int beatIndex = syncBeatsIndex(playback.syncBeats);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ui::beginCombo(trId("Clip length in beats", "playBeats"), beatLabels[static_cast<size_t>(beatIndex)].c_str())) {
            for (int i = 0; i < kSyncBeatChoices; ++i) {
                if (ImGui::Selectable(beatLabels[static_cast<size_t>(i)].c_str(), i == beatIndex)) {
                    playback.syncBeats = syncBeatsChoice(i);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Plays the range from In to Out in exactly this many beats and follows the tempo of the deck. Off plays the clip at its own speed."));

        if (playback.syncBeats <= 0.0f && playback.speed != 0.0f) {
            const double range = std::max((playback.out > 0.0 ? std::min(playback.out, duration) : duration) - playback.in, period);
            double seconds = range / std::fabs(static_cast<double>(playback.speed));
            const double shortest = range / static_cast<double>(kMaxPlaySpeed);
            const double longest = range * 100.0;
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
            if (ImGui::DragScalar(trId("Duration", "playDuration"), ImGuiDataType_Double, &seconds, 0.02f, &shortest, &longest, "%.2f s") && seconds > 0.0) {
                const float sign = playback.speed < 0.0f ? -1.0f : 1.0f;
                playback.speed = sign * std::clamp(static_cast<float>(range / seconds), 0.01f, kMaxPlaySpeed);
            }
            ImGui::SetItemTooltip("%s", tr("How long one run from In to Out takes. Changing it sets the clip speed."));
        }

        if (!playback.isDefault() && ImGui::SmallButton(trId("Reset playback", "playReset"))) {
            playback = ClipPlayback{};
        }
    }
}

namespace {

const char* followKindLabel(FollowKind kind, bool layerLevel) {
    switch (kind) {
    case FollowKind::Inherit:
        return tr("Layer setting");
    case FollowKind::Hold:
        return layerLevel ? tr("Off") : tr("Do nothing");
    case FollowKind::Next:
        return tr("Next clip");
    case FollowKind::Previous:
        return tr("Previous clip");
    case FollowKind::Random:
        return tr("Random clip");
    case FollowKind::First:
        return tr("First clip");
    case FollowKind::Last:
        return tr("Last clip");
    case FollowKind::Target:
        return tr("Clip number");
    case FollowKind::Bag:
        return tr("Shuffle, every clip once");
    }
    return "";
}

const char* followTimeLabel(FollowTime time) {
    switch (time) {
    case FollowTime::End:
        return tr("End of clip");
    case FollowTime::Beats:
        return tr("Beats");
    case FollowTime::Frames:
        return tr("Clip frames");
    }
    return "";
}

void drawFollowEditor(FollowAction& follow, bool layerLevel) {
    const int firstKind = layerLevel ? static_cast<int>(FollowKind::Hold) : static_cast<int>(FollowKind::Inherit);
    if (layerLevel && follow.kind == FollowKind::Inherit) {
        follow.kind = FollowKind::Hold;
    }
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
    if (ui::beginCombo(tr("Then play"), followKindLabel(follow.kind, layerLevel))) {
        for (int k = firstKind; k < kFollowKindCount; ++k) {
            const FollowKind kind = static_cast<FollowKind>(k);
            if (ImGui::Selectable(followKindLabel(kind, layerLevel), follow.kind == kind)) {
                follow.kind = kind;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", layerLevel ? tr("Works for every clip that has no follow action of its own.") : tr("What the layer plays next, and when. Empty cells are skipped. Layer setting uses the layer autopilot."));
    if (!follow.active()) {
        return;
    }
    if (follow.kind == FollowKind::Target) {
        int number = follow.target + 1;
        if (ui::sliderInt(tr("Clip number"), &number, 1, kColumnCount, "%d")) {
            follow.target = std::clamp(number - 1, 0, kColumnCount - 1);
        }
    }
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
    if (ui::beginCombo(tr("After"), followTimeLabel(follow.time))) {
        for (int t = 0; t < kFollowTimeCount; ++t) {
            const FollowTime time = static_cast<FollowTime>(t);
            if (ImGui::Selectable(followTimeLabel(time), follow.time == time)) {
                follow.time = time;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", follow.time == FollowTime::End ? tr("The end is one full run through the range from In to Out, ping-pong counts each direction. Only video clips have an end.") : tr("Clip frames count at the frame rate of a video and at 30 a second for other clips, in layer time."));
    if (follow.time != FollowTime::End) {
        const int high = follow.time == FollowTime::Beats ? 128 : kMaxFollowAmount;
        ui::sliderInt(follow.time == FollowTime::Beats ? tr("Beats") : tr("Clip frames"), &follow.amount, 1, high, "%d");
    }
    ui::sliderInt(tr("Repeats"), &follow.repeats, 1, kMaxFollowRepeats, "%d");
    ImGui::SetItemTooltip("%s", tr("How often the time or the run through the clip repeats before the action fires."));
    follow = clampedFollow(follow, kColumnCount);
}

const char* gridLabel(int grid) {
    switch (grid) {
    case static_cast<int>(QuantizeGrid::Off):
        return tr("Off");
    case static_cast<int>(QuantizeGrid::Beat):
        return tr("Beat");
    case static_cast<int>(QuantizeGrid::Bar):
        return tr("Bar");
    case static_cast<int>(QuantizeGrid::TwoBars):
        return tr("2 bars");
    case static_cast<int>(QuantizeGrid::FourBars):
        return tr("4 bars");
    case static_cast<int>(QuantizeGrid::EightBars):
        return tr("8 bars");
    case static_cast<int>(QuantizeGrid::SixteenBars):
        return tr("16 bars");
    case static_cast<int>(QuantizeGrid::ThirtyTwoBars):
        return tr("32 bars");
    default:
        break;
    }
    return tr("Deck setting");
}

}

void App::drawTransportControls(Layer& layer, int column) {
    if (column < 0 || column >= kColumnCount) {
        return;
    }
    ClipTransport& transport = layer.transport[static_cast<size_t>(column)];
    ImGui::PushID("transport");
    if (ui::section(tr("Transport"))) {
        const char* modeLabels[kTriggerModeCount] = {tr("Normal"), tr("Toggle"), tr("Piano")};
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ui::beginCombo(tr("Trigger mode"), modeLabels[static_cast<int>(transport.mode)])) {
            for (int m = 0; m < kTriggerModeCount; ++m) {
                if (ImGui::Selectable(modeLabels[m], static_cast<int>(transport.mode) == m)) {
                    transport.mode = static_cast<TriggerMode>(m);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Normal starts the clip at every click or press. Toggle stops it with the next press. Piano plays it only while the pad, key or mouse button is held."));
        const char* startLabels[kStartModeCount] = {tr("Restart"), tr("Continue"), tr("Pick up"), tr("Relative pick up")};
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ui::beginCombo(tr("Start mode"), startLabels[static_cast<int>(transport.start)])) {
            for (int s = 0; s < kStartModeCount; ++s) {
                if (ImGui::Selectable(startLabels[s], static_cast<int>(transport.start) == s)) {
                    transport.start = static_cast<StartMode>(s);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Restart plays the clip from its start position at every trigger. Continue leaves a clip alone that already plays on the layer. Pick up goes on where the clip was when another clip took over. Relative pick up goes on as if the clip had kept playing in the background."));
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ui::beginCombo(tr("Quantize"), gridLabel(transport.quantize))) {
            for (int g = kTransportGridInherit; g < kQuantizeGridCount; ++g) {
                if (ImGui::Selectable(gridLabel(g), transport.quantize == g)) {
                    transport.quantize = g;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Launch quantize for this clip alone. Deck setting uses the one from the toolbar."));
        ImGui::Checkbox(tr("Ignore column trigger"), &transport.ignoreColumn);
        ImGui::SetItemTooltip("%s", tr("Column triggers skip this clip. Clicking or pressing the clip itself still starts it."));
        const char* targetLabels[kClipTargetCount] = {tr("Own layer"), tr("Selected layer"), tr("First free layer")};
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (layer.guestOf[static_cast<size_t>(column)] != 0) {
            ImGui::TextDisabled("%s", tr("This clip is a guest from another layer and goes away when it stops."));
        } else if (ui::beginCombo(tr("Plays on"), targetLabels[static_cast<int>(transport.target)])) {
            for (int t = 0; t < kClipTargetCount; ++t) {
                if (ImGui::Selectable(targetLabels[t], static_cast<int>(transport.target) == t)) {
                    transport.target = static_cast<ClipTarget>(t);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Own layer plays the clip where it is. Selected layer and First free layer put a copy into an empty cell of that layer for as long as it plays, which works well with Piano. When that layer has no empty cell, the clip plays on its own layer."));
        {
            const int clip = layer.cells[static_cast<size_t>(column)];
            const std::vector<ClipDef>& library = clipLibrary();
            if (clip >= 0 && clip < static_cast<int>(library.size()) && library[static_cast<size_t>(clip)].isRoute()) {
                ImGui::Checkbox(tr("Follow the opacity and bypass of the source"), &transport.routeFollow);
                ImGui::SetItemTooltip("%s", tr("Off: the routed picture shows even when its layer or group is at opacity 0 or bypassed. On: it fades and switches off with it."));
            }
        }
        ImGui::Checkbox(tr("Persistent on every deck"), &transport.persistent);
        ImGui::SetItemTooltip("%s", tr("The clip stays in its cell on every deck where that cell is empty and plays on when the deck changes."));
    }
    if (ui::section(tr("Clip mixing"))) {
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ui::beginCombo(tr("Clip blend mode"), transport.blend < 0 ? tr("Layer setting") : tr(blendName(transport.blend)))) {
            if (ImGui::Selectable(tr("Layer setting"), transport.blend < 0)) {
                transport.blend = kClipInherit;
            }
            for (int b = 0; b < BlendModeCount; ++b) {
                if (ImGui::Selectable(tr(blendName(b)), transport.blend == b)) {
                    transport.blend = b;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("While this clip plays, the layer mixes with this blend mode instead of its own."));
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ui::beginCombo(tr("Clip transition"), transport.transition < 0 ? tr("Layer setting") : tr(transitionName(transport.transition)))) {
            if (ImGui::Selectable(tr("Layer setting"), transport.transition < 0)) {
                transport.transition = kClipInherit;
            }
            for (int t = 0; t < TransitionTypeCount; ++t) {
                if (ImGui::Selectable(tr(transitionName(t)), transport.transition == t)) {
                    transport.transition = t;
                }
            }
            ImGui::EndCombo();
        }
        bool ownSeconds = transport.transitionSeconds >= 0.0f;
        if (ImGui::Checkbox(tr("Own transition time"), &ownSeconds)) {
            transport.transitionSeconds = ownSeconds ? std::max(layer.transitionSeconds, 0.5f) : kClipSecondsInherit;
        }
        if (ownSeconds) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.6f);
            ui::sliderFloat("##clipTransitionSeconds", &transport.transitionSeconds, 0.0f, kMaxLayerTransitionSeconds, "%.2f s", ImGuiSliderFlags_Logarithmic);
        }
        ImGui::SetItemTooltip("%s", tr("The transition into this clip. Layer setting uses the transition of the layer."));
        ImGui::Checkbox(tr("Mute the sound of this clip"), &transport.muteAudio);
        ImGui::Checkbox(tr("Hide the picture of this clip"), &transport.hideVideo);
        ImGui::SetItemTooltip("%s", tr("The clip keeps playing, so its sound goes on, but its picture is not mixed into the layer."));
        ImGui::Checkbox(tr("Skip the effects of the layer"), &transport.skipLayerFx);
        ImGui::SetItemTooltip("%s", tr("While this clip plays, the effects of its layer are left out. The effects of the clip itself, of the group and of the master still run."));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Channels"));
        struct ChannelButton {
            const char* label;
            bool* off;
            const char* tip;
        };
        const ChannelButton channels[] = {
            {"R", &transport.redOff, tr("Red of this clip. Off takes the red out of its picture.")},
            {"G", &transport.greenOff, tr("Green of this clip. Off takes the green out of its picture.")},
            {"B", &transport.blueOff, tr("Blue of this clip. Off takes the blue out of its picture.")},
            {"A", &transport.alphaOff, tr("Transparency of this clip. Off shows the clip as if it had no transparent areas.")},
        };
        for (const ChannelButton& channel : channels) {
            ImGui::SameLine();
            bool on = !*channel.off;
            if (ui::toggleButton(channel.label, on)) {
                *channel.off = !on;
            }
            ImGui::SetItemTooltip("%s", channel.tip);
        }
        int alphaType = transport.straightAlpha ? 1 : 0;
        const char* alphaLabels[2] = {tr("Premultiplied"), tr("Straight")};
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ui::beginCombo(tr("Alpha type"), alphaLabels[alphaType])) {
            for (int a = 0; a < 2; ++a) {
                if (ImGui::Selectable(alphaLabels[a], alphaType == a)) {
                    transport.straightAlpha = a == 1;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Try Straight when soft edges show a seam."));
    }
    const int layerIndex = static_cast<int>(&layer - engine_.comp.layers.data());
    if (layerIndex >= 0 && layerIndex < kLayerCount && layer.activeColumn == column && ui::section(tr("Beat loop"))) {
        const float looping = engine_.beatLoopBeats(layerIndex);
        const float sizes[] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f};
        const char* labels[] = {"1/4", "1/2", "1", "2", "4", "8"};
        for (int i = 0; i < 6; ++i) {
            if (i > 0) {
                ImGui::SameLine();
            }
            const bool on = looping == sizes[i];
            if (on) {
                ImGui::PushStyleColor(ImGuiCol_Button, ui::kAccent);
            }
            if (ImGui::SmallButton(labels[i])) {
                if (on) {
                    engine_.stopBeatLoop(layerIndex);
                } else {
                    engine_.startBeatLoop(layerIndex, sizes[i], beatLoopCatchUp_);
                }
            }
            if (on) {
                ImGui::PopStyleColor();
            }
        }
        ImGui::Checkbox(tr("Catch up"), &beatLoopCatchUp_);
        ImGui::SetItemTooltip("%s", tr("Repeats the last beats of the clip until you press the button again. With Catch up the clip then goes on where it would be without the loop, otherwise it goes on from the loop."));
        if (looping > 0.0f && ImGui::SmallButton(tr("End the loop"))) {
            engine_.stopBeatLoop(layerIndex);
        }
    }
    if (ui::section(tr("Follow action"))) {
        ImGui::PushID("clipFollow");
        drawFollowEditor(transport.follow, false);
        ImGui::PopID();
        if (!transport.isDefault() && ImGui::SmallButton(tr("Reset transport"))) {
            transport = ClipTransport{};
        }
    }
    if (ui::section(tr("Layer autopilot"))) {
        ImGui::PushID("layerFollow");
        drawFollowEditor(layer.autopilot, true);
        ImGui::PopID();
        unsigned int seed = engine_.comp.autopilotSeed;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ImGui::InputScalar(tr("Random seed"), ImGuiDataType_U32, &seed)) {
            engine_.comp.autopilotSeed = static_cast<std::uint32_t>(seed);
        }
        ImGui::SetItemTooltip("%s", tr("The same seed gives the same random order after the same start. It is saved in the preset."));
    }
    if (ui::section(tr("Column autopilot"))) {
        ImGui::PushID("compPilot");
        drawColumnPilot(engine_.comp.columnPilot, false);
        ImGui::PopID();
    }
    ImGui::PopID();
}

void App::drawColumnPilot(ColumnPilot& pilot, bool group) {
    ImGui::Checkbox(tr("Play the columns by themselves"), &pilot.on);
    ImGui::SetItemTooltip("%s", group ? tr("Starts the columns one after another, only on the layers of this group.") : tr("Starts the columns one after another on all layers, like a column trigger."));
    ImGui::BeginDisabled(!pilot.on);
    const char* orders[kPilotOrderCount] = {tr("Next"), tr("Previous"), tr("Random"), tr("Random, not the same"), tr("Random, each once")};
    int order = static_cast<int>(pilot.order);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
    if (ImGui::Combo(tr("Order"), &order, orders, kPilotOrderCount)) {
        pilot.order = static_cast<PilotOrder>(std::clamp(order, 0, kPilotOrderCount - 1));
    }
    const char* timings[kPilotTimingCount] = {tr("Seconds"), tr("Beats"), tr("Longest clip"), tr("Shortest clip"), tr("Top clip"), tr("Bottom clip"), tr("Clip of one layer")};
    int timing = static_cast<int>(pilot.timing);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
    if (ImGui::Combo(tr("Change after"), &timing, timings, kPilotTimingCount)) {
        pilot.timing = static_cast<PilotTiming>(std::clamp(timing, 0, kPilotTimingCount - 1));
    }
    ImGui::SetItemTooltip("%s", tr("Longest, Shortest, Top and Bottom clip wait until that video has played once from In to Out. A column without a video uses the beats."));
    if (pilot.timing == PilotTiming::ClipLayer) {
        int master = pilot.masterLayer + 1;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        if (ImGui::SliderInt(tr("Lead layer"), &master, 1, kLayerCount)) {
            pilot.masterLayer = std::clamp(master - 1, 0, kLayerCount - 1);
        }
        ImGui::SetItemTooltip("%s", tr("The columns change when the video on this layer has played once. The other layers follow it."));
    }
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
    if (pilot.timing == PilotTiming::Seconds) {
        ImGui::DragFloat(tr("Seconds"), &pilot.seconds, 0.1f, kMinPilotSeconds, kMaxPilotSeconds, "%.1f s", ImGuiSliderFlags_AlwaysClamp);
    } else {
        ImGui::DragFloat(tr("Beats"), &pilot.beats, 0.25f, kMinPilotBeats, kMaxPilotBeats, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    }
    ImGui::Checkbox(tr("Start again after the last column"), &pilot.loop);
    if (ImGui::TreeNode(tr("Rules per column"))) {
        ImGui::TextWrapped("%s", tr("What happens after a column and how long it stays. Default follows the order above. Length 0 uses the time above."));
        const char* actions[kPilotActionCount] = {tr("Default"), tr("Next"), tr("Previous"), tr("First"), tr("Last"), tr("Random"), tr("Go to column"), tr("Stay")};
        const int columns = std::clamp(engine_.comp.columnCount, 1, kPilotColumns);
        if (ImGui::BeginTable("##pilotRules", 4, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0.0f, ui::px(220.0f)))) {
            ImGui::TableSetupColumn(tr("Column"), ImGuiTableColumnFlags_WidthFixed, ui::px(60.0f));
            ImGui::TableSetupColumn(tr("Then"));
            ImGui::TableSetupColumn(tr("Target"), ImGuiTableColumnFlags_WidthFixed, ui::px(70.0f));
            ImGui::TableSetupColumn(tr("Length"), ImGuiTableColumnFlags_WidthFixed, ui::px(90.0f));
            ImGui::TableHeadersRow();
            for (int c = 0; c < columns; ++c) {
                const auto at = static_cast<size_t>(c);
                ImGui::PushID(c);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%d", c + 1);
                ImGui::TableNextColumn();
                int action = pilot.actions[at];
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::Combo("##action", &action, actions, kPilotActionCount)) {
                    pilot.actions[at] = static_cast<std::uint8_t>(std::clamp(action, 0, kPilotActionCount - 1));
                }
                ImGui::TableNextColumn();
                if (static_cast<PilotAction>(pilot.actions[at]) == PilotAction::Goto) {
                    int target = pilot.targets[at] + 1;
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::InputInt("##target", &target, 0, 0)) {
                        pilot.targets[at] = static_cast<std::uint8_t>(std::clamp(target, 1, columns) - 1);
                    }
                }
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-FLT_MIN);
                float length = pilot.beatsAt[at];
                if (ImGui::DragFloat("##length", &length, 0.25f, 0.0f, kMaxPilotBeats, pilot.timing == PilotTiming::Seconds ? "%.1f s" : "%.2f b", ImGuiSliderFlags_AlwaysClamp)) {
                    pilot.beatsAt[at] = length;
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        ImGui::TreePop();
    }
    ImGui::EndDisabled();
}

void App::assignClipToSelectedCell(int clip) {
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || clip >= static_cast<int>(library.size())) {
        return;
    }
    selectedLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    selectedColumn_ = std::clamp(selectedColumn_, 0, kColumnCount - 1);
    if (refuseHeldCell(engine_.comp.layers[static_cast<size_t>(selectedLayer_)], selectedColumn_)) {
        return;
    }
    engine_.comp.layers[static_cast<size_t>(selectedLayer_)].setCell(static_cast<size_t>(selectedColumn_), clip);
    engine_.trigger(selectedLayer_, selectedColumn_);
    toast(library[static_cast<size_t>(clip)].name + "  >  " + ui::cellLabel(selectedLayer_, selectedColumn_));
}

void App::assignClipToFreeCell(int clip, int layer) {
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || clip >= static_cast<int>(library.size()) || layer < 0 || layer >= kLayerCount) {
        return;
    }
    Layer& target = engine_.comp.layers[static_cast<size_t>(layer)];
    for (int c = 0; c < kColumnCount; ++c) {
        if (target.cells[static_cast<size_t>(c)] < 0) {
            target.setCell(static_cast<size_t>(c), clip);
            selectedLayer_ = layer;
            selectedColumn_ = c;
            engine_.trigger(layer, c);
            toast(library[static_cast<size_t>(clip)].name + "  >  " + ui::cellLabel(layer, c));
            return;
        }
    }
    toast(tr("This layer has no free cell"));
}

void App::addEffectToLayer(int effect, int layer) {
    const std::vector<EffectDef>& library = effectLibrary();
    if (effect < 0 || effect >= static_cast<int>(library.size()) || layer < 0 || layer >= kLayerCount) {
        return;
    }
    Layer& target = engine_.comp.layers[static_cast<size_t>(layer)];
    bool free = false;
    for (const EffectSlot& slot : target.fx) {
        free = free || slot.effect < 0;
    }
    if (!free) {
        target.fx.grow();
    }
    for (EffectSlot& slot : target.fx) {
        if (slot.effect < 0) {
            setEffect(slot, effect);
            selectedLayer_ = layer;
            toast(library[static_cast<size_t>(effect)].name + "  >  " + tr("Layer ") + std::to_string(layer + 1));
            return;
        }
    }
    toast(tr("All effect slots are used"));
}

void App::addEffectToMaster(int effect) {
    const std::vector<EffectDef>& library = effectLibrary();
    if (effect < 0 || effect >= static_cast<int>(library.size())) {
        return;
    }
    bool free = false;
    for (const EffectSlot& slot : engine_.comp.master.fx) {
        free = free || slot.effect < 0;
    }
    if (!free) {
        engine_.comp.master.fx.grow();
    }
    for (EffectSlot& slot : engine_.comp.master.fx) {
        if (slot.effect < 0) {
            setEffect(slot, effect);
            toast(library[static_cast<size_t>(effect)].name + "  >  " + tr("Master"));
            return;
        }
    }
    toast(tr("All effect slots are used"));
}

unsigned int App::clipThumbnailTexture(int clip, std::string* officialName) {
    const unsigned int custom = customThumbTexture(clip);
    if (custom != 0) {
        return custom;
    }
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip >= 0 && static_cast<size_t>(clip) < library.size() && plugins_) {
        const ClipDef& def = library[static_cast<size_t>(clip)];
        if (def.kind == ClipKind::PluginSource) {
            const unsigned int texture = pluginpreviews::frameSlotTexture(*plugins_, def.sceneIndex, officialName);
            if (texture != 0) {
                return texture;
            }
        }
    }
    return engine_.clipThumbnail(clip);
}

namespace {

struct SourceCard {
    const char* kind = nullptr;
    std::string target;
    const char* hint = nullptr;
    ImU32 color = 0;
    int icon = 0;
};

std::string translatedTarget(const std::string& name) {
    std::string rest = name;
    for (const char* prefix : {"Route: ", "Feedback: "}) {
        if (rest.rfind(prefix, 0) == 0) {
            rest = rest.substr(std::char_traits<char>::length(prefix));
        }
    }
    const std::pair<const char*, const char*> words[] = {{"Layer group ", tr("Layer group")}, {"Layer ", tr("Layer")}, {"Group ", tr("Group")}};
    for (const auto& [word, label] : words) {
        if (rest.rfind(word, 0) == 0) {
            return std::string(label) + " " + rest.substr(std::char_traits<char>::length(word));
        }
    }
    if (rest == "Master") {
        return tr("Master");
    }
    return rest;
}

bool sourceCard(const ClipDef& clip, SourceCard& card) {
    const auto number = [&clip]() {
        const size_t space = clip.name.find_last_of(' ');
        return space == std::string::npos ? std::string() : clip.name.substr(space + 1);
    };
    if (clip.kind == ClipKind::SpoutSource) {
        card = SourceCard{tr("SPOUT IN"), std::string(tr("Input")) + " " + number(), tr("Picture another program sends over Spout"), IM_COL32(70, 205, 125, 255), 0};
        return true;
    }
    if (clip.kind == ClipKind::NdiSource) {
        card = SourceCard{tr("NDI IN"), std::string(tr("Input")) + " " + number(), tr("Picture from the network over NDI"), IM_COL32(60, 200, 210, 255), 0};
        return true;
    }
    if (clip.kind == ClipKind::StreamSource) {
        card = SourceCard{tr("STREAM IN"), std::string(tr("Input")) + " " + number(), tr("Live stream from a URL"), IM_COL32(120, 160, 255, 255), 0};
        return true;
    }
    if (clip.kind != ClipKind::RouteSource) {
        return false;
    }
    const size_t at = static_cast<size_t>(clip.sceneIndex);
    if (at >= routing::clipSources().size()) {
        return false;
    }
    const routing::Source& source = routing::clipSources()[at];
    if (source.kind == routing::SourceKind::Below) {
        card = SourceCard{tr("EFFECT CLIP"), tr("Layers below"), tr("Effects on this cell change everything under it"), IM_COL32(185, 115, 255, 255), 3};
    } else if (source.previousFrame) {
        card = SourceCard{tr("FEEDBACK"), translatedTarget(clip.name), tr("Last frame of it, for trails and echoes"), IM_COL32(255, 150, 60, 255), 2};
    } else {
        card = SourceCard{tr("ROUTE"), translatedTarget(clip.name), tr("Live picture of it, this frame"), IM_COL32(80, 170, 255, 255), 1};
    }
    return true;
}

void drawSourceCard(ImDrawList* draw, const ImVec2& min, const ImVec2& max, const SourceCard& card) {
    const float width = max.x - min.x;
    const float height = max.y - min.y;
    draw->AddRectFilled(min, max, IM_COL32(14, 15, 20, 235), 3.0f);
    const ImU32 soft = (card.color & 0x00FFFFFFu) | 0x30000000u;
    draw->AddRectFilledMultiColor(min, max, soft, IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), soft);
    draw->AddRectFilled(min, ImVec2(min.x + 4.0f, max.y), card.color);
    ImFont* font = ImGui::GetFont();
    const float small = ImGui::GetFontSize() * 0.78f;
    const float big = std::min(ImGui::GetFontSize() * 1.55f, height * 0.32f);
    const float left = min.x + 10.0f;
    draw->AddText(font, small, ImVec2(left, min.y + 5.0f), card.color, card.kind);
    draw->PushClipRect(min, max, true);
    draw->AddText(font, big, ImVec2(left, min.y + 5.0f + small + 2.0f), IM_COL32(245, 245, 250, 255), card.target.c_str());
    draw->AddText(font, small, ImVec2(left, max.y - small - 5.0f), IM_COL32(190, 190, 200, 255), card.hint, nullptr, width - 14.0f);
    draw->PopClipRect();
    const float r = std::min(width, height) * 0.13f;
    const ImVec2 c(max.x - r - 8.0f, min.y + r + 8.0f);
    if (card.icon == 1) {
        draw->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r * 0.6f, c.y), card.color, 2.5f);
        draw->AddTriangleFilled(ImVec2(c.x + r, c.y), ImVec2(c.x + r * 0.35f, c.y - r * 0.55f), ImVec2(c.x + r * 0.35f, c.y + r * 0.55f), card.color);
    } else if (card.icon == 2) {
        draw->PathArcTo(c, r * 0.8f, 0.6f, 5.6f, 20);
        draw->PathStroke(card.color, 0, 2.5f);
        const ImVec2 tip(c.x + r * 0.8f * std::cos(0.6f), c.y + r * 0.8f * std::sin(0.6f));
        draw->AddTriangleFilled(ImVec2(tip.x + r * 0.45f, tip.y - r * 0.1f), ImVec2(tip.x - r * 0.35f, tip.y - r * 0.25f), ImVec2(tip.x + r * 0.05f, tip.y + r * 0.5f), card.color);
    } else if (card.icon == 3) {
        for (int i = 0; i < 3; ++i) {
            const float y = c.y - r * 0.6f + static_cast<float>(i) * r * 0.6f;
            draw->AddRectFilled(ImVec2(c.x - r, y - r * 0.18f), ImVec2(c.x + r, y + r * 0.18f), i == 0 ? card.color : IM_COL32(150, 150, 165, 255), 2.0f);
        }
    } else {
        draw->AddCircle(c, r * 0.8f, card.color, 20, 2.5f);
        draw->AddCircleFilled(c, r * 0.3f, card.color, 12);
    }
}

}

void App::drawClipTile(int index, const ImVec2& size) {
    const std::vector<ClipDef>& library = clipLibrary();
    const ClipDef& clip = library[static_cast<size_t>(index)];
    ImGui::PushID(index);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    if (index == g_browserProbe.clip) {
        g_browserProbe.clipX = pos.x + size.x * 0.5f;
        g_browserProbe.clipY = pos.y + size.y * 0.5f;
    }
    const bool clicked = ImGui::InvisibleButton("clip", size);
    const bool hovered = ImGui::IsItemHovered();
    const bool selected = selectedLibraryClip_ == index;

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float labelHeight = ImGui::GetTextLineHeight() + 6.0f;
    const ImVec2 imageMax(pos.x + size.x, pos.y + size.y - labelHeight);
    const ImVec2 max(pos.x + size.x, pos.y + size.y);
    draw->AddRectFilled(pos, max, ImGui::GetColorU32(hovered ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg), 3.0f);
    std::string officialName;
    SourceCard card;
    const bool hasCard = sourceCard(clip, card);
    if (hasCard) {
        drawSourceCard(draw, pos, imageMax, card);
    } else {
        draw->AddImage(ui::texId(clipThumbnailTexture(index, &officialName)), pos, imageMax, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f), IM_COL32_WHITE);
    }
    draw->PushClipRect(ImVec2(pos.x, imageMax.y), max, true);
    draw->AddText(ImVec2(pos.x + 6.0f, imageMax.y + 3.0f), IM_COL32(230, 230, 235, 255), officialName.empty() ? clip.name.c_str() : officialName.c_str());
    draw->PopClipRect();
    if (isNewClip(clip.name)) {
        const float tagSize = ImGui::GetFontSize() * 0.66f;
        const char* tagText = tr("new");
        const float tagWidth = ImGui::CalcTextSize(tagText).x * 0.66f;
        const float nameEnd = pos.x + 6.0f + ImGui::CalcTextSize(clip.name.c_str()).x + 7.0f;
        if (nameEnd + tagWidth <= max.x - 3.0f) {
            draw->AddText(ImGui::GetFont(), tagSize, ImVec2(nameEnd, imageMax.y + 3.0f + (ImGui::GetTextLineHeight() - tagSize) * 0.5f), ImGui::GetColorU32(ui::kAccent), tagText);
        } else {
            const ImVec2 pillMin(pos.x + 4.0f, pos.y + 4.0f);
            const ImVec2 pillMax(pillMin.x + tagWidth + 8.0f, pillMin.y + tagSize + 4.0f);
            draw->AddRectFilled(pillMin, pillMax, ImGui::GetColorU32(ui::kAccent), 3.0f);
            draw->AddText(ImGui::GetFont(), tagSize, ImVec2(pillMin.x + 4.0f, pillMin.y + 2.0f), ImGui::GetColorU32(ui::kBlack), tagText);
        }
    }
    const char* badge = nullptr;
    if (clip.kind == ClipKind::SpoutSource) {
        badge = tr("Spout");
    } else if (clip.kind == ClipKind::NdiSource) {
        badge = tr("NDI");
    } else if (clip.kind == ClipKind::CameraSource) {
        badge = tr("Camera");
    } else if (clip.kind == ClipKind::PluginSource) {
        badge = tr("Plugin");
    } else if (clip.kind == ClipKind::StreamSource) {
        badge = tr("Stream");
    } else if (clip.kind == ClipKind::AudioFile) {
        badge = tr("Audio");
    } else if (clip.kind == ClipKind::VideoFile) {
        badge = tr("Video");
    } else if (clip.kind == ClipKind::ImageFile) {
        badge = tr("Image");
    } else if (clip.kind == ClipKind::TextFile) {
        badge = tr("Text");
    } else if (clip.kind == ClipKind::ParticleClip) {
        badge = tr("Particles");
    } else if (clip.kind == ClipKind::Sequence) {
        badge = tr("Sequence");
    } else if (clip.kind == ClipKind::Stack) {
        badge = tr("Stack");
    } else if (clip.kind == ClipKind::RouteSource) {
        const size_t at = static_cast<size_t>(clip.sceneIndex);
        const bool feedback = at < routing::clipSources().size() && routing::clipSources()[at].previousFrame;
        badge = feedback ? tr("Feedback") : tr("Route");
    }
    if (hasCard) {
        badge = nullptr;
    }
    if (badge != nullptr) {
        const char* label = badge;
        const ImVec2 badgeSize = ImGui::CalcTextSize(label);
        const ImVec2 badgeMin(imageMax.x - badgeSize.x - 10.0f, pos.y + 4.0f);
        const ImVec2 badgeMax(imageMax.x - 4.0f, pos.y + 8.0f + badgeSize.y);
        draw->AddRectFilled(badgeMin, badgeMax, IM_COL32(0, 0, 0, 170), 3.0f);
        draw->AddText(ImVec2(badgeMin.x + 3.0f, badgeMin.y + 2.0f), ImGui::GetColorU32(ui::kAccent), label);
    } else if (clip.is3d) {
        const ImVec2 badgeSize = ImGui::CalcTextSize("3D");
        const ImVec2 badgeMin(imageMax.x - badgeSize.x - 10.0f, pos.y + 4.0f);
        const ImVec2 badgeMax(imageMax.x - 4.0f, pos.y + 8.0f + badgeSize.y);
        draw->AddRectFilled(badgeMin, badgeMax, IM_COL32(0, 0, 0, 170), 3.0f);
        draw->AddText(ImVec2(badgeMin.x + 3.0f, badgeMin.y + 2.0f), ImGui::GetColorU32(ui::kAccent), "3D");
    }
    if (libraryMeta_.favorite(clip.name)) {
        const ImVec2 center(pos.x + 11.0f, pos.y + 11.0f);
        draw->AddQuadFilled(ImVec2(center.x, center.y - 7.0f), ImVec2(center.x + 5.0f, center.y), ImVec2(center.x, center.y + 7.0f), ImVec2(center.x - 5.0f, center.y), ImGui::GetColorU32(ui::kAccent));
        draw->AddQuad(ImVec2(center.x, center.y - 7.0f), ImVec2(center.x + 5.0f, center.y), ImVec2(center.x, center.y + 7.0f), ImVec2(center.x - 5.0f, center.y), IM_COL32(0, 0, 0, 200), 1.0f);
    }
    if (clip.missing) {
        draw->AddRectFilled(ImVec2(pos.x, pos.y + size.y * 0.35f), ImVec2(imageMax.x, pos.y + size.y * 0.35f + ImGui::GetTextLineHeight() + 4.0f), IM_COL32(150, 40, 35, 220));
        draw->AddText(ImVec2(pos.x + 6.0f, pos.y + size.y * 0.35f + 2.0f), IM_COL32(255, 235, 230, 255), tr("File missing"));
    }
    if (librarySelection_.count(index) > 0) {
        draw->AddRectFilled(pos, max, IM_COL32(90, 170, 255, 40), 3.0f);
        draw->AddRect(pos, max, IM_COL32(90, 170, 255, 255), 3.0f, 0, 2.5f);
    } else if (selected) {
        draw->AddRect(pos, max, ImGui::GetColorU32(ui::kAccent), 3.0f, 0, 2.5f);
    } else if (hovered) {
        draw->AddRect(pos, max, ImGui::GetColorU32(ui::kAccentHover), 3.0f, 0, 1.5f);
    } else {
        draw->AddRect(pos, max, ImGui::GetColorU32(ImGuiCol_Border), 3.0f);
    }

    if (clicked && ImGui::GetIO().KeyShift) {
        const int anchor = libraryAnchor_ >= 0 ? libraryAnchor_ : selectedLibraryClip_;
        const auto from = std::find(libraryShown_.begin(), libraryShown_.end(), anchor);
        const auto to = std::find(libraryShown_.begin(), libraryShown_.end(), index);
        if (from != libraryShown_.end() && to != libraryShown_.end()) {
            librarySelection_.clear();
            for (auto it = std::min(from, to); it <= std::max(from, to); ++it) {
                librarySelection_.insert(*it);
            }
        } else {
            librarySelection_.insert(index);
        }
        libraryAnchor_ = anchor;
        selectedLibraryClip_ = index;
    } else if (clicked && ImGui::GetIO().KeyCtrl) {
        if (librarySelection_.empty() && selectedLibraryClip_ >= 0) {
            librarySelection_.insert(selectedLibraryClip_);
        }
        if (!librarySelection_.erase(index)) {
            librarySelection_.insert(index);
        }
        libraryAnchor_ = index;
        selectedLibraryClip_ = index;
    } else if (clicked) {
        librarySelection_.clear();
        libraryAnchor_ = index;
        selectedLibraryClip_ = index;
        if (settings_.browserSingleClick) {
            assignClipToSelectedCell(index);
        }
    }
    if (!settings_.browserSingleClick && hovered && !ImGui::GetIO().KeyShift && !ImGui::GetIO().KeyCtrl && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        assignClipToSelectedCell(index);
    }
    if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
        ImGui::SetDragDropPayload("NVJ_CLIP", &index, sizeof(int));
        ImGui::Image(ui::texId(clipThumbnailTexture(index)), ImVec2(ui::px(96.0f), ui::px(54.0f)), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        ImGui::TextUnformatted(clip.name.c_str());
        ImGui::EndDragDropSource();
    } else if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(clip.name.c_str());
        const std::vector<std::string>& clipTags = libraryMeta_.tags(clip.name);
        if (!clipTags.empty()) {
            std::string line;
            for (const std::string& tag : clipTags) {
                line += (line.empty() ? "" : "  ") + std::string("#") + tag;
            }
            ImGui::TextDisabled("%s", line.c_str());
        }
        if (engine_.isSceneClip(index)) {
            ImGui::TextDisabled("%s", tr("3D scene"));
            drawSceneDetails(*engine_.scenePlayer(index));
        }
        const bool liveSource = clip.kind == ClipKind::SpoutSource || clip.kind == ClipKind::NdiSource || clip.kind == ClipKind::CameraSource || clip.kind == ClipKind::PluginSource || clip.kind == ClipKind::StreamSource || clip.kind == ClipKind::AudioFile || clip.isRoute();
        if (settings_.hoverPreview && !liveSource) {
            engine_.requestClipPreview(index);
            const GLuint preview = engine_.previewTexture();
            if (preview != 0) {
                const float aspect = engine_.height() > 0 ? static_cast<float>(engine_.width()) / static_cast<float>(engine_.height()) : 16.0f / 9.0f;
                ImGui::Image(ui::texId(preview), ImVec2(ui::px(240.0f), ui::px(240.0f) / aspect), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
            }
        }
        if (MediaPlayer* player = engine_.mediaPlayer(index)) {
            drawMediaDetails(*player, true);
        }
        ImGui::Separator();
        ImGui::TextDisabled("%s", settings_.browserSingleClick ? tr("Click: put it into the selected cell and play it") : tr("Double click: put it into the selected cell and play it"));
        ImGui::TextDisabled("%s", tr("Ctrl+click or Shift+click selects several clips"));
        ImGui::TextDisabled("%s", tr("Drag it onto any cell or column"));
        ImGui::TextDisabled("%s", tr("Right click for more"));
        ImGui::EndTooltip();
    }
    if (ImGui::BeginPopupContextItem("clipmenu")) {
        ImGui::TextDisabled("%s", clip.name.c_str());
        ImGui::Separator();
        const std::string selectedLabel = std::string(tr("Put into the selected cell")) + "  (" + ui::cellLabel(selectedLayer_, selectedColumn_) + ")";
        if (ImGui::MenuItem(selectedLabel.c_str())) {
            selectedLibraryClip_ = index;
            assignClipToSelectedCell(index);
        }
        if (ImGui::BeginMenu(tr("Put into the next free cell of"))) {
            for (int l = kLayerCount - 1; l >= 0; --l) {
                const std::string label = std::string(tr("Layer ")) + std::to_string(l + 1);
                if (ImGui::MenuItem(label.c_str())) {
                    selectedLibraryClip_ = index;
                    assignClipToFreeCell(index, l);
                }
            }
            ImGui::EndMenu();
        }
        if ((clip.kind == ClipKind::Sequence || clip.kind == ClipKind::Stack) && ImGui::MenuItem(tr("Edit the clip list..."))) {
            openClipListEditor(clip);
        }
        ImGui::Separator();
        const bool isFavorite = libraryMeta_.favorite(clip.name);
        if (ImGui::MenuItem(isFavorite ? tr("Remove from favorites") : tr("Add to favorites"))) {
            libraryMeta_.setFavorite(clip.name, !isFavorite);
            saveLibraryMeta();
        }
        if (ImGui::MenuItem(tr("Edit tags"))) {
            libraryPopup_ = 1;
            libraryPopupClip_ = index;
            tagInput_[0] = '\0';
        }
        if (ImGui::MenuItem(tr("Replace this clip everywhere"))) {
            libraryPopup_ = 2;
            libraryPopupClip_ = index;
            replaceFilter_[0] = '\0';
        }
        if (canEditInCreator(clip)) {
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Edit in the Clip Creator"))) {
                openCreatorWith(clip.name);
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

void App::loadLibraryMeta() {
    std::string error;
    if (!loadLibraryMetaFile(libraryMeta_, std::filesystem::path(userDataDir()) / "library_meta.json", error)) {
        logLine("Library tags and favorites could not be read, the file was set aside: " + error);
    }
}

void App::saveLibraryMeta() {
    std::string error;
    if (!saveLibraryMetaFile(libraryMeta_, std::filesystem::path(userDataDir()) / "library_meta.json", error)) {
        toast(tr("Library tags and favorites could not be saved"));
        logLine("Library tags and favorites could not be saved: " + error);
        return;
    }
    libraryMeta_.markClean();
}

void App::drawLibraryPopups() {
    const std::vector<ClipDef>& library = clipLibrary();
    if (libraryPopup_ != 0 && libraryPopupClip_ >= 0 && libraryPopupClip_ < static_cast<int>(library.size())) {
        ImGui::OpenPopup(libraryPopup_ == 1 ? "##libraryTags" : "##libraryReplace");
        libraryPopup_ = 0;
    }
    const bool valid = libraryPopupClip_ >= 0 && libraryPopupClip_ < static_cast<int>(library.size());
    const std::string clipName = valid ? library[static_cast<size_t>(libraryPopupClip_)].name : std::string();
    if (ImGui::BeginPopup("##libraryTags")) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Tags"));
        ImGui::SameLine();
        ImGui::TextDisabled("%s", clipName.c_str());
        const std::vector<std::string> own = libraryMeta_.tags(clipName);
        if (own.empty()) {
            ImGui::TextDisabled("%s", tr("No tags yet"));
        }
        for (const std::string& tag : own) {
            const std::string label = "#" + tag + "  x";
            if (ImGui::SmallButton(label.c_str())) {
                libraryMeta_.removeTag(clipName, tag);
                saveLibraryMeta();
            }
            ImGui::SameLine();
        }
        ImGui::NewLine();
        ImGui::SetNextItemWidth(ui::px(180.0f));
        const bool entered = ImGui::InputTextWithHint("##newTag", tr("New tag"), tagInput_, sizeof(tagInput_), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if ((ImGui::Button(trId("Add", "addTag")) || entered) && tagInput_[0] != '\0') {
            if (libraryMeta_.addTag(clipName, tagInput_)) {
                saveLibraryMeta();
            } else {
                toast(tr("This tag was not added. A clip can have 8 tags of up to 24 characters."));
            }
            tagInput_[0] = '\0';
        }
        const std::vector<std::string> known = libraryMeta_.allTags();
        if (!known.empty()) {
            ImGui::Spacing();
            ImGui::TextDisabled("%s", tr("Tags in your library"));
            int shownKnown = 0;
            for (const std::string& tag : known) {
                if (std::find(own.begin(), own.end(), tag) != own.end() || shownKnown >= 16) {
                    continue;
                }
                const std::string label = "#" + tag;
                if (ImGui::SmallButton(label.c_str())) {
                    if (libraryMeta_.addTag(clipName, tag)) {
                        saveLibraryMeta();
                    }
                }
                ImGui::SameLine();
                ++shownKnown;
            }
            ImGui::NewLine();
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##libraryReplace")) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Replace this clip everywhere"));
        ImGui::TextDisabled("%s", clipName.c_str());
        ImGui::TextWrapped("%s", tr("Every cell of every deck that plays this clip plays the clip you pick instead. Layer, effect and mixing settings stay."));
        ImGui::Checkbox(trId("Keep the playback settings of the cells", "replaceKeep"), &replaceKeepPlayback_);
        ImGui::SetNextItemWidth(ui::px(260.0f));
        ImGui::InputTextWithHint("##replaceFilter", tr("Search"), replaceFilter_, sizeof(replaceFilter_));
        const LibraryQuery query = parseLibraryQuery(replaceFilter_);
        ImGui::BeginChild("##replaceList", ImVec2(ui::px(300.0f), ui::px(220.0f)), ImGuiChildFlags_Borders);
        for (int i = 0; i < static_cast<int>(library.size()); ++i) {
            const ClipDef& candidate = library[static_cast<size_t>(i)];
            if (i == libraryPopupClip_ || candidate.isFilePlaceholder() || !libraryMeta_.matches(candidate.name, query)) {
                continue;
            }
            if (ImGui::Selectable(candidate.name.c_str())) {
                EditHistory::Transaction batch(history_, engine_.comp);
                const int changed = replaceClipEverywhere(engine_.comp, libraryPopupClip_, i, replaceKeepPlayback_);
                toast(std::to_string(changed) + " " + tr("cells now play") + " " + candidate.name);
                ImGui::CloseCurrentPopup();
                break;
            }
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }
}

void App::refreshLibraryShown(const std::vector<ClipDef>& library) {
    constexpr double kRefreshSeconds = 0.1;
    const std::string key = std::string(libraryFilter_) + "\n" + std::to_string(libraryKind_) + "\n" + std::to_string(library.size()) + "\n" + std::to_string(libraryMeta_.size());
    const double now = ImGui::GetTime();
    if (key == libraryShownKey_ && now - libraryShownAt_ < kRefreshSeconds) {
        return;
    }
    libraryShownKey_ = key;
    libraryShownAt_ = now;
    const LibraryQuery query = parseLibraryQuery(libraryFilter_);
    const auto inKind = [this](const ClipDef& clip) {
        if (clip.isFilePlaceholder()) {
            return false;
        }
        if (libraryKind_ == kLibraryKindRecent) {
            return std::find(recentClips_.begin(), recentClips_.end(), clip.name) != recentClips_.end();
        }
        return libraryKind_ == kLibraryKindFavorites ? libraryMeta_.favorite(clip.name) : matchesKind(clip, libraryKind_);
    };
    libraryShown_.clear();
    libraryTotal_ = 0;
    for (const ClipDef& clip : library) {
        if (inKind(clip)) {
            ++libraryTotal_;
        }
    }
    for (int i = 0; i < static_cast<int>(library.size()); ++i) {
        const ClipDef& clip = library[static_cast<size_t>(i)];
        if (inKind(clip) && libraryMeta_.matches(clip.name, query)) {
            libraryShown_.push_back(i);
        }
    }
    if (libraryKind_ == kLibraryKindRecent) {
        const auto rank = [this, &library](int index) {
            const auto found = std::find(recentClips_.begin(), recentClips_.end(), library[static_cast<size_t>(index)].name);
            return static_cast<int>(found - recentClips_.begin());
        };
        std::stable_sort(libraryShown_.begin(), libraryShown_.end(), [&rank](int a, int b) { return rank(a) < rank(b); });
    }
}

void App::drawLibraryClips() {
    const std::vector<ClipDef>& library = clipLibrary();
    const char* kinds[] = {tr("All"), tr("2D"), tr("3D"), tr("Models"), tr("Scenes"), tr("Spout"), tr("Media"), tr("Shaders"), tr("Live"), tr("Generators"), tr("Favorites"), tr("Routing"), tr("Recent")};
    static_assert(sizeof(kinds) / sizeof(kinds[0]) == static_cast<size_t>(kLibraryKindCount), "the library kind buttons and the kind count must agree");
    const float rightEdge = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    for (int k = 0; k < kLibraryKindCount; ++k) {
        if (k > 0) {
            if (ImGui::GetItemRectMax().x + ui::px(4.0f) + buttonWidth(kinds[k]) < rightEdge) {
                ImGui::SameLine(0.0f, ui::px(4.0f));
            }
        }
        ImGui::PushID(k);
        if (ui::accentButton(kinds[k], libraryKind_ == k)) {
            libraryKind_ = k;
        }
        ImGui::PopID();
    }
    sameLineIfRoom(checkboxWidth(tr("One click is enough")), rightEdge);
    drawSingleClickOption();

    const ImGuiStyle& style = ImGui::GetStyle();
    const float spacing = style.ItemSpacing.x;
    const float avail = ImGui::GetContentRegionAvail().x - style.ScrollbarSize * 0.5f;
    const int columns = std::max(1, static_cast<int>((avail + spacing) / (ui::px(132.0f) + spacing)));
    const float tileWidth = (avail - spacing * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    const ImVec2 tileSize(tileWidth, tileWidth * 9.0f / 16.0f + ImGui::GetTextLineHeight() + 6.0f);

    refreshLibraryShown(library);
    const int total = libraryTotal_;
    const int shown = static_cast<int>(libraryShown_.size());
    ImGui::BeginChild("clipTiles", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    const int rows = (shown + columns - 1) / columns;
    ImGuiListClipper clipper;
    clipper.Begin(rows, tileSize.y + style.ItemSpacing.y);
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            for (int c = 0; c < columns; ++c) {
                const int at = row * columns + c;
                if (at >= shown) {
                    break;
                }
                if (c > 0) {
                    ImGui::SameLine();
                }
                drawClipTile(libraryShown_[static_cast<size_t>(at)], tileSize);
            }
        }
    }
    clipper.End();
    if (shown == 0) {
        ImGui::TextDisabled("%s", tr("Nothing found"));
    }
    ImGui::Spacing();
    ImGui::TextDisabled("%d / %d %s", shown, total, tr("clips"));
    drawLibraryBatchBar();
    ImGui::Spacing();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("3D models: put .glb or .gltf files into this folder, then press Scan again"));
    ImGui::TextDisabled("%s", modelDirectory().c_str());
    ImGui::TextDisabled("%s", tr("Images and videos: drag files onto this window or put them into this folder"));
    ImGui::TextDisabled("%s", mediaDirectory().c_str());
    ImGui::TextDisabled("%s", tr("Your own shaders: put .glsl, .frag or .fs files into this folder, changes are picked up when you save"));
    ImGui::TextDisabled("%s", shaderDirectory().c_str());
    ImGui::PopTextWrapPos();
    const float rowEdge = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    if (ImGui::SmallButton(tr("Open models folder"))) {
        platform::openFolder(modelDirectory());
    }
    sameLineIfRoom(buttonWidth(tr("Open media folder")), rowEdge);
    if (ImGui::SmallButton(tr("Open media folder"))) {
        platform::openFolder(mediaDirectory());
    }
    sameLineIfRoom(buttonWidth(tr("Open shaders folder")), rowEdge);
    if (ImGui::SmallButton(tr("Open shaders folder"))) {
        platform::openFolder(shaderDirectory());
    }
    sameLineIfRoom(buttonWidth(tr("Create example shader")), rowEdge);
    if (ImGui::SmallButton(tr("Create example shader"))) {
        const std::string created = createExampleShader();
        if (created.empty()) {
            toast(tr("The example shader could not be created"));
        } else {
            rescanModels_ = true;
            toast(std::string(tr("Created: ")) + created);
        }
    }
    ImGui::SetItemTooltip("%s", tr("Writes a small shader into the shaders folder that you can open in any text editor"));
    sameLineIfRoom(buttonWidth(tr("Scan again")), rowEdge);
    if (ImGui::SmallButton(trId("Scan again", "scanModels"))) {
        rescanModels_ = true;
    }
    ImGui::SetItemTooltip("%s", tr("Looks for new model files without restarting. Removed files stay in the list until the next start."));
    sameLineIfRoom(checkboxWidth(tr("Watch the folders")), rowEdge);
    if (ImGui::Checkbox(tr("Watch the folders"), &settings_.watchMediaFolders)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Checks the media and model folders every few seconds. New files appear in the Library by themselves."));
    sameLineIfRoom(checkboxWidth(tr("Play on hover")), rowEdge);
    if (ImGui::Checkbox(tr("Play on hover"), &settings_.hoverPreview)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("When the mouse rests on a clip in the Library, its tooltip shows the clip running, without putting it on a layer. Cameras, NDI, Spout and other live sources are left out."));
    sameLineIfRoom(buttonWidth(tr("Open Clip Creator")), rowEdge);
    if (ui::accentButton(tr("Open Clip Creator"), false)) {
        openCreator();
    }
    ImGui::SetItemTooltip("%s", tr("Build your own 3D scenes from shapes, models, lights and audio reactions"));
    drawLibraryPopups();
    ImGui::EndChild();
}

void App::drawLibraryAssets() {
    if (assetsDirty_) {
        assetModels_ = listModelAssets();
        assetTextures_ = listTextureAssets();
        assetPacks_ = listPackAssets();
        assetMedia_ = listMediaAssets();
        assetsDirty_ = false;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Everything your scenes can use. Put files into these folders and press Scan again."));
    ImGui::PopTextWrapPos();
    if (ImGui::SmallButton(tr("Models folder"))) {
        platform::openFolder(modelDirectory());
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Textures folder"))) {
        platform::openFolder(texturesDirectory());
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Scenes folder"))) {
        platform::openFolder(clipsDirectory());
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Media folder"))) {
        platform::openFolder(mediaDirectory());
    }
    if (ImGui::SmallButton(trId("Scan again", "scanModels"))) {
        rescanModels_ = true;
        assetsDirty_ = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Open Clip Creator"))) {
        openCreator();
    }
    ImGui::BeginChild("assetRows", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    if (ui::section(tr("Favourite folders"))) {
        if (drawFolderList("favoriteFolders", settings_.favoriteFolders, favoriteFolderInput_, sizeof(favoriteFolderInput_))) {
            saveSettings(settings_);
            favoriteOpen_.clear();
        }
        for (const std::string& folder : settings_.favoriteFolders) {
            const bool open = favoriteOpen_ == folder;
            if (ImGui::Selectable((std::string(open ? "v " : "> ") + pathToUtf8(pathFromUtf8(folder).filename()) + "##fav" + folder).c_str(), open)) {
                favoriteOpen_ = open ? std::string() : folder;
                favoriteFiles_.clear();
                if (!open) {
                    std::error_code ec;
                    for (std::filesystem::directory_iterator it(pathFromUtf8(folder), ec), end; !ec && it != end && favoriteFiles_.size() < 500; it.increment(ec)) {
                        std::error_code entryError;
                        const std::string name = pathToUtf8(it->path().filename());
                        if (it->is_regular_file(entryError) && (isVideoFileName(name) || isImageFileName(name) || isAudioFileName(pathToUtf8(it->path())))) {
                            favoriteFiles_.push_back(pathToUtf8(it->path()));
                        }
                    }
                    std::sort(favoriteFiles_.begin(), favoriteFiles_.end());
                }
            }
            ImGui::SetItemTooltip("%s", folder.c_str());
            if (open) {
                ImGui::Indent(ui::px(12.0f));
                if (favoriteFiles_.empty()) {
                    ImGui::TextDisabled("%s", tr("No pictures, videos or sounds in this folder"));
                }
                for (const std::string& file : favoriteFiles_) {
                    const bool pickedFile = ImGui::Selectable((pathToUtf8(pathFromUtf8(file).filename()) + "##" + file).c_str(), assetPicked_ == file, ImGuiSelectableFlags_AllowDoubleClick);
                    assetPicked_ = pickedFile ? file : assetPicked_;
                    if (pickedFile && (settings_.browserSingleClick || ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))) {
                        const std::vector<ClipDef>& library = clipLibrary();
                        int known = -1;
                        for (size_t k = 0; k < library.size() && known < 0; ++k) {
                            std::error_code same;
                            if (!library[k].path.empty() && std::filesystem::equivalent(pathFromUtf8(library[k].path), pathFromUtf8(file), same)) {
                                known = static_cast<int>(k);
                            }
                        }
                        if (known >= 0) {
                            assignClipToSelectedCell(known);
                        } else {
                            queueDroppedFiles({file});
                            toast(tr("Added to the library. Use it again to put it into the selected cell."));
                        }
                    }
                    ImGui::SetItemTooltip("%s", settings_.browserSingleClick ? tr("Click puts the file into the selected cell.") : tr("Double click: put it into the selected cell and play it"));
                }
                ImGui::Unindent(ui::px(12.0f));
            }
        }
    }
    const auto section = [&](const char* title, const std::vector<AssetFile>& files, bool models) {
        if (ui::section(title)) {
            if (files.empty()) {
                ImGui::TextDisabled("%s", tr("Nothing found"));
            }
            for (const AssetFile& file : files) {
                const bool usable = models ? isModelAssetName(file.name) : true;
                ImGui::PushID(file.name.c_str());
                ImGui::BeginDisabled(!usable);
                ImGui::Selectable(file.name.c_str(), false);
                ImGui::EndDisabled();
                const std::string size = formatBytes(file.bytes);
                ImGui::SameLine(std::max(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(size.c_str()).x - 6.0f, 0.0f));
                ImGui::TextDisabled("%s", size.c_str());
                if (!usable) {
                    ImGui::SetItemTooltip("%s", tr("Only .glb files can be used in your own scenes"));
                }
                ImGui::PopID();
            }
        }
    };
    section(tr("Models"), assetModels_, true);
    section(tr("Textures"), assetTextures_, false);
    if (ui::section(tr("Images and videos"))) {
        if (assetMedia_.empty()) {
            ImGui::TextDisabled("%s", tr("Nothing found"));
        }
        for (const AssetFile& file : assetMedia_) {
            ImGui::PushID(file.path.c_str());
            const std::string stem = pathToUtf8(pathFromUtf8(file.name).stem());
            const bool video = isVideoFileName(file.name);
            const bool pickedFile = ImGui::Selectable(file.name.c_str(), assetPicked_ == file.path, ImGuiSelectableFlags_AllowDoubleClick);
            assetPicked_ = pickedFile ? file.path : assetPicked_;
            if (pickedFile && (settings_.browserSingleClick || ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))) {
                const int clip = clipIndexByName(video ? videoClipName(stem) : imageClipName(stem));
                if (clip >= 0) {
                    selectedLibraryClip_ = clip;
                    assignClipToSelectedCell(clip);
                } else {
                    toast(tr("Press Scan again first"));
                }
            }
            const std::string size = formatBytes(file.bytes);
            ImGui::SameLine(std::max(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(size.c_str()).x - 6.0f, 0.0f));
            ImGui::TextDisabled("%s", size.c_str());
            ImGui::SetItemTooltip("%s", settings_.browserSingleClick ? tr("Click to put it into the selected cell") : tr("Double click: put it into the selected cell and play it"));
            ImGui::PopID();
        }
    }
    if (ui::section(tr("Your scenes"))) {
        if (assetPacks_.empty()) {
            ImGui::TextDisabled("%s", tr("No saved scenes yet"));
        }
        for (const AssetFile& file : assetPacks_) {
            ImGui::PushID(file.path.c_str());
            const std::string stem = pathToUtf8(pathFromUtf8(file.name).stem());
            if (ImGui::Selectable(stem.c_str(), false)) {
                openCreatorWith(packClipName(stem));
            }
            const std::string size = formatBytes(file.bytes);
            ImGui::SameLine(std::max(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(size.c_str()).x - 6.0f, 0.0f));
            ImGui::TextDisabled("%s", size.c_str());
            ImGui::SetItemTooltip("%s", tr("Click to edit this scene in the Clip Creator"));
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}

void App::drawLibraryEffects() {
    const std::vector<EffectDef>& effects = effectLibrary();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Click: add to the first free slot of the selected layer"));
    ImGui::PopTextWrapPos();
    if (ui::accentButton(tr("Favourites only"), effectFavOnly_)) {
        effectFavOnly_ = !effectFavOnly_;
    }
    ImGui::SetItemTooltip("%s", tr("Shows only the effects you marked with the star"));
    ImGui::BeginChild("effectRows", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    int shown = 0;
    for (int i = 0; i < static_cast<int>(effects.size()); ++i) {
        const EffectDef& effect = effects[static_cast<size_t>(i)];
        if (effect.hidden || !matchesFilter(effect.name, libraryFilter_)) {
            continue;
        }
        const std::string favKey = "Effect: " + effect.name;
        const bool favourite = libraryMeta_.favorite(favKey);
        if (effectFavOnly_ && !favourite) {
            continue;
        }
        ImGui::PushID(i);
        {
            const float star = ImGui::GetTextLineHeight();
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##fav", ImVec2(star, star))) {
                libraryMeta_.setFavorite(favKey, !favourite);
            }
            ImGui::SetItemTooltip("%s", favourite ? tr("Remove from favourites") : tr("Add to favourites"));
            const ImVec2 c(at.x + star * 0.5f, at.y + star * 0.5f);
            const float r = star * 0.42f;
            ImVec2 points[10];
            for (int k = 0; k < 10; ++k) {
                const float a = -1.5707963f + static_cast<float>(k) * 0.6283185f;
                const float radius = k % 2 == 0 ? r : r * 0.45f;
                points[k] = ImVec2(c.x + std::cos(a) * radius, c.y + std::sin(a) * radius);
            }
            ImDrawList* draw = ImGui::GetWindowDrawList();
            if (favourite) {
                draw->AddConcavePolyFilled(points, 10, ImGui::GetColorU32(ui::kAccent));
            } else {
                draw->AddPolyline(points, 10, ImGui::IsItemHovered() ? IM_COL32(220, 220, 225, 255) : IM_COL32(110, 110, 118, 255), ImDrawFlags_Closed, 1.2f);
            }
            ImGui::SameLine(0.0f, 4.0f);
        }
        const std::vector<std::string>& presets = cachedEffectPresets(effect.name);
        if (!presets.empty()) {
            const bool open = effectPresetsOpen_.count(effect.name) != 0;
            if (ImGui::ArrowButton("##presets", open ? ImGuiDir_Down : ImGuiDir_Right)) {
                if (open) {
                    effectPresetsOpen_.erase(effect.name);
                } else {
                    effectPresetsOpen_.insert(effect.name);
                }
            }
            ImGui::SetItemTooltip("%s", tr("Show the saved presets of this effect"));
            ImGui::SameLine(0.0f, 4.0f);
        }
        const ImVec2 rowStart = ImGui::GetCursorScreenPos();
        const bool broken = !effect.error.empty();
        if (broken) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.45f, 0.45f, 1.0f));
        }
        if (ImGui::Selectable(effect.name.c_str(), selectedLibraryEffect_ == i)) {
            selectedLibraryEffect_ = i;
            if (ImGui::GetIO().KeyShift) {
                engine_.setPreviewEffect(engine_.previewEffect() == i ? -1 : i);
            } else {
                addEffectToLayer(i, selectedLayer_);
            }
        }
        if (!broken) {
            ImGui::SetItemTooltip("%s", tr("Click adds the effect to the selected layer. Shift+click shows it in the preview over the output picture."));
        }
        if (broken) {
            ImGui::PopStyleColor();
            ImGui::SetItemTooltip("%s", effect.error.c_str());
        }
        if (isNewEffect(effect.name)) {
            ui::newTag(rowStart, effect.name.c_str(), ImGui::GetTextLineHeight());
        }
        if (effect.is3d) {
            const ImVec2 badgeSize = ImGui::CalcTextSize("3D");
            ImGui::SameLine(ImGui::GetContentRegionMax().x - badgeSize.x - 6.0f);
            ImGui::TextColored(ui::kAccent, "3D");
        }
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("NVJ_EFFECT", &i, sizeof(int));
            ImGui::TextUnformatted(effect.name.c_str());
            ImGui::TextDisabled("%s", tr("Hold Alt while dropping to add it with opacity 0"));
            ImGui::EndDragDropSource();
        }
        if (!presets.empty() && effectPresetsOpen_.count(effect.name) != 0) {
            ImGui::Indent(ImGui::GetTextLineHeight() * 2.2f);
            for (const std::string& name : presets) {
                ImGui::PushID(name.c_str());
                const std::string label = "  " + name;
                if (ImGui::Selectable(label.c_str(), false)) {
                    Layer& layer = engine_.comp.layers[static_cast<size_t>(std::clamp(selectedLayer_, 0, kLayerCount - 1))];
                    EditHistory::Transaction batch(history_, engine_.comp);
                    size_t free = layer.fx.size();
                    for (size_t s = 0; s < layer.fx.size(); ++s) {
                        if (layer.fx[s].effect < 0) {
                            free = s;
                            break;
                        }
                    }
                    if (free >= layer.fx.size() && layer.fx.grow()) {
                        free = layer.fx.size() - 1;
                    }
                    if (free < layer.fx.size() && loadEffectPreset(layer.fx[free], i, name)) {
                        toast(std::string(tr("Preset loaded: ")) + name);
                    }
                }
                ImGui::SetItemTooltip("%s", tr("Click adds the effect with these values to the selected layer. Drag it onto a slot, a clip or the + Effect slot button."));
                if (ImGui::BeginDragDropSource()) {
                    EffectPresetDrag drag;
                    drag.effect = i;
                    utf::copyTo(drag.name, name);
                    ImGui::SetDragDropPayload("NVJ_EFFECT_PRESET", &drag, sizeof(drag));
                    ImGui::Text("%s: %s", effect.name.c_str(), name.c_str());
                    ImGui::EndDragDropSource();
                }
                ImGui::PopID();
            }
            ImGui::Unindent(ImGui::GetTextLineHeight() * 2.2f);
        }
        if (ImGui::BeginPopupContextItem("effectmenu")) {
            ImGui::TextDisabled("%s", effect.name.c_str());
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Show in the preview"), nullptr, engine_.previewEffect() == i)) {
                engine_.setPreviewEffect(engine_.previewEffect() == i ? -1 : i);
            }
            std::string graphStem;
            if (effect.isGraph && graphStemFromEffectName(effect.name, graphStem)) {
                if (ImGui::MenuItem(tr("Edit in the node editor"))) {
                    openNodeEditor(graphStem);
                }
                ImGui::Separator();
            }
            for (int l = kLayerCount - 1; l >= 0; --l) {
                const std::string label = std::string(tr("Add to layer ")) + std::to_string(l + 1);
                if (ImGui::MenuItem(label.c_str())) {
                    addEffectToLayer(i, l);
                }
            }
            if (ImGui::MenuItem(tr("Add to master"))) {
                addEffectToMaster(i);
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
        ++shown;
    }
    if (shown == 0) {
        ImGui::TextDisabled("%s", tr("Nothing found"));
    }
    ImGui::Spacing();
    ImGui::TextDisabled("%d / %d %s", shown, static_cast<int>(effects.size()), tr("effects"));
    ImGui::EndChild();
}

void App::drawLibraryTab() {
    const char* modes[] = {tr("Clips"), tr("Effects"), tr("Assets")};
    for (int m = 0; m < 3; ++m) {
        if (m > 0) {
            ImGui::SameLine(0.0f, ui::px(4.0f));
        }
        ImGui::PushID(m);
        if (ui::accentButton(modes[m], libraryMode_ == m, ImVec2(ui::px(72.0f), 0.0f))) {
            libraryMode_ = m;
            assetsDirty_ = true;
        }
        ImGui::PopID();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##libraryfilter", tr("Search"), libraryFilter_, sizeof(libraryFilter_));
    ImGui::SetItemTooltip("%s", tr("Type words to search names and tags. tag:name finds a tag, is:fav finds favorites."));
    ImGui::Spacing();
    if (libraryMode_ == 0) {
        drawLibraryClips();
    } else if (libraryMode_ == 1) {
        drawLibraryEffects();
    } else {
        drawLibraryAssets();
    }
}

void App::drawAudioSource() {
    std::string preview = tr("Off");
    if (audio_.selected() == AudioSystem::demoId()) {
        preview = tr("Demo signal");
    } else if (!audio_.selected().empty()) {
        preview = audio_.selected();
        for (const AudioDevice& device : audio_.devices()) {
            if (device.id == audio_.selected()) {
                preview = std::string(device.loopback ? tr("System audio: ") : tr("Input: ")) + device.name;
            }
        }
    }

    ImGui::TextDisabled("%s", tr("Audio source"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ui::beginCombo("##audiosource", preview.c_str())) {
        if (ImGui::Selectable(tr("Off"), audio_.selected().empty())) {
            audio_.select("");
            settings_.audioDevice.clear();
        }
        if (ImGui::Selectable(tr("Demo signal"), audio_.selected() == AudioSystem::demoId())) {
            audio_.select(AudioSystem::demoId());
        }
        bool loopbackHeader = false;
        bool inputHeader = false;
        for (int pass = 0; pass < 2; ++pass) {
            for (const AudioDevice& device : audio_.devices()) {
                if (device.loopback != (pass == 0)) {
                    continue;
                }
                bool& header = pass == 0 ? loopbackHeader : inputHeader;
                if (!header) {
                    ui::sectionHeader(pass == 0 ? tr("System audio (what your PC plays)") : tr("Inputs (microphone, line-in)"));
                    header = true;
                }
                ImGui::PushID(device.id.c_str());
                if (ImGui::Selectable(device.name.c_str(), audio_.selected() == device.id)) {
                    if (audio_.select(device.id)) {
                        settings_.audioDevice = device.id;
                    } else {
                        toast(trMessage(audio_.error()));
                    }
                }
                ImGui::PopID();
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::SmallButton(trId("Refresh devices", "audioRefresh"))) {
        audioHub_.refreshDevices();
    }
    if (!audio_.error().empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.3f, 1.0f), "%s", trMessage(audio_.error()).c_str());
    }
    if (audio_.lost()) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.3f, 1.0f), "%s", tr("The audio device is no longer available."));
    }
    if (audio_.noSignal()) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("No sound is arriving on this device. Play something on this output or pick another source."));
    }
}

void App::drawAudioInputs() {
    if (!ui::collapsingHeader(trId("More inputs and mix", "audioMoreInputs"))) {
        return;
    }
    const char* routeNames[kAudioRouteMix + 1] = {tr("Input 1"), tr("Input 2"), tr("Input 3"), tr("Input 4"), tr("Input 5"), tr("Input 6"), tr("Input 7"), tr("Input 8"), tr("Mix of all inputs")};
    ImGui::PushID("audioInputs");
    ui::fieldLabel(routeNames[0]);
    ImGui::TextDisabled("%s", audioSourceLabel().c_str());
    ImGui::Checkbox(trId("In mix", "audioInMix"), &settings_.audioInput1Mix);
    for (int i = 0; i < kExtraAudioInputs; ++i) {
        ImGui::PushID(i);
        AudioSystem& input = audioHub_.input(i + 1);
        AudioExtraInput& extra = settings_.audioExtra[static_cast<size_t>(i)];
        ImGui::Separator();
        ui::fieldLabel(routeNames[i + 1]);
        std::string preview = tr("Off");
        if (!input.selected().empty()) {
            preview = input.selected();
            for (const AudioDevice& device : input.devices()) {
                if (device.id == input.selected()) {
                    preview = std::string(device.loopback ? tr("System audio: ") : tr("Input: ")) + device.name;
                }
            }
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##source", preview.c_str())) {
            if (ImGui::Selectable(tr("Off"), input.selected().empty())) {
                input.select("");
                extra.device.clear();
                saveSettings(settings_);
            }
            for (const AudioDevice& device : input.devices()) {
                ImGui::PushID(device.id.c_str());
                const std::string label = std::string(device.loopback ? tr("System audio: ") : tr("Input: ")) + device.name;
                if (ImGui::Selectable(label.c_str(), input.selected() == device.id)) {
                    if (!input.select(device.id)) {
                        toast(trMessage(input.error()));
                    }
                    extra.device = input.selected();
                    saveSettings(settings_);
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        ui::sliderFloat(trId("Gain", "audioInputGain"), &extra.gain, 0.1f, 8.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
        ImGui::Checkbox(trId("In mix", "audioInMix"), &extra.mix);
        if (input.features().active) {
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ui::kAccent);
            ImGui::ProgressBar(std::clamp(input.features().level, 0.0f, 1.0f), ImVec2(-FLT_MIN, ui::px(8.0f)), "");
            ImGui::PopStyleColor();
        }
        if (input.lost()) {
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("Waiting for the device. It connects again by itself."));
        } else if (input.noSignal()) {
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("No sound is arriving on this device. Play something on this output or pick another source."));
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    const auto routeCombo = [&](const char* id, const char* label, std::string& route, bool locked) {
        ui::fieldLabel(label);
        const bool clips = route == "clips";
        const int current = audioRouteFromName(clips ? std::string("1") : route);
        ImGui::BeginDisabled(locked);
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo(id, clips ? tr("Sound of the clips") : routeNames[current])) {
            for (int r = 0; r <= kAudioRouteMix; ++r) {
                if (ImGui::Selectable(routeNames[r], !clips && current == r)) {
                    route = audioRouteName(r);
                    saveSettings(settings_);
                }
            }
            if (!locked && ImGui::Selectable(tr("Sound of the clips"), clips)) {
                route = "clips";
                saveSettings(settings_);
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
    };
    routeCombo("##audioMain", tr("Drives the show"), settings_.audioMain, false);
    ImGui::SetItemTooltip("%s", tr("The show follows this input: the audio rows Bass, Mid, High, Level and Kick, the tempo and the beat. The sources Audio 1 to 4 always follow their own input."));
    routeCombo("##audioRecorder", tr("Recorder source"), settings_.audioRecorder, recorder_.active());
    ImGui::SetItemTooltip("%s", tr("The input that goes into a recording. It cannot be changed while recording."));
    ImGui::TextWrapped("%s", tr("The mix puts every input marked In mix together at 48 kHz with a simple conversion. That is good for the analysis. For the best sound in a recording choose one input."));
    ImGui::Checkbox(trId("Connect lost devices again", "audioReconnect"), &settings_.audioReconnect);
    ImGui::SetItemTooltip("%s", tr("Looks for a lost or missing device in the background and connects it again. The picture never waits for this."));
    ImGui::PopID();
}

void App::drawAudioTracking() {
    if (ui::section(tr("Beat tracking"))) {
        const char* methods[2] = {tr("Classic"), tr("Improved")};
        const int method = settings_.audioTracking == "improved" ? 1 : 0;
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##audioTracking", methods[method])) {
            for (int i = 0; i < 2; ++i) {
                if (ImGui::Selectable(methods[i], method == i)) {
                    settings_.audioTracking = i == 1 ? "improved" : "classic";
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Improved follows the tempo from every hit, keeps the beat through short breaks and puts the beats on a steady grid. Classic is the earlier detector."));
        if (method == 1) {
            const AudioFeatures& features = audioHub_.mainFeatures();
            if (features.active) {
                ImGui::TextDisabled("%s  %s %d%%  %s %d%%", features.tracking ? tr("Locked") : tr("Searching"), tr("Tempo"), static_cast<int>(features.bpmConfidence * 100.0f), tr("Beat"), static_cast<int>(features.beatConfidence * 100.0f));
            }
            ui::sliderFloat(trId("Audio latency", "audioLatency"), &settings_.audioLatencyMs, -250.0f, 250.0f, "%.0f ms");
            ImGui::SetItemTooltip("%s", tr("How long the sound takes to reach the analysis. Positive values place the beats earlier, negative values later. It only works with Improved."));
        }
        ui::fieldLabel(tr("Channel"));
        const char* channels[kAudioChannelCount] = {tr("Mix"), tr("Left"), tr("Right")};
        const int channel = static_cast<int>(audioChannelFromName(settings_.audioChannel.c_str()));
        ImGui::BeginDisabled(!audio_.channelSupported());
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##audioChannel", channels[channel])) {
            for (int i = 0; i < kAudioChannelCount; ++i) {
                if (ImGui::Selectable(channels[i], channel == i)) {
                    settings_.audioChannel = audioChannelName(static_cast<AudioChannel>(i));
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if (!audio_.channelSupported()) {
            ImGui::SetItemTooltip("%s", tr("This input always listens to both channels mixed."));
        }
        ui::sliderFloat(trId("Bass and mid split", "audioCrossLow"), &settings_.audioCrossLow, 60.0f, 400.0f, "%.0f Hz");
        ImGui::SetItemTooltip("%s", tr("Where the bands Bass, Mid and High meet. The defaults are 150 Hz and 2000 Hz."));
        ui::sliderFloat(trId("Mid and high split", "audioCrossHigh"), &settings_.audioCrossHigh, 800.0f, 6000.0f, "%.0f Hz");
    }
}

void App::drawAudioTab() {
    const AudioFeatures& features = engine_.audio();
    ImGui::Spacing();
    if (!features.active) {
        ImGui::TextWrapped("%s", tr("Audio is off. Clips and effects follow the BPM clock instead."));
    }

    ImVec2 size(ImGui::GetContentRegionAvail().x, ui::px(64.0f));
    ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), IM_COL32(14, 14, 17, 255));
    const float barWidth = size.x / static_cast<float>(kSpectrumBins);
    for (int i = 0; i < kSpectrumBins; ++i) {
        const float value = std::clamp(features.spectrum[static_cast<size_t>(i)], 0.0f, 1.0f);
        const float x0 = origin.x + barWidth * static_cast<float>(i);
        const float t = static_cast<float>(i) / static_cast<float>(kSpectrumBins - 1);
        const ImU32 color = IM_COL32(static_cast<int>(255.0f - 255.0f * t), static_cast<int>(115.0f + 85.0f * t), static_cast<int>(0.0f + 255.0f * t), 255);
        draw->AddRectFilled(ImVec2(x0, origin.y + size.y * (1.0f - value)), ImVec2(x0 + std::max(1.0f, barWidth - 1.0f), origin.y + size.y), color);
    }
    ImGui::Dummy(size);

    const char* names[4] = {tr("Bass"), tr("Mid"), tr("High"), tr("Level")};
    const float values[4] = {features.bass, features.mid, features.high, features.level};
    for (int i = 0; i < 4; ++i) {
        ui::fieldLabel(names[i]);
        const ImVec2 start = ImGui::GetCursorScreenPos();
        const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
        const float height = ui::px(8.0f);
        const float top = start.y + (ImGui::GetFrameHeight() - height) * 0.5f;
        draw->AddRectFilled(ImVec2(start.x, top), ImVec2(start.x + width, top + height), IM_COL32(14, 14, 17, 255), 2.0f);
        draw->AddRectFilled(ImVec2(start.x, top), ImVec2(start.x + width * std::clamp(values[i], 0.0f, 1.0f), top + height), ImGui::GetColorU32(ui::kAccent), 2.0f);
        ImGui::Dummy(ImVec2(width, ImGui::GetFrameHeight()));
    }

    ImVec2 dot = ImGui::GetCursorScreenPos();
    const float kick = std::clamp(features.kick, 0.0f, 1.0f);
    draw->AddCircleFilled(ImVec2(dot.x + ui::px(8.0f), dot.y + ui::px(9.0f)), ui::px(7.0f), ImGui::GetColorU32(ImVec4(ui::kAccent.x, ui::kAccent.y + (1.0f - ui::kAccent.y) * 0.5f * kick, ui::kAccent.z + (1.0f - ui::kAccent.z) * 0.5f * kick, 0.25f + 0.75f * kick)));
    ImGui::Dummy(ImVec2(ui::px(18.0f), ui::px(18.0f)));
    ImGui::SameLine();
    if (features.active && features.bpm > 0.0f) {
        ImGui::Text("%s %.1f BPM", tr("Detected tempo"), features.bpm);
        ImGui::SameLine();
        ImGui::TextDisabled("(%d%%)", static_cast<int>(features.bpmConfidence * 100.0f));
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Use", "audioUseBpm"))) {
            engine_.comp.bpm = std::clamp(features.bpm, 40.0f, 240.0f);
        }
    } else if (features.active) {
        ImGui::TextDisabled("%s", tr("Listening for the beat..."));
    } else {
        ImGui::TextDisabled("%s", tr("Beat"));
    }
    ImGui::Checkbox(trId("Sync BPM to audio", "audioSyncBpm"), &settings_.audioSyncBpm);

    if (ui::section(tr("Analysis"))) {
        ui::sliderFloat(trId("Gain", "audioGain"), &settings_.audioGain, 0.1f, 8.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
        ui::sliderFloat(trId("Smoothing", "audioSmoothing"), &settings_.audioSmoothing, 0.0f, 1.0f, "%.2f");
        ui::sliderFloat(trId("Beat sensitivity", "audioSensitivity"), &settings_.audioBeatSensitivity, 0.0f, 1.0f, "%.2f");
        drawAudioTracking();
        drawAudioInputs();

        ImGui::Spacing();
        ImGui::TextWrapped("%s", tr("System audio listens to everything your PC plays, for example a DJ program or a music player. Inputs are microphones, line-in and audio interfaces."));
        ImGui::TextWrapped("%s", tr("Use the Audio reactivity rows on layers, the master and effects to let values follow Bass, Mid, High, Level or Kick."));
    }
#if !defined(_WIN32)
    ImGui::TextWrapped("%s", tr("Capturing from devices is only available on Windows. Use the demo signal to try the audio reaction."));
#endif
}

void App::drawBrowser() {
    ImGui::Begin(trId("Browser", "browser"));
    if (ImGui::BeginTabBar("browser_tabs")) {
        const char* names[] = {trId("Presets", "tabPresets"), trId("Library", "tabLibrary")};
        for (int i = 0; i < 2; ++i) {
            ImGuiTabItemFlags flags = focusTab_ == i ? ImGuiTabItemFlags_SetSelected : 0;
            if (ImGui::BeginTabItem(names[i], nullptr, flags)) {
                if (i == 0) {
                    drawPresetsTab();
                } else {
                    drawLibraryTab();
                }
                ImGui::EndTabItem();
            }
        }
        if (focusTab_ >= 0 && ++focusTabAge_ > 6) {
            focusTab_ = -1;
            focusTabAge_ = 0;
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

}

namespace nvj {

const std::vector<std::string>& App::cachedEffectPresets(const std::string& effectName) {
    const double now = ImGui::GetTime();
    if (now - effectPresetCacheAt_ > 3.0) {
        effectPresetCache_.clear();
        effectPresetCacheAt_ = now;
    }
    const auto found = effectPresetCache_.find(effectName);
    if (found != effectPresetCache_.end()) {
        return found->second;
    }
    const std::filesystem::path root = std::filesystem::path(userDataDir()) / "effect_presets";
    return effectPresetCache_[effectName] = effectpresets::list(root, effectName);
}

bool App::loadEffectPreset(EffectSlot& slot, int effect, const std::string& preset) {
    const std::vector<EffectDef>& library = effectLibrary();
    if (effect < 0 || effect >= static_cast<int>(library.size())) {
        return false;
    }
    std::string text;
    const std::filesystem::path root = std::filesystem::path(userDataDir()) / "effect_presets";
    if (!effectpresets::load(root, library[static_cast<size_t>(effect)].name, preset, text)) {
        toast(tr("This preset could not be read"));
        return false;
    }
    const editclip::Pasted pasted = editclip::parse(text);
    if (!pasted.ok() || pasted.kind != editclip::Kind::Effect || pasted.effect.effect != effect) {
        toast(tr("This preset could not be read"));
        return false;
    }
    setEffect(slot, effect);
    editclip::pasteEffect(slot, pasted);
    return true;
}

}
