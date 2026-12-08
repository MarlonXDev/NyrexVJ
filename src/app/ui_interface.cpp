#include "app/app.hpp"

#include "app/shortcut_keys.hpp"
#include "app/fonts.hpp"
#include "app/theme.hpp"
#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "core/ui_scale.hpp"
#include "core/workspace.hpp"
#include "platform/platform.hpp"
#include "scene3d/scene_pack.hpp"

#include <GLFW/glfw3.h>
#include <imgui_impl_glfw.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

namespace nvj {

namespace {

constexpr int kRecoveredLayout = 1;
constexpr int kRecoveredSettings = 2;
constexpr int kRecoveredShortcuts = 4;
constexpr int kShortcutsNewer = 8;
constexpr int kInterfaceReset = 16;
constexpr int kLayoutReset = 32;
constexpr int kSettingsNewer = 64;
constexpr int kKeptOlderLayout = 128;

constexpr float kMinScale = 0.7f;
constexpr float kMaxScale = 2.5f;

std::string readFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::string();
    }
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

std::string translatedReason(const std::string& english) {
    return trMessage(english);
}

std::string fillTwo(const std::string& text, const std::string& first, const std::string& second) {
    std::string out;
    int seen = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 1 < text.size() && text[i + 1] == 's' && seen < 2) {
            out += seen == 0 ? first : second;
            ++seen;
            ++i;
        } else {
            out += text[i];
        }
    }
    return out;
}

const char* shortcutLabel(shortcuts::Action action) {
    return tr(shortcuts::info(action).label);
}

}

void App::recoverInterfaceFiles(const StartOptions& options) {
    const std::filesystem::path dataDir = userDataDir();
    const std::filesystem::path layoutFile(iniPath_);
    const std::filesystem::path settingsFile = dataDir / "settings.json";

    if (options.resetLayout || options.resetInterface) {
        std::error_code ec;
        if (std::filesystem::exists(layoutFile, ec)) {
            workspace::quarantine(layoutFile);
        }
        recoveryFlags_ |= kLayoutReset;
    }
    if (options.resetInterface) {
        std::error_code ec;
        const std::filesystem::path shortcutFile = dataDir / "shortcuts.json";
        if (std::filesystem::exists(shortcutFile, ec)) {
            workspace::quarantine(shortcutFile);
        }
        recoveryFlags_ |= kInterfaceReset;
    }

    if (!options.resetLayout && !options.resetInterface && layoutFile.filename() == workspace::kLayoutFile) {
        const workspace::Kept kept = workspace::keepOlderLayout(dataDir, std::string("NyrexVJ ") + NYREXVJ_VERSION);
        if (kept.kept) {
            logLine("The window layout of " + kept.from + " was kept as the workspace " + workspace::kKeptLayoutName + (kept.changes > 0 ? ", with the Status window placed where its older windows were" : std::string()));
            keptLayoutFrom_ = kept.from;
            recoveryFlags_ |= kKeptOlderLayout;
            workspacesStale_ = true;
        } else if (!kept.error.empty()) {
            logLine("The window layout of " + kept.from + " could not be kept as a workspace: " + kept.error);
        }
    }

    std::error_code ec;
    if (std::filesystem::exists(layoutFile, ec)) {
        const std::string text = readFile(layoutFile);
        const workspace::Check check = workspace::inspectLayout(text);
        if (!check.ok) {
            logLine("Saved window layout is not usable: " + check.reason);
            workspace::quarantine(layoutFile);
            recoveryFlags_ |= kRecoveredLayout;
        }
    }
    if (std::filesystem::exists(settingsFile, ec)) {
        const std::string text = readFile(settingsFile);
        const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) {
            logLine("settings.json is not usable and was set aside");
            workspace::quarantine(settingsFile);
            recoveryFlags_ |= kRecoveredSettings;
        } else {
            const SettingsFileNote note = inspectSettingsFile(settingsFile, NYREXVJ_VERSION);
            if (note.newer) {
                logLine("settings.json was written by NyrexVJ " + note.savedBy + ", newer than " + NYREXVJ_VERSION + (note.backedUp ? ", a copy was kept as " + note.backup : std::string(", no copy could be made")));
                settingsNewerSaved_ = note.savedBy;
                settingsNewerBackup_ = note.backup;
                recoveryFlags_ |= kSettingsNewer;
            }
        }
    }
    needsLayout_ = !std::filesystem::exists(layoutFile, ec);
}

void App::loadShortcuts() {
    bindShortcutTable(&shortcuts_, &shortcutCapture_);
    shortcutsPath_ = (std::filesystem::path(userDataDir()) / "shortcuts.json").string();
    shortcutPresetFolder_ = (std::filesystem::path(userDataDir()) / "shortcut-presets").string();
    shortcutPresetsStale_ = true;
    const shortcuts::LoadResult result = shortcuts::loadFile(shortcutsPath_, shortcuts_);
    if (result.state == shortcuts::LoadState::Damaged) {
        logLine("shortcuts.json is not usable: " + result.error);
        workspace::quarantine(shortcutsPath_);
        shortcuts_.resetAll();
        recoveryFlags_ |= kRecoveredShortcuts;
    } else if (result.state == shortcuts::LoadState::Newer) {
        shortcuts_.resetAll();
        recoveryFlags_ |= kShortcutsNewer;
        shortcutsNewerKept_ = true;
    }
    for (const std::string& note : result.notes) {
        logLine("shortcuts.json: " + note);
    }
}

void App::saveShortcuts() {
    if (shortcutsPath_.empty()) {
        return;
    }
    if (shortcutsNewerKept_) {
        workspace::quarantine(shortcutsPath_);
        shortcutsNewerKept_ = false;
    }
    if (!shortcuts::saveFile(shortcutsPath_, shortcuts_)) {
        toast(tr("The shortcuts could not be saved"));
    }
}

bool App::shortcutBlocked() const {
    const ImGuiIO& io = ImGui::GetIO();
    return io.WantTextInput || shortcutCapture_ >= 0;
}

shortcuts::Focus App::shortcutFocus() const {
    shortcuts::Focus focus;
    focus.textInput = ImGui::GetIO().WantTextInput;
    focus.capturing = shortcutCapture_ >= 0;
    focus.creator = creatorHasFocus_;
    focus.nodes = nodesHasFocus_;
    focus.timeline = timelineHasFocus_;
    return focus;
}

bool App::shortcutAvailable(shortcuts::Action action) const {
    return shortcuts::available(action, shortcutFocus());
}

bool App::shortcutPressed(shortcuts::Action action, bool repeat) {
    const shortcuts::Binding& binding = shortcuts_.get(action);
    if (binding.empty() || shortcutBlocked()) {
        return false;
    }
    return bindingPressed(binding, repeat);
}

void App::updateInterfaceStyle() {
    ImGuiIO& io = ImGui::GetIO();
    float dpi = 1.0f;
    if (settings_.uiAutoScale) {
        dpi = dpiOverride_ > 0.0f ? dpiOverride_ : (window_ ? ImGui_ImplGlfw_GetContentScaleForWindow(window_) : 1.0f);
    }
    const uiscale::Applied applied = uiscale::apply(settings_.uiScale, dpi);
    dpi = applied.display;
    dpiScale_ = dpi;
    static float loggedTotal = 0.0f;
    if (settings_.uiAutoScale && dpiOverride_ <= 0.0f && std::fabs(applied.total - loggedTotal) > 0.0001f) {
        loggedTotal = applied.total;
        char text[160];
        std::snprintf(text, sizeof(text), "Display scale %.2f, interface size %.2f, together %.2f%s", applied.display, applied.user, applied.total, applied.limited ? ", limited" : "");
        logLine(text);
    }
    const float scale = applied.user;
    const float sizeScale = applied.total;
    const bool high = settings_.uiContrast == "high";
    if (std::fabs(sizeScale - appliedSizeScale_) > 0.0001f || high != appliedHighContrast_ || settings_.theme != appliedTheme_) {
        ThemeOptions options;
        options.highContrast = high;
        options.sizeScale = sizeScale;
        ImGuiStyle& style = ImGui::GetStyle();
        style.FontScaleMain = scale;
        style.FontScaleDpi = dpi;
        applyTheme(themeIndex(settings_.theme), options);
        useSansFont(wantsSansFont());
        appliedSizeScale_ = sizeScale;
        appliedHighContrast_ = high;
        appliedTheme_ = settings_.theme;
    }
    ImGuiStyle& style = ImGui::GetStyle();
    style.FontScaleMain = scale;
    style.FontScaleDpi = dpi;
    if (settings_.uiKeyboardNav != appliedKeyboardNav_ || !keyboardNavSeen_) {
        if (settings_.uiKeyboardNav) {
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        } else {
            io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
        }
        appliedKeyboardNav_ = settings_.uiKeyboardNav;
        keyboardNavSeen_ = true;
    }
}

void App::rememberWindowGeometry(const windowgeo::State& state) {
    settings_.windowWidth = state.width;
    settings_.windowHeight = state.height;
    settings_.windowMaximized = state.maximized;
    settings_.windowPlaced = state.hasPosition;
    settings_.windowX = state.x;
    settings_.windowY = state.y;
}

float App::recommendedInterfaceScale() const {
    GLFWmonitor* monitor = nullptr;
    if (window_ != nullptr) {
        monitor = glfwGetWindowMonitor(window_);
        if (monitor == nullptr) {
            int x = 0;
            int y = 0;
            int width = 0;
            int height = 0;
            glfwGetWindowPos(window_, &x, &y);
            glfwGetWindowSize(window_, &width, &height);
            const int centerX = x + width / 2;
            const int centerY = y + height / 2;
            int count = 0;
            GLFWmonitor** monitors = glfwGetMonitors(&count);
            for (int i = 0; monitors != nullptr && i < count && monitor == nullptr; ++i) {
                int left = 0;
                int top = 0;
                glfwGetMonitorPos(monitors[i], &left, &top);
                const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
                if (mode != nullptr && centerX >= left && centerX < left + mode->width && centerY >= top && centerY < top + mode->height) {
                    monitor = monitors[i];
                }
            }
        }
    }
    if (monitor == nullptr) {
        monitor = glfwGetPrimaryMonitor();
    }
    if (monitor == nullptr) {
        return 1.0f;
    }
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    glfwGetMonitorContentScale(monitor, &scaleX, &scaleY);
    return uiscale::recommended(mode != nullptr ? static_cast<float>(mode->height) : 0.0f, settings_.uiAutoScale ? scaleY : 1.0f);
}

void App::changeInterfaceScale(int direction) {
    float value = settings_.uiScale;
    if (direction == 0) {
        value = recommendedInterfaceScale();
    } else {
        value = std::round((value + 0.1f * static_cast<float>(direction)) * 100.0f) / 100.0f;
    }
    value = std::clamp(value, kMinScale, kMaxScale);
    settings_.uiScale = value;
    uiScaleEdit_ = value;
    saveSettings(settings_);
    char text[64];
    std::snprintf(text, sizeof(text), "%s: %d%%", tr("Interface size"), static_cast<int>(std::lround(value * 100.0f)));
    toast(text);
}

void App::refreshWorkspaces() {
    workspaces_ = workspace::list(userDataDir());
    workspacesStale_ = false;
}

void App::requestWorkspace(const std::string& name) {
    pendingWorkspace_ = name;
}

void App::applyPendingWorkspace() {
    if (!pendingWorkspace_.empty()) {
        const std::string name = pendingWorkspace_;
        pendingWorkspace_.clear();
        std::string layout;
        workspace::Header header;
        const workspace::Result result = workspace::load(userDataDir(), name, layout, &header);
        if (!result.ok) {
            workspaceMessage_ = translatedReason(result.error);
            toast(workspaceMessage_);
        } else {
            const workspace::Migration migration = workspace::migrateLayout(layout);
            if (migration.changes > 0) {
                logLine("Workspace " + name + " is from an older version: the Status window takes the place of " + migration.statusFrom);
            }
            ImGui::LoadIniSettingsFromMemory(migration.layout.c_str(), migration.layout.size());
            needsLayout_ = false;
            const ImVec2 size = ImGui::GetMainViewport()->Size;
            const bool differs = header.width > 0 && header.height > 0 && (std::abs(header.width - static_cast<int>(size.x)) > 40 || std::abs(header.height - static_cast<int>(size.y)) > 40);
            char text[192];
            if (differs) {
                std::snprintf(text, sizeof(text), "%s: %s (%dx%d)", tr("Workspace loaded"), name.c_str(), header.width, header.height);
            } else {
                std::snprintf(text, sizeof(text), "%s: %s", tr("Workspace loaded"), name.c_str());
            }
            workspaceMessage_ = text;
            toast(text);
        }
    }
    if (recoveryFlags_ != 0) {
        std::string note;
        auto add = [&note](const char* text) {
            if (!note.empty()) {
                note += " ";
            }
            note += text;
        };
        if (recoveryFlags_ & kRecoveredLayout) {
            add(tr("The saved window layout was damaged. A copy was kept as layout_v9.ini.bad and the default layout was restored."));
        }
        if (recoveryFlags_ & kRecoveredSettings) {
            add(tr("settings.json was damaged. A copy was kept as settings.json.bad and the defaults are used."));
        }
        if (recoveryFlags_ & kSettingsNewer) {
            add(fillTwo(tr("settings.json was written by NyrexVJ %s, which is newer than this version. A copy was kept as %s. Settings that this version does not know are lost when it saves."), settingsNewerSaved_, settingsNewerBackup_).c_str());
        }
        if (recoveryFlags_ & kKeptOlderLayout) {
            add(fillTwo(tr("The window arrangement of the older version (%s) was kept as the workspace %s. You find it under View, Workspaces."), keptLayoutFrom_, workspace::kKeptLayoutName).c_str());
        }
        if (recoveryFlags_ & kRecoveredShortcuts) {
            add(tr("shortcuts.json was damaged. A copy was kept as shortcuts.json.bad and the default shortcuts are used."));
        }
        if (recoveryFlags_ & kShortcutsNewer) {
            add(tr("shortcuts.json comes from a newer version of NyrexVJ and was not changed. The default shortcuts are used."));
        }
        if (recoveryFlags_ & kInterfaceReset) {
            add(tr("Interface settings, layout and shortcuts were reset to the defaults."));
        } else if (recoveryFlags_ & kLayoutReset) {
            add(tr("The window layout was reset to the default."));
        }
        recoveryFlags_ = 0;
        toast(note);
        toastUntil_ = ImGui::GetTime() + 12.0;
    }
}

void App::saveWorkspaceAs(const std::string& name) {
    size_t size = 0;
    const char* data = ImGui::SaveIniSettingsToMemory(&size);
    const std::string layout(data ? data : "", data ? size : 0);
    const ImVec2 view = ImGui::GetMainViewport()->Size;
    const workspace::Result result = workspace::save(userDataDir(), name, layout, static_cast<int>(view.x), static_cast<int>(view.y), std::string("NyrexVJ ") + NYREXVJ_VERSION);
    workspacesStale_ = true;
    if (result.ok) {
        workspaceMessage_ = std::string(tr("Workspace saved")) + ": " + workspace::cleanName(name);
        workspaceName_[0] = '\0';
    } else {
        workspaceMessage_ = translatedReason(result.error);
    }
    toast(workspaceMessage_);
}

void App::deleteWorkspace(const std::string& name) {
    const workspace::Result result = workspace::remove(userDataDir(), name);
    workspacesStale_ = true;
    workspaceDeleteArmed_.clear();
    workspaceMessage_ = result.ok ? std::string(tr("Workspace deleted")) + ": " + name : translatedReason(result.error);
}

void App::exportWorkspace(const std::string& name, bool openFolder) {
    std::filesystem::path written;
    const std::string folderText = workspaceExportFolder_;
    const std::filesystem::path destination = folderText.empty() ? std::filesystem::path() : pathFromUtf8(folderText);
    const workspace::Result result = workspace::exportTo(userDataDir(), name, destination, &written);
    if (result.ok) {
        workspaceMessage_ = std::string(tr("Workspace exported")) + ": " + pathToUtf8(written);
        if (openFolder) {
            platform::openFolder(pathToUtf8(written.parent_path()));
        }
    } else {
        workspaceMessage_ = translatedReason(result.error);
    }
    toast(workspaceMessage_);
}

void App::importWorkspaceFile(const std::string& path) {
    std::string name;
    const workspace::Result result = workspace::importFile(userDataDir(), pathFromUtf8(path), &name);
    workspacesStale_ = true;
    if (result.ok) {
        workspaceMessage_ = std::string(tr("Workspace imported")) + ": " + name + ". " + tr("Load it from View, Workspaces.");
        workspaceImportPath_[0] = '\0';
    } else {
        workspaceMessage_ = translatedReason(result.error);
    }
    toast(workspaceMessage_);
}

namespace {

struct MainWindowEntry {
    const char* key;
    const char* label;
};

const MainWindowEntry kMainWindows[] = {
    {"deck", "Deck"},
    {"output", "Output"},
    {"preview", "Preview"},
    {"clip", "Clip"},
    {"master", "Master"},
    {"layer", "Layer"},
    {"audio", "Audio"},
    {"browser", "Browser"},
    {"trigger", "Trigger"},
    {"status", "Status"},
};

ImGuiSettingsHandler windowVisibilityHandler;

}

bool App::windowShown(const char* key) const {
    return hiddenWindows_.find(key) == hiddenWindows_.end();
}

void App::setWindowShown(const char* key, bool shown) {
    const bool wasShown = windowShown(key);
    if (shown) {
        hiddenWindows_.erase(key);
    } else {
        hiddenWindows_.insert(key);
    }
    if (wasShown != shown) {
        ImGui::MarkIniSettingsDirty();
    }
}

void App::showAllWindows() {
    if (!hiddenWindows_.empty()) {
        hiddenWindows_.clear();
        ImGui::MarkIniSettingsDirty();
    }
}

void App::registerWindowVisibilitySettings() {
    windowVisibilityHandler = ImGuiSettingsHandler();
    windowVisibilityHandler.TypeName = "NyrexWindows";
    windowVisibilityHandler.TypeHash = ImHashStr(windowVisibilityHandler.TypeName);
    windowVisibilityHandler.UserData = &hiddenWindows_;
    windowVisibilityHandler.ReadInitFn = [](ImGuiContext*, ImGuiSettingsHandler* handler) {
        static_cast<std::set<std::string>*>(handler->UserData)->clear();
    };
    windowVisibilityHandler.ReadOpenFn = [](ImGuiContext*, ImGuiSettingsHandler* handler, const char* name) -> void* {
        return std::strcmp(name, "Hidden") == 0 ? handler->UserData : nullptr;
    };
    windowVisibilityHandler.ReadLineFn = [](ImGuiContext*, ImGuiSettingsHandler*, void* entry, const char* line) {
        if (entry == nullptr || line == nullptr || std::strncmp(line, "windows=", 8) != 0) {
            return;
        }
        std::set<std::string>& hidden = *static_cast<std::set<std::string>*>(entry);
        std::string list(line + 8);
        size_t start = 0;
        while (start <= list.size()) {
            size_t comma = list.find(',', start);
            if (comma == std::string::npos) {
                comma = list.size();
            }
            const std::string name = list.substr(start, comma - start);
            for (const MainWindowEntry& window : kMainWindows) {
                if (name == window.key) {
                    hidden.insert(name);
                }
            }
            start = comma + 1;
        }
    };
    windowVisibilityHandler.WriteAllFn = [](ImGuiContext*, ImGuiSettingsHandler* handler, ImGuiTextBuffer* buffer) {
        const std::set<std::string>& hidden = *static_cast<const std::set<std::string>*>(handler->UserData);
        if (hidden.empty()) {
            return;
        }
        std::string list;
        for (const MainWindowEntry& window : kMainWindows) {
            if (hidden.count(window.key) != 0) {
                list += list.empty() ? "" : ",";
                list += window.key;
            }
        }
        buffer->appendf("[%s][Hidden]\nwindows=%s\n\n", handler->TypeName, list.c_str());
    };
    ImGui::AddSettingsHandler(&windowVisibilityHandler);
}

void App::resetWindowLayout() {
    showAllWindows();
    needsLayout_ = true;
    toast(tr("Window layout reset"));
}

void App::drawViewMenu() {
    if (workspacesStale_) {
        refreshWorkspaces();
    }
    if (ImGui::BeginMenu(trId("View", "menuView"))) {
        if (ImGui::BeginMenu(trId("Workspaces", "menuWorkspaces"))) {
            bool any = false;
            for (const workspace::Entry& entry : workspaces_) {
                if (!entry.valid) {
                    continue;
                }
                any = true;
                if (ImGui::MenuItem(entry.name.c_str())) {
                    requestWorkspace(entry.name);
                }
            }
            if (!any) {
                ImGui::TextDisabled("%s", tr("No saved workspaces yet"));
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Save current layout as..."))) {
                workspacePopupOpen_ = true;
            }
            if (ImGui::MenuItem(tr("Manage workspaces..."))) {
                openSettings(SettingsAppearance);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(trId("Windows", "menuWindows"))) {
            for (const MainWindowEntry& window : kMainWindows) {
                bool shown = windowShown(window.key);
                if (ImGui::MenuItem(tr(window.label), nullptr, &shown)) {
                    setWindowShown(window.key, shown);
                }
            }
            ImGui::Separator();
            ImGui::BeginDisabled(hiddenWindows_.empty());
            if (ImGui::MenuItem(tr("Show all windows"))) {
                showAllWindows();
            }
            ImGui::EndDisabled();
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(tr("Reset window layout"))) {
            resetWindowLayout();
        }
        ImGui::Separator();
        const std::string larger = shortcuts::format(shortcuts_.get(shortcuts::Action::InterfaceLarger));
        const std::string smaller = shortcuts::format(shortcuts_.get(shortcuts::Action::InterfaceSmaller));
        const std::string normal = shortcuts::format(shortcuts_.get(shortcuts::Action::InterfaceReset));
        if (ImGui::MenuItem(tr("Larger interface"), larger.c_str(), false, settings_.uiScale < kMaxScale - 0.001f)) {
            changeInterfaceScale(1);
        }
        if (ImGui::MenuItem(tr("Smaller interface"), smaller.c_str(), false, settings_.uiScale > kMinScale + 0.001f)) {
            changeInterfaceScale(-1);
        }
        if (ImGui::MenuItem(tr("Normal interface size"), normal.c_str())) {
            changeInterfaceScale(0);
        }
        ImGui::Separator();
        bool high = settings_.uiContrast == "high";
        if (ImGui::MenuItem(tr("High contrast"), nullptr, &high)) {
            settings_.uiContrast = high ? "high" : "standard";
            saveSettings(settings_);
        }
        if (ImGui::MenuItem(tr("Keyboard navigation"), nullptr, &settings_.uiKeyboardNav)) {
            saveSettings(settings_);
        }
        if (ImGui::MenuItem(tr("Show status bar"), nullptr, &settings_.showStatusBar)) {
            saveSettings(settings_);
        }
        ImGui::EndMenu();
    }
    if (workspacePopupOpen_) {
        ImGui::OpenPopup("###saveWorkspace");
        workspacePopupOpen_ = false;
    }
    if (ImGui::BeginPopupModal(trId("Save workspace", "saveWorkspace"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const float em = ImGui::GetFontSize();
        ImGui::TextWrapped("%s", tr("Saves where every panel sits and how big it is."));
        ImGui::SetNextItemWidth(em * 18.0f);
        const bool entered = ImGui::InputTextWithHint("##workspaceModalName", tr("Workspace name"), workspaceName_, sizeof(workspaceName_), ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere(-1);
        }
        const bool nameOk = workspaceName_[0] != '\0';
        ImGui::BeginDisabled(!nameOk);
        const bool save = ImGui::Button(trId("Save", "workspaceModalSave"));
        ImGui::EndDisabled();
        if ((save || (entered && nameOk))) {
            saveWorkspaceAs(workspaceName_);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(trId("Cancel", "workspaceModalCancel"))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void App::drawWorkspacePanel() {
    if (workspacesStale_) {
        refreshWorkspaces();
    }
    const float em = ImGui::GetFontSize();
    ImGui::TextWrapped("%s", tr("A workspace stores where every panel sits and how big it is. Load one to switch the whole layout at once."));
    ImGui::SetNextItemWidth(em * 16.0f);
    ImGui::InputTextWithHint("##workspaceName", tr("Workspace name"), workspaceName_, sizeof(workspaceName_));
    ImGui::SameLine();
    ImGui::BeginDisabled(workspaceName_[0] == '\0');
    if (ImGui::Button(trId("Save current layout", "workspaceSave"))) {
        saveWorkspaceAs(workspaceName_);
    }
    ImGui::EndDisabled();
    if (!workspaceMessage_.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", workspaceMessage_.c_str());
        ImGui::PopTextWrapPos();
    }
    if (workspaces_.empty()) {
        ImGui::TextDisabled("%s", tr("No saved workspaces yet"));
    }
    for (size_t i = 0; i < workspaces_.size(); ++i) {
        const workspace::Entry& entry = workspaces_[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(entry.name.c_str());
        if (entry.valid && entry.width > 0 && entry.height > 0) {
            ImGui::SameLine();
            ImGui::TextDisabled("%dx%d", entry.width, entry.height);
        }
        ImGui::SameLine(em * 18.0f);
        ImGui::BeginDisabled(!entry.valid);
        if (ImGui::Button(tr("Load"))) {
            requestWorkspace(entry.name);
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!entry.valid);
        if (ImGui::Button(tr("Export"))) {
            exportWorkspace(entry.name, true);
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        const bool armed = workspaceDeleteArmed_ == entry.name;
        if (ImGui::Button(armed ? tr("Really delete?") : tr("Delete"))) {
            if (armed) {
                deleteWorkspace(entry.name);
            } else {
                workspaceDeleteArmed_ = entry.name;
            }
        }
        if (!entry.valid) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s: %s", tr("Damaged"), translatedReason(entry.problem).c_str());
        }
        ImGui::PopID();
    }
    ImGui::Spacing();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Share a workspace: Export writes a .nyxlayout file that you can send to a friend. To use a file you received, drop it onto the window or enter its path below."));
    ImGui::PopTextWrapPos();
    const char* importLabel = tr("Import layout");
    const float importWidth = ImGui::CalcTextSize(importLabel).x + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SetNextItemWidth(-(importWidth + ImGui::GetStyle().ItemSpacing.x));
    ImGui::InputTextWithHint("##workspaceImportPath", tr("Path of a .nyxlayout file"), workspaceImportPath_, sizeof(workspaceImportPath_));
    ImGui::SameLine();
    ImGui::BeginDisabled(workspaceImportPath_[0] == '\0');
    if (ImGui::Button(importLabel)) {
        importWorkspaceFile(workspaceImportPath_);
    }
    ImGui::EndDisabled();
    const char* openLabel = tr("Open export folder");
    const float openWidth = ImGui::CalcTextSize(openLabel).x + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SetNextItemWidth(-(openWidth + ImGui::GetStyle().ItemSpacing.x));
    ImGui::InputTextWithHint("##workspaceExportFolder", tr("Export folder (optional)"), workspaceExportFolder_, sizeof(workspaceExportFolder_));
    ImGui::SameLine();
    if (ImGui::Button(openLabel)) {
        const std::string folderText = workspaceExportFolder_;
        const std::filesystem::path target = folderText.empty() ? workspace::exportFolder(userDataDir()) : pathFromUtf8(folderText);
        std::error_code ec;
        std::filesystem::create_directories(target, ec);
        platform::openFolder(pathToUtf8(target));
    }
}

void App::drawInterfaceOptions() {
    const float em = ImGui::GetFontSize();
    if (ui::section(tr("Scale"))) {
        ImGui::SetNextItemWidth(em * 18.0f);
        ui::sliderFloat(trId("Interface size", "optScale"), &uiScaleEdit_, kMinScale, kMaxScale, "%.2f");
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            settings_.uiScale = uiScaleEdit_;
            saveSettings(settings_);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Reset", "optScaleReset"))) {
            uiScaleEdit_ = recommendedInterfaceScale();
            settings_.uiScale = uiScaleEdit_;
            saveSettings(settings_);
        }
        ImGui::TextDisabled(tr("Recommended for this screen: %d%%"), static_cast<int>(std::lround(recommendedInterfaceScale() * 100.0f)));
        if (ImGui::Checkbox(trId("Match the display scale", "optAutoScale"), &settings_.uiAutoScale)) {
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Follows the scale your operating system sets for this screen, on top of the interface size above."));
        if (settings_.uiAutoScale) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s: %d%%", tr("Display scale"), static_cast<int>(std::lround(dpiScale_ * 100.0f)));
        }
    }
    if (ui::section(tr("Window"))) {
        if (ImGui::Checkbox(trId("Remember the window position", "optRememberWindowPosition"), &settings_.uiRememberWindowPosition)) {
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("The size of the window is always remembered. With this on, the position is remembered as well and the window opens where you left it. It is always moved back onto a screen that is connected."));
    }
    if (ui::section(tr("Contrast"))) {
        bool high = settings_.uiContrast == "high";
        if (ImGui::Checkbox(trId("High contrast", "optHighContrast"), &high)) {
            settings_.uiContrast = high ? "high" : "standard";
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Brighter text, stronger borders and a yellow focus ring."));
    }
    if (ui::section(tr("Keyboard"))) {
        if (ImGui::Checkbox(trId("Keyboard navigation", "optKeyboardNav"), &settings_.uiKeyboardNav)) {
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Move between controls with Tab and the arrow keys. The focused control gets a visible ring. Esc leaves it."));
        if (settings_.uiKeyboardNav) {
            ImGui::TextDisabled("%s", tr("While a control is focused, Space presses it instead of tapping the tempo."));
        }
    }
}

void App::drawShortcutPresets() {
    if (ui::section(tr("Presets"))) {
        if (shortcutPresetsStale_) {
            shortcutPresets_ = shortcuts::userPresets(std::filesystem::path(shortcutPresetFolder_));
            shortcutPresetsStale_ = false;
        }
        std::string pickLabel;
        bool pickKnown = false;
        for (const shortcuts::PresetInfo& preset : shortcuts::builtinPresets()) {
            if (shortcutPresetPick_ == std::string("builtin:") + preset.id) {
                pickLabel = tr(preset.label);
                pickKnown = true;
            }
        }
        for (const std::string& name : shortcutPresets_) {
            if (shortcutPresetPick_ == "user:" + name) {
                pickLabel = name;
                pickKnown = true;
            }
        }
        if (!pickKnown) {
            shortcutPresetPick_ = "builtin:default";
            pickLabel = tr("Default");
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo("##shortcutPreset", pickLabel.c_str())) {
            for (const shortcuts::PresetInfo& preset : shortcuts::builtinPresets()) {
                const std::string key = std::string("builtin:") + preset.id;
                if (ImGui::Selectable(tr(preset.label), shortcutPresetPick_ == key)) {
                    shortcutPresetPick_ = key;
                    shortcutPresetConfirmRemove_ = false;
                }
            }
            if (!shortcutPresets_.empty()) {
                ImGui::Separator();
            }
            for (const std::string& name : shortcutPresets_) {
                ImGui::PushID(name.c_str());
                if (ImGui::Selectable(name.c_str(), shortcutPresetPick_ == "user:" + name)) {
                    shortcutPresetPick_ = "user:" + name;
                    shortcutPresetConfirmRemove_ = false;
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Apply preset"))) {
            shortcutPresetMessage_.clear();
            shortcutPresetMessageBad_ = false;
            bool applied = false;
            if (shortcutPresetPick_.rfind("builtin:", 0) == 0) {
                applied = shortcuts::builtinPreset(shortcutPresetPick_.substr(8), shortcuts_);
            } else if (shortcutPresetPick_.rfind("user:", 0) == 0) {
                shortcuts::Table loaded;
                const shortcuts::LoadResult result = shortcuts::loadPreset(std::filesystem::path(shortcutPresetFolder_), shortcutPresetPick_.substr(5), loaded);
                if (result.state == shortcuts::LoadState::Loaded) {
                    shortcuts_ = loaded;
                    applied = true;
                } else {
                    shortcutPresetMessage_ = result.error.empty() ? std::string(tr("The preset could not be read")) : translatedReason(result.error);
                    shortcutPresetMessageBad_ = true;
                }
            }
            if (applied) {
                saveShortcuts();
                shortcutCapture_ = -1;
                shortcutMessage_.clear();
                shortcutPresetMessage_ = tr("Preset applied");
            }
        }
        ImGui::SetItemTooltip("%s", tr("Replaces all shortcuts with the ones of the preset. Your current shortcuts are only kept if you saved them as a preset."));
        if (shortcutPresetPick_.rfind("user:", 0) == 0) {
            ImGui::SameLine();
            if (!shortcutPresetConfirmRemove_) {
                if (ImGui::Button(tr("Delete preset"))) {
                    shortcutPresetConfirmRemove_ = true;
                }
            } else {
                if (ImGui::Button(tr("Really delete?"))) {
                    const bool removed = shortcuts::removePreset(std::filesystem::path(shortcutPresetFolder_), shortcutPresetPick_.substr(5));
                    shortcutPresetMessage_ = removed ? std::string(tr("Preset deleted")) : std::string(tr("The preset could not be deleted"));
                    shortcutPresetMessageBad_ = !removed;
                    shortcutPresetPick_ = "builtin:default";
                    shortcutPresetConfirmRemove_ = false;
                    shortcutPresetsStale_ = true;
                }
                ImGui::SameLine();
                if (ImGui::Button(tr("Cancel"))) {
                    shortcutPresetConfirmRemove_ = false;
                }
            }
            ImGui::SetItemTooltip("%s", tr("Removes only the preset file. The shortcuts in use stay as they are."));
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        ImGui::InputTextWithHint("##shortcutPresetName", tr("Name for a new preset"), shortcutPresetNameBuf_, sizeof(shortcutPresetNameBuf_));
        ImGui::SameLine();
        if (ImGui::Button(tr("Save current shortcuts as preset"))) {
            std::string error;
            const std::string name = shortcutPresetNameBuf_;
            if (shortcuts::savePreset(std::filesystem::path(shortcutPresetFolder_), name, shortcuts_, error)) {
                shortcutPresetMessage_ = tr("Preset saved");
                shortcutPresetMessageBad_ = false;
                shortcutPresetPick_ = "user:" + name;
                shortcutPresetNameBuf_[0] = '\0';
                shortcutPresetsStale_ = true;
            } else {
                shortcutPresetMessage_ = translatedReason(error);
                shortcutPresetMessageBad_ = true;
            }
        }
        if (!shortcutPresetMessage_.empty()) {
            if (shortcutPresetMessageBad_) {
                ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", shortcutPresetMessage_.c_str());
            } else {
                ImGui::TextDisabled("%s", shortcutPresetMessage_.c_str());
            }
        }
    }
}

namespace {

std::string shortcutConflictName(int index) {
    const shortcuts::Action other = static_cast<shortcuts::Action>(index);
    const shortcuts::Scope scope = shortcuts::scopeOf(other);
    if (scope == shortcuts::Scope::Global) {
        return shortcutLabel(other);
    }
    return std::string(tr(shortcuts::scopeInfo(scope).label)) + ", " + shortcutLabel(other);
}

}

void App::drawShortcutsPage() {
    ImGui::TextWrapped("%s", tr("Click a shortcut, then press the new key combination. Esc cancels."));
    ImGui::TextWrapped("%s", tr("The keys of an editor work while that editor is in front. Two editors can use the same key."));
    ImGuiIO& io = ImGui::GetIO();
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;
    bool captureShown = false;
    for (int scopeIndex = 0; scopeIndex < shortcuts::kScopeCount; ++scopeIndex) {
        const shortcuts::Scope scope = static_cast<shortcuts::Scope>(scopeIndex);
        const shortcuts::ScopeInfo& scopeData = shortcuts::scopeInfo(scope);
        const std::string headerText = std::string(tr(scopeData.label)) + "###shortcutScope" + scopeData.id;
        const ImGuiTreeNodeFlags headerFlags = scope == shortcuts::Scope::Global ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None;
        if (shortcutCapture_ >= 0 && shortcutCapture_ < shortcuts::kActionCount && shortcuts::scopeOf(static_cast<shortcuts::Action>(shortcutCapture_)) == scope) {
            ImGui::SetNextItemOpen(true, ImGuiCond_Always);
        }
        if (!ImGui::CollapsingHeader(headerText.c_str(), headerFlags)) {
            continue;
        }
        const std::string tableId = std::string("shortcutTable##") + scopeData.id;
        if (!ImGui::BeginTable(tableId.c_str(), 3, flags)) {
            continue;
        }
        ImGui::TableSetupColumn(tr("Action"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn(tr("Shortcut"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("##shortcutButtons", ImGuiTableColumnFlags_WidthStretch, 1.5f);
        ImGui::TableHeadersRow();
        for (const shortcuts::Action action : shortcuts::actionsIn(scope)) {
            const int i = static_cast<int>(action);
            ImGui::PushID(i);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(shortcutLabel(action));
            ImGui::TableSetColumnIndex(1);
            const bool capturing = shortcutCapture_ == i;
            captureShown = captureShown || capturing;
            const shortcuts::Binding& binding = shortcuts_.get(action);
            std::string text;
            if (capturing) {
                text = tr("Press a key combination...");
            } else if (binding.empty()) {
                text = tr("Not assigned");
            } else {
                text = shortcuts::format(binding);
            }
            text += "###shortcutButton";
            if (ImGui::Button(text.c_str(), ImVec2(-FLT_MIN, 0.0f))) {
                shortcutCapture_ = capturing ? -1 : i;
                shortcutMessage_.clear();
            }
            if (capturing) {
                bool escape = false;
                const std::string key = capturedKeyName(&escape);
                if (escape) {
                    shortcutCapture_ = -1;
                } else if (!key.empty()) {
                    shortcuts::Binding wanted;
                    wanted.key = key;
                    wanted.ctrl = io.KeyCtrl;
                    wanted.shift = io.KeyShift;
                    wanted.alt = io.KeyAlt;
                    const shortcuts::SetResult result = shortcuts_.set(action, wanted);
                    if (result.ok) {
                        saveShortcuts();
                        shortcutMessage_.clear();
                    } else {
                        shortcutMessage_ = translatedReason(result.error);
                        if (result.conflict >= 0) {
                            shortcutMessage_ += ": ";
                            shortcutMessage_ += shortcutConflictName(result.conflict);
                        }
                        shortcutMessage_ += " (" + shortcuts::format(wanted) + ")";
                    }
                    shortcutCapture_ = -1;
                }
            }
            ImGui::TableSetColumnIndex(2);
            ImGui::BeginDisabled(binding.empty());
            if (ImGui::SmallButton(tr("Clear"))) {
                shortcuts_.set(action, shortcuts::Binding());
                saveShortcuts();
                shortcutMessage_.clear();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(shortcuts_.isDefault(action));
            if (ImGui::SmallButton(tr("Default"))) {
                const shortcuts::Binding fallback = shortcuts::defaultBinding(action);
                const int other = shortcuts_.conflict(action, fallback);
                if (other >= 0) {
                    shortcutMessage_ = std::string(tr("That shortcut is already used")) + ": " + shortcutConflictName(other) + " (" + shortcuts::format(fallback) + ")";
                } else {
                    shortcuts_.reset(action);
                    saveShortcuts();
                    shortcutMessage_.clear();
                }
            }
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (shortcutCapture_ >= 0 && !captureShown) {
        shortcutCapture_ = -1;
    }
    if (!shortcutMessage_.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", shortcutMessage_.c_str());
    }
    ImGui::BeginDisabled(shortcuts_.isDefault());
    if (ImGui::Button(trId("Reset all shortcuts", "shortcutsResetAll"))) {
        shortcuts_.resetAll();
        saveShortcuts();
        shortcutMessage_.clear();
        shortcutCapture_ = -1;
    }
    ImGui::EndDisabled();
    drawShortcutPresets();
    if (ui::section(tr("Fixed shortcuts"))) {
        ImGui::BulletText("%s", tr("1 - 8  trigger a column"));
        ImGui::BulletText("%s", tr("Ctrl + 1 - 8  deck 1 - 8"));
        ImGui::BulletText("%s", tr("Ctrl + Shift + 1 - 8  deck 9 - 16"));
        ImGui::BulletText("%s", tr("Ctrl + Shift + Z  redo"));
        ImGui::BulletText("%s", tr("Right click a slider  reset effect value"));
        ImGui::BulletText("%s", tr("Shader editor  the keys that edit the text (Ctrl + A, L, C, X, V, Z, Y and /, the arrow keys, Home, End, Tab)"));
    }
}

}
