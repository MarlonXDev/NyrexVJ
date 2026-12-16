#pragma once

#include "core/composition.hpp"
#include "core/i18n.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>

namespace nvj::ui {

inline constexpr std::array<int, 8> kCommonBlends = {0, 1, 2, 3, 7, 5, 10, 17};

inline bool isCommonBlend(int blend) {
    return std::find(kCommonBlends.begin(), kCommonBlends.end(), blend) != kCommonBlends.end();
}

inline bool blendSelectables(int& blend, bool currentShown = true) {
    bool changed = false;
    for (const int b : kCommonBlends) {
        if (ImGui::Selectable(tr(blendName(b)), currentShown && blend == b)) {
            blend = b;
            changed = true;
        }
    }
    ImGui::SetNextItemOpen(currentShown && !isCommonBlend(blend), ImGuiCond_Appearing);
    if (ImGui::TreeNodeEx(tr("More blend modes"), ImGuiTreeNodeFlags_SpanAvailWidth)) {
        for (int b = 0; b < BlendModeCount; ++b) {
            if (isCommonBlend(b)) {
                continue;
            }
            if (ImGui::Selectable(tr(blendName(b)), currentShown && blend == b)) {
                blend = b;
                changed = true;
            }
        }
        ImGui::TreePop();
    }
    return changed;
}

}
