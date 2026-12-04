#include "app/shortcut_keys.hpp"

#include "core/i18n.hpp"
#include "core/shortcuts.hpp"

#include <cstdlib>

namespace nvj {

ImGuiKey imguiKeyFor(const std::string& name) {
    if (name.size() == 1 && name[0] >= 'A' && name[0] <= 'Z') {
        return static_cast<ImGuiKey>(ImGuiKey_A + (name[0] - 'A'));
    }
    if (name.size() == 1 && name[0] >= '0' && name[0] <= '9') {
        return static_cast<ImGuiKey>(ImGuiKey_0 + (name[0] - '0'));
    }
    if (name.size() >= 2 && name.size() <= 3 && name[0] == 'F') {
        const int number = std::atoi(name.c_str() + 1);
        if (number >= 1 && number <= 12) {
            return static_cast<ImGuiKey>(ImGuiKey_F1 + (number - 1));
        }
    }
    if (name == "Space") {
        return ImGuiKey_Space;
    }
    if (name == "Comma") {
        return ImGuiKey_Comma;
    }
    if (name == "Period") {
        return ImGuiKey_Period;
    }
    if (name == "Minus") {
        return ImGuiKey_Minus;
    }
    if (name == "Equal") {
        return ImGuiKey_Equal;
    }
    if (name == "Slash") {
        return ImGuiKey_Slash;
    }
    if (name == "Semicolon") {
        return ImGuiKey_Semicolon;
    }
    if (name == "PageUp") {
        return ImGuiKey_PageUp;
    }
    if (name == "PageDown") {
        return ImGuiKey_PageDown;
    }
    if (name == "Home") {
        return ImGuiKey_Home;
    }
    if (name == "End") {
        return ImGuiKey_End;
    }
    if (name == "Insert") {
        return ImGuiKey_Insert;
    }
    if (name == "Delete") {
        return ImGuiKey_Delete;
    }
    if (name == "Backspace") {
        return ImGuiKey_Backspace;
    }
    if (name == "Enter") {
        return ImGuiKey_Enter;
    }
    if (name == "Tab") {
        return ImGuiKey_Tab;
    }
    if (name == "Left") {
        return ImGuiKey_LeftArrow;
    }
    if (name == "Right") {
        return ImGuiKey_RightArrow;
    }
    if (name == "Up") {
        return ImGuiKey_UpArrow;
    }
    if (name == "Down") {
        return ImGuiKey_DownArrow;
    }
    return ImGuiKey_None;
}

namespace {

const shortcuts::Table* activeTable = nullptr;
const int* activeCapture = nullptr;

const shortcuts::Table& fallbackTable() {
    static const shortcuts::Table table;
    return table;
}

bool keyPressedFor(const std::string& name, bool repeat) {
    const ImGuiKey key = imguiKeyFor(name);
    if (key == ImGuiKey_None) {
        return false;
    }
    if (ImGui::IsKeyPressed(key, repeat)) {
        return true;
    }
    return name == "Enter" && ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, repeat);
}

bool usedByNavigation(const shortcuts::Binding& binding) {
    if (binding.ctrl || binding.alt) {
        return false;
    }
    if (binding.key == "Space") {
        return !binding.shift;
    }
    return binding.key == "Enter" || binding.key == "Tab" || binding.key == "Left" || binding.key == "Right" || binding.key == "Up" || binding.key == "Down";
}

}

bool bindingPressed(const shortcuts::Binding& binding, bool repeat) {
    if (binding.empty() || !keyPressedFor(binding.key, repeat)) {
        return false;
    }
    const ImGuiIO& io = ImGui::GetIO();
    if ((io.ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) != 0 && io.NavActive && io.NavVisible && usedByNavigation(binding)) {
        return false;
    }
    return binding.ctrl == io.KeyCtrl && binding.shift == io.KeyShift && binding.alt == io.KeyAlt;
}

bool fixedRedoPressed() {
    const ImGuiIO& io = ImGui::GetIO();
    return io.KeyCtrl && io.KeyShift && !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_Z, false);
}

void bindShortcutTable(const shortcuts::Table* table, const int* capturing) {
    activeTable = table;
    activeCapture = capturing;
}

bool editorShortcutPressed(shortcuts::Action action, bool repeat) {
    if (activeCapture != nullptr && *activeCapture >= 0) {
        return false;
    }
    const shortcuts::Table& table = activeTable != nullptr ? *activeTable : fallbackTable();
    return bindingPressed(table.get(action), repeat);
}

std::string editorShortcutText(shortcuts::Action action) {
    const shortcuts::Table& table = activeTable != nullptr ? *activeTable : fallbackTable();
    return shortcuts::format(table.get(action));
}

std::string editorShortcutHint(shortcuts::Action action) {
    const std::string text = editorShortcutText(action);
    if (text.empty()) {
        return std::string();
    }
    return std::string(" ") + tr("Shortcut") + ": " + text;
}

void drawChangedKeysNote(shortcuts::Scope scope) {
    const shortcuts::Table& table = activeTable != nullptr ? *activeTable : fallbackTable();
    if (table.isDefault(scope)) {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Some keys of this window were changed in Settings, Shortcuts. The text above names the default keys."));
    ImGui::PopTextWrapPos();
}

std::string capturedKeyName(bool* escape) {
    if (escape) {
        *escape = false;
    }
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !io.KeyCtrl && !io.KeyShift && !io.KeyAlt) {
        if (escape) {
            *escape = true;
        }
        return std::string();
    }
    for (const std::string& name : shortcuts::keyNames()) {
        const ImGuiKey key = imguiKeyFor(name);
        if (key != ImGuiKey_None && ImGui::IsKeyPressed(key, false)) {
            return name;
        }
    }
    return std::string();
}

}
