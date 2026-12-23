#include "app/shortcut_keys.hpp"

#include "core/i18n.hpp"
#include "core/shortcuts.hpp"

#include <imgui_internal.h>

#include <algorithm>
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

}

bool bindingPressed(const shortcuts::Binding& binding, bool repeat) {
    if (binding.empty() || !keyPressedFor(binding.key, repeat)) {
        return false;
    }
    const ImGuiIO& io = ImGui::GetIO();
    if ((io.ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) != 0 && io.NavActive && io.NavVisible && shortcuts::usedByKeyboardNavigation(binding)) {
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

namespace {

struct OutputPress {
    ImGuiKey key = ImGuiKey_None;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
};

constexpr size_t kMostOutputPresses = 32;
std::vector<OutputPress> outputPresses;
int outputPressFrame = -1;

bool worksWithoutInterface(shortcuts::Action action) {
    return action == shortcuts::Action::Blackout || action == shortcuts::Action::StillPicture || action == shortcuts::Action::NextDj;
}

}

void noteOutputPress(ImGuiKey key, bool ctrl, bool shift, bool alt) {
    if (outputPressFrame != ImGui::GetFrameCount()) {
        outputPressFrame = ImGui::GetFrameCount();
        outputPresses.clear();
    }
    if (outputPresses.size() < kMostOutputPresses) {
        outputPresses.push_back({key, ctrl, shift, alt});
    }
}

std::vector<shortcuts::Action> takeKeysWhileMinimised(const shortcuts::Table& table) {
    std::vector<shortcuts::Action> pressed;
    const auto collect = [&](const OutputPress& press, bool (*meant)(shortcuts::Action)) {
        for (int i = 0; i < shortcuts::kActionCount; ++i) {
            const shortcuts::Action action = static_cast<shortcuts::Action>(i);
            const shortcuts::Binding& binding = table.get(action);
            if (meant(action) && !binding.empty() && imguiKeyFor(binding.key) == press.key && binding.ctrl == press.ctrl && binding.shift == press.shift && binding.alt == press.alt) {
                pressed.push_back(action);
            }
        }
    };
    ImGuiContext& context = *ImGui::GetCurrentContext();
    ImGuiIO& io = context.IO;
    OutputPress held{ImGuiKey_None, io.KeyCtrl, io.KeyShift, io.KeyAlt};
    for (const ImGuiInputEvent& event : context.InputEventsQueue) {
        if (event.Type != ImGuiInputEventType_Key) {
            continue;
        }
        const ImGuiKey key = event.Key.Key;
        if (key == ImGuiMod_Ctrl) {
            held.ctrl = event.Key.Down;
        } else if (key == ImGuiMod_Shift) {
            held.shift = event.Key.Down;
        } else if (key == ImGuiMod_Alt) {
            held.alt = event.Key.Down;
        } else if (event.Key.Down) {
            held.key = key;
            collect(held, &shortcuts::worksEverywhere);
        }
    }
    if (outputPressFrame == ImGui::GetFrameCount()) {
        for (const OutputPress& press : outputPresses) {
            collect(press, &worksWithoutInterface);
        }
    }
    outputPresses.clear();
    io.ClearEventsQueue();
    io.ClearInputKeys();
    io.ClearInputMouse();
    return pressed;
}

int shortcutOnKey(const shortcuts::Table& table, const KeyBinding& key) {
    for (int i = 0; i < shortcuts::kActionCount; ++i) {
        const shortcuts::Action action = static_cast<shortcuts::Action>(i);
        const shortcuts::Binding& binding = table.get(action);
        if (shortcuts::scopeOf(action) != shortcuts::Scope::Global || binding.empty() || binding.ctrl != key.ctrl || binding.shift != key.shift || binding.alt != key.alt) {
            continue;
        }
        if (key.key == ImGui::GetKeyName(imguiKeyFor(binding.key))) {
            return i;
        }
    }
    return -1;
}

std::vector<shortcuts::Action> leaveKeysToControls(shortcuts::Table& table, const std::vector<KeyBinding>& keys) {
    using shortcuts::Action;
    std::vector<Action> left;
    for (const KeyBinding& key : keys) {
        const int index = shortcutOnKey(table, key);
        if (index < 0) {
            continue;
        }
        const Action action = static_cast<Action>(index);
        const bool newer = action == Action::Cut || action == Action::ClearCells || action == Action::SaveShow || (action >= Action::BlackoutAnywhere && action <= Action::TakeDeck);
        if (newer && table.isDefault(action)) {
            table.set(action, shortcuts::Binding{});
            left.push_back(action);
        }
    }
    return left;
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
