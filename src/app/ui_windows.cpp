#include "app/app.hpp"

#include "app/look_window.hpp"
#include "app/transition_window.hpp"
#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/text_search.hpp"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

std::vector<ToolWindow> App::toolWindows() {
    using shortcuts::Action;
    std::vector<ToolWindow> list;
    list.reserve(48);
    const auto key = [this](Action action) { return shortcuts::format(shortcuts_.get(action)); };
    const auto flag = [&list](const char* group, const char* label, bool& open, std::string shortcut = std::string()) {
        bool* value = &open;
        list.push_back({group, label, open, true, [value]() { *value = !*value; }, std::move(shortcut)});
    };
    const auto custom = [&list](const char* group, const char* label, bool open, bool inMenu, std::function<void()> toggle, std::string shortcut = std::string()) {
        list.push_back({group, label, open, inMenu, std::move(toggle), std::move(shortcut)});
    };

    custom("Live", "Timeline", timelineOpen_, true, [this]() {
        timelineOpen_ = !timelineOpen_;
        timelineFocus_ = timelineOpen_;
    }, key(Action::ToggleTimeline));
    custom("Live", "Line-up", lineUpWindow_.open, true, [this]() {
        lineUpWindow_.open = !lineUpWindow_.open;
        lineUpWindow_.focus = lineUpWindow_.open;
    }, key(Action::ToggleLineUp));
    flag("Live", "Event automation", eventsOpen_);
    flag("Live", "Looks", lookWindow_->open);
    flag("Live", "Transitions", transitionWindow_->open);
    flag("Live", "DJ show automation", djShowOpen_);
    flag("Live", "Show schedule", scheduleOpen_);
    flag("Live", "Show notes", notesOpen_);
    flag("Live", "Pre-show check", preShowOpen_);
    flag("Live", "Clip clock", clipClockOpen_);
    flag("Live", "Timecode", bigTimecodeOpen_);
    flag("Live", "Dashboard", dashboardOpen_);
    flag("Live", "Find a clip in all decks", findInDecksOpen_);
    flag("Live", "Media manager", mediaManagerOpen_, key(Action::OpenMediaManager));

    flag("Sound and beat", "Level meter", levelMeterOpen_);
    flag("Sound and beat", "Clip sound", clipAudioOpen_);

    flag("Picture and output", "Multiview", multiviewOpen_, key(Action::ToggleMultiview));
    flag("Picture and output", "Scopes", scopesOpen_);
    flag("Picture and output", "Shared playhead", sharedPlayheadOpen_);
    flag("Picture and output", "Draw on the output", liveDrawOpen_);
    flag("Picture and output", "Make a QR code", qrOpen_);
    flag("Picture and output", "Video routing", routingOpen_);
    flag("Picture and output", "Offline render", offlineOpen_);
    flag("Picture and output", "Batch converter", batchOpen_);
    flag("Picture and output", "Hot standby", failoverOpen_);

    flag("Light and control", "Pixel mapping", pixelsOpen_);
    flag("Light and control", "Stage simulator", stageOpen_);
    flag("Light and control", "VRChat stage toolkit", stageToolOpen_);
    flag("Light and control", "Laser output", laserOpen_);
    flag("Light and control", "MIDI, OSC and DMX monitor", monitorOpen_);

    custom("Creator", "Clip Creator", creatorOpen_, false, [this]() { openCreator(); }, key(Action::OpenCreator));
    custom("Creator", "Node effect editor", nodesOpen_, false, [this]() {
        if (nodesOpen_) {
            nodesOpen_ = false;
        } else {
            openNodeEditorNew();
        }
    }, key(Action::ToggleNodeEditor));
    custom("Creator", "Shader editor", shaderEditor_.open, false, [this]() {
        if (shaderEditor_.open) {
            shaderEditor_.open = false;
        } else {
            openShaderEditor(std::string());
        }
    }, key(Action::OpenShaderEditor));
    custom("Creator", "Text and particles", generatorDialog_.open, false, [this]() {
        if (generatorDialog_.open) {
            generatorDialog_.open = false;
        } else {
            openGeneratorStudio(-1, std::string());
        }
    });
    custom("Creator", "Effect chains", chainDialog_.open, false, [this]() {
        if (chainDialog_.open) {
            chainDialog_.open = false;
        } else {
            openChainLibrary(selectedLayer_);
        }
    });

    flag("Program", "Messages", messagesOpen_);
    flag("Program", "Undo steps", undoStepsOpen_);
    flag("Program", "Animations", animationsOpen_);
    flag("Program", "Collaboration", collabOpen_);
    flag("Program", "Help under the mouse", hoverHelpOpen_);
    custom("Program", "User manual", manualOpen_, false, [this]() {
        if (manualOpen_) {
            manualOpen_ = false;
        } else {
            openManual(std::string());
        }
    }, key(Action::Manual));
    custom("Program", "Community packages", false, false, [this]() { openCommunityPackages(0); });
    custom("Program", "What's new", false, false, [this]() { openWelcome(false); });
    return list;
}

void App::drawWindowMenu() {
    if (!ImGui::BeginMenu(trId("Window", "menuWindow"))) {
        return;
    }
    drawPanelMenuItems();
    const char* group = nullptr;
    for (const ToolWindow& window : toolWindows()) {
        if (!window.inMenu) {
            continue;
        }
        if (group == nullptr || std::string(group) != window.group) {
            group = window.group;
            ImGui::SeparatorText(tr(group));
        }
        if (ImGui::MenuItem(tr(window.label), window.shortcut.empty() ? nullptr : window.shortcut.c_str(), window.open)) {
            window.toggle();
        }
    }
    ImGui::EndMenu();
}

namespace {

constexpr size_t kPaletteShown = 60;

struct PaletteEntry {
    std::string label;
    textsearch::Haystack text;
    std::string shortcut;
    std::function<void()> run;
    int target = -1;
};

struct PaletteState {
    std::vector<PaletteEntry> entries;
    std::vector<size_t> shown;
    std::string query;
    bool ready = false;
};

PaletteState& paletteState() {
    static PaletteState state;
    return state;
}

std::function<void()>& openAgain() {
    static std::function<void()> next;
    return next;
}

void filterPalette(PaletteState& state, const std::string& query) {
    state.query = query;
    state.shown.clear();
    const std::vector<std::string> words = textsearch::words(query);
    if (words.empty()) {
        for (size_t i = 0; i < state.entries.size() && state.shown.size() < kPaletteShown; ++i) {
            state.shown.push_back(i);
        }
        return;
    }
    std::vector<size_t> later;
    for (size_t i = 0; i < state.entries.size() && state.shown.size() < kPaletteShown; ++i) {
        const textsearch::Haystack& text = state.entries[i].text;
        if (!textsearch::matchesAll(text, words)) {
            continue;
        }
        if (text.hasWordStart(words.front())) {
            state.shown.push_back(i);
        } else if (later.size() < kPaletteShown) {
            later.push_back(i);
        }
    }
    for (const size_t index : later) {
        if (state.shown.size() >= kPaletteShown) {
            break;
        }
        state.shown.push_back(index);
    }
}

}

void App::drawCommandPalette() {
    const ImGuiIO& io = ImGui::GetIO();
    if (openAgain()) {
        const std::function<void()> open = std::exchange(openAgain(), nullptr);
        open();
    }
    if (!uiLocked_ && !shortcutBlocked() && shortcuts_.find(shortcuts::Binding{"P", true, true, false}) < 0 && io.KeyCtrl && io.KeyShift && !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_P, false)) {
        paletteRequest_ = true;
    }
    if (paletteRequest_) {
        paletteRequest_ = false;
        paletteQuery_[0] = '\0';
        paletteSelection_ = 0;
        paletteState().ready = false;
        ImGui::OpenPopup("##commandPalette");
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.18f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(std::min(ui::px(620.0f), viewport->WorkSize.x * 0.9f), 0.0f));
    PaletteState& state = paletteState();
    if (!ImGui::BeginPopup("##commandPalette")) {
        if (state.ready) {
            state = PaletteState{};
        }
        return;
    }
    if (!state.ready) {
        state = PaletteState{};
        state.ready = true;
        const auto add = [&state](std::string label, std::string shortcut, std::function<void()> run, const std::string& extra = std::string()) {
            PaletteEntry entry;
            entry.text = textsearch::Haystack(label + " " + extra);
            entry.label = std::move(label);
            entry.shortcut = std::move(shortcut);
            entry.run = std::move(run);
            state.entries.push_back(std::move(entry));
        };
        const std::string window = std::string(tr("Window")) + ": ";
        for (ToolWindow& tool : toolWindows()) {
            if (tool.open && tool.inMenu) {
                const std::function<void()> toggle = tool.toggle;
                add(window + tr(tool.label), tool.shortcut, [toggle]() {
                    toggle();
                    openAgain() = toggle;
                }, tool.label);
            } else if (!tool.open) {
                add(window + tr(tool.label), tool.shortcut, std::move(tool.toggle), tool.label);
            }
        }
        for (const auto& [panelKey, panelLabel] : panelNames()) {
            const std::string name = panelKey;
            add(window + tr(panelLabel), std::string(), [this, name]() { showPanel(name.c_str()); }, panelLabel);
        }
        const std::string settings = std::string(tr("Settings")) + ": ";
        for (int g = 0; g < settingsGroupCount(); ++g) {
            const SettingsGroupInfo& group = settingsGroup(g);
            for (int i = 0; i < group.count; ++i) {
                const int page = group.pages[i].page;
                add(settings + tr(group.pages[i].title), std::string(), [this, page]() { openSettings(page); }, group.pages[i].title);
            }
        }
        for (int i = 0; i < shortcuts::kActionCount; ++i) {
            const shortcuts::Action action = static_cast<shortcuts::Action>(i);
            if (action == shortcuts::Action::OpenOutputs || action == shortcuts::Action::CloseOutputs) {
                add(tr(shortcuts::info(action).label), shortcuts::format(shortcuts_.get(action)), [this, action]() {
                    if (action == shortcuts::Action::CloseOutputs || outputs_.anyOpen()) {
                        requestCloseOutputs();
                    } else {
                        openOutputWindowsNormally();
                    }
                });
            }
        }
        const std::vector<ControlTarget>& targets = controlTargets();
        for (size_t i = 0; i < targets.size(); ++i) {
            if (targets[i].kind == ControlKind::Continuous || targets[i].layer == kSelectedLayerTarget) {
                continue;
            }
            add(targetName(static_cast<int>(i)), std::string(), std::function<void()>());
            state.entries.back().target = static_cast<int>(i);
        }
        for (const SettingsEntry& entry : settingsIndex()) {
            SettingsHit hit;
            hit.page = entry.page;
            hit.section = entry.section[0] != '\0' ? tr(entry.section) : "";
            hit.label = entry.label != nullptr ? tr(entry.label) : "";
            const std::string name = hit.label.empty() ? hit.section : hit.label;
            add(settings + tr(settingsPageInfo(entry.page).title) + ", " + name, std::string(), [this, hit]() { openSettingsAt(hit); }, hit.section + " " + entry.words);
        }
        filterPalette(state, std::string());
    }
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##paletteQuery", tr("Type to find a window, a setting or an action"), paletteQuery_, sizeof(paletteQuery_));
    if (state.query != paletteQuery_) {
        filterPalette(state, paletteQuery_);
        paletteSelection_ = 0;
    }
    const int last = std::max(static_cast<int>(state.shown.size()) - 1, 0);
    const bool down = ImGui::IsKeyPressed(ImGuiKey_DownArrow);
    const bool up = ImGui::IsKeyPressed(ImGuiKey_UpArrow);
    paletteSelection_ = std::clamp(paletteSelection_ + (down ? 1 : 0) - (up ? 1 : 0), 0, last);
    int chosen = -1;
    if ((ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) && !state.shown.empty()) {
        chosen = static_cast<int>(state.shown[static_cast<size_t>(paletteSelection_)]);
    }
    ImGui::BeginChild("##paletteList", ImVec2(0.0f, ui::px(320.0f)), ImGuiChildFlags_None);
    for (size_t i = 0; i < state.shown.size(); ++i) {
        const PaletteEntry& entry = state.entries[state.shown[i]];
        const bool selected = static_cast<int>(i) == paletteSelection_;
        ImGui::PushID(static_cast<int>(i));
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const float right = pos.x + ImGui::GetContentRegionAvail().x;
        if (ImGui::Selectable(entry.label.c_str(), selected)) {
            chosen = static_cast<int>(state.shown[i]);
        }
        if (!entry.shortcut.empty()) {
            const float width = ImGui::CalcTextSize(entry.shortcut.c_str()).x;
            ImGui::GetWindowDrawList()->AddText(ImVec2(right - width - ui::px(4.0f), pos.y), ImGui::GetColorU32(ImGuiCol_TextDisabled), entry.shortcut.c_str());
        }
        if (selected && (down || up)) {
            ImGui::SetScrollHereY();
        }
        ImGui::PopID();
    }
    if (state.shown.empty()) {
        ImGui::TextDisabled("%s", tr("Nothing found"));
    }
    ImGui::EndChild();
    if (chosen >= 0) {
        const PaletteEntry entry = state.entries[static_cast<size_t>(chosen)];
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        if (entry.run) {
            entry.run();
        } else if (entry.target >= 0) {
            const ControlTarget& target = controlTargets()[static_cast<size_t>(entry.target)];
            if (target.kind == ControlKind::Toggle) {
                control_.router().toggle(entry.target);
            } else {
                control_.fireTarget(target.id, 1.0f);
            }
        }
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}
