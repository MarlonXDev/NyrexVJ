#include "app/app.hpp"

#include "app/color_tools.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"
#include "core/text_search.hpp"
#include "core/visible_layers.hpp"
#include "render/clip_library.hpp"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>
#include <vector>

namespace nvj {

namespace {

constexpr float kQuietDb = -48.0f;
constexpr double kNewShowSeconds = 4.0;
constexpr int kNewShowFrames = 3;
constexpr int kMostClipsShown = 200;
const ImVec4 kStillTone(0.45f, 0.80f, 1.0f, 1.0f);

void placeNextButton(const char* label, float left) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float width = ImGui::CalcTextSize(label).x + style.FramePadding.x * 2.0f;
    const float right = ImGui::GetWindowPos().x + ImGui::GetContentRegionMax().x;
    if (ImGui::GetItemRectMax().x + style.ItemSpacing.x + width <= right) {
        ImGui::SameLine();
    } else {
        ImGui::SetCursorScreenPos(ImVec2(left, ImGui::GetCursorScreenPos().y));
    }
}

float rawDecibels(const AudioFeatures& features, float autoGain) {
    return features.level * 55.0f - 60.0f - 20.0f * std::log10(std::max(autoGain, 0.001f));
}

bool hadPictureSinceOpened(const Engine& engine, const ClipDef& def) {
    switch (def.kind) {
    case ClipKind::NdiSource:
        return engine.liveInfo(LiveKind::Ndi, def.sceneIndex).status.frames > 0;
    case ClipKind::StreamSource:
        return engine.liveInfo(LiveKind::Stream, def.sceneIndex).status.frames > 0;
    case ClipKind::PluginSource:
        return engine.liveInfo(LiveKind::Plugin, def.sceneIndex).status.frames > 0;
    case ClipKind::CameraSource:
        return engine.liveInfo(LiveKind::Camera, def.sceneIndex).status.frames > 0;
    default:
        return false;
    }
}

}

void App::toggleStillPicture() {
    engine_.setStillPicture(!engine_.stillPicture() || engine_.holdingForNewShow());
    showChange_.waiting = false;
}

void App::toggleEmergencyPicture() {
    engine_.setEmergencyPicture(!engine_.emergencyPicture());
}

void App::serviceCover(double dt) {
    CoverRun& run = coverRun_;
    engine_.setCover(settings_.cover);
    const Composition& comp = engine_.comp;
    const std::vector<ClipDef>& library = clipLibrary();
    run.inputs.clear();
    const auto watch = [&](int clip, bool shown) {
        if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
            return;
        }
        const ClipDef& def = library[static_cast<size_t>(clip)];
        if (def.isLive() || def.kind == ClipKind::SpoutSource) {
            run.inputs.push_back({def.name, engine_.livePictureArrives(def), hadPictureSinceOpened(engine_, def), shown});
        }
    };
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (!layerReachesOutput(comp, l, engine_.liveLayerValues(l)[0])) {
            continue;
        }
        const int clip = layer.cells[static_cast<size_t>(layer.activeColumn)];
        if (clip >= 0 && static_cast<size_t>(clip) < library.size() && library[static_cast<size_t>(clip)].isLineUp()) {
            watch(engine_.lineUpClipShown(library[static_cast<size_t>(clip)].sceneIndex), true);
        } else {
            watch(clip, true);
        }
    }
    if (const std::string& opening = engine_.lineUpShown().waitingSource; !opening.empty()) {
        watch(clipIndexByName(opening), false);
    }
    const bool seen = !engine_.blackout && !engine_.stillPicture() && masterReachesOutput(comp.master);
    run.guard.update(run.inputs, settings_.cover.byItself && seen ? static_cast<double>(settings_.cover.afterSeconds) : -1.0, dt);
    for (const std::string& name : run.guard.lost()) {
        run.signals.push_back({EventKind::InputLost, name});
        logLine("Live source without a picture: " + name);
    }
    for (const std::string& name : run.guard.back()) {
        run.signals.push_back({EventKind::InputBack, name});
        logLine("Live source is back: " + name);
    }
    switch (run.automatic.update(settings_.cover.byItself, run.guard.anyCovered(), engine_.emergencyPicture())) {
    case AutoCoverStep::Cover:
        engine_.setEmergencyPicture(true);
        warn(std::string(tr("Emergency picture on, no picture from")) + " " + run.guard.coveredInput(), "emergency");
        break;
    case AutoCoverStep::Release:
        engine_.setEmergencyPicture(false);
        warningOver("emergency", tr("The live source is back, the emergency picture is off"));
        break;
    default:
        break;
    }
    const AudioFeatures& audio = audioHub_.mainFeatures();
    const bool heard = audio.active && rawDecibels(audio, audioHub_.mainAutoGain()) >= kQuietDb;
    if (heard) {
        run.silentSeconds = 0.0;
    } else if (audio.active || run.silentSeconds >= 0.0) {
        run.silentSeconds = std::max(run.silentSeconds, 0.0) + dt;
    }
}

void App::serviceShowChange() {
    if (!engine_.holdingForNewShow()) {
        showChange_.waiting = false;
        return;
    }
    const std::vector<ClipDef>& library = clipLibrary();
    bool ready = true;
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = engine_.comp.layers[static_cast<size_t>(l)];
        const int clip = layerReachesOutput(engine_.comp, l, engine_.liveLayerValues(l)[0]) ? layer.cells[static_cast<size_t>(layer.activeColumn)] : -1;
        if (clip < 0 || static_cast<size_t>(clip) >= library.size() || library[static_cast<size_t>(clip)].missing) {
            continue;
        }
        const MediaPlayer* player = engine_.mediaPlayer(clip);
        const bool failed = player != nullptr && player->state() == MediaState::Failed;
        ready = ready && (failed || (engine_.layerLive(l) && (player == nullptr || player->ready())));
    }
    showChange_.readyFrames = ready ? showChange_.readyFrames + 1 : 0;
    if (!showChange_.waiting || showChange_.readyFrames >= kNewShowFrames || steadyNowSeconds() - showChange_.since > kNewShowSeconds) {
        engine_.showNewShow(showChange_.transition, showChange_.seconds);
        showChange_.waiting = false;
    }
}

void App::drawCoverButtons() {
    const float left = ImGui::GetItemRectMin().x;
    placeNextButton(tr("Still picture"), left);
    bool still = engine_.stillPicture() && !engine_.holdingForNewShow();
    if (ui::toggleButton(trId("Still picture", "coverStill"), still)) {
        toggleStillPicture();
    }
    ImGui::SetItemTooltip("%s  %s", tr("Holds the picture on every way out: outputs, stream, Spout, NDI, webcam and SDI. You can rebuild the show unseen. The second click goes on with a short fade. The light strip keeps running."), shortcuts::format(shortcuts_.get(shortcuts::Action::StillPicture)).c_str());
    placeNextButton(tr("Emergency picture"), left);
    bool emergency = engine_.emergencyPicture();
    if (ui::toggleButton(trId("Emergency picture", "coverEmergency"), emergency)) {
        toggleEmergencyPicture();
    }
    ImGui::SetItemTooltip("%s  %s\n%s", tr("Lays the emergency picture over everything at once. The second click takes it away again."), shortcuts::format(shortcuts_.get(shortcuts::Action::EmergencyAnywhere)).c_str(), tr("Right click to choose the picture."));
    if (ImGui::BeginPopupContextItem("##coverMenu")) {
        if (ImGui::MenuItem(tr("Choose..."))) {
            openSettings(SettingsOutput);
        }
        ImGui::EndPopup();
    }
}

void App::drawCoverSigns(bool menuBar) {
    const auto sign = [menuBar](const ImVec4& color, const std::string& text, const char* tip) {
        ImGui::TextColored(color, "%s", text.c_str());
        if (tip != nullptr) {
            ImGui::SetItemTooltip("%s", tip);
        }
        if (!menuBar) {
            ImGui::SameLine();
        }
    };
    if (engine_.emergencyPicture() || engine_.emergencyLevel() > 0.0f) {
        sign(ui::kOnAir, tr("Emergency picture"), engine_.restingUnderCover() ? tr("The show is very slow at the moment and is drawn only now and then, so that you can work on it.") : nullptr);
    }
    if (engine_.holdingForNewShow()) {
        sign(kStillTone, tr("Loading..."), nullptr);
    } else if (engine_.stillPicture()) {
        sign(kStillTone, tr("Still picture"), tr("The audience sees the held picture. What you change now is not visible yet."));
    }
    for (int output = 0; output < kMaxOutputs; ++output) {
        if (outputs_.isOpen(output) && outputs_.frozen(output)) {
            sign(kStillTone, std::string(tr("Output")) + " " + std::to_string(output + 1) + ": " + tr("Freeze"), tr("The audience sees the held picture. What you change now is not visible yet."));
        }
    }
    if (menuBar && engine_.preparedDeck() >= 0) {
        sign(ui::kPrepareText, tr("PREPARING"), nullptr);
    }
    const int next = upcomingDj();
    if (menuBar || next < 0 || engine_.comp.lineup.entries[static_cast<size_t>(next)].minutes < 0 || !lineUpDue(next)) {
        return;
    }
    const std::vector<LineUpIssue>& issues = lineUpIssues(next);
    const auto blocking = std::find_if(issues.begin(), issues.end(), [](const LineUpIssue& issue) { return lineUpIssueBlocks(issue.problem); });
    if (blocking == issues.end()) {
        return;
    }
    sign(ui::kWarn, engine_.comp.lineup.entries[static_cast<size_t>(next)].name + ": " + tr("Not ready"), lineUpIssueText(*blocking).c_str());
    if (ImGui::IsItemClicked()) {
        lineUpWindow_.open = true;
        lineUpWindow_.focus = true;
    }
}

void App::drawStillInset(const ImVec2& min, const ImVec2& size) {
    if (!engine_.pictureCovered()) {
        return;
    }
    const bool emergency = engine_.emergencyLevel() > 0.0f;
    const GLuint texture = engine_.outputTexture();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 inset(size.x * 0.34f, size.y * 0.34f);
    const float gap = ui::px(6.0f);
    const ImVec2 at(min.x + size.x - inset.x - gap, min.y + gap);
    const ImVec2 end(at.x + inset.x, at.y + inset.y);
    const ImU32 tone = ImGui::GetColorU32(emergency ? ui::kOnAir : kStillTone);
    const char* text = tr("The audience sees");
    const float line = ImGui::GetTextLineHeight();
    draw->AddRectFilled(ImVec2(at.x, at.y), ImVec2(end.x, end.y + line + 4.0f), IM_COL32(10, 10, 12, 235));
    draw->AddImage(ui::texId(texture), at, end, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    draw->AddRect(ImVec2(at.x, at.y), ImVec2(end.x, end.y + line + 4.0f), tone, 0.0f, 0, 2.0f);
    draw->PushClipRect(at, ImVec2(end.x, end.y + line + 4.0f), true);
    draw->AddText(ImVec2(at.x + 5.0f, end.y + 2.0f), tone, text);
    draw->PopClipRect();
    const char* behind = tr("Not visible yet");
    const ImVec2 label(min.x + gap, min.y + gap);
    const ImVec2 extent = ImGui::CalcTextSize(behind);
    draw->AddRectFilled(label, ImVec2(label.x + extent.x + 10.0f, label.y + extent.y + 6.0f), IM_COL32(10, 10, 12, 210));
    draw->AddText(ImVec2(label.x + 5.0f, label.y + 3.0f), tone, behind);
}

void App::drawCoverSettings() {
    if (!ui::section(tr("Still picture and emergency picture"))) {
        return;
    }
    CoverSettings& cover = settings_.cover;
    const CoverSettings before = cover;
    const std::vector<ClipDef>& library = clipLibrary();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Lays the emergency picture over everything at once. The second click takes it away again."));
    ImGui::PopTextWrapPos();
    if (ui::beginCombo(tr("Emergency picture"), cover.clip.empty() ? tr("Only the color") : cover.clip.c_str())) {
        static char search[96] = {};
        if (ImGui::IsWindowAppearing()) {
            search[0] = '\0';
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##coverSearch", tr("Search a clip"), search, sizeof(search));
        if (ImGui::Selectable(tr("Only the color"), cover.clip.empty())) {
            cover.clip.clear();
        }
        const std::vector<std::string> words = textsearch::words(search);
        int shown = 0;
        for (size_t i = 0; i < library.size() && shown < kMostClipsShown; ++i) {
            const ClipDef& def = library[i];
            if (def.isRoute() || def.isLineUp() || def.isAudio() || def.isClipList() || def.isFilePlaceholder() || !textsearch::matchesAll(textsearch::Haystack(def.name), words)) {
                continue;
            }
            ++shown;
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Selectable(def.name.c_str(), def.name == cover.clip)) {
                cover.clip = def.name;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_CLIP")) {
            const int clip = *static_cast<const int*>(payload->Data);
            if (clip >= 0 && static_cast<size_t>(clip) < library.size() && !library[static_cast<size_t>(clip)].isRoute() && !library[static_cast<size_t>(clip)].isLineUp()) {
                cover.clip = library[static_cast<size_t>(clip)].name;
            }
        }
        ImGui::EndDragDropTarget();
    }
    colortools::edit3(trId("Color", "coverColor"), cover.color.data());
    if (!cover.clip.empty() && !engine_.emergencyReady()) {
        ImGui::TextColored(ui::kWarn, "%s", tr("The emergency picture is not loaded. Until then the color is shown."));
    }
    ui::sliderFloat(trId("Fade", "coverFade"), &cover.fade, 0.0f, kMaxCoverFade, "%.1f s");
    ImGui::Checkbox(trId("Switch it on by itself when a live source on air has no picture", "coverByItself"), &cover.byItself);
    if (cover.byItself) {
        ui::sliderFloat(trId("After", "coverAfter"), &cover.afterSeconds, kMinCoverWait, 30.0f, "%.0f s");
        ImGui::SetItemTooltip("%s", tr("It goes away by itself when the picture is back."));
    }
    ui::sliderFloat(trId("Fade after the still picture", "coverStillFade"), &cover.stillFade, 0.0f, kMaxCoverFade, "%.1f s");
    ImGui::Checkbox(trId("The recording shows them too", "coverRecording"), &cover.inRecording);
    ImGui::SetItemTooltip("%s", tr("Off: a recording of the whole picture goes on with the real picture of the show. A recording of one output or of a bus always shows what the audience sees."));
    if (ImGui::Checkbox(trId("Load a show with its transition", "softShowLoad"), &settings_.softShowLoad)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("The last picture is held until the first clips of the new show are loaded. Then the transition of the old show runs."));
    if (!(cover == before) && !ImGui::IsAnyItemActive()) {
        saveSettings(settings_);
    } else if (!(cover == before)) {
        coverDirty_ = true;
    }
    if (coverDirty_ && !ImGui::IsAnyItemActive()) {
        coverDirty_ = false;
        saveSettings(settings_);
    }
}

}
