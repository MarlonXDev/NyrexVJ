#pragma once

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace nvj::ui {

inline ImVec2 bezierPoint(const ImVec2& a, const ImVec2& b, const ImVec2& c, const ImVec2& d, float t) {
    const float u = 1.0f - t;
    return ImVec2(u * u * u * a.x + 3.0f * u * u * t * b.x + 3.0f * u * t * t * c.x + t * t * t * d.x, u * u * u * a.y + 3.0f * u * u * t * b.y + 3.0f * u * t * t * c.y + t * t * t * d.y);
}

inline void drawFlowLink(ImDrawList* list, const ImVec2& from, const ImVec2& to, ImU32 colour, float thickness, float k, bool flow) {
    const float reach = std::max(40.0f * k, std::fabs(to.x - from.x) * 0.5f);
    const ImVec2 b(from.x + reach, from.y);
    const ImVec2 c(to.x - reach, to.y);
    list->AddBezierCubic(from, b, c, to, colour, thickness);
    const float arrow = std::max(4.0f, 5.5f * k);
    const ImVec2 tip(to.x - 6.0f * k, to.y);
    list->AddTriangleFilled(tip, ImVec2(tip.x - arrow * 1.5f, tip.y - arrow), ImVec2(tip.x - arrow * 1.5f, tip.y + arrow), colour);
    list->AddCircleFilled(from, std::max(2.0f, 2.5f * k), colour);
    const float length = std::hypot(to.x - from.x, to.y - from.y) + reach;
    if (length > 120.0f * k) {
        const ImVec2 m = bezierPoint(from, b, c, to, 0.5f);
        const ImVec2 n = bezierPoint(from, b, c, to, 0.52f);
        float dx = n.x - m.x;
        float dy = n.y - m.y;
        const float len = std::max(0.0001f, std::hypot(dx, dy));
        dx /= len;
        dy /= len;
        const float s = std::max(3.0f, 4.5f * k);
        list->AddTriangleFilled(ImVec2(m.x + dx * s, m.y + dy * s), ImVec2(m.x - dx * s - dy * s * 0.8f, m.y - dy * s + dx * s * 0.8f), ImVec2(m.x - dx * s + dy * s * 0.8f, m.y - dy * s - dx * s * 0.8f), colour);
    }
    if (flow) {
        const int dots = std::clamp(static_cast<int>(length / (70.0f * std::max(k, 0.3f))), 1, 12);
        const float phase = static_cast<float>(std::fmod(ImGui::GetTime() * 0.45, 1.0));
        const ImU32 bright = (colour & 0x00FFFFFFu) | (std::min<ImU32>(255u, ((colour >> 24) & 0xFFu) + 40u) << 24);
        for (int i = 0; i < dots; ++i) {
            float t = phase + static_cast<float>(i) / static_cast<float>(dots);
            t -= std::floor(t);
            const ImVec2 p = bezierPoint(from, b, c, to, t);
            list->AddCircleFilled(p, std::max(1.5f, 2.2f * k), IM_COL32(255, 255, 255, 150));
            list->AddCircleFilled(p, std::max(1.0f, 1.4f * k), bright);
        }
    }
}

}
