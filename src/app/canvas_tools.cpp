#include "app/canvas_tools.hpp"

#include "app/ui_common.hpp"
#include "core/graph_clipboard.hpp"
#include "core/i18n.hpp"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>

namespace nvj {

namespace {

constexpr float kOverviewWidth = 220.0f;
constexpr float kOverviewShape = 0.62f;
constexpr float kOverviewMargin = 10.0f;
constexpr float kOverviewSmallest = 60.0f;
constexpr int kFindShown = 30;

float overviewWidth(const ImVec2& cmin, const ImVec2& cmax, float k, float zoom) {
    return std::min(kOverviewWidth * k / std::max(zoom, 0.01f), (cmax.x - cmin.x) * 0.3f);
}

std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

}

float snapCanvas(float value) {
    return std::round(value / kCanvasSnap) * kCanvasSnap;
}

float wireDistance(const ImVec2& a, const ImVec2& d, float k, const ImVec2& point) {
    const float bend = std::max(40.0f * k, std::fabs(d.x - a.x) * 0.5f);
    const ImVec2 b(a.x + bend, a.y);
    const ImVec2 c(d.x - bend, d.y);
    float best = FLT_MAX;
    for (int step = 0; step <= 32; ++step) {
        const float t = static_cast<float>(step) / 32.0f;
        const float u = 1.0f - t;
        const float x = u * u * u * a.x + 3.0f * u * u * t * b.x + 3.0f * u * t * t * c.x + t * t * t * d.x;
        const float y = u * u * u * a.y + 3.0f * u * u * t * b.y + 3.0f * u * t * t * c.y + t * t * t * d.y;
        best = std::min(best, std::hypot(x - point.x, y - point.y));
    }
    return best;
}

bool overviewHovered(const ImVec2& cmin, const ImVec2& cmax, float k, float zoom) {
    const float width = overviewWidth(cmin, cmax, k, zoom);
    if (width < kOverviewSmallest) {
        return false;
    }
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const ImVec2 high(cmax.x - kOverviewMargin, cmax.y - kOverviewMargin);
    return mouse.x >= high.x - width && mouse.x <= high.x && mouse.y >= high.y - width * kOverviewShape && mouse.y <= high.y;
}

void drawOverview(ImDrawList* list, const std::vector<OverviewItem>& items, ImVec2& pan, float k, float zoom, const ImVec2& cmin, const ImVec2& cmax, bool& dragging) {
    const float width = overviewWidth(cmin, cmax, k, zoom);
    if (items.empty() || width < kOverviewSmallest) {
        dragging = false;
        return;
    }
    const float height = width * kOverviewShape;
    const ImVec2 viewLow(-pan.x / k, -pan.y / k);
    const ImVec2 viewHigh(viewLow.x + (cmax.x - cmin.x) / k, viewLow.y + (cmax.y - cmin.y) / k);
    ImVec2 low = viewLow;
    ImVec2 high = viewHigh;
    for (const OverviewItem& item : items) {
        low = ImVec2(std::min(low.x, item.low.x), std::min(low.y, item.low.y));
        high = ImVec2(std::max(high.x, item.high.x), std::max(high.y, item.high.y));
    }
    low = ImVec2(low.x - 40.0f, low.y - 40.0f);
    high = ImVec2(high.x + 40.0f, high.y + 40.0f);
    const ImVec2 boxHigh(cmax.x - kOverviewMargin, cmax.y - kOverviewMargin);
    const ImVec2 boxLow(boxHigh.x - width, boxHigh.y - height);
    const float scale = std::min(width / (high.x - low.x), height / (high.y - low.y));
    const ImVec2 base(boxLow.x + (width - (high.x - low.x) * scale) * 0.5f, boxLow.y + (height - (high.y - low.y) * scale) * 0.5f);
    const auto place = [&](const ImVec2& p) { return ImVec2(base.x + (p.x - low.x) * scale, base.y + (p.y - low.y) * scale); };
    list->AddRectFilled(boxLow, boxHigh, IM_COL32(10, 10, 12, 220), 4.0f);
    list->AddRect(boxLow, boxHigh, IM_COL32(255, 255, 255, 40), 4.0f);
    for (const OverviewItem& item : items) {
        ImVec4 colour = ImGui::ColorConvertU32ToFloat4(item.colour);
        colour.w *= item.picked ? 1.0f : 0.7f;
        list->AddRectFilled(place(item.low), place(item.high), ImGui::ColorConvertFloat4ToU32(colour), 1.5f);
    }
    list->AddRect(place(viewLow), place(viewHigh), IM_COL32(255, 200, 80, 220), 2.0f, 0, 1.5f);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && mouse.x >= boxLow.x && mouse.x <= boxHigh.x && mouse.y >= boxLow.y && mouse.y <= boxHigh.y) {
        dragging = true;
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        dragging = false;
    }
    if (dragging) {
        const ImVec2 at(low.x + (mouse.x - base.x) / scale, low.y + (mouse.y - base.y) / scale);
        pan.x = -(at.x - (viewHigh.x - viewLow.x) * 0.5f) * k;
        pan.y = -(at.y - (viewHigh.y - viewLow.y) * 0.5f) * k;
    }
}

int drawFindList(const char* hint, char* text, size_t size, const std::vector<std::string>& names) {
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(ui::px(260.0f));
    const bool entered = ImGui::InputTextWithHint("##findtext", hint, text, size, ImGuiInputTextFlags_EnterReturnsTrue);
    const std::string needle = lowered(text);
    int chosen = -1;
    int shown = 0;
    for (size_t i = 0; i < names.size() && shown < kFindShown; ++i) {
        if (!needle.empty() && lowered(names[i]).find(needle) == std::string::npos) {
            continue;
        }
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Selectable(names[i].c_str()) || (entered && shown == 0)) {
            chosen = static_cast<int>(i);
        }
        ImGui::PopID();
        ++shown;
    }
    if (shown == 0) {
        ImGui::TextDisabled("%s", tr("Nothing found"));
    }
    return chosen;
}

void drawBypassMark(ImDrawList* list, const ImVec2& a, const ImVec2& b, float k, float titleHeight, float fontSize, float right) {
    list->PushClipRect(a, b, true);
    for (float x = a.x - (b.y - a.y); x < b.x; x += 12.0f * k) {
        list->AddLine(ImVec2(x, b.y), ImVec2(x + (b.y - a.y), a.y), IM_COL32(255, 200, 60, 40), 2.0f * k);
    }
    list->PopClipRect();
    ImFont* font = ImGui::GetFont();
    const char* tag = tr("bypass");
    const ImVec2 size = font->CalcTextSizeA(fontSize * 0.85f, FLT_MAX, 0.0f, tag);
    list->AddText(font, fontSize * 0.85f, ImVec2(b.x - size.x - right * k, a.y + (titleHeight * k - fontSize * 0.85f) * 0.5f), IM_COL32(255, 210, 90, 255), tag);
}

float buttonWidth(const char* label) {
    return ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f;
}

float checkWidth(const char* label) {
    return ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
}

void nextTool(float width) {
    ImGui::SameLine();
    if (ImGui::GetContentRegionAvail().x < width) {
        ImGui::NewLine();
    }
}

void drawCanvasToggles(bool& snap, bool& overview, bool& find) {
    nextTool(checkWidth(tr("Snap")));
    ImGui::Checkbox(trId("Snap", "canvasSnap"), &snap);
    ImGui::SetItemTooltip("%s", tr("Nodes snap to the grid while you move them. Hold Alt to move freely."));
    nextTool(checkWidth(tr("Overview")));
    ImGui::Checkbox(trId("Overview", "canvasOverview"), &overview);
    ImGui::SetItemTooltip("%s", tr("Shows a small map of the whole graph in the corner. Click or drag in it to move the view."));
    nextTool(buttonWidth(tr("Find")));
    if (ImGui::Button(trId("Find", "canvasFind"))) {
        find = true;
    }
    ImGui::SetItemTooltip("%s", tr("Finds a node by its name and shows it"));
}

void checkPaste(const char* kind, double& checked, bool& ready) {
    if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) {
        checked = -1.0e9;
        return;
    }
    if (checked >= 0.0) {
        return;
    }
    checked = ImGui::GetTime();
    const char* clip = ImGui::GetClipboardText();
    ready = clip && fragmentKind(clip) == kind;
}

}
