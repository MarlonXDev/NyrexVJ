#pragma once

#include "core/key_binding.hpp"
#include "core/shortcuts.hpp"

#include <imgui.h>

#include <string>
#include <vector>

namespace nvj {

ImGuiKey imguiKeyFor(const std::string& name);
std::string capturedKeyName(bool* escape);
bool bindingPressed(const shortcuts::Binding& binding, bool repeat);
bool fixedRedoPressed();
void bindShortcutTable(const shortcuts::Table* table, const int* capturing);
bool editorShortcutPressed(shortcuts::Action action, bool repeat = false);
std::string editorShortcutText(shortcuts::Action action);
std::string editorShortcutHint(shortcuts::Action action);
void drawChangedKeysNote(shortcuts::Scope scope);
void connectOutputKeys(bool on);
void noteOutputPress(ImGuiKey key, bool ctrl, bool shift, bool alt);
std::vector<shortcuts::Action> takeKeysWhileMinimised(const shortcuts::Table& table);
int shortcutOnKey(const shortcuts::Table& table, const KeyBinding& key);
std::vector<shortcuts::Action> leaveKeysToControls(shortcuts::Table& table, const std::vector<KeyBinding>& keys);

}
