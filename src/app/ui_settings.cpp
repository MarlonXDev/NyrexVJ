#include "app/app.hpp"

#include "app/id_audit.hpp"
#include "app/ui_common.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>

namespace nvj {

namespace {

constexpr float kNavigationWidth = 210.0f;
constexpr float kNarrowWindow = 640.0f;
constexpr float kLowestWidth = 420.0f;
constexpr float kWindowMargin = 8.0f;
constexpr size_t kMaxHits = 40;
constexpr double kTargetSeconds = 2.6;

void observeSettingsLabel(const char* label) {
    if (ui::labelFinder.inHeader) {
        return;
    }
    ui::reportLabel(label, ImGui::GetCurrentContext()->LastItemData.Rect);
}

void keepWindowOnScreen() {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    if (window->DockIsActive || window->ViewportId != viewport->ID) {
        return;
    }
    const float margin = ui::px(kWindowMargin);
    const ImVec2 room(viewport->WorkSize.x - margin * 2.0f, viewport->WorkSize.y - margin * 2.0f);
    const ImVec2 size(std::min(window->SizeFull.x, std::max(room.x, 160.0f)), std::min(window->SizeFull.y, std::max(room.y, 120.0f)));
    const ImVec2 lowest(viewport->WorkPos.x + margin, viewport->WorkPos.y + margin);
    const ImVec2 pos(std::clamp(window->Pos.x, lowest.x, std::max(lowest.x, lowest.x + room.x - size.x)), std::clamp(window->Pos.y, lowest.y, std::max(lowest.y, lowest.y + room.y - size.y)));
    if (std::fabs(size.x - window->SizeFull.x) > 0.5f || std::fabs(size.y - window->SizeFull.y) > 0.5f) {
        ImGui::SetWindowSize(size, ImGuiCond_Always);
    }
    if (std::fabs(pos.x - window->Pos.x) > 0.5f || std::fabs(pos.y - window->Pos.y) > 0.5f) {
        ImGui::SetWindowPos(pos, ImGuiCond_Always);
    }
}

}

unsigned App::audioInputMask() const {
    unsigned mask = 0;
    for (int i = 0; i < kAudioInputMax; ++i) {
        if (audioHub_.input(i).active()) {
            mask |= 1u << static_cast<unsigned>(i);
        }
    }
    return mask;
}

void App::openSettings(int page) {
    settingsOpen_ = true;
    settingsFocus_ = true;
    if (page >= 0) {
        settingsPage_ = std::clamp(page, 0, static_cast<int>(SettingsPageCount) - 1);
        settingsQuery_[0] = '\0';
    }
    uiScaleEdit_ = settings_.uiScale;
}

void App::openSettingsAt(const SettingsHit& hit) {
    settingsOpen_ = true;
    settingsFocus_ = true;
    settingsPage_ = std::clamp(hit.page, 0, static_cast<int>(SettingsPageCount) - 1);
    uiScaleEdit_ = settings_.uiScale;
    ui::LabelFinder& finder = ui::labelFinder;
    finder.active = !hit.section.empty() || !hit.label.empty();
    finder.section = hit.section;
    finder.label = hit.label;
    finder.found = false;
    settingsTargetScroll_ = finder.active;
    settingsTargetFrames_ = 0;
    settingsTargetUntil_ = ImGui::GetTime() + kTargetSeconds;
}

void App::serviceSettingsTarget() {
    ui::LabelFinder& finder = ui::labelFinder;
    if (!finder.active) {
        return;
    }
    constexpr int kSettle = 3;
    constexpr int kSteps = 12;
    ++settingsTargetFrames_;
    const double now = ImGui::GetTime();
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (finder.found) {
        if (settingsTargetScroll_ && settingsTargetFrames_ >= kSettle) {
            ImGui::SetScrollFromPosY(window, finder.rect.Min.y - window->Pos.y, 0.3f);
            settingsTargetScroll_ = false;
            settingsTargetUntil_ = now + kTargetSeconds;
        }
        const float left = static_cast<float>(std::clamp((settingsTargetUntil_ - now) / 0.6, 0.0, 1.0));
        const float grow = ui::px(3.0f);
        ImVec4 color = ui::kAccent;
        color.w = left;
        ImGui::GetWindowDrawList()->AddRect(ImVec2(finder.rect.Min.x - grow, finder.rect.Min.y - grow), ImVec2(finder.rect.Max.x + grow, finder.rect.Max.y + grow), ImGui::GetColorU32(color), 0.0f, 0, std::max(1.5f, ui::px(1.5f)));
    } else if (!finder.label.empty() && settingsTargetFrames_ % kSettle == 0) {
        const int step = settingsTargetFrames_ / kSettle - 1;
        settingsTargetUntil_ = now + kTargetSeconds;
        if (step >= kSteps || (step > 0 && window->Scroll.y >= window->ScrollMax.y - 1.0f)) {
            finder.label.clear();
            settingsTargetFrames_ = 0;
        } else if (step == 0 && finder.sectionFound) {
            ImGui::SetScrollFromPosY(window, finder.sectionRect.Min.y - window->Pos.y, 0.0f);
        } else {
            ImGui::SetScrollY(window, step == 0 ? 0.0f : window->Scroll.y + window->InnerRect.GetHeight() * 0.7f);
        }
    }
    finder.found = false;
    finder.sectionFound = false;
    if (now > settingsTargetUntil_ && settingsTargetFrames_ > 8) {
        finder.active = false;
        finder.section.clear();
        finder.label.clear();
    }
}

void App::drawSettingsNavigation() {
    const float height = std::ceil(ImGui::GetTextLineHeight() + ui::px(8.0f));
    const float indent = ui::px(10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, ui::px(1.0f)));
    for (int g = 0; g < settingsGroupCount(); ++g) {
        const SettingsGroupInfo& group = settingsGroup(g);
        if (g > 0) {
            ImGui::Dummy(ImVec2(0.0f, ui::px(5.0f)));
        }
        ImGui::TextDisabled("%s", tr(group.title));
        for (int i = 0; i < group.count; ++i) {
            const int page = group.pages[i].page;
            ImGui::PushID(page);
            const bool selected = settingsPage_ == page;
            const ImVec2 pos = ImGui::GetCursorScreenPos();
            const float width = ImGui::GetContentRegionAvail().x;
            if (ImGui::Selectable("##settingsNav", selected, 0, ImVec2(0.0f, height))) {
                settingsPage_ = page;
            }
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const float textTop = pos.y + std::floor((height - ImGui::GetTextLineHeight()) * 0.5f);
            ImGui::RenderTextEllipsis(draw, ImVec2(pos.x + indent, textTop), ImVec2(pos.x + width, textTop + ImGui::GetTextLineHeight()), pos.x + width, tr(group.pages[i].title), nullptr, nullptr);
            if (selected) {
                draw->AddRectFilled(ImVec2(pos.x, pos.y), ImVec2(pos.x + ui::px(3.0f), pos.y + height), ImGui::GetColorU32(ui::kAccent));
            }
            ImGui::PopID();
        }
    }
    ImGui::PopStyleVar();
}

void App::drawSettingsResults() {
    const int language = static_cast<int>(currentLanguage());
    if (settingsQueryDone_ != settingsQuery_ || settingsQueryLanguage_ != language) {
        settingsQueryDone_ = settingsQuery_;
        settingsQueryLanguage_ = language;
        settingsHits_ = searchSettings(settingsQueryDone_, kMaxHits);
        settingsHitPick_ = 0;
    }
    if (settingsHits_.empty()) {
        ImGui::TextDisabled("%s", tr("Nothing found"));
        return;
    }
    const float line = ImGui::GetTextLineHeight();
    const float height = std::ceil(line * 2.0f + ui::px(8.0f));
    for (size_t i = 0; i < settingsHits_.size(); ++i) {
        const SettingsHit& hit = settingsHits_[i];
        ImGui::PushID(static_cast<int>(i));
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const float right = pos.x + ImGui::GetContentRegionAvail().x;
        const bool picked = static_cast<int>(i) == settingsHitPick_;
        if (ImGui::Selectable("##settingsHit", picked, 0, ImVec2(0.0f, height))) {
            settingsHitPick_ = static_cast<int>(i);
            openSettingsAt(hit);
        }
        const std::string page = tr(settingsPageInfo(hit.page).title);
        const std::string name = !hit.label.empty() ? hit.label : (!hit.section.empty() ? hit.section : page);
        const std::string place = hit.label.empty() || hit.section.empty() ? page : page + ", " + hit.section;
        const float top = pos.y + ui::px(4.0f);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImGui::RenderTextEllipsis(draw, ImVec2(pos.x + ui::px(4.0f), top), ImVec2(right, top + line), right, name.c_str(), nullptr, nullptr);
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::RenderTextEllipsis(draw, ImVec2(pos.x + ui::px(4.0f), top + line), ImVec2(right, top + line * 2.0f), right, place.c_str(), nullptr, nullptr);
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s\n%s", name.c_str(), place.c_str());
        }
        ImGui::PopID();
    }
}

void App::drawSettingsPagePicker() {
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ui::beginCombo("##settingsPagePicker", tr(settingsPageInfo(settingsPage_).title), ImGuiComboFlags_HeightLargest)) {
        for (int g = 0; g < settingsGroupCount(); ++g) {
            const SettingsGroupInfo& group = settingsGroup(g);
            ImGui::TextDisabled("%s", tr(group.title));
            for (int i = 0; i < group.count; ++i) {
                ImGui::PushID(group.pages[i].page);
                if (ImGui::Selectable(tr(group.pages[i].title), settingsPage_ == group.pages[i].page)) {
                    settingsPage_ = group.pages[i].page;
                }
                ImGui::PopID();
            }
        }
        ImGui::EndCombo();
    }
}

void App::drawSettingsWindow() {
    const auto follow = [this](bool shown) {
        const bool controlPage = shown && settingsPage_ == SettingsControl;
        if (controlPageShown_ && !controlPage) {
            control_.stopLearning();
            keyLearn_ = -1;
        }
        controlPageShown_ = controlPage;
        if (!shown || ImGui::GetIO().AppFocusLost || !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
            shortcutCapture_ = -1;
        }
    };
    if (!settingsOpen_) {
        follow(false);
        return;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float height = std::clamp(viewport->WorkSize.y / ui::scale() * 0.68f, 460.0f, 760.0f);
    ui::setNextWindowSize(ImVec2(980.0f, height), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - ui::px(16.0f), viewport->WorkPos.y + viewport->WorkSize.y - ui::px(16.0f)), ImGuiCond_FirstUseEver, ImVec2(1.0f, 1.0f));
    const float room = viewport->WorkSize.y / ui::scale() - kWindowMargin * 2.0f;
    ui::setNextWindowSizeConstraints(ImVec2(kLowestWidth, std::clamp(room, 60.0f, 300.0f)), ImVec2(FLT_MAX, FLT_MAX));
    if (settingsFocus_) {
        ImGui::SetNextWindowFocus();
        settingsFocus_ = false;
    }
    const bool capturing = shortcutCapture_ >= 0;
    const bool shown = ui::beginTool(trId("Settings", "settingsWindow"), &settingsOpen_, ImGuiWindowFlags_NoCollapse);
    settingsOpen_ = settingsOpen_ || (capturing && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
    follow(shown);
    if (!shown) {
        ImGui::End();
        return;
    }
    if (ImGui::IsWindowAppearing()) {
        keepWindowOnScreen();
    }
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && io.KeyCtrl && !io.KeyShift && !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_F, false)) {
        settingsSearchFocus_ = true;
    }

    const bool narrow = ImGui::GetContentRegionAvail().x < ui::px(kNarrowWindow);
    const auto drawSearch = [this]() {
        if (settingsSearchFocus_) {
            ImGui::SetKeyboardFocusHere();
            settingsSearchFocus_ = false;
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        const bool entered = ImGui::InputTextWithHint("##settingsSearch", tr("Search settings"), settingsQuery_, sizeof(settingsQuery_), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_EscapeClearsAll);
        const bool typing = ImGui::IsItemActive() || entered;
        ImGui::SetItemTooltip("%s", tr("Finds single settings on all pages. Ctrl+F puts the cursor here."));
        if (typing && !settingsHits_.empty() && settingsQuery_[0] != '\0') {
            const int last = static_cast<int>(settingsHits_.size()) - 1;
            if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
                settingsHitPick_ = std::min(settingsHitPick_ + 1, last);
            }
            if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
                settingsHitPick_ = std::max(settingsHitPick_ - 1, 0);
            }
            if (entered && settingsQueryDone_ == settingsQuery_) {
                openSettingsAt(settingsHits_[static_cast<size_t>(std::clamp(settingsHitPick_, 0, last))]);
            }
        }
    };

    const bool searching = settingsQuery_[0] != '\0';
    if (narrow) {
        drawSearch();
        if (searching) {
            ImGui::BeginChild("settingsHits", ImVec2(0.0f, ui::px(150.0f)), ImGuiChildFlags_Borders);
            drawSettingsResults();
            ImGui::EndChild();
        }
        drawSettingsPagePicker();
    } else {
        ImGui::BeginGroup();
        ImGui::BeginChild("settingsNav", ImVec2(ui::px(kNavigationWidth), 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
        drawSearch();
        ImGui::Spacing();
        ImGui::BeginChild("settingsNavList");
        if (searching) {
            drawSettingsResults();
        } else {
            drawSettingsNavigation();
        }
        ImGui::EndChild();
        ImGui::EndChild();
        ImGui::EndGroup();
        ImGui::SameLine();
    }
    ImGui::BeginChild("settingsPage", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    if (settingsShownPage_ != settingsPage_) {
        settingsShownPage_ = settingsPage_;
        ImGui::SetScrollY(0.0f);
    }
    ui::LabelFinder& finder = ui::labelFinder;
    const bool observing = finder.active || finder.seen != nullptr;
    finder.inSection = finder.section.empty();
    finder.here = observing;
    if (observing) {
        idaudit::observeLabels(&observeSettingsLabel);
    }
    drawSettingsPage(settingsPage_);
    if (observing) {
        idaudit::observeLabels(nullptr);
    }
    finder.here = false;
    serviceSettingsTarget();
    ImGui::EndChild();
    ImGui::End();
}

void App::drawSettingsHeader(int page) {
    const SettingsPageInfo& info = settingsPageInfo(page);
    const char* resetLabel = tr("Reset this page");
    const float buttonWidth = ImGui::CalcTextSize(resetLabel).x + ImGui::GetStyle().FramePadding.x * 2.0f;
    const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.45f);
    ImGui::TextColored(ui::kAccent, "%s", tr(info.title));
    ImGui::PopFont();
    if (info.resets) {
        const auto recording = [this, page]() { return page == SettingsRecording && recorder_.active(); };
        ImGui::SameLine(std::max(right - buttonWidth, ImGui::GetCursorPosX() + ui::px(12.0f)));
        ImGui::BeginDisabled(recording());
        if (ImGui::Button(trId("Reset this page", "settingsReset"))) {
            const std::string title = tr(info.title);
            const char* text = page == SettingsShortcuts ? tr("Replaces all shortcuts with the ones of the preset. Your current shortcuts are only kept if you saved them as a preset.") : tr("The values on this page go back to their defaults. Chosen devices, folders, names, addresses, mappings and lists that you made stay as they are.");
            ask({std::string(tr("Reset this page")) + ": " + title, text, tr("Reset"), [this, page, recording]() {
                     if (recording()) {
                         warn(tr("Stop the recording first."));
                         return;
                     }
                     resetSettingsPage(page);
                     toast(std::string(tr("Page reset: ")) + tr(settingsPageInfo(page).title));
                 }, std::string()});
        }
        ImGui::EndDisabled();
        if (recording()) {
            ImGui::SetItemTooltip("%s", tr("Stop the recording first."));
        }
    }
    ui::helpText(tr(info.hint));
    ImGui::Spacing();
}

void App::drawSettingsPage(int page) {
    if (page != SettingsShortcuts) {
        shortcutCapture_ = -1;
    }
    drawSettingsHeader(page);
    const ui::RowScope rows;
    switch (page) {
    case SettingsGeneral:
        drawGeneralPage();
        break;
    case SettingsAppearance:
        drawAppearancePage();
        break;
    case SettingsAudio:
        drawAudioPage();
        break;
    case SettingsOutput:
        drawOutputPage();
        break;
    case SettingsStream:
        drawStreamPage();
        break;
    case SettingsRecording:
        drawRecordingPage();
        break;
    case SettingsVideo:
        drawVideoPage();
        break;
    case SettingsControl:
        drawControlPage();
        break;
    case SettingsStage:
        drawStagePage();
        break;
    case SettingsSync:
        drawSyncPage();
        break;
    case SettingsUpdates:
        drawUpdateSection();
        break;
    case SettingsShortcuts:
        drawShortcutsPage();
        break;
    case SettingsPerformance:
        drawPerformancePage();
        break;
    case SettingsPlugins:
        drawPluginsPage();
        break;
    case SettingsReport:
        drawReportPage();
        break;
    default:
        drawAboutPage();
        break;
    }
}

}
