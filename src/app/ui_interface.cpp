#include "app/app.hpp"
#include "nyrexvj_build_info.h"

#include "app/shortcut_keys.hpp"
#include "app/slice_view.hpp"
#include "app/fonts.hpp"
#include "app/theme.hpp"
#include "app/ui_common.hpp"
#include "core/keyboard_layout.hpp"
#include "core/log.hpp"
#include "core/ui_scale.hpp"
#include "core/workspace.hpp"
#include "platform/platform.hpp"
#include "render/output_keys.hpp"
#include "scene3d/scene_pack.hpp"

#include <GLFW/glfw3.h>
#include <imgui_impl_glfw.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

ImGuiKey ImGui_ImplGlfw_KeyToImGuiKey(int keycode, int scancode);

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
    static std::array<std::string, shortcuts::kColumnKeyCount + shortcuts::kDeckKeyCount> numbered;
    if (const int column = shortcuts::columnOf(action); column >= 0) {
        std::string& text = numbered[static_cast<size_t>(column)];
        text = std::string(tr("Column ")) + std::to_string(column + 1);
        return text.c_str();
    }
    if (const int deck = shortcuts::deckOf(action); deck >= 0) {
        std::string& text = numbered[static_cast<size_t>(shortcuts::kColumnKeyCount + deck)];
        text = std::string(tr("Deck")) + " " + std::to_string(deck + 1);
        return text.c_str();
    }
    return tr(shortcuts::info(action).label);
}

bool windowInFront(const char* name) {
    ImGuiWindow* window = ImGui::FindWindowByName(name);
    ImGuiWindow* front = ImGui::GetCurrentContext()->NavWindow;
    return window != nullptr && front != nullptr && window->WasActive && (front->RootWindow == window->RootWindow || ImGui::IsWindowChildOf(front, window, true, false));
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
    tabFocusFrames_ = needsLayout_ ? 0 : -1;
}

namespace {

ImGuiKey interfaceKey(int key, int scancode) {
    if (key < GLFW_KEY_KP_0 || key > GLFW_KEY_KP_EQUAL) {
        GLFWerrorfun previous = glfwSetErrorCallback(nullptr);
        const char* name = glfwGetKeyName(key, scancode);
        glfwSetErrorCallback(previous);
        if (name != nullptr && name[0] != '\0' && name[1] == '\0') {
            const char letter = name[0];
            if (letter >= 'a' && letter <= 'z') {
                key = GLFW_KEY_A + (letter - 'a');
            } else if (letter >= 'A' && letter <= 'Z') {
                key = GLFW_KEY_A + (letter - 'A');
            } else if (letter >= '0' && letter <= '9') {
                key = GLFW_KEY_0 + (letter - '0');
            }
        }
    }
    return ImGui_ImplGlfw_KeyToImGuiKey(key, scancode);
}

void outputKeyToInterface(int key, int scancode, bool down, int mods) {
    ImGuiContext& context = *ImGui::GetCurrentContext();
    ImGuiIO& io = context.IO;
    if (down && context.WantTextInputNextFrame == 1) {
        ImGui::ClearActiveID();
        context.WantTextInputNextFrame = 0;
    }
    io.AddKeyEvent(ImGuiMod_Ctrl, (mods & GLFW_MOD_CONTROL) != 0);
    io.AddKeyEvent(ImGuiMod_Shift, (mods & GLFW_MOD_SHIFT) != 0);
    io.AddKeyEvent(ImGuiMod_Alt, (mods & GLFW_MOD_ALT) != 0);
    io.AddKeyEvent(ImGuiMod_Super, (mods & GLFW_MOD_SUPER) != 0);
    const ImGuiKey translated = interfaceKey(key, scancode);
    if (translated != ImGuiKey_None) {
        io.AddKeyEvent(translated, down);
    }
    if (down && translated != ImGuiKey_None) {
        noteOutputPress(translated, (mods & GLFW_MOD_CONTROL) != 0, (mods & GLFW_MOD_SHIFT) != 0, (mods & GLFW_MOD_ALT) != 0);
    }
}

}

void connectOutputKeys(bool on) {
    setOutputKeyReceiver(on ? &outputKeyToInterface : nullptr);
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
    for (const shortcuts::Action action : leaveKeysToControls(shortcuts_, settings_.keyBindings)) {
        logLine(std::string("The default key of ") + shortcuts::info(action).id + " is on a control, so the shortcut has none");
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
        warn(tr("The shortcuts could not be saved"));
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
    focus.creator = creatorHasFocus_ || windowInFront("###creator");
    focus.nodes = nodesHasFocus_ || windowInFront("###nodeeditor");
    focus.timeline = timelineHasFocus_ || windowInFront("###timeline");
    focus.shader = windowInFront("###shaderEditorWindow");
    focus.pixelmap = windowInFront("###pixelWindow");
    focus.slices = sliceView_ && sliceView_->takesKeys();
    return focus;
}

bool App::shortcutAvailable(shortcuts::Action action) const {
    return shortcuts::available(action, shortcutFocus());
}

bool App::shortcutPressed(shortcuts::Action action, bool repeat) {
    const shortcuts::Binding& binding = shortcuts_.get(action);
    if (binding.empty() || !bindingPressed(binding, repeat)) {
        return false;
    }
    if (shortcuts::worksEverywhere(action)) {
        return !uiLocked_ && shortcuts::available(action, binding, shortcutFocus());
    }
    return !shortcutBlocked() && (shortcuts::scopeOf(action) != shortcuts::Scope::Global || shortcuts::available(action, binding, shortcutFocus()));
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
            tabFocusFrames_ = -1;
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
        warn(note);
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

std::vector<std::pair<const char*, const char*>> App::panelNames() const {
    std::vector<std::pair<const char*, const char*>> list;
    for (const MainWindowEntry& window : kMainWindows) {
        list.emplace_back(window.key, window.label);
    }
    return list;
}

void App::showPanel(const char* key) {
    setWindowShown(key, true);
    ImGui::SetWindowFocus((std::string("###") + key).c_str());
}

void App::drawPanelMenuItems() {
    if (ImGui::BeginMenu(trId("Panels of the main window", "menuPanels"))) {
        for (const MainWindowEntry& window : kMainWindows) {
            bool shown = windowShown(window.key);
            if (ImGui::MenuItem(tr(window.label), nullptr, &shown)) {
                setWindowShown(window.key, shown);
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Show all windows"), nullptr, false, !hiddenWindows_.empty())) {
            showAllWindows();
        }
        if (ImGui::MenuItem(tr("Reset window layout"))) {
            resetWindowLayout();
        }
        ImGui::EndMenu();
    }
    drawMonitorMenu();
    if (ImGui::MenuItem(tr("New preview monitor"), nullptr, false, settings_.monitorWindows.size() < 4)) {
        settings_.monitorWindows.push_back("selected");
        saveSettings(settings_);
    }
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
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Lock the interface..."))) {
            uiLockSetupOpen_ = true;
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
    ui::helpText(tr("A workspace stores where every panel sits and how big it is. Load one to switch the whole layout at once."));
    ImGui::SetNextItemWidth(em * 16.0f);
    ImGui::InputTextWithHint("##workspaceName", tr("Workspace name"), workspaceName_, sizeof(workspaceName_));
    ui::sameLineIfRoom(ui::buttonWidth(trId("Save current layout", "workspaceSave")));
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
        ui::sameLineIfRoom(ui::buttonWidth(tr("Export")));
        ImGui::BeginDisabled(!entry.valid);
        if (ImGui::Button(tr("Export"))) {
            exportWorkspace(entry.name, true);
        }
        ImGui::EndDisabled();
        const bool armed = workspaceDeleteArmed_ == entry.name;
        ui::sameLineIfRoom(ui::buttonWidth(armed ? tr("Really delete?") : tr("Delete")));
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
    const float importWidth = ImGui::CalcTextSize(importLabel).x + ImGui::CalcTextSize("...").x + ImGui::GetStyle().FramePadding.x * 4.0f + ImGui::GetStyle().ItemSpacing.x * 2.0f;
    ImGui::SetNextItemWidth(-importWidth);
    ImGui::InputTextWithHint("##workspaceImportPath", tr("Path of a .nyxlayout file"), workspaceImportPath_, sizeof(workspaceImportPath_));
    ImGui::SameLine();
    browseButton("workspaceImportPathBrowse", workspaceImportPath_, sizeof(workspaceImportPath_), platform::PickKind::OpenFile, "Layout", "*.nyxlayout");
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
    ui::fieldLabel(tr("Interface size"));
    const float reset = ImGui::CalcTextSize(tr("Reset")).x + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().ItemSpacing.x;
    ImGui::SetNextItemWidth(std::max(ui::px(80.0f), std::min(ui::rowFieldWidth(), ImGui::GetContentRegionAvail().x - reset)));
    ui::sliderFloat("###optScale", &uiScaleEdit_, kMinScale, kMaxScale, "%.2f");
    if (ui::editCommitted()) {
        settings_.uiScale = uiScaleEdit_;
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip(tr("Recommended for this screen: %d%%"), static_cast<int>(std::lround(recommendedInterfaceScale() * 100.0f)));
    ImGui::SameLine();
    if (ImGui::Button(trId("Reset", "optScaleReset"))) {
        uiScaleEdit_ = recommendedInterfaceScale();
        settings_.uiScale = uiScaleEdit_;
        saveSettings(settings_);
    }
    if (ImGui::Checkbox(trId("Match the display scale", "optAutoScale"), &settings_.uiAutoScale)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Follows the scale your operating system sets for this screen, on top of the interface size above."));
    if (settings_.uiAutoScale) {
        ImGui::SameLine();
        ImGui::TextDisabled("%d%%", static_cast<int>(std::lround(dpiScale_ * 100.0f)));
    }
    bool high = settings_.uiContrast == "high";
    if (ImGui::Checkbox(trId("High contrast", "optHighContrast"), &high)) {
        settings_.uiContrast = high ? "high" : "standard";
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Brighter text, stronger borders and a yellow focus ring."));
    if (ImGui::Checkbox(trId("Keyboard navigation", "optKeyboardNav"), &settings_.uiKeyboardNav)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Move between controls with Tab and the arrow keys. The focused control gets a visible ring. Esc leaves it."));
    if (settings_.uiKeyboardNav) {
        ui::helpText(tr("While a control is focused, Space presses it instead of tapping the tempo."));
    }
    if (ImGui::Checkbox(trId("Remember the window position", "optRememberWindowPosition"), &settings_.uiRememberWindowPosition)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("The size of the window is always remembered. With this on, the position is remembered as well and the window opens where you left it. It is always moved back onto a screen that is connected."));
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
        ui::sameLineIfRoom(ui::buttonWidth(tr("Apply preset")));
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
            ui::sameLineIfRoom(ui::buttonWidth(shortcutPresetConfirmRemove_ ? tr("Really delete?") : tr("Delete preset")));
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
                ui::sameLineIfRoom(ui::buttonWidth(tr("Cancel")));
                if (ImGui::Button(tr("Cancel"))) {
                    shortcutPresetConfirmRemove_ = false;
                }
            }
            ImGui::SetItemTooltip("%s", tr("Removes only the preset file. The shortcuts in use stay as they are."));
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        ImGui::InputTextWithHint("##shortcutPresetName", tr("Name for a new preset"), shortcutPresetNameBuf_, sizeof(shortcutPresetNameBuf_));
        ui::sameLineIfRoom(ui::buttonWidth(tr("Save current shortcuts as preset")));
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

struct KeyCap {
    int key;
    float x;
    float y;
    float w;
    float h;
    const char* label;
};

const char* physicalKeyName(int key) {
    static char letter[2] = {0, 0};
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z) {
        letter[0] = static_cast<char>('A' + (key - GLFW_KEY_A));
        return letter;
    }
    if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) {
        letter[0] = static_cast<char>('0' + (key - GLFW_KEY_0));
        return letter;
    }
    switch (key) {
    case GLFW_KEY_MINUS:
        return "Minus";
    case GLFW_KEY_EQUAL:
        return "Equal";
    case GLFW_KEY_COMMA:
        return "Comma";
    case GLFW_KEY_PERIOD:
        return "Period";
    case GLFW_KEY_SLASH:
        return "Slash";
    case GLFW_KEY_SEMICOLON:
        return "Semicolon";
    case GLFW_KEY_SPACE:
        return "Space";
    case GLFW_KEY_ENTER:
        return "Enter";
    case GLFW_KEY_TAB:
        return "Tab";
    case GLFW_KEY_BACKSPACE:
        return "Backspace";
    case GLFW_KEY_INSERT:
        return "Insert";
    case GLFW_KEY_DELETE:
        return "Delete";
    case GLFW_KEY_HOME:
        return "Home";
    case GLFW_KEY_END:
        return "End";
    case GLFW_KEY_PAGE_UP:
        return "PageUp";
    case GLFW_KEY_PAGE_DOWN:
        return "PageDown";
    case GLFW_KEY_LEFT:
        return "Left";
    case GLFW_KEY_RIGHT:
        return "Right";
    case GLFW_KEY_UP:
        return "Up";
    case GLFW_KEY_DOWN:
        return "Down";
    default:
        break;
    }
    if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F12) {
        static char function[4] = {0, 0, 0, 0};
        std::snprintf(function, sizeof(function), "F%d", key - GLFW_KEY_F1 + 1);
        return function;
    }
    return "";
}

std::vector<KeyCap> keyboardCaps(bool iso) {
    std::vector<KeyCap> caps;
    const auto row = [&caps](float x, float y, std::initializer_list<int> keys) {
        for (int key : keys) {
            caps.push_back(KeyCap{key, x, y, 1.0f, 1.0f, nullptr});
            x += 1.0f;
        }
        return x;
    };
    caps.push_back(KeyCap{GLFW_KEY_ESCAPE, 0.0f, 0.0f, 1.0f, 1.0f, "Esc"});
    row(2.0f, 0.0f, {GLFW_KEY_F1, GLFW_KEY_F2, GLFW_KEY_F3, GLFW_KEY_F4});
    row(6.5f, 0.0f, {GLFW_KEY_F5, GLFW_KEY_F6, GLFW_KEY_F7, GLFW_KEY_F8});
    row(11.0f, 0.0f, {GLFW_KEY_F9, GLFW_KEY_F10, GLFW_KEY_F11, GLFW_KEY_F12});
    float x = row(0.0f, 1.25f, {GLFW_KEY_GRAVE_ACCENT, GLFW_KEY_1, GLFW_KEY_2, GLFW_KEY_3, GLFW_KEY_4, GLFW_KEY_5, GLFW_KEY_6, GLFW_KEY_7, GLFW_KEY_8, GLFW_KEY_9, GLFW_KEY_0, GLFW_KEY_MINUS, GLFW_KEY_EQUAL});
    caps.push_back(KeyCap{GLFW_KEY_BACKSPACE, x, 1.25f, 2.0f, 1.0f, "Backspace"});
    caps.push_back(KeyCap{GLFW_KEY_TAB, 0.0f, 2.25f, 1.5f, 1.0f, "Tab"});
    x = row(1.5f, 2.25f, {GLFW_KEY_Q, GLFW_KEY_W, GLFW_KEY_E, GLFW_KEY_R, GLFW_KEY_T, GLFW_KEY_Y, GLFW_KEY_U, GLFW_KEY_I, GLFW_KEY_O, GLFW_KEY_P, GLFW_KEY_LEFT_BRACKET, GLFW_KEY_RIGHT_BRACKET});
    if (iso) {
        caps.push_back(KeyCap{GLFW_KEY_ENTER, x + 0.25f, 2.25f, 1.25f, 2.0f, "Enter"});
    } else {
        caps.push_back(KeyCap{GLFW_KEY_BACKSLASH, x, 2.25f, 1.5f, 1.0f, nullptr});
    }
    caps.push_back(KeyCap{GLFW_KEY_CAPS_LOCK, 0.0f, 3.25f, 1.75f, 1.0f, "Caps"});
    x = row(1.75f, 3.25f, {GLFW_KEY_A, GLFW_KEY_S, GLFW_KEY_D, GLFW_KEY_F, GLFW_KEY_G, GLFW_KEY_H, GLFW_KEY_J, GLFW_KEY_K, GLFW_KEY_L, GLFW_KEY_SEMICOLON, GLFW_KEY_APOSTROPHE});
    if (iso) {
        row(x, 3.25f, {GLFW_KEY_BACKSLASH});
    } else {
        caps.push_back(KeyCap{GLFW_KEY_ENTER, x, 3.25f, 2.25f, 1.0f, "Enter"});
    }
    if (iso) {
        caps.push_back(KeyCap{GLFW_KEY_LEFT_SHIFT, 0.0f, 4.25f, 1.25f, 1.0f, "Shift"});
        x = row(1.25f, 4.25f, {GLFW_KEY_WORLD_2, GLFW_KEY_Z, GLFW_KEY_X, GLFW_KEY_C, GLFW_KEY_V, GLFW_KEY_B, GLFW_KEY_N, GLFW_KEY_M, GLFW_KEY_COMMA, GLFW_KEY_PERIOD, GLFW_KEY_SLASH});
    } else {
        caps.push_back(KeyCap{GLFW_KEY_LEFT_SHIFT, 0.0f, 4.25f, 2.25f, 1.0f, "Shift"});
        x = row(2.25f, 4.25f, {GLFW_KEY_Z, GLFW_KEY_X, GLFW_KEY_C, GLFW_KEY_V, GLFW_KEY_B, GLFW_KEY_N, GLFW_KEY_M, GLFW_KEY_COMMA, GLFW_KEY_PERIOD, GLFW_KEY_SLASH});
    }
    caps.push_back(KeyCap{GLFW_KEY_RIGHT_SHIFT, x, 4.25f, 15.0f - x, 1.0f, "Shift"});
    caps.push_back(KeyCap{GLFW_KEY_LEFT_CONTROL, 0.0f, 5.25f, 1.25f, 1.0f, "Ctrl"});
    caps.push_back(KeyCap{GLFW_KEY_LEFT_SUPER, 1.25f, 5.25f, 1.25f, 1.0f, "Win"});
    caps.push_back(KeyCap{GLFW_KEY_LEFT_ALT, 2.5f, 5.25f, 1.25f, 1.0f, "Alt"});
    caps.push_back(KeyCap{GLFW_KEY_SPACE, 3.75f, 5.25f, 6.25f, 1.0f, "Space"});
    caps.push_back(KeyCap{GLFW_KEY_RIGHT_ALT, 10.0f, 5.25f, 1.25f, 1.0f, iso ? "AltGr" : "Alt"});
    caps.push_back(KeyCap{GLFW_KEY_RIGHT_SUPER, 11.25f, 5.25f, 1.25f, 1.0f, "Win"});
    caps.push_back(KeyCap{GLFW_KEY_MENU, 12.5f, 5.25f, 1.25f, 1.0f, "Menu"});
    caps.push_back(KeyCap{GLFW_KEY_RIGHT_CONTROL, 13.75f, 5.25f, 1.25f, 1.0f, "Ctrl"});
    caps.push_back(KeyCap{GLFW_KEY_INSERT, 15.5f, 1.25f, 1.0f, 1.0f, "Ins"});
    caps.push_back(KeyCap{GLFW_KEY_HOME, 16.5f, 1.25f, 1.0f, 1.0f, "Home"});
    caps.push_back(KeyCap{GLFW_KEY_PAGE_UP, 17.5f, 1.25f, 1.0f, 1.0f, "PgUp"});
    caps.push_back(KeyCap{GLFW_KEY_DELETE, 15.5f, 2.25f, 1.0f, 1.0f, "Del"});
    caps.push_back(KeyCap{GLFW_KEY_END, 16.5f, 2.25f, 1.0f, 1.0f, "End"});
    caps.push_back(KeyCap{GLFW_KEY_PAGE_DOWN, 17.5f, 2.25f, 1.0f, 1.0f, "PgDn"});
    caps.push_back(KeyCap{GLFW_KEY_UP, 16.5f, 4.25f, 1.0f, 1.0f, ""});
    caps.push_back(KeyCap{GLFW_KEY_LEFT, 15.5f, 5.25f, 1.0f, 1.0f, ""});
    caps.push_back(KeyCap{GLFW_KEY_DOWN, 16.5f, 5.25f, 1.0f, 1.0f, ""});
    caps.push_back(KeyCap{GLFW_KEY_RIGHT, 17.5f, 5.25f, 1.0f, 1.0f, ""});
    return caps;
}

std::string capText(const KeyCap& cap) {
    const std::string name = physicalKeyName(cap.key);
    const std::string known = name.empty() ? name : shortcuts::keyLabel(name);
    if (known != name) {
        return known;
    }
    const std::string modifier = std::string(cap.label) + "+";
    const std::string text = tr(modifier.c_str());
    return text != modifier && text.size() > 1 ? text.substr(0, text.size() - 1) : std::string(cap.label);
}

std::string layoutCharFor(int key) {
    if (key == GLFW_KEY_UNKNOWN) {
        return std::string();
    }
    GLFWerrorfun previous = glfwSetErrorCallback(nullptr);
    const char* name = glfwGetKeyName(key, 0);
    glfwSetErrorCallback(previous);
    return name ? std::string(name) : std::string();
}

bool modsMatch(int filter, const shortcuts::Binding& binding) {
    switch (filter) {
    case 1:
        return !binding.ctrl && !binding.shift && !binding.alt;
    case 2:
        return binding.ctrl && !binding.shift && !binding.alt;
    case 3:
        return !binding.ctrl && binding.shift && !binding.alt;
    case 4:
        return binding.ctrl && binding.shift && !binding.alt;
    case 5:
        return binding.alt;
    default:
        return true;
    }
}

}

void App::drawKeyboardView() {
    const keyboard::Layout layout = keyboard::detect(layoutCharFor(GLFW_KEY_Q), layoutCharFor(GLFW_KEY_W), layoutCharFor(GLFW_KEY_Y), layoutCharFor(GLFW_KEY_Z));
    const std::string backslash = layoutCharFor(GLFW_KEY_BACKSLASH);
    const bool iso = layout == keyboard::Layout::Qwertz || layout == keyboard::Layout::Azerty || (layout == keyboard::Layout::Qwerty && !backslash.empty() && backslash != "\\");
    std::string layoutText = std::string(tr("Detected keyboard layout: ")) + (layout == keyboard::Layout::Other ? tr("other") : (layout == keyboard::Layout::Unknown ? tr("not known, showing QWERTY") : keyboard::layoutName(layout)));
    ImGui::TextDisabled("%s", layoutText.c_str());

    std::string scopePreview = keyboardScope_ < 0 ? tr("All areas") : tr(shortcuts::scopeInfo(static_cast<shortcuts::Scope>(keyboardScope_)).label);
    ImGui::SetNextItemWidth(ui::px(170.0f));
    if (ui::beginCombo("##keyboardScope", scopePreview.c_str())) {
        if (ImGui::Selectable(tr("All areas"), keyboardScope_ < 0)) {
            keyboardScope_ = -1;
        }
        for (int i = 0; i < shortcuts::kScopeCount; ++i) {
            if (ImGui::Selectable(tr(shortcuts::scopeInfo(static_cast<shortcuts::Scope>(i)).label), keyboardScope_ == i)) {
                keyboardScope_ = i;
            }
        }
        ImGui::EndCombo();
    }
    ui::sameLineIfRoom(ui::px(130.0f));
    const char* modNames[] = {tr("Any keys"), tr("Key alone"), "Ctrl", "Shift", "Ctrl+Shift", "Alt"};
    ImGui::SetNextItemWidth(ui::px(130.0f));
    if (ui::beginCombo("##keyboardMods", modNames[std::clamp(keyboardMods_, 0, 5)])) {
        for (int i = 0; i < 6; ++i) {
            if (ImGui::Selectable(modNames[i], keyboardMods_ == i)) {
                keyboardMods_ = i;
            }
        }
        ImGui::EndCombo();
    }

    const ImU32 usedColor = IM_COL32(64, 156, 255, 255);
    const ImU32 modColor = IM_COL32(48, 98, 150, 255);
    const ImU32 freeColor = IM_COL32(52, 52, 58, 255);
    const ImU32 modifierColor = IM_COL32(36, 36, 40, 255);
    const auto legend = [](ImU32 color, const char* text, bool first = false) {
        const float size = ImGui::GetTextLineHeight();
        if (!first) {
            ui::sameLineIfRoom(size + ImGui::GetStyle().ItemSpacing.x + ImGui::CalcTextSize(text).x);
        }
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + size, p.y + size), color, ui::px(3.0f));
        ImGui::Dummy(ImVec2(size, size));
        ImGui::SameLine();
        ImGui::TextUnformatted(text);
    };
    legend(usedColor, tr("Used as key alone"), true);
    legend(modColor, tr("Used with Ctrl, Shift or Alt"));
    legend(freeColor, tr("Free"));

    const std::vector<KeyCap> caps = keyboardCaps(iso);
    const float width = ImGui::GetContentRegionAvail().x;
    const float unit = std::min(width / 18.5f, ui::px(40.0f));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##keyboardPicture", ImVec2(18.5f * unit, 6.25f * unit));
    const bool areaHovered = ImGui::IsItemHovered();
    const bool areaClicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float gap = std::max(1.0f, unit * 0.06f);
    const KeyCap* hovered = nullptr;
    std::vector<std::pair<int, shortcuts::Action>> hoveredActions;
    for (const KeyCap& cap : caps) {
        const ImVec2 a(origin.x + cap.x * unit + gap, origin.y + cap.y * unit + gap);
        const ImVec2 b(origin.x + (cap.x + cap.w) * unit - gap, origin.y + (cap.y + cap.h) * unit - gap);
        const std::string layoutChar = cap.label ? std::string() : layoutCharFor(cap.key);
        std::string name;
        if (!keyboard::translateLayoutChar(layoutChar, name)) {
            name = physicalKeyName(cap.key);
        }
        if (cap.label && name.empty()) {
            name = physicalKeyName(cap.key);
        }
        const bool modifier = cap.key == GLFW_KEY_LEFT_SHIFT || cap.key == GLFW_KEY_RIGHT_SHIFT || cap.key == GLFW_KEY_LEFT_CONTROL || cap.key == GLFW_KEY_RIGHT_CONTROL || cap.key == GLFW_KEY_LEFT_ALT || cap.key == GLFW_KEY_RIGHT_ALT || cap.key == GLFW_KEY_LEFT_SUPER || cap.key == GLFW_KEY_RIGHT_SUPER || cap.key == GLFW_KEY_MENU || cap.key == GLFW_KEY_CAPS_LOCK;
        bool alone = false;
        bool withMods = false;
        std::vector<std::pair<int, shortcuts::Action>> found;
        if (!name.empty()) {
            for (int i = 0; i < shortcuts::kActionCount; ++i) {
                const shortcuts::Action action = static_cast<shortcuts::Action>(i);
                if (keyboardScope_ >= 0 && static_cast<int>(shortcuts::scopeOf(action)) != keyboardScope_) {
                    continue;
                }
                const shortcuts::Binding& binding = shortcuts_.get(action);
                if (binding.empty() || binding.key != name || !modsMatch(keyboardMods_, binding)) {
                    continue;
                }
                found.emplace_back(i, action);
                if (!binding.ctrl && !binding.shift && !binding.alt) {
                    alone = true;
                } else {
                    withMods = true;
                }
            }
        }
        ImU32 fill = freeColor;
        if (modifier) {
            fill = modifierColor;
        } else if (alone) {
            fill = usedColor;
        } else if (withMods) {
            fill = modColor;
        }
        const bool isHovered = mouse.x >= a.x && mouse.x < b.x && mouse.y >= a.y && mouse.y < b.y && areaHovered;
        draw->AddRectFilled(a, b, fill, unit * 0.12f);
        draw->AddRect(a, b, isHovered ? IM_COL32(255, 214, 64, 255) : IM_COL32(0, 0, 0, 120), unit * 0.12f, 0, isHovered ? 2.0f : 1.0f);
        const ImU32 textColor = fill == freeColor || fill == modifierColor ? IM_COL32(200, 200, 205, 255) : IM_COL32(255, 255, 255, 255);
        if (cap.key == GLFW_KEY_UP || cap.key == GLFW_KEY_DOWN || cap.key == GLFW_KEY_LEFT || cap.key == GLFW_KEY_RIGHT) {
            const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
            const float r = unit * 0.16f;
            ImVec2 p1;
            ImVec2 p2;
            ImVec2 p3;
            if (cap.key == GLFW_KEY_UP) {
                p1 = ImVec2(c.x, c.y - r);
                p2 = ImVec2(c.x - r, c.y + r * 0.7f);
                p3 = ImVec2(c.x + r, c.y + r * 0.7f);
            } else if (cap.key == GLFW_KEY_DOWN) {
                p1 = ImVec2(c.x, c.y + r);
                p2 = ImVec2(c.x + r, c.y - r * 0.7f);
                p3 = ImVec2(c.x - r, c.y - r * 0.7f);
            } else if (cap.key == GLFW_KEY_LEFT) {
                p1 = ImVec2(c.x - r, c.y);
                p2 = ImVec2(c.x + r * 0.7f, c.y + r);
                p3 = ImVec2(c.x + r * 0.7f, c.y - r);
            } else {
                p1 = ImVec2(c.x + r, c.y);
                p2 = ImVec2(c.x - r * 0.7f, c.y - r);
                p3 = ImVec2(c.x - r * 0.7f, c.y + r);
            }
            draw->AddTriangleFilled(p1, p2, p3, textColor);
        } else {
            std::string main;
            std::string small;
            if (cap.label) {
                main = capText(cap);
            } else if (!layoutChar.empty()) {
                main = keyboard::capLabel(layoutChar);
                const std::string bound = shortcuts::keyLabel(name);
                if (!name.empty() && !keyboard::sameLabel(bound, main) && !keyboard::sameLabel(bound, layoutChar)) {
                    small = bound;
                }
            } else {
                main = shortcuts::keyLabel(physicalKeyName(cap.key));
            }
            const ImVec2 size = ImGui::CalcTextSize(main.c_str());
            const float fit = std::min(1.0f, (b.x - a.x - 4.0f) / std::max(size.x, 1.0f));
            ImFont* font = ImGui::GetFont();
            const float fontSize = ImGui::GetFontSize() * fit;
            draw->AddText(font, fontSize, ImVec2(a.x + (b.x - a.x - size.x * fit) * 0.5f, a.y + (b.y - a.y - size.y * fit) * 0.5f), textColor, main.c_str());
            if (!small.empty()) {
                draw->AddText(font, ImGui::GetFontSize() * 0.7f, ImVec2(b.x - ImGui::CalcTextSize(small.c_str()).x * 0.7f - 3.0f, b.y - ImGui::GetFontSize() * 0.75f), IM_COL32(255, 220, 150, 230), small.c_str());
            }
        }
        if (isHovered) {
            hovered = &cap;
            hoveredActions = found;
        }
    }
    if (hovered && !hovered->label && hoveredActions.empty()) {
        const std::string layoutChar = layoutCharFor(hovered->key);
        std::string name;
        if (!keyboard::translateLayoutChar(layoutChar, name)) {
            name = physicalKeyName(hovered->key);
        }
        if (name.empty()) {
            ImGui::SetTooltip("%s", tr("This key cannot be used for a shortcut"));
        } else {
            ImGui::SetTooltip("%s", tr("Free"));
        }
    } else if (hovered && !hoveredActions.empty()) {
        ImGui::BeginTooltip();
        for (const auto& entry : hoveredActions) {
            const shortcuts::Scope scope = shortcuts::scopeOf(entry.second);
            ImGui::TextColored(ui::kAccent, "%s", shortcuts::format(shortcuts_.get(entry.second)).c_str());
            ImGui::SameLine();
            ImGui::TextUnformatted(shortcutLabel(entry.second));
            if (scope != shortcuts::Scope::Global) {
                ImGui::SameLine();
                ImGui::TextDisabled("(%s)", tr(shortcuts::scopeInfo(scope).label));
            }
        }
        ImGui::TextDisabled("%s", tr("Click to change"));
        ImGui::EndTooltip();
        if (areaClicked) {
            shortcutCapture_ = hoveredActions.front().first;
            shortcutMessage_.clear();
        }
    } else if (hovered && hovered->label && hoveredActions.empty()) {
        const char* name = physicalKeyName(hovered->key);
        if (*name) {
            ImGui::SetTooltip("%s", tr("Free"));
        }
    }
}

void App::drawShortcutTable(const char* id, const std::vector<shortcuts::Action>& actions, bool& captureShown) {
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;
    const ImGuiIO& io = ImGui::GetIO();
    if (!ImGui::BeginTable(id, 3, flags)) {
        return;
    }
    ImGui::TableSetupColumn(tr("Action"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn(tr("Shortcut"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("##shortcutButtons", ImGuiTableColumnFlags_WidthStretch, 1.5f);
    ImGui::TableHeadersRow();
    for (const shortcuts::Action action : actions) {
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
        ui::sameLineIfRoom(ui::buttonWidth(tr("Default")));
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

void App::drawColumnKeySwitch() {
    bool anyKey = false;
    for (int column = 0; column < shortcuts::kColumnKeyCount; ++column) {
        anyKey = anyKey || !shortcuts_.get(shortcuts::columnAction(column)).empty();
    }
    if (!ImGui::Checkbox(trId("Keys play columns", "columnKeys"), &anyKey)) {
        ImGui::SetItemTooltip("%s", tr("Off: no key plays a column. On: the keys 1 to 8 play the columns 1 to 8."));
        return;
    }
    shortcutMessage_.clear();
    shortcutCapture_ = -1;
    for (int column = 0; column < shortcuts::kColumnKeyCount; ++column) {
        const shortcuts::Action action = shortcuts::columnAction(column);
        if (!anyKey) {
            shortcuts_.set(action, shortcuts::Binding());
            continue;
        }
        const shortcuts::Binding fallback = shortcuts::defaultBinding(action);
        const int other = shortcuts_.conflict(action, fallback);
        if (other >= 0) {
            shortcutMessage_ = std::string(tr("That shortcut is already used")) + ": " + shortcutConflictName(other) + " (" + shortcuts::format(fallback) + ")";
        } else {
            shortcuts_.reset(action);
        }
    }
    saveShortcuts();
}

void App::drawShortcutsPage() {
    ui::helpText(tr("Click a shortcut, then press the new key combination. Esc cancels."));
    if (!shortcutMessage_.empty()) {
        ImGui::TextColored(ui::kWarn, "%s", shortcutMessage_.c_str());
    }
    bool captureShown = false;
    const auto captured = [this](bool (*belongs)(shortcuts::Action)) {
        return shortcutCapture_ >= 0 && shortcutCapture_ < shortcuts::kActionCount && belongs(static_cast<shortcuts::Action>(shortcutCapture_));
    };
    const auto numbered = [](shortcuts::Action action) { return shortcuts::columnOf(action) >= 0 || shortcuts::deckOf(action) >= 0; };
    for (int scopeIndex = 0; scopeIndex < shortcuts::kScopeCount; ++scopeIndex) {
        const shortcuts::Scope scope = static_cast<shortcuts::Scope>(scopeIndex);
        const shortcuts::ScopeInfo& scopeData = shortcuts::scopeInfo(scope);
        if (scope == shortcuts::Scope::Timeline) {
            ImGui::Spacing();
            ui::helpText(tr("The keys of an editor work while that editor is in front. Two editors can use the same key."));
        }
        if (shortcutCapture_ >= 0 && shortcutCapture_ < shortcuts::kActionCount) {
            const shortcuts::Action wanted = static_cast<shortcuts::Action>(shortcutCapture_);
            if (shortcuts::scopeOf(wanted) == scope && !numbered(wanted)) {
                ImGui::SetNextItemOpen(true, ImGuiCond_Always);
            }
        }
        const std::string headerText = std::string(tr(scopeData.label)) + "###shortcutScope" + scopeData.id;
        const std::string tableId = std::string("shortcutTable##") + scopeData.id;
        if (ui::section(headerText.c_str(), scope == shortcuts::Scope::Global)) {
            std::vector<shortcuts::Action> actions = shortcuts::actionsIn(scope);
            actions.erase(std::remove_if(actions.begin(), actions.end(), numbered), actions.end());
            drawShortcutTable(tableId.c_str(), actions, captureShown);
        }
        if (scope != shortcuts::Scope::Global) {
            continue;
        }
        if (captured([](shortcuts::Action action) { return shortcuts::columnOf(action) >= 0 || shortcuts::deckOf(action) >= 0; })) {
            ImGui::SetNextItemOpen(true, ImGuiCond_Always);
        }
        if (ui::section(trId("Columns and decks", "shortcutNumbers"), false)) {
            drawColumnKeySwitch();
            std::vector<shortcuts::Action> actions;
            for (int column = 0; column < shortcuts::kColumnKeyCount; ++column) {
                actions.push_back(shortcuts::columnAction(column));
            }
            for (int deck = 0; deck < shortcuts::kDeckKeyCount; ++deck) {
                actions.push_back(shortcuts::deckAction(deck));
            }
            drawShortcutTable("shortcutTable##numbers", actions, captureShown);
        }
    }
    if (shortcutCapture_ >= 0 && !captureShown) {
        shortcutCapture_ = -1;
    }
    if (ui::section(tr("Keyboard"))) {
        drawKeyboardView();
    }
    drawShortcutPresets();
    if (ui::section(tr("Fixed shortcuts"), false)) {
        ImGui::BulletText("%s", tr("Ctrl + Shift + Z  redo"));
        ImGui::BulletText("%s", tr("Right click a slider  reset effect value"));
        ImGui::BulletText("%s", tr("Shader editor  the keys that edit the text (Ctrl + A, L, C, X, V, Z, Y, D, F, G, H and /, Alt + Up and Down, the arrow keys, Home, End, Tab)"));
    }
}

}
