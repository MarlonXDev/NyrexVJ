#include "app/look_window.hpp"

#include "app/app.hpp"
#include "app/label_colors.hpp"
#include "app/ui_common.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace nvj {

namespace {

constexpr float kButtonWidth = 132.0f;
constexpr float kButtonHeight = 44.0f;
constexpr int kCheckColumns = 3;

ImU32 labelColor(int index) {
    const unsigned char* rgb = labelColorRgb(index);
    return IM_COL32(rgb[0], rgb[1], rgb[2], 255);
}

std::string partLabel(LookWhere where, int row, const std::string& name) {
    if (where == LookWhere::Master) {
        return tr("Master");
    }
    const std::string label = where == LookWhere::Group ? std::string(tr("Group")) + " " + std::to_string(row + 1) : tr("Layer ") + std::to_string(row + 1);
    return name.empty() ? label : label + "  " + name;
}

std::string lookLabel(const LookBook& book, int index) {
    const Look& look = book.list[static_cast<size_t>(index)];
    return look.name.empty() ? std::string(tr("Look")) + " " + std::to_string(index + 1) : look.name;
}

bool groupInUse(const Composition& comp, int group) {
    return std::any_of(comp.layers.begin(), comp.layers.begin() + std::clamp(comp.layerCount, 0, kLayerCount), [group](const Layer& layer) { return layer.group == group + 1; });
}

bool beginChecks(const char* id) {
    return ImGui::BeginTable(id, kCheckColumns, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoSavedSettings);
}

}

bool App::recallLook(int index, bool byHand) {
    Composition& comp = engine_.comp;
    if (index < 0 || index >= static_cast<int>(comp.looks.list.size())) {
        return false;
    }
    const Look look = comp.looks.list[static_cast<size_t>(index)];
    LookPlan plan = planLook(comp, look);
    lookWindow_->noteGaps(look.id, plan.gaps);
    if (byHand) {
        history_.checkpoint(comp);
        applyLook(comp, plan, 1.0f);
        history_.checkpoint(comp);
        history_.beginAutomation(comp);
        applyLook(comp, plan, 0.0f);
        history_.endAutomation(comp);
    }
    looks_.start(std::move(plan), comp, look);
    return true;
}

void App::stepLook(int direction, bool byHand) {
    const int count = static_cast<int>(engine_.comp.looks.list.size());
    if (count == 0) {
        return;
    }
    const int now = lookIndex(engine_.comp.looks, looks_.last());
    recallLook(now < 0 ? (direction > 0 ? 0 : count - 1) : (now + direction + count) % count, byHand);
}

void App::blendLooks(float share) {
    Composition& comp = engine_.comp;
    lookBlend_ = std::clamp(share, 0.0f, 1.0f);
    const int from = lookIndex(comp.looks, comp.looks.from);
    const int to = lookIndex(comp.looks, comp.looks.to);
    if (from < 0 || to < 0) {
        return;
    }
    looks_.stop();
    LookPlan plan = planLookBlend(comp, comp.looks.list[static_cast<size_t>(from)], comp.looks.list[static_cast<size_t>(to)]);
    lookWindow_->noteGaps(comp.looks.to, plan.gaps);
    applyLook(comp, plan, lookBlend_);
}

void App::settleLooks() {
    if (!looks_.running()) {
        return;
    }
    history_.beginAutomation(engine_.comp);
    looks_.finish(engine_.comp);
    history_.endAutomation(engine_.comp);
}

void LookWindow::noteGaps(std::uint32_t look, std::vector<LookGap> left) {
    gapsOf = look;
    gaps = std::move(left);
}

void LookWindow::storeNew() {
    Composition& comp = app.engine_.comp;
    app.history_.checkpoint(comp);
    const std::uint32_t id = storeLook(comp, std::string(tr("Look")) + " " + std::to_string(comp.looks.list.size() + 1));
    app.history_.checkpoint(comp);
    if (id == 0) {
        app.warn(tr("The list is full"));
        return;
    }
    selected = id;
    renaming = id;
    utf::copyTo(name, comp.looks.list.back().name);
}

void LookWindow::drawMenu(int index) {
    LookBook& book = app.engine_.comp.looks;
    Look& look = book.list[static_cast<size_t>(index)];
    if (ImGui::MenuItem(tr("Rename"))) {
        selected = look.id;
        renaming = look.id;
        utf::copyTo(name, look.name);
    }
    if (ImGui::MenuItem(tr("Overwrite"))) {
        storeLookAgain(app.engine_.comp, look.id);
    }
    if (ImGui::BeginMenu(tr("Colour"))) {
        for (int color = 0; color < kCellColorCount; ++color) {
            ImGui::PushID(color);
            ImGui::ColorButton("##lookColor", ImGui::ColorConvertU32ToFloat4(labelColor(color)), ImGuiColorEditFlags_NoTooltip, ImVec2(ImGui::GetFontSize(), ImGui::GetFontSize()));
            ImGui::SameLine();
            if (ImGui::MenuItem(tr(labelColorName(color)), nullptr, look.color == color)) {
                look.color = static_cast<std::uint8_t>(color);
            }
            ImGui::PopID();
        }
        ImGui::EndMenu();
    }
    ImGui::Separator();
    if (ImGui::MenuItem(tr("Move left"), nullptr, false, index > 0)) {
        moveLook(book, index, index - 1);
    } else if (ImGui::MenuItem(tr("Move right"), nullptr, false, index + 1 < static_cast<int>(book.list.size()))) {
        moveLook(book, index, index + 1);
    } else if (ImGui::MenuItem(tr("MIDI learn"))) {
        app.learnTarget("look/" + std::to_string(index + 1));
    } else if (ImGui::MenuItem(tr("Delete"))) {
        removeLook(book, look.id);
    }
}

void LookWindow::drawButtons() {
    LookBook& book = app.engine_.comp.looks;
    if (ImGui::Button(tr("New look"))) {
        storeNew();
    }
    if (book.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("A look holds opacity, colours, positions and effect values, but no clips. A click on a look goes there softly."));
        ImGui::PopTextWrapPos();
        return;
    }
    const float width = ui::px(kButtonWidth);
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const int columns = std::max(static_cast<int>((ImGui::GetContentRegionAvail().x + gap) / (width + gap)), 1);
    for (int i = 0; i < static_cast<int>(book.list.size()); ++i) {
        const Look& look = book.list[static_cast<size_t>(i)];
        const std::uint32_t id = look.id;
        const bool running = app.looks_.runs(id);
        const bool last = app.looks_.last() == id;
        ImGui::PushID(static_cast<int>(id));
        if (i % columns != 0) {
            ImGui::SameLine();
        }
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const ImVec2 size(width, ui::px(kButtonHeight));
        if (ImGui::InvisibleButton("look", size)) {
            app.recallLook(i, true);
            selected = id;
        }
        const bool hovered = ImGui::IsItemHovered();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 end(at.x + size.x, at.y + size.y);
        draw->AddRectFilled(at, end, ImGui::GetColorU32(hovered ? ImGuiCol_ButtonHovered : ImGuiCol_Button), ui::px(3.0f));
        if (running) {
            ImVec4 fill = ui::kAccent;
            fill.w = 0.35f;
            draw->AddRectFilled(at, ImVec2(at.x + size.x * app.looks_.share(), end.y), ImGui::GetColorU32(fill), ui::px(3.0f));
        }
        draw->AddRectFilled(at, ImVec2(at.x + ui::px(4.0f), end.y), look.color == 0 ? ImGui::GetColorU32(ImGuiCol_Border) : labelColor(look.color));
        if (last || selected == id) {
            draw->AddRect(at, end, ImGui::GetColorU32(last ? ui::kAccent : ImGui::GetStyleColorVec4(ImGuiCol_Text)), ui::px(3.0f));
        }
        const std::string label = lookLabel(book, i);
        char time[48];
        std::snprintf(time, sizeof(time), "%d   %.4g %s", i + 1, static_cast<double>(look.time), look.beats ? tr("Beats") : "s");
        const ImVec2 text(at.x + ui::px(11.0f), at.y + ui::px(5.0f));
        draw->PushClipRect(at, ImVec2(end.x - ui::px(4.0f), end.y), true);
        draw->AddText(text, ImGui::GetColorU32(ImGuiCol_Text), label.c_str());
        draw->AddText(ImVec2(text.x, text.y + ImGui::GetTextLineHeight() + ui::px(2.0f)), ImGui::GetColorU32(ImGuiCol_TextDisabled), time);
        draw->PopClipRect();
        if (ImGui::BeginPopupContextItem("lookMenu")) {
            selected = id;
            drawMenu(i);
            ImGui::EndPopup();
        }
        ImGui::PopID();
        if (static_cast<int>(book.list.size()) <= i || book.list[static_cast<size_t>(i)].id != id) {
            break;
        }
    }
}

void LookWindow::drawParts(Look& look) {
    const std::pair<LookShare, const char*> shares[] = {{LookFaders, tr("Opacity")}, {LookColors, tr("Colors")}, {LookPlace, tr("Position")}, {LookEffects, tr("Effects")}, {LookGroups, tr("Groups")}, {LookMaster, tr("Master")}};
    if (beginChecks("lookShares")) {
        for (size_t i = 0; i < std::size(shares); ++i) {
            ImGui::TableNextColumn();
            bool on = (look.shares & shares[i].first) != 0;
            if (ImGui::Checkbox((std::string(shares[i].second) + "##share" + std::to_string(i)).c_str(), &on)) {
                look.shares = on ? look.shares | static_cast<std::uint32_t>(shares[i].first) : look.shares & ~static_cast<std::uint32_t>(shares[i].first);
            }
        }
        ImGui::EndTable();
    }
    ImGui::Separator();
    if (!look.data || !beginChecks("lookParts")) {
        return;
    }
    const Composition& comp = app.engine_.comp;
    int changed = -1;
    bool wanted = false;
    for (size_t p = 0; p < look.data->parts.size(); ++p) {
        const LookPart& part = look.data->parts[p];
        const bool listed = part.where == LookWhere::Layer || (part.where == LookWhere::Group && (look.shares & LookGroups) != 0 && groupInUse(comp, part.row));
        if (!listed) {
            continue;
        }
        ImGui::TableNextColumn();
        bool used = part.used;
        if (ImGui::Checkbox((partLabel(part.where, part.row, part.name) + "##part" + std::to_string(p)).c_str(), &used)) {
            changed = static_cast<int>(p);
            wanted = used;
        }
    }
    ImGui::EndTable();
    if (changed >= 0) {
        look.data = lookWithPart(*look.data, static_cast<size_t>(changed), wanted);
    }
}

void LookWindow::drawGaps() {
    if (gapsOf != selected || gaps.empty()) {
        return;
    }
    ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("Left out because it is no longer in the show:"));
    for (const LookGap& gap : gaps) {
        const std::string where = partLabel(gap.where, gap.row, gap.name);
        ImGui::BulletText("%s", gap.effect.empty() ? where.c_str() : (where + ": " + tr(gap.effect.c_str())).c_str());
    }
}

void LookWindow::drawDetails(Look& look) {
    if (renaming == look.id) {
        ui::fieldLabel(tr("Name"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::IsWindowAppearing() || !ImGui::IsAnyItemActive()) {
            ImGui::SetKeyboardFocusHere();
        }
        const bool done = ImGui::InputText("##lookName", name, sizeof(name), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
        if (done || ImGui::IsItemDeactivated()) {
            look.name = name;
            utf::clamp(look.name, kMaxLookName);
            renaming = 0;
        }
    } else {
        ui::fieldLabel(tr("Name"));
        ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
        const bool chosen = ImGui::Selectable((look.name + "##lookNameShown").c_str(), false, 0, ImVec2(0.0f, ImGui::GetFrameHeight()));
        ImGui::PopStyleVar();
        if (chosen) {
            renaming = look.id;
            utf::copyTo(name, look.name);
        }
    }
    ui::sliderFloat(tr("Time"), &look.time, 0.0f, look.beats ? 32.0f : 20.0f, look.beats ? "%.3g" : "%.1f s");
    look.time = std::clamp(look.time, 0.0f, look.beats ? kMaxLookBeats : kMaxLookSeconds);
    ImGui::Checkbox(trId("Beats", "lookBeats"), &look.beats);
    ImGui::SameLine();
    bool smooth = !look.even;
    if (ImGui::Checkbox(trId("Ease in and out", "lookSmooth"), &smooth)) {
        look.even = !smooth;
    }
    if (ui::section(tr("What it changes"))) {
        drawParts(look);
    }
    drawGaps();
}

void LookWindow::drawBlend() {
    LookBook& book = app.engine_.comp.looks;
    const auto pick = [&book](const char* id, std::uint32_t& value, float width) {
        const int now = lookIndex(book, value);
        ImGui::SetNextItemWidth(width);
        if (!ui::beginCombo(id, now >= 0 ? lookLabel(book, now).c_str() : "-")) {
            return;
        }
        for (int i = 0; i < static_cast<int>(book.list.size()); ++i) {
            ImGui::PushID(i);
            if (ImGui::Selectable(lookLabel(book, i).c_str(), i == now)) {
                value = book.list[static_cast<size_t>(i)].id;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    };
    pick("##blendFrom", book.from, ImGui::GetContentRegionAvail().x * 0.48f);
    ImGui::SameLine();
    pick("##blendTo", book.to, -FLT_MIN);
    ImGui::BeginDisabled(book.from == 0 || book.to == 0);
    ImGui::SetNextItemWidth(-FLT_MIN);
    float share = app.lookBlend_;
    if (ui::sliderFloat("##lookBlend", &share, 0.0f, 1.0f, "%.2f")) {
        app.blendLooks(share);
    }
    if (ImGui::BeginPopupContextItem("lookBlendMenu")) {
        if (ImGui::MenuItem(tr("MIDI learn"))) {
            app.learnTarget("look/blend");
        }
        ImGui::EndPopup();
    }
    ImGui::EndDisabled();
}

void LookWindow::draw() {
    if (!open) {
        return;
    }
    ui::setNextWindowSize(ImVec2(560.0f, 560.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Looks")) + "###looksWindow";
    if (!ui::beginTool(title.c_str(), &open)) {
        ImGui::End();
        return;
    }
    if (app.engine_.preparedDeck() >= 0) {
        ImGui::TextColored(ui::kOnAir, "%s  %s", tr("ON AIR"), deckDisplayName(app.engine_.comp, app.engine_.comp.activeDeck).c_str());
    }
    drawButtons();
    LookBook& book = app.engine_.comp.looks;
    const int index = lookIndex(book, selected);
    if (index >= 0) {
        ImGui::Spacing();
        ImGui::SeparatorText(lookLabel(book, index).c_str());
        ImGui::PushID(static_cast<int>(selected));
        drawDetails(book.list[static_cast<size_t>(index)]);
        ImGui::PopID();
    }
    if (book.list.size() > 1 && ui::section(tr("Blend of two looks"))) {
        drawBlend();
    }
    ImGui::End();
}

}
