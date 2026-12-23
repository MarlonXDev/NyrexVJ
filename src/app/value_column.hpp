#pragma once

#include "app/ui_common.hpp"

namespace nvj::ui {

inline void toValueColumn(float column) {
    const ImGuiWindow* window = ImGui::GetCurrentWindow();
    const float start = window->Pos.x - window->Scroll.x + window->DC.GroupOffset.x + window->DC.ColumnsOffset.x;
    ImGui::SameLine(std::max(px(column), ImGui::GetItemRectMax().x - start + px(10.0f)));
}

}
