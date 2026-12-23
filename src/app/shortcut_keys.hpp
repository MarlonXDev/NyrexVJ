#pragma once

#include "core/shortcuts.hpp"

#include <imgui.h>

#include <string>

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

}
