#include "app/ui_changelog.hpp"

#include "app/manual_view.hpp"
#include "app/ui_common.hpp"
#include "core/manual.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <string>

namespace nvj {

namespace {

constexpr float kBoldExtra = 0.6f;
constexpr ChangeKind kKinds[] = {ChangeKind::New, ChangeKind::Change, ChangeKind::Fix, ChangeKind::Removed, ChangeKind::Note};

float chipWidth(bool german) {
    float widest = 0.0f;
    for (const ChangeKind kind : kKinds) {
        widest = std::max(widest, ImGui::CalcTextSize(changelogKindLabel(kind, german)).x);
    }
    return widest + ui::px(14.0f);
}

void drawChip(ImDrawList* list, const ImVec2& at, float width, ChangeKind kind, bool german) {
    const ImVec4 color = changeKindColor(kind);
    const float height = ImGui::GetTextLineHeight();
    const char* label = changelogKindLabel(kind, german);
    const ImVec2 labelSize = ImGui::CalcTextSize(label);
    list->AddRectFilled(ImVec2(at.x, at.y - 1.0f), ImVec2(at.x + width, at.y + height + 1.0f), ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, 0.18f)), 3.0f);
    list->AddRectFilled(ImVec2(at.x, at.y - 1.0f), ImVec2(at.x + 3.0f, at.y + height + 1.0f), ImGui::GetColorU32(color), 3.0f, ImDrawFlags_RoundCornersLeft);
    const ImVec2 textAt(at.x + (width - labelSize.x) * 0.5f + 1.0f, at.y);
    ImFont* font = ImGui::GetFont();
    const float size = ImGui::GetFontSize();
    list->AddText(font, size, textAt, ImGui::GetColorU32(color), label);
    list->AddText(font, size, ImVec2(textAt.x + kBoldExtra, textAt.y), ImGui::GetColorU32(color), label);
}

std::string linkTarget(const std::string& target) {
    if (target.rfind("http", 0) == 0) {
        return target;
    }
    std::string path = target;
    while (path.rfind("./", 0) == 0) {
        path.erase(0, 2);
    }
    return std::string(ui::kRepoUrl) + "/blob/main/" + path;
}

}

ImVec4 changeKindColor(ChangeKind kind) {
    switch (kind) {
    case ChangeKind::New:
        return ImVec4(0.38f, 0.85f, 0.48f, 1.0f);
    case ChangeKind::Change:
        return ImVec4(0.97f, 0.82f, 0.30f, 1.0f);
    case ChangeKind::Removed:
        return ImVec4(1.0f, 0.55f, 0.55f, 1.0f);
    case ChangeKind::Fix:
        return ImVec4(0.45f, 0.68f, 1.0f, 1.0f);
    case ChangeKind::Note:
        return ImVec4(0.68f, 0.70f, 0.76f, 1.0f);
    case ChangeKind::None:
        break;
    }
    return ImGui::GetStyleColorVec4(ImGuiCol_Text);
}

void drawChangelogLegend(bool german) {
    ImDrawList* list = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float available = std::max(ImGui::GetContentRegionAvail().x, 120.0f);
    const float lineHeight = ImGui::GetTextLineHeight();
    const float lineStep = lineHeight + ui::px(6.0f);
    const float chip = chipWidth(german);
    const float gap = ui::px(6.0f);
    const float spacing = ui::px(16.0f);
    float x = 0.0f;
    float y = 0.0f;
    for (const ChangeKind kind : kKinds) {
        const std::string meaning = changelogKindMeaning(kind, german);
        const float width = chip + gap + ImGui::CalcTextSize(meaning.c_str()).x;
        if (x > 0.0f && x + width > available) {
            x = 0.0f;
            y += lineStep;
        }
        const ImVec2 at(origin.x + x, origin.y + y);
        drawChip(list, at, chip, kind, german);
        list->AddText(ImVec2(at.x + chip + gap, at.y), ImGui::GetColorU32(ImGuiCol_TextDisabled), meaning.c_str());
        x += width + spacing;
    }
    ImGui::Dummy(ImVec2(available, y + lineHeight + 2.0f));
}

void drawChangelogItems(const std::vector<ChangelogItem>& items, bool german) {
    const float chip = chipWidth(german);
    const float gap = ui::px(8.0f);
    for (size_t i = 0; i < items.size(); ++i) {
        const ChangelogItem& item = items[i];
        const float available = std::max(ImGui::GetContentRegionAvail().x, 80.0f);
        const ImVec2 start = ImGui::GetCursorScreenPos();
        ImGui::PushID(static_cast<int>(i));
        float indent = chip + gap;
        if (item.kind != ChangeKind::None) {
            drawChip(ImGui::GetWindowDrawList(), start, chip, item.kind, german);
        } else {
            ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(start.x + 8.0f, start.y + ImGui::GetTextLineHeight() * 0.5f), 2.6f, ImGui::GetColorU32(ui::kAccent));
            indent = ui::px(22.0f);
        }
        ImGui::Indent(indent);
        std::string clicked;
        drawRichText(parseInline(stripItalicMarks(item.text)), std::max(available - indent, 60.0f), clicked);
        ImGui::Unindent(indent);
        ImGui::Dummy(ImVec2(0.0f, ui::px(3.0f)));
        ImGui::PopID();
        if (!clicked.empty()) {
            const std::string url = linkTarget(clicked);
            if (isAllowedManualLink(url)) {
                platform::openUrl(url);
            }
        }
    }
}

}
