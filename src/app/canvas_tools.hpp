#pragma once

#include <imgui.h>

#include <cstddef>
#include <string>
#include <vector>

namespace nvj {

constexpr float kCanvasSnap = 16.0f;

struct OverviewItem {
    ImVec2 low{0.0f, 0.0f};
    ImVec2 high{0.0f, 0.0f};
    ImU32 colour = IM_COL32(120, 120, 120, 255);
    bool picked = false;
};

float snapCanvas(float value);
float wireDistance(const ImVec2& from, const ImVec2& to, float k, const ImVec2& point);
bool overviewHovered(const ImVec2& cmin, const ImVec2& cmax, float k, float zoom);
void drawOverview(ImDrawList* list, const std::vector<OverviewItem>& items, ImVec2& pan, float k, float zoom, const ImVec2& cmin, const ImVec2& cmax, bool& dragging);
int drawFindList(const char* hint, char* text, size_t size, const std::vector<std::string>& names);
void drawBypassMark(ImDrawList* list, const ImVec2& a, const ImVec2& b, float k, float titleHeight, float fontSize, float right);
void drawCanvasToggles(bool& snap, bool& overview, bool& find);
void checkPaste(const char* kind, double& checked, bool& ready);
float buttonWidth(const char* label);
float checkWidth(const char* label);
void nextTool(float width);

}
