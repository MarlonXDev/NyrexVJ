#pragma once

#include <imgui.h>

namespace nvj::ui {

inline bool wrappedCheckbox(const char* text, const char* id, bool* value) {
    ImGui::PushID(id);
    bool changed = ImGui::Checkbox("##box", value);
    ImGui::SameLine();
    ImGui::TextWrapped("%s", text);
    if (ImGui::IsItemClicked()) {
        *value = !*value;
        changed = true;
    }
    ImGui::PopID();
    return changed;
}

}
