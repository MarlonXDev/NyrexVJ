#include "app/ui_icons.hpp"

#include <algorithm>
#include <cmath>

namespace nvj::ui {

namespace {

ImVec2 at(ImVec2 c, float s, float x, float y) {
    return ImVec2(c.x + x * s, c.y + y * s);
}

void arrowHead(ImDrawList* list, ImVec2 tip, ImVec2 dir, float s, ImU32 col) {
    const ImVec2 side(-dir.y, dir.x);
    list->AddTriangleFilled(tip, ImVec2(tip.x - dir.x * s + side.x * s * 0.6f, tip.y - dir.y * s + side.y * s * 0.6f), ImVec2(tip.x - dir.x * s - side.x * s * 0.6f, tip.y - dir.y * s - side.y * s * 0.6f), col);
}

}

void drawIcon(ImDrawList* list, Icon icon, ImVec2 c, float size, ImU32 col) {
    const float s = size * 0.5f;
    const float w = std::max(1.0f, size * 0.09f);
    switch (icon) {
    case Icon::Select:
        list->AddTriangleFilled(at(c, s, -0.45f, -0.75f), at(c, s, -0.45f, 0.45f), at(c, s, 0.45f, 0.05f), col);
        list->AddLine(at(c, s, -0.05f, 0.2f), at(c, s, 0.3f, 0.8f), col, w * 1.4f);
        break;
    case Icon::Move:
        list->AddLine(at(c, s, -0.8f, 0.0f), at(c, s, 0.8f, 0.0f), col, w);
        list->AddLine(at(c, s, 0.0f, -0.8f), at(c, s, 0.0f, 0.8f), col, w);
        arrowHead(list, at(c, s, 0.95f, 0.0f), ImVec2(1.0f, 0.0f), s * 0.35f, col);
        arrowHead(list, at(c, s, -0.95f, 0.0f), ImVec2(-1.0f, 0.0f), s * 0.35f, col);
        arrowHead(list, at(c, s, 0.0f, 0.95f), ImVec2(0.0f, 1.0f), s * 0.35f, col);
        arrowHead(list, at(c, s, 0.0f, -0.95f), ImVec2(0.0f, -1.0f), s * 0.35f, col);
        break;
    case Icon::Rotate:
        list->PathArcTo(c, s * 0.62f, 0.5f, 5.4f, 20);
        list->PathStroke(col, 0, w);
        arrowHead(list, ImVec2(c.x + std::cos(5.6f) * s * 0.62f, c.y + std::sin(5.6f) * s * 0.62f), ImVec2(0.55f, 0.83f), s * 0.35f, col);
        break;
    case Icon::Scale:
        list->AddRect(at(c, s, -0.75f, -0.2f), at(c, s, 0.2f, 0.75f), col, 0.0f, 0, w);
        list->AddLine(at(c, s, -0.1f, 0.1f), at(c, s, 0.7f, -0.7f), col, w);
        arrowHead(list, at(c, s, 0.8f, -0.8f), ImVec2(0.707f, -0.707f), s * 0.35f, col);
        break;
    case Icon::Grid:
        for (int i = -1; i <= 1; ++i) {
            const float f = static_cast<float>(i) * 0.5f;
            list->AddLine(at(c, s, f, -0.75f), at(c, s, f, 0.75f), col, w);
            list->AddLine(at(c, s, -0.75f, f), at(c, s, 0.75f, f), col, w);
        }
        break;
    case Icon::Snap:
        list->PathArcTo(at(c, s, 0.0f, 0.0f), s * 0.5f, 0.0f, 3.14159f, 14);
        list->PathStroke(col, 0, w * 2.0f);
        list->AddLine(at(c, s, -0.5f, 0.0f), at(c, s, -0.5f, -0.7f), col, w * 2.0f);
        list->AddLine(at(c, s, 0.5f, 0.0f), at(c, s, 0.5f, -0.7f), col, w * 2.0f);
        break;
    case Icon::Play:
        list->AddTriangleFilled(at(c, s, -0.45f, -0.65f), at(c, s, -0.45f, 0.65f), at(c, s, 0.65f, 0.0f), col);
        break;
    case Icon::Pause:
        list->AddRectFilled(at(c, s, -0.55f, -0.6f), at(c, s, -0.15f, 0.6f), col);
        list->AddRectFilled(at(c, s, 0.15f, -0.6f), at(c, s, 0.55f, 0.6f), col);
        break;
    case Icon::Restart:
        list->AddRectFilled(at(c, s, -0.65f, -0.6f), at(c, s, -0.45f, 0.6f), col);
        list->AddTriangleFilled(at(c, s, 0.6f, -0.6f), at(c, s, 0.6f, 0.6f), at(c, s, -0.35f, 0.0f), col);
        break;
    case Icon::Add:
        list->AddLine(at(c, s, -0.65f, 0.0f), at(c, s, 0.65f, 0.0f), col, w * 1.5f);
        list->AddLine(at(c, s, 0.0f, -0.65f), at(c, s, 0.0f, 0.65f), col, w * 1.5f);
        break;
    case Icon::Duplicate:
        list->AddRect(at(c, s, -0.7f, -0.7f), at(c, s, 0.25f, 0.25f), col, 1.0f, 0, w);
        list->AddRectFilled(at(c, s, -0.2f, -0.2f), at(c, s, 0.7f, 0.7f), col, 1.0f);
        break;
    case Icon::Delete:
        list->AddLine(at(c, s, -0.55f, -0.55f), at(c, s, 0.55f, 0.55f), col, w * 1.5f);
        list->AddLine(at(c, s, -0.55f, 0.55f), at(c, s, 0.55f, -0.55f), col, w * 1.5f);
        break;
    case Icon::Up:
        list->AddTriangleFilled(at(c, s, 0.0f, -0.5f), at(c, s, -0.6f, 0.35f), at(c, s, 0.6f, 0.35f), col);
        break;
    case Icon::Down:
        list->AddTriangleFilled(at(c, s, 0.0f, 0.5f), at(c, s, -0.6f, -0.35f), at(c, s, 0.6f, -0.35f), col);
        break;
    case Icon::Eye:
        list->PathArcTo(at(c, s, 0.0f, 0.55f), s * 0.95f, -2.3f, -0.84f, 14);
        list->PathArcTo(at(c, s, 0.0f, -0.55f), s * 0.95f, 0.84f, 2.3f, 14);
        list->PathStroke(col, ImDrawFlags_Closed, w);
        list->AddCircleFilled(c, s * 0.22f, col, 12);
        break;
    case Icon::EyeClosed:
        list->PathArcTo(at(c, s, 0.0f, -0.55f), s * 0.95f, 0.84f, 2.3f, 14);
        list->PathStroke(col, 0, w);
        for (int i = -1; i <= 1; ++i) {
            const float f = static_cast<float>(i) * 0.35f;
            list->AddLine(at(c, s, f, 0.3f), at(c, s, f * 1.3f, 0.6f), col, w);
        }
        break;
    case Icon::Mesh:
        list->AddTriangle(at(c, s, 0.0f, -0.7f), at(c, s, -0.7f, 0.55f), at(c, s, 0.7f, 0.55f), col, w);
        list->AddCircleFilled(at(c, s, 0.0f, -0.7f), w * 1.3f, col);
        list->AddCircleFilled(at(c, s, -0.7f, 0.55f), w * 1.3f, col);
        list->AddCircleFilled(at(c, s, 0.7f, 0.55f), w * 1.3f, col);
        break;
    case Icon::Light:
        list->AddCircleFilled(c, s * 0.32f, col, 12);
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) * 0.785398f;
            list->AddLine(ImVec2(c.x + std::cos(a) * s * 0.5f, c.y + std::sin(a) * s * 0.5f), ImVec2(c.x + std::cos(a) * s * 0.8f, c.y + std::sin(a) * s * 0.8f), col, w);
        }
        break;
    case Icon::Scene:
        list->AddCircle(c, s * 0.7f, col, 16, w);
        list->AddLine(at(c, s, -0.7f, 0.0f), at(c, s, 0.7f, 0.0f), col, w);
        list->AddEllipse(c, ImVec2(s * 0.3f, s * 0.7f), col, 0.0f, 14, w);
        break;
    case Icon::Camera:
        list->AddRect(at(c, s, -0.75f, -0.4f), at(c, s, 0.3f, 0.45f), col, 1.0f, 0, w);
        list->AddTriangleFilled(at(c, s, 0.3f, 0.0f), at(c, s, 0.8f, -0.4f), at(c, s, 0.8f, 0.4f), col);
        break;
    case Icon::Graph:
        list->AddRectFilled(at(c, s, -0.8f, -0.6f), at(c, s, -0.25f, -0.15f), col, 1.0f);
        list->AddRectFilled(at(c, s, 0.25f, 0.15f), at(c, s, 0.8f, 0.6f), col, 1.0f);
        list->AddBezierCubic(at(c, s, -0.25f, -0.38f), at(c, s, 0.15f, -0.38f), at(c, s, -0.15f, 0.38f), at(c, s, 0.25f, 0.38f), col, w);
        break;
    case Icon::Model:
        list->AddQuad(at(c, s, 0.0f, -0.75f), at(c, s, 0.7f, -0.35f), at(c, s, 0.0f, 0.05f), at(c, s, -0.7f, -0.35f), col, w);
        list->AddLine(at(c, s, -0.7f, -0.35f), at(c, s, -0.7f, 0.4f), col, w);
        list->AddLine(at(c, s, 0.7f, -0.35f), at(c, s, 0.7f, 0.4f), col, w);
        list->AddLine(at(c, s, 0.0f, 0.05f), at(c, s, 0.0f, 0.8f), col, w);
        list->AddLine(at(c, s, -0.7f, 0.4f), at(c, s, 0.0f, 0.8f), col, w);
        list->AddLine(at(c, s, 0.7f, 0.4f), at(c, s, 0.0f, 0.8f), col, w);
        break;
    case Icon::Scissors:
        list->AddCircle(at(c, s, -0.45f, 0.45f), s * 0.25f, col, 10, w);
        list->AddCircle(at(c, s, 0.45f, 0.45f), s * 0.25f, col, 10, w);
        list->AddLine(at(c, s, -0.3f, 0.25f), at(c, s, 0.45f, -0.75f), col, w);
        list->AddLine(at(c, s, 0.3f, 0.25f), at(c, s, -0.45f, -0.75f), col, w);
        break;
    case Icon::Marker:
        list->AddTriangleFilled(at(c, s, -0.5f, -0.6f), at(c, s, 0.5f, -0.6f), at(c, s, 0.0f, 0.1f), col);
        list->AddLine(at(c, s, 0.0f, 0.0f), at(c, s, 0.0f, 0.8f), col, w);
        break;
    case Icon::Lock:
    case Icon::Unlock:
        list->AddRectFilled(at(c, s, -0.55f, -0.05f), at(c, s, 0.55f, 0.75f), col, 1.5f);
        list->PathArcTo(at(c, s, icon == Icon::Lock ? 0.0f : 0.45f, -0.1f), s * 0.38f, 3.14159f, 6.28318f, 12);
        list->PathStroke(col, 0, w * 1.3f);
        break;
    case Icon::Mute:
        list->AddQuadFilled(at(c, s, -0.75f, -0.25f), at(c, s, -0.35f, -0.25f), at(c, s, -0.35f, 0.25f), at(c, s, -0.75f, 0.25f), col);
        list->AddTriangleFilled(at(c, s, -0.4f, -0.25f), at(c, s, 0.1f, -0.7f), at(c, s, 0.1f, 0.7f), col);
        list->AddTriangleFilled(at(c, s, -0.4f, -0.25f), at(c, s, 0.1f, 0.7f), at(c, s, -0.4f, 0.25f), col);
        list->AddLine(at(c, s, 0.3f, -0.35f), at(c, s, 0.8f, 0.35f), col, w);
        list->AddLine(at(c, s, 0.3f, 0.35f), at(c, s, 0.8f, -0.35f), col, w);
        break;
    case Icon::Track:
        list->AddRectFilled(at(c, s, -0.8f, -0.55f), at(c, s, 0.3f, -0.15f), col, 1.0f);
        list->AddRectFilled(at(c, s, -0.3f, 0.15f), at(c, s, 0.8f, 0.55f), col, 1.0f);
        break;
    }
}

bool iconButton(const char* id, Icon icon, bool active, float size, const char* tip) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(size, size));
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    ImDrawList* list = ImGui::GetWindowDrawList();
    const ImVec2 end(pos.x + size, pos.y + size);
    ImU32 back = IM_COL32(48, 48, 52, 235);
    if (active) {
        back = IM_COL32(71, 114, 179, 255);
    } else if (held) {
        back = IM_COL32(36, 36, 40, 255);
    } else if (hovered) {
        back = IM_COL32(70, 70, 76, 255);
    }
    list->AddRectFilled(pos, end, back, size * 0.18f);
    list->AddRect(pos, end, IM_COL32(0, 0, 0, 110), size * 0.18f);
    const bool enabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) == 0;
    const ImU32 ink = enabled ? IM_COL32(228, 228, 232, 255) : IM_COL32(120, 120, 126, 255);
    drawIcon(list, icon, ImVec2(pos.x + size * 0.5f, pos.y + size * 0.5f), size * 0.62f, ink);
    if (tip != nullptr && tip[0] != '\0') {
        ImGui::SetItemTooltip("%s", tip);
    }
    return pressed;
}

bool iconToggle(const char* id, Icon on, Icon off, bool& value, float size, const char* tip) {
    if (iconButton(id, value ? on : off, false, size, tip)) {
        value = !value;
        return true;
    }
    return false;
}

}
