#pragma once

#include "core/expression.hpp"

#include "core/composition.hpp"
#include "core/i18n.hpp"
#include "render/shader_source.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#ifdef NYREXVJ_ID_AUDIT_LABELS
void ImGuiTestEngineHook_ItemInfo(ImGuiContext* context, ImGuiID id, const char* label, ImGuiItemStatusFlags flags);
#endif

namespace nvj::ui {

inline bool kHighContrast = false;
inline bool kFlatLook = false;
inline bool kSliderSteppers = true;
inline ImVec4 kAccent(1.00f, 0.55f, 0.12f, 1.00f);
inline ImVec4 kAccentHover(1.00f, 0.68f, 0.32f, 1.00f);
inline ImVec4 kAccentDim(0.50f, 0.28f, 0.06f, 1.00f);
inline ImVec4 kSelectionBg(0.20f, 0.12f, 0.06f, 1.00f);
inline const ImVec4 kBlack(0.04f, 0.04f, 0.04f, 1.00f);
inline const ImVec4 kWarn(1.00f, 0.65f, 0.20f, 1.00f);
inline const ImVec4 kOnAir(1.00f, 0.33f, 0.30f, 1.00f);
inline const ImVec4 kPrepare(0.25f, 0.56f, 1.00f, 1.00f);
inline const ImVec4 kPrepareText(0.55f, 0.76f, 1.00f, 1.00f);
inline const ImVec4 kPrepareDim(0.08f, 0.17f, 0.32f, 1.00f);
inline const char* const kReleasesUrl = "https://github.com/MarlonXDev/NyrexVJ/releases";
inline const char* const kRepoUrl = "https://github.com/MarlonXDev/NyrexVJ";
inline const char* const kObsPluginUrl = "https://github.com/Off-World-Live/obs-spout2-plugin/releases";

struct Palette {
    const char* name;
    std::array<float, 3> a;
    std::array<float, 3> b;
};

inline const Palette kPalettes[] = {
    {"Orange / Cyan", {1.00f, 0.45f, 0.00f}, {0.00f, 0.80f, 1.00f}},
    {"Neon Pink / Blue", {1.00f, 0.10f, 0.60f}, {0.20f, 0.50f, 1.00f}},
    {"Synthwave", {1.00f, 0.20f, 0.55f}, {0.20f, 0.85f, 1.00f}},
    {"Toxic", {0.45f, 1.00f, 0.10f}, {0.00f, 0.60f, 0.35f}},
    {"Ice", {0.55f, 0.85f, 1.00f}, {0.15f, 0.30f, 1.00f}},
    {"Sunset", {1.00f, 0.35f, 0.10f}, {0.70f, 0.10f, 0.60f}},
    {"Acid", {0.80f, 1.00f, 0.00f}, {1.00f, 0.00f, 0.80f}},
    {"Gold", {1.00f, 0.80f, 0.20f}, {0.70f, 0.30f, 0.00f}},
    {"Violet", {0.55f, 0.25f, 1.00f}, {0.00f, 0.85f, 0.90f}},
    {"Mono", {1.00f, 1.00f, 1.00f}, {0.35f, 0.35f, 0.35f}},
};

inline float scale() {
    const ImGuiStyle& style = ImGui::GetStyle();
    return style.FontScaleMain * style.FontScaleDpi;
}

inline float px(float value) {
    return value * scale();
}

inline void setNextWindowSize(const ImVec2& size, ImGuiCond condition = 0) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float margin = 16.0f;
    const float factor = scale();
    ImGui::SetNextWindowSize(ImVec2(std::min(size.x * factor, std::max(160.0f, viewport->Size.x - margin * 2.0f)), std::min(size.y * factor, std::max(120.0f, viewport->Size.y - margin * 2.0f))), condition);
}

inline void setNextWindowSizeConstraints(const ImVec2& smallest, const ImVec2& largest) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float margin = 16.0f;
    const float factor = scale();
    const float maxWidth = std::max(160.0f, viewport->Size.x - margin * 2.0f);
    const float maxHeight = std::max(120.0f, viewport->Size.y - margin * 2.0f);
    ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(smallest.x * factor, maxWidth), std::min(smallest.y * factor, maxHeight)), largest);
}

inline float fitComboWidth(float minWidth, const char* text) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float needed = ImGui::CalcTextSize(text).x + style.FramePadding.x * 2.0f + ImGui::GetFrameHeight();
    return std::max(minWidth, needed);
}

inline float sliderRatio(double value, double low, double high, bool logarithmic) {
    if (high == low) {
        return 0.0f;
    }
    double ratio = (value - low) / (high - low);
    if (logarithmic && low > 0.0 && high > 0.0 && value > 0.0) {
        ratio = std::log(value / low) / std::log(high / low);
    }
    return static_cast<float>(std::clamp(ratio, 0.0, 1.0));
}

inline void sliderBackground(float ratio) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = ImGui::CalcItemWidth();
    const float height = ImGui::GetFrameHeight();
    const float rounding = ImGui::GetStyle().FrameRounding;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(ImGuiCol_FrameBg), rounding);
    const float grab = std::min(ImGui::GetStyle().GrabMinSize, width);
    const float fillEnd = pos.x + grab * 0.5f + ratio * (width - grab);
    if (fillEnd - pos.x > 2.0f) {
        const ImVec4 fill(kAccentDim.x, kAccentDim.y, kAccentDim.z, 0.85f);
        draw->AddRectFilled(pos, ImVec2(fillEnd, pos.y + height), ImGui::GetColorU32(fill), rounding, ratio >= 0.999f ? ImDrawFlags_RoundCornersAll : ImDrawFlags_RoundCornersLeft);
    }
    draw->AddRect(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(ImGuiCol_Border), rounding);
}

inline float labelColumn(const char* text, const char* end) {
    const float avail = ImGui::GetContentRegionAvail().x;
    const float column = std::clamp(avail * 0.36f, px(56.0f), px(150.0f));
    const float textWidth = ImGui::CalcTextSize(text, end).x;
    return std::max(column, std::min(textWidth + px(10.0f), avail * 0.5f));
}

inline bool speedSlider(const char* label, float* speed, float low, float high) {
    const auto toSlider = [](float v) {
        const float a = std::fabs(v);
        const float s = a <= 2.0f ? a / 2.0f * 0.6f : 0.6f + (a - 2.0f) / 8.0f * 0.4f;
        return v < 0.0f ? -s : s;
    };
    const auto fromSlider = [](float s) {
        const float a = std::fabs(s);
        const float v = a <= 0.6f ? a / 0.6f * 2.0f : 2.0f + (a - 0.6f) / 0.4f * 8.0f;
        return s < 0.0f ? -v : v;
    };
    float position = toSlider(*speed);
    char text[32];
    std::snprintf(text, sizeof(text), "%.2fx", *speed);
    const bool changed = ImGui::SliderFloat(label, &position, toSlider(low), toSlider(high), text, ImGuiSliderFlags_NoInput);
    if (changed) {
        const float value = fromSlider(position);
        *speed = std::clamp(std::fabs(value - 1.0f) < 0.03f ? 1.0f : value, low, high);
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        *speed = 1.0f;
        return true;
    }
    return changed;
}

inline bool beginTool(const char* title, bool* open, ImGuiWindowFlags flags = 0) {
    const bool shown = ImGui::Begin(title, open, flags);
    if (open != nullptr && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false) &&
        !ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) {
        *open = false;
    }
    return shown;
}

inline ImU32 flatLineColor() {
    return ImGui::GetColorU32(ImVec4(0.039f, 0.035f, 0.035f, 1.00f));
}

inline void drawFieldLabel(ImDrawList* draw, const ImVec2& origin, float column, float height, const char* text, const char* end) {
    const float textWidth = ImGui::CalcTextSize(text, end).x;
    const float inner = column - px(8.0f);
    const float offset = kFlatLook ? std::max(0.0f, inner - textWidth) : 0.0f;
    draw->PushClipRect(origin, ImVec2(origin.x + column - px(6.0f), origin.y + height), true);
    draw->AddText(ImVec2(origin.x + offset, origin.y + ImGui::GetStyle().FramePadding.y), ImGui::GetColorU32(ImGuiCol_Text), text, end);
    draw->PopClipRect();
    if (kFlatLook) {
        draw->AddRectFilled(ImVec2(origin.x + column - 1.0f, origin.y), ImVec2(origin.x + column, origin.y + height), flatLineColor());
    }
}

inline const char* visibleEnd(const char* label) {
    const char* hash = std::strstr(label, "##");
    return hash ? hash : label + std::strlen(label);
}

struct LabelFinder {
    bool here = false;
    bool active = false;
    bool openAll = false;
    std::string section;
    std::string label;
    bool inSection = false;
    bool inHeader = false;
    bool found = false;
    bool sectionFound = false;
    ImRect rect;
    ImRect sectionRect;
    std::vector<std::string>* seen = nullptr;
    std::vector<std::string>* seenSections = nullptr;
};

inline LabelFinder labelFinder;

inline bool sameVisibleText(const char* label, const std::string& text) {
    const size_t length = static_cast<size_t>(visibleEnd(label) - label);
    return length == text.size() && std::strncmp(label, text.c_str(), length) == 0;
}

inline void reportLabel(const char* label, const ImRect& rect) {
    LabelFinder& finder = labelFinder;
    if (!finder.here) {
        return;
    }
    if (finder.seen != nullptr && visibleEnd(label) != label) {
        finder.seen->push_back(std::string(label, visibleEnd(label)));
    }
    if (finder.active && !finder.found && finder.inSection && !finder.label.empty() && sameVisibleText(label, finder.label)) {
        finder.found = true;
        finder.rect = rect;
    }
}

inline void reportSection(const char* label) {
    LabelFinder& finder = labelFinder;
    if (!finder.here) {
        return;
    }
    if (finder.openAll) {
        ImGui::SetNextItemOpen(true, ImGuiCond_Always);
    }
    if (finder.seenSections != nullptr) {
        finder.seenSections->push_back(std::string(label, visibleEnd(label)));
    }
    if (!finder.active || finder.section.empty()) {
        return;
    }
    finder.inSection = sameVisibleText(label, finder.section);
    if (!finder.inSection) {
        return;
    }
    ImGui::SetNextItemOpen(true, ImGuiCond_Always);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    finder.sectionFound = true;
    finder.sectionRect = ImRect(pos, ImVec2(pos.x + ImGui::GetContentRegionAvail().x, pos.y + ImGui::GetFrameHeight()));
    if (finder.label.empty() && !finder.found) {
        finder.found = true;
        finder.rect = finder.sectionRect;
    }
}

inline bool button(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = ImGui::CalcTextSize(label, visibleEnd(label)).x + ImGui::GetStyle().FramePadding.x * 2.0f;
    reportLabel(label, ImRect(pos, ImVec2(pos.x + width, pos.y + ImGui::GetFrameHeight())));
    return ImGui::Button(label, size);
}

inline bool rowsActive = false;
inline bool rowPending = false;
inline float rowWideReserve = -1.0f;
inline ImRect rowLabelRect;

struct RowScope {
    bool before;
    explicit RowScope(bool on = true) : before(rowsActive) {
        rowsActive = on;
    }
    ~RowScope() {
        rowsActive = before;
    }
    RowScope(const RowScope&) = delete;
    RowScope& operator=(const RowScope&) = delete;
};

inline float rowWidth() {
    return std::max(1.0f, ImGui::GetCurrentWindowRead()->WorkRect.GetWidth());
}

inline bool rowStacked() {
    return rowWidth() < px(320.0f);
}

inline float rowColumn() {
    return std::clamp(rowWidth() * 0.36f, px(130.0f), px(270.0f));
}

inline void nextRowWide(float reserve = 0.0f) {
    rowWideReserve = std::max(0.0f, reserve);
}

inline float rowFieldWidth() {
    const float room = std::max(px(40.0f), ImGui::GetCurrentWindowRead()->WorkRect.Max.x - ImGui::GetCursorScreenPos().x);
    if (rowWideReserve >= 0.0f) {
        const float width = std::max(px(40.0f), room - rowWideReserve);
        rowWideReserve = -1.0f;
        return width;
    }
    return std::min(room, px(320.0f));
}

inline float buttonWidth(const char* label) {
    return ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f;
}

inline float checkboxWidth(const char* label) {
    return ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(label, nullptr, true).x;
}

inline float labelledWidth(float field, const char* label) {
    return field + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(label, nullptr, true).x;
}

inline void sameLineIfRoom(float width) {
    const ImGuiWindow* window = ImGui::GetCurrentWindowRead();
    const ImGuiTable* table = ImGui::GetCurrentTable();
    const ImGuiTableColumn* column = table != nullptr && table->CurrentColumn >= 0 ? &table->Columns[table->CurrentColumn] : nullptr;
    const bool grows = (window->Flags & ImGuiWindowFlags_AlwaysAutoResize) != 0 || (column != nullptr && (column->Flags & ImGuiTableColumnFlags_WidthFixed) != 0 && column->InitStretchWeightOrWidth <= 0.0f);
    if (grows || ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + width <= window->WorkRect.Max.x + 1.0f) {
        ImGui::SameLine();
    }
}

inline float rowFieldWidthBeside(float width) {
    const float room = std::max(px(40.0f), ImGui::GetCurrentWindowRead()->WorkRect.Max.x - ImGui::GetCursorScreenPos().x);
    const float rest = room - width - ImGui::GetStyle().ItemSpacing.x;
    return std::min(rest >= px(110.0f) ? rest : room, px(320.0f));
}

inline void besideField(float width) {
    const float left = ImGui::GetItemRectMin().x;
    if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + width <= ImGui::GetCurrentWindowRead()->WorkRect.Max.x + 1.0f) {
        ImGui::SameLine();
        return;
    }
    ImGui::SetCursorScreenPos(ImVec2(left, ImGui::GetCursorScreenPos().y));
}

inline bool startsRow(const char* label) {
    if (!rowsActive || visibleEnd(label) == label) {
        return false;
    }
    const ImGuiWindow* window = ImGui::GetCurrentWindowRead();
    return !window->DC.IsSameLine && (window->Flags & (ImGuiWindowFlags_Popup | ImGuiWindowFlags_Tooltip)) == 0;
}

inline void beginRow(const char* label) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const char* end = visibleEnd(label);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float height = ImGui::GetFrameHeight();
    const bool stacked = rowStacked();
    const float width = std::max(px(24.0f), stacked ? window->WorkRect.Max.x - origin.x : window->WorkRect.Min.x + rowColumn() - origin.x);
    const ImVec2 corner(origin.x + width - (stacked ? 0.0f : px(8.0f)), origin.y + height);
    ImGui::RenderTextEllipsis(window->DrawList, ImVec2(origin.x, origin.y + ImGui::GetStyle().FramePadding.y), corner, corner.x, label, end, nullptr);
    rowLabelRect = ImRect(origin, corner);
    rowPending = true;
    ImGui::Dummy(ImVec2(width, height));
    if (!stacked) {
        ImGui::SameLine(0.0f, 0.0f);
    }
    reportLabel(label, ImRect(origin, ImVec2(window->WorkRect.Max.x, corner.y)));
}

inline void endRow() {
    if (!rowPending) {
        return;
    }
    rowPending = false;
    if (ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(rowLabelRect.Min, rowLabelRect.Max)) {
        ImGui::GetCurrentContext()->LastItemData.StatusFlags |= ImGuiItemStatusFlags_HoveredRect;
    }
}

inline void rowLabel(const char* label) {
    if (startsRow(label)) {
        beginRow(label);
        rowPending = false;
        ImGui::AlignTextToFramePadding();
        return;
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label, visibleEnd(label));
    ImGui::SameLine();
}

template <typename Draw>
inline bool rowItem(const char* label, Draw draw) {
    if (!startsRow(label)) {
        return draw(label);
    }
    beginRow(label);
    ImGui::SetNextItemWidth(rowFieldWidth());
    const std::string id = std::string("##") + label;
    const bool changed = draw(id.c_str());
    endRow();
    return changed;
}

inline bool inputText(const char* label, char* buffer, size_t size, ImGuiInputTextFlags flags = 0) {
    return rowItem(label, [&](const char* id) { return ImGui::InputText(id, buffer, size, flags); });
}

inline bool inputTextWithHint(const char* label, const char* hint, char* buffer, size_t size, ImGuiInputTextFlags flags = 0) {
    return rowItem(label, [&](const char* id) { return ImGui::InputTextWithHint(id, hint, buffer, size, flags); });
}

inline bool inputInt(const char* label, int* value, int step = 1, int fastStep = 100, ImGuiInputTextFlags flags = 0) {
    return rowItem(label, [&](const char* id) { return ImGui::InputInt(id, value, step, fastStep, flags); });
}

inline bool dragInt(const char* label, int* value, float speed, int low, int high, const char* format = "%d", ImGuiSliderFlags flags = 0) {
    return rowItem(label, [&](const char* id) { return ImGui::DragInt(id, value, speed, low, high, format, flags); });
}

inline bool dragFloat(const char* label, float* value, float speed, float low, float high, const char* format = "%.3f", ImGuiSliderFlags flags = 0) {
    return rowItem(label, [&](const char* id) { return ImGui::DragFloat(id, value, speed, low, high, format, flags); });
}

inline void fieldLabel(const char* label) {
    if (startsRow(label)) {
        beginRow(label);
        rowPending = false;
        ImGui::AlignTextToFramePadding();
        return;
    }
    if (rowsActive && visibleEnd(label) == label) {
        if (!rowStacked()) {
            const ImGuiWindow* window = ImGui::GetCurrentWindowRead();
            ImGui::Dummy(ImVec2(std::max(1.0f, window->WorkRect.Min.x + rowColumn() - ImGui::GetCursorScreenPos().x), ImGui::GetFrameHeight()));
            ImGui::SameLine(0.0f, 0.0f);
        }
        return;
    }
    const char* end = visibleEnd(label);
    const float column = labelColumn(label, end);
    const float height = ImGui::GetFrameHeight();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    drawFieldLabel(ImGui::GetWindowDrawList(), origin, column, height, label, end);
    ImGui::Dummy(ImVec2(column, height));
    ImGui::SameLine(0.0f, 0.0f);
}

inline bool stepCell(const char* id, const char* glyph, float width, float height) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImRect bb(min, ImVec2(min.x + width, min.y + height));
    const ImGuiID widgetId = window->GetID(id);
    ImGui::ItemSize(bb);
    if (!ImGui::ItemAdd(bb, widgetId)) {
        return false;
    }
    bool hovered = false;
    bool held = false;
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    const bool pressed = ImGui::ButtonBehavior(bb, widgetId, &hovered, &held, ImGuiButtonFlags_PressedOnClick);
    ImGui::PopItemFlag();
    const ImVec2 size = ImGui::CalcTextSize(glyph);
    ImVec4 colour = ImGui::GetStyleColorVec4(ImGuiCol_Text);
    colour.w = held ? 1.0f : (hovered ? 0.95f : 0.55f);
    ImGui::GetWindowDrawList()->AddText(ImVec2(min.x + (width - size.x) * 0.5f, min.y + (height - size.y) * 0.5f), ImGui::GetColorU32(colour), glyph);
    return pressed;
}

inline bool lastSliderStepped = false;

inline bool editCommitted() {
    return ImGui::IsItemDeactivatedAfterEdit() || lastSliderStepped;
}

inline const char* testValueCellLabel = nullptr;
inline ImRect testValueCellRect;
inline ImRect testStepUpRect;
inline bool testScrollToCell = false;
inline ImGuiID testValueCellId = 0;

namespace detail {

template <typename Run, typename Legacy, typename Step>
inline bool styledSlider(const char* label, const std::string& valueText, float ratio, Run run, Legacy legacy, Step step) {
    lastSliderStepped = false;
    ImGuiContext& g = *ImGui::GetCurrentContext();
    const ImGuiStyle& style = ImGui::GetStyle();
    const char* end = visibleEnd(label);
    const bool hasLabel = end != label;
    const bool inRow = startsRow(label);
    const float requested = ImGui::CalcItemWidth();
    const bool explicitWidth = (g.NextItemData.HasFlags & ImGuiNextItemDataFlags_HasWidth) != 0 || ImGui::GetCurrentWindowRead()->DC.ItemWidth != ImGui::GetCurrentWindowRead()->DC.ItemWidthDefault;
    const float avail = ImGui::GetContentRegionAvail().x;
    const float frameHeight = ImGui::GetFrameHeight();
    float labelWidth = 0.0f;
    float area = requested;
    if (hasLabel) {
        labelWidth = ui::labelColumn(label, end);
        if (!explicitWidth) {
            area = std::max(0.0f, avail - labelWidth);
        }
    }
    if (inRow) {
        beginRow(label);
        area = rowFieldWidth();
    }
    const bool flat = kFlatLook;
    const float valueWidth = flat ? std::max(px(52.0f), ImGui::CalcTextSize(valueText.c_str()).x + px(14.0f)) : std::max(px(46.0f), ImGui::CalcTextSize(valueText.c_str()).x + px(4.0f));
    const float gap = flat ? 0.0f : px(8.0f);
    const float stepWidth = px(44.0f);
    const bool steppers = flat && kSliderSteppers && area - valueWidth - gap - stepWidth >= px(72.0f);
    const float trackWidth = area - valueWidth - gap - (steppers ? stepWidth : 0.0f);
    if (trackWidth < px(56.0f)) {
        if (inRow) {
            ImGui::SetNextItemWidth(area);
            return legacy((std::string("##") + label).c_str());
        }
        return legacy(label);
    }

    struct SpacingGuard {
        bool on;
        explicit SpacingGuard(bool enable, float x, float y) : on(enable) {
            if (on) {
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(x, y));
            }
        }
        ~SpacingGuard() {
            if (on) {
                ImGui::PopStyleVar();
            }
        }
    } spacingGuard(flat && !inRow, style.ItemSpacing.x, px(1.0f));

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 rowPos = ImGui::GetCursorScreenPos();
    if (hasLabel && !inRow) {
        drawFieldLabel(draw, rowPos, labelWidth, frameHeight, label, end);
        ImGui::Dummy(ImVec2(labelWidth, frameHeight));
        ImGui::SameLine(0.0f, 0.0f);
    }
    bool stepped = false;
    const ImGuiID typeKey = ImHashStr("nvjTypeNext", 0, ImGui::GetCurrentWindow()->GetID(hasLabel ? (std::string("##") + label).c_str() : label));
    if (flat) {
        ImGui::PushID(label);
        ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
        ImGui::InvisibleButton("value", ImVec2(valueWidth, frameHeight));
        ImGui::PopItemFlag();
        if (testValueCellLabel != nullptr && std::strcmp(label, testValueCellLabel) == 0) {
            testValueCellRect = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        }
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            ImGui::GetStateStorage()->SetBool(typeKey, true);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
            ImGui::SetTooltip("%s", tr("Double-click to type a number or a formula, for example 1920/4, sin(pi/4) or max(2, 3)."));
        }
        ImGui::PopID();
        ImGui::SameLine(0.0f, 0.0f);
        if (steppers) {
            ImGui::PushID(label);
            const float cell = stepWidth * 0.5f;
            const bool down = stepCell("dec", "-", cell, frameHeight);
            ImGui::SameLine(0.0f, 0.0f);
            const bool up = stepCell("inc", "+", cell, frameHeight);
            if (testValueCellLabel != nullptr && std::strcmp(label, testValueCellLabel) == 0) {
                testStepUpRect = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
                if (testScrollToCell) {
                    ImGui::SetScrollHereY(0.5f);
                    testScrollToCell = false;
                }
            }
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::PopID();
            if (down) {
                stepped = step(-1) || stepped;
            }
            if (up) {
                stepped = step(1) || stepped;
            }
            lastSliderStepped = stepped;
        }
    }

    const float radius = px(6.0f);
    const std::string id = hasLabel ? std::string("##") + label : std::string(label);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::SetNextItemWidth(trackWidth);
    const ImGuiID widgetId = ImGui::GetCurrentWindow()->GetID(id.c_str());
    const bool typingBefore = ImGui::TempInputIsActive(widgetId);
    bool changed = false;
    if (!typingBefore && ImGui::GetStateStorage()->GetBool(typeKey, false)) {
        ImGui::GetStateStorage()->SetBool(typeKey, false);
        g.NavActivateId = widgetId;
        g.NavActivateFlags = ImGuiActivateFlags_PreferInput;
    }
    if (testValueCellLabel != nullptr && std::strcmp(label, testValueCellLabel) == 0) {
        testValueCellId = widgetId;
    }
    if (typingBefore) {
        const bool confirming = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) || ImGui::IsKeyPressed(ImGuiKey_Tab, false) || ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        if (confirming) {
            if (ImGuiInputTextState* state = ImGui::GetInputTextState(widgetId)) {
                const std::string typed(state->GetText(), static_cast<size_t>(std::max(0, state->TextLen)));
                double evaluated = 0.0;
                if (!expr::isPlainNumber(typed) && expr::evaluate(typed, evaluated)) {
                    const std::string number = expr::formatNumber(evaluated);
                    if (state->TextA.Size < static_cast<int>(number.size()) + 1) {
                        state->TextA.resize(static_cast<int>(number.size()) + 1);
                    }
                    std::memcpy(state->TextA.Data, number.c_str(), number.size() + 1);
                    state->TextLen = static_cast<int>(number.size());
                    state->CursorClamp();
                }
            }
        }
        const bool ran = run(id.c_str(), trackWidth);
        changed = ran || stepped;
    } else {
        ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, radius * 2.0f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        const bool ran = run(id.c_str(), trackWidth);
        changed = ran || stepped;
        ImGui::PopStyleColor(7);
        ImGui::PopStyleVar();
    }
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    if (hovered && !typingBefore && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        ImGui::GetStateStorage()->SetBool(typeKey, true);
    }
    const bool typing = typingBefore || ImGui::TempInputIsActive(widgetId);
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (typing) {
        if (!flat) {
            window->DC.CursorPosPrevLine.x += gap + valueWidth;
            window->DC.CursorMaxPos.x = std::max(window->DC.CursorMaxPos.x, window->DC.CursorPosPrevLine.x);
        }
        return changed;
    }

    if (flat) {
        const float inset = std::max(1.0f, px(2.0f));
        const ImVec2 barMin(pos.x, pos.y + inset);
        const ImVec2 barMax(pos.x + trackWidth, pos.y + frameHeight - inset);
        const float markerWidth = std::max(2.0f, px(3.0f));
        const float markerX = barMin.x + std::clamp(ratio, 0.0f, 1.0f) * (trackWidth - markerWidth);
        const float level = hovered || active ? 0.188f : 0.145f;
        const float valueStart = pos.x - valueWidth - (steppers ? stepWidth : 0.0f);
        draw->AddRectFilled(barMin, barMax, ImGui::GetColorU32(ImVec4(0.031f, 0.031f, 0.031f, 1.00f)));
        draw->AddRectFilled(barMin, ImVec2(markerX + markerWidth, barMax.y), ImGui::GetColorU32(ImVec4(level, level, level, 1.00f)));
        draw->AddRectFilled(ImVec2(markerX, barMin.y), ImVec2(markerX + markerWidth, barMax.y), ImGui::GetColorU32(active ? kAccentHover : kAccent));
        draw->AddRectFilled(ImVec2(rowPos.x, pos.y + frameHeight), ImVec2(barMax.x + inset, pos.y + frameHeight + 1.0f), flatLineColor());
        draw->PushClipRect(ImVec2(valueStart, pos.y), ImVec2(valueStart + valueWidth - 2.0f, pos.y + frameHeight), true);
        draw->AddText(ImVec2(valueStart + px(7.0f), pos.y + style.FramePadding.y), ImGui::GetColorU32(ImGuiCol_Text), valueText.c_str());
        draw->PopClipRect();
        return changed;
    }

    const float centerY = pos.y + frameHeight * 0.5f;
    const float trackHeight = std::max(3.0f, px(4.0f));
    const float usableMin = pos.x + 2.0f + radius;
    const float usableMax = pos.x + trackWidth - 2.0f - radius;
    const float handleX = usableMin + std::clamp(ratio, 0.0f, 1.0f) * std::max(0.0f, usableMax - usableMin);
    const ImVec2 trackMin(pos.x, centerY - trackHeight * 0.5f);
    const ImVec2 trackMax(pos.x + trackWidth, centerY + trackHeight * 0.5f);
    const ImVec4 trackColor = ImGui::GetStyleColorVec4(hovered || active ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg);
    draw->AddRectFilled(trackMin, trackMax, ImGui::GetColorU32(trackColor), trackHeight * 0.5f);
    if (kHighContrast) {
        draw->AddRect(trackMin, trackMax, ImGui::GetColorU32(ImGuiCol_Border), trackHeight * 0.5f);
    }
    if (handleX - trackMin.x > 1.0f) {
        draw->AddRectFilled(trackMin, ImVec2(handleX, trackMax.y), ImGui::GetColorU32(kAccent), trackHeight * 0.5f);
    }
    const float handleRadius = active ? radius : (hovered ? radius * 0.95f : radius * 0.85f);
    draw->AddCircleFilled(ImVec2(handleX, centerY), handleRadius, ImGui::GetColorU32(active ? ImVec4(1.0f, 1.0f, 1.0f, 1.0f) : ImVec4(0.90f, 0.90f, 0.92f, 1.0f)));
    if (active || hovered || kHighContrast) {
        draw->AddCircle(ImVec2(handleX, centerY), handleRadius, ImGui::GetColorU32(kAccent), 0, std::max(1.5f, px(1.5f)));
    }

    const float textWidth = ImGui::CalcTextSize(valueText.c_str()).x;
    draw->AddText(ImVec2(pos.x + trackWidth + gap + std::max(0.0f, valueWidth - textWidth), pos.y + style.FramePadding.y), ImGui::GetColorU32(ImGuiCol_Text), valueText.c_str());

    window->DC.CursorPosPrevLine.x += gap + valueWidth;
    window->DC.CursorMaxPos.x = std::max(window->DC.CursorMaxPos.x, window->DC.CursorPosPrevLine.x);
    return changed;
}

}

inline bool sliderFloat(const char* label, float* value, float low, float high, const char* format = "%.3f", ImGuiSliderFlags flags = 0) {
    const bool logarithmic = (flags & ImGuiSliderFlags_Logarithmic) != 0;
    char text[64];
    std::snprintf(text, sizeof(text), format, static_cast<double>(*value));
    const bool edited = detail::styledSlider(
        label,
        text,
        sliderRatio(*value, low, high, logarithmic),
        [&](const char* id, float) { return ImGui::SliderFloat(id, value, low, high, format, flags); },
        [&](const char* original) {
            sliderBackground(sliderRatio(*value, low, high, logarithmic));
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(1.0f, 1.0f, 1.0f, 0.05f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(1.0f, 1.0f, 1.0f, 0.08f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            const bool changed = ImGui::SliderFloat(original, value, low, high, format, flags);
            ImGui::PopStyleColor(4);
            return changed;
        },
        [&](int direction) {
            const float before = *value;
            const float lowest = std::min(low, high);
            const float highest = std::max(low, high);
            if (logarithmic && lowest > 0.0f) {
                *value = std::clamp(*value * (direction > 0 ? 1.05f : 1.0f / 1.05f), lowest, highest);
            } else {
                *value = std::clamp(*value + static_cast<float>(direction) * (highest - lowest) * 0.01f, lowest, highest);
            }
            return *value != before;
        });
    endRow();
    return edited;
}

inline bool sliderInt(const char* label, int* value, int low, int high, const char* format = "%d", ImGuiSliderFlags flags = 0) {
    const bool logarithmic = (flags & ImGuiSliderFlags_Logarithmic) != 0;
    char text[64];
    std::snprintf(text, sizeof(text), format, *value);
    const bool edited = detail::styledSlider(
        label,
        text,
        sliderRatio(*value, low, high, logarithmic),
        [&](const char* id, float) { return ImGui::SliderInt(id, value, low, high, format, flags); },
        [&](const char* original) {
            sliderBackground(sliderRatio(*value, low, high, logarithmic));
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(1.0f, 1.0f, 1.0f, 0.05f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(1.0f, 1.0f, 1.0f, 0.08f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            const bool changed = ImGui::SliderInt(original, value, low, high, format, flags);
            ImGui::PopStyleColor(4);
            return changed;
        },
        [&](int direction) {
            const int before = *value;
            *value = std::clamp(*value + direction, std::min(low, high), std::max(low, high));
            return *value != before;
        });
    endRow();
    return edited;
}

inline void sectionHeader(const char* label) {
    if (!kFlatLook) {
        ImGui::SeparatorText(label);
        return;
    }
    const ImGuiStyle& style = ImGui::GetStyle();
    const float height = ImGui::GetFrameHeight();
    const float width = ImGui::GetContentRegionAvail().x;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float left = pos.x - style.WindowPadding.x;
    const float right = pos.x + width + style.WindowPadding.x;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(ImVec2(left, pos.y), ImVec2(right, pos.y + height), ImGui::GetColorU32(ImVec4(0.173f, 0.173f, 0.173f, 1.00f)));
    const float arrow = std::max(3.0f, height * 0.17f);
    const float arrowX = left + px(10.0f);
    const float arrowY = pos.y + height * 0.5f - arrow * 0.35f;
    draw->AddTriangleFilled(ImVec2(arrowX - arrow, arrowY), ImVec2(arrowX + arrow, arrowY), ImVec2(arrowX, arrowY + arrow * 1.2f), ImGui::GetColorU32(ImVec4(0.56f, 0.56f, 0.56f, 1.00f)));
    draw->AddText(ImVec2(left + px(22.0f), pos.y + style.FramePadding.y), ImGui::GetColorU32(ImGuiCol_Text), label);
    ImGui::Dummy(ImVec2(width, height));
}

inline ImGuiID sectionId(const ImGuiWindow* window, const char* label) {
    return ImHashStr(label, 0, ImHashStr("nvjSection", 0, window->IDStack.back()));
}

inline bool collapsingHeader(const char* label, ImGuiTreeNodeFlags flags = 0) {
    reportSection(label);
    if (!kFlatLook) {
        ImGui::PushID("nvjSection");
        const bool shown = ImGui::CollapsingHeader(label, flags);
        ImGui::PopID();
        return shown;
    }
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiID id = sectionId(window, label);
    bool open = ImGui::TreeNodeUpdateNextOpen(id, flags);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float height = ImGui::GetFrameHeight();
    const float width = ImGui::GetContentRegionAvail().x;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float left = pos.x - style.WindowPadding.x;
    const float right = pos.x + width + style.WindowPadding.x;
    const ImRect bounds(ImVec2(left, pos.y), ImVec2(right, pos.y + height));
    ImGui::ItemSize(ImVec2(width, height), 0.0f);
    if (!ImGui::ItemAdd(bounds, id)) {
        return open;
    }
#ifdef NYREXVJ_ID_AUDIT_LABELS
    labelFinder.inHeader = true;
    ImGuiTestEngineHook_ItemInfo(ImGui::GetCurrentContext(), id, label, ImGuiItemStatusFlags_None);
    labelFinder.inHeader = false;
#endif
    bool hovered = false;
    bool held = false;
    if (ImGui::ButtonBehavior(bounds, id, &hovered, &held)) {
        open = !open;
        ImGui::TreeNodeSetOpen(id, open);
    }
    ImDrawList* draw = window->DrawList;
    const float shade = hovered ? 0.208f : 0.173f;
    draw->AddRectFilled(bounds.Min, bounds.Max, ImGui::GetColorU32(ImVec4(shade, shade, shade, 1.00f)));
    const float arrow = std::max(3.0f, height * 0.17f);
    const float arrowX = left + px(10.0f);
    const float arrowY = pos.y + height * 0.5f;
    const ImU32 arrowColor = ImGui::GetColorU32(ImVec4(0.56f, 0.56f, 0.56f, 1.00f));
    if (open) {
        draw->AddTriangleFilled(ImVec2(arrowX - arrow, arrowY - arrow * 0.6f), ImVec2(arrowX + arrow, arrowY - arrow * 0.6f), ImVec2(arrowX, arrowY + arrow * 0.7f), arrowColor);
    } else {
        draw->AddTriangleFilled(ImVec2(arrowX - arrow * 0.6f, arrowY - arrow), ImVec2(arrowX - arrow * 0.6f, arrowY + arrow), ImVec2(arrowX + arrow * 0.7f, arrowY), arrowColor);
    }
    draw->AddText(ImVec2(left + px(22.0f), pos.y + style.FramePadding.y), ImGui::GetColorU32(ImGuiCol_Text), label, ImGui::FindRenderedTextEnd(label));
    return open;
}

inline bool section(const char* label) {
    return collapsingHeader(label, ImGuiTreeNodeFlags_DefaultOpen);
}

inline bool section(const char* label, bool open) {
    return collapsingHeader(label, open ? ImGuiTreeNodeFlags_DefaultOpen : 0);
}

inline bool switchSection(const char* label, bool on) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float right = pos.x + ImGui::GetContentRegionAvail().x;
    const ImGuiID id = sectionId(ImGui::GetCurrentWindow(), label);
    const bool open = section(label, on);
    if (open) {
        ImGui::GetStateStorage()->SetInt(id, 1);
    }
    const char* state = on ? tr("On") : tr("Off");
    const ImVec4 color = on ? kAccent : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
    ImGui::GetWindowDrawList()->AddText(ImVec2(right - ImGui::CalcTextSize(state).x - px(6.0f), pos.y + ImGui::GetStyle().FramePadding.y), ImGui::GetColorU32(color), state);
    return open;
}

inline bool beginCombo(const char* label, const char* preview, ImGuiComboFlags flags = 0) {
    if (startsRow(label)) {
        beginRow(label);
        ImGui::SetNextItemWidth(rowFieldWidth());
        const bool open = beginCombo((std::string("##") + label).c_str(), preview, flags);
        if (open) {
            rowPending = false;
        } else {
            endRow();
        }
        return open;
    }
    ImGui::SetNextWindowViewport(ImGui::GetWindowViewport()->ID);
    if (!kFlatLook || (flags & (ImGuiComboFlags_NoArrowButton | ImGuiComboFlags_NoPreview)) != 0) {
        return ImGui::BeginCombo(label, preview, flags);
    }
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImVec2 max(min.x + ImGui::CalcItemWidth(), min.y + ImGui::GetFrameHeight());
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const bool open = ImGui::BeginCombo(label, preview, flags | ImGuiComboFlags_NoArrowButton);
    const float size = std::max(3.0f, (max.y - min.y) * 0.14f);
    const float x = max.x - px(10.0f);
    const float y = (min.y + max.y) * 0.5f;
    draw->AddTriangleFilled(ImVec2(x - size, y - size * 0.6f), ImVec2(x + size, y - size * 0.6f), ImVec2(x, y + size * 0.8f), ImGui::GetColorU32(ImVec4(0.78f, 0.78f, 0.78f, 1.00f)));
    return open;
}

inline bool combo(const char* label, int* current, const char* const items[], int count) {
    bool changed = false;
    if (beginCombo(label, *current >= 0 && *current < count ? items[*current] : "")) {
        for (int i = 0; i < count; ++i) {
            ImGui::PushID(i);
            const bool selected = *current == i;
            if (ImGui::Selectable(items[i], selected) && !selected) {
                *current = i;
                changed = true;
            }
            if (selected) {
                ImGui::SetItemDefaultFocus();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    return changed;
}

inline void helpText(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

inline std::string cellLabel(int layer, int column) {
    return std::string(tr("Layer ")) + std::to_string(layer + 1) + ", " + tr("Column ") + std::to_string(column + 1);
}

inline void newTag(const ImVec2& textStart, const char* label, float lineHeight) {
    const float size = ImGui::GetFontSize() * 0.66f;
    const float x = textStart.x + ImGui::CalcTextSize(label).x + 7.0f;
    const float y = textStart.y + (lineHeight - size) * 0.5f;
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), size, ImVec2(x, y), ImGui::GetColorU32(kAccent), tr("new"));
}

inline ImTextureID texId(unsigned int texture) {
    return static_cast<ImTextureID>(static_cast<std::uintptr_t>(texture));
}

inline bool toggleButton(const char* label, bool& value, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
    if (value) {
        ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kAccentHover);
        ImGui::PushStyleColor(ImGuiCol_Text, kBlack);
    }
    bool pressed = size.x > 0.0f ? ImGui::Button(label, size) : ImGui::SmallButton(label);
    if (value) {
        ImGui::PopStyleColor(3);
    }
    if (pressed) {
        value = !value;
    }
    return pressed;
}

inline bool accentButton(const char* label, bool highlighted, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
    if (highlighted) {
        ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kAccentHover);
        ImGui::PushStyleColor(ImGuiCol_Text, kBlack);
    }
    bool pressed = ImGui::Button(label, size);
    if (highlighted) {
        ImGui::PopStyleColor(3);
    }
    return pressed;
}

}

namespace nvj {
void drawShaderControlValues(const ShaderPlan& plan, ShaderValues& values, const std::function<void()>& more = {}, bool translated = false);
}
