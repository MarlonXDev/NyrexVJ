#include "app/app.hpp"
#include "core/cell_files.hpp"
#include "core/show_schedule.hpp"
#include "core/routing.hpp"
#include "render/effect_library.hpp"

#include "app/deck_bar_probe.hpp"
#include "app/help_text.hpp"
#include "app/label_colors.hpp"
#include "app/prepared_scope.hpp"
#include "app/ui_common.hpp"
#include "core/composition_shape.hpp"
#include "core/launch_quantizer.hpp"
#include "core/modulation.hpp"
#include "core/novelty.hpp"
#include "core/preset.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <cstring>
#include <memory>
#include <optional>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>

namespace nvj {

namespace {

ImU32 cellPaletteColor(int index, int alpha) {
    const unsigned char* c = labelColorRgb(index);
    return IM_COL32(c[0], c[1], c[2], alpha);
}

const char* columnGridLabel(int grid) {
    static const char* const kLabels[kQuantizeGridCount] = {"Off", "Beat", "Bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars"};
    return grid >= 0 && grid < kQuantizeGridCount ? tr(kLabels[grid]) : tr("Deck setting");
}

const char* cellColorName(int index) {
    return labelColorName(index);
}

std::string columnTitle(const std::string& name, int column) {
    return name.empty() ? std::string(tr("Column ")) + std::to_string(column + 1) : name;
}

std::string columnHeader(const std::string& name, int column, const std::string& time, float room) {
    const auto fits = [room](const std::string& text) { return ImGui::CalcTextSize(text.c_str()).x <= room; };
    const std::string title = columnTitle(name, column);
    if (time.empty()) {
        return title;
    }
    if (fits(title + "  " + time)) {
        return title + "  " + time;
    }
    if (name.empty()) {
        return std::to_string(column + 1) + "  " + time;
    }
    std::string start = name;
    while (!start.empty() && !fits(start + "... " + time)) {
        start = utf::cut(start, start.size() - 1);
    }
    return start.empty() ? time : start + "... " + time;
}

}

void App::stopColumn(int column) {
    for (int l = 0; l < kLayerCount; ++l) {
        if (engine_.comp.layers[static_cast<size_t>(l)].activeColumn == column) {
            engine_.clearLayer(l);
        }
    }
}

bool App::duplicatePickedColumns() {
    Composition& comp = engine_.comp;
    bool done = false;
    for (int c = comp.columnCount - 1; c >= 0; --c) {
        if (columnPicked_[static_cast<size_t>(c)] && comp.columnCount < kColumnCount) {
            done = duplicateColumn(comp, c) || done;
        }
    }
    columnPicked_.fill(false);
    return done;
}

bool App::movePickedColumns(int direction) {
    Composition& comp = engine_.comp;
    std::array<bool, kColumnCount> moved{};
    bool done = false;
    if (direction < 0) {
        for (int c = 1; c < comp.columnCount; ++c) {
            if (columnPicked_[static_cast<size_t>(c)] && !moved[static_cast<size_t>(c - 1)] && moveColumn(comp, c, c - 1)) {
                std::swap(columnPicked_[static_cast<size_t>(c)], columnPicked_[static_cast<size_t>(c - 1)]);
                moved[static_cast<size_t>(c - 1)] = true;
                done = true;
            }
        }
    } else {
        for (int c = comp.columnCount - 2; c >= 0; --c) {
            if (columnPicked_[static_cast<size_t>(c)] && !moved[static_cast<size_t>(c + 1)] && moveColumn(comp, c, c + 1)) {
                std::swap(columnPicked_[static_cast<size_t>(c)], columnPicked_[static_cast<size_t>(c + 1)]);
                moved[static_cast<size_t>(c + 1)] = true;
                done = true;
            }
        }
    }
    return done;
}

bool App::removePickedColumns() {
    Composition& comp = engine_.comp;
    bool done = false;
    for (int c = comp.columnCount - 1; c >= 0; --c) {
        if (columnPicked_[static_cast<size_t>(c)] && comp.columnCount > 1) {
            done = removeColumn(comp, c) || done;
        }
    }
    columnPicked_.fill(false);
    return done;
}

void App::drawCellCountdown(ImDrawList* draw, const Layer& layer, int column, int clip, ImVec2 centre, float radius) {
    MediaPlayer* player = engine_.mediaPlayer(clip);
    if (player == nullptr || !player->controllable()) {
        return;
    }
    const ClipPlayback& playback = layer.playback[static_cast<size_t>(column)];
    const PlayRange range = resolveRange(playback, player->videoInfo().duration, player->framePeriod());
    if (range.length() <= 0.0) {
        return;
    }
    double done = (player->position() - range.in) / range.length();
    done = std::clamp(playback.speed < 0.0f ? 1.0 - done : done, 0.0, 1.0);
    const float left = static_cast<float>(1.0 - done);
    draw->AddCircleFilled(centre, radius + 1.5f, IM_COL32(0, 0, 0, 170));
    if (left > 0.001f) {
        const float start = -1.5707963f;
        draw->PathLineTo(centre);
        draw->PathArcTo(centre, radius, start, start + left * 6.2831853f, 24);
        draw->PathFillConvex(left < 0.15f ? IM_COL32(236, 80, 64, 235) : IM_COL32(240, 240, 240, 220));
    }
}

bool App::pushCellsAside(int row, int column) {
    Composition& comp = engine_.comp;
    const Layer& layer = comp.layers[static_cast<size_t>(row)];
    if (layer.cells.back() >= 0 && layer.cells[static_cast<size_t>(column)] >= 0) {
        toast(tr("The layer is full, there is no room to push the clips aside"));
        return false;
    }
    if (!media::pushCells(comp.layers, row, column)) {
        toast(tr("A locked cell is in the way"));
        return false;
    }
    for (int c = 0; c < kColumnCount; ++c) {
        if (layer.cells[static_cast<size_t>(c)] >= 0) {
            comp.columnCount = std::max(comp.columnCount, c + 1);
        }
    }
    return true;
}

void App::switchDeckTo(int index) {
    const Composition& comp = engine_.comp;
    if (index >= 0 && index < kDeckCount && index != comp.activeDeck && !comp.deckUsed[static_cast<size_t>(index)]) {
        toast(std::string(tr("The deck is missing")) + ": " + deckDisplayName(comp, index));
        return;
    }
    engine_.requestSwitchDeck(index);
}

void App::fillDeckFromLook(int index, const Composition& look) {
    if (index < 0 || index >= kDeckCount) {
        return;
    }
    Composition& comp = engine_.comp;
    const size_t slot = static_cast<size_t>(index);
    history_.checkpoint(comp);
    if (index == comp.activeDeck) {
        engine_.loadLook(look);
    } else {
        dropKeptLayers(comp, index);
        comp.decks[slot] = captureDeck(look);
        comp.deckUsed[slot] = true;
        comp.deckClosed[slot] = false;
        numberCells(comp);
    }
    comp.deckNames[slot] = look.name;
}

void App::loadFactoryBank() {
    auto compStore = std::make_unique<Composition>(engine_.comp);
    Composition& comp = *compStore;
    const std::vector<int>& bank = factoryBank();
    const std::vector<Composition>& factory = factoryPresets();
    comp.deckUsed.fill(false);
    comp.deckNames = {};
    comp.keptHome = noKeptLayers();
    comp.activeDeck = 0;
    for (size_t slot = 0; slot < bank.size() && slot < static_cast<size_t>(kDeckCount); ++slot) {
        const Composition& look = factory[static_cast<size_t>(bank[slot])];
        comp.deckUsed[slot] = true;
        comp.deckNames[slot] = look.name;
        if (slot == 0) {
            restoreDeck(comp, captureDeck(look));
            comp.bpm = look.bpm;
        } else {
            comp.decks[slot] = captureDeck(look);
        }
    }
    comp.name = "Factory Bank";
    loadComposition(comp, tr("Loaded 16 factory looks into the decks"));
}

void App::drawDeckBar() {
    Composition& comp = engine_.comp;
    comp.deckClosed[static_cast<size_t>(std::clamp(comp.activeDeck, 0, kDeckCount - 1))] = false;
    const float buttonWidth = 34.0f;

    const bool namedTabs = ui::kFlatLook;
    const int preparedDeck = engine_.preparedDeck();
    const auto tabLabel = [&](int d) {
        const std::string name = deckDisplayName(comp, d);
        return preparedDeck < 0 || (d != comp.activeDeck && d != preparedDeck) ? name : std::string(d == preparedDeck ? tr("PREPARING") : tr("ON AIR")) + "  " + name;
    };
    int firstFree = -1;
    float tabsWidth = 0.0f;
    int tabCount = 0;
    for (int d = 0; d < kDeckCount; ++d) {
        const bool used = comp.deckUsed[static_cast<size_t>(d)];
        if (!used && d != comp.activeDeck) {
            firstFree = firstFree < 0 ? d : firstFree;
            continue;
        }
        if (comp.deckClosed[static_cast<size_t>(d)] && d != comp.activeDeck) {
            continue;
        }
        tabsWidth += std::max(ui::px(112.0f), ImGui::CalcTextSize(tabLabel(d).c_str()).x + ui::px(26.0f)) + 4.0f;
        ++tabCount;
    }
    if (!namedTabs) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", tr("Decks"));
    }
    const float tabRoom = ImGui::GetContentRegionAvail().x - ui::px(230.0f);
    const float shrunkTab = tabCount > 0 ? (tabRoom - 4.0f * static_cast<float>(tabCount)) / static_cast<float>(tabCount) : 0.0f;
    const bool shrink = namedTabs && tabsWidth > tabRoom;
    const bool numbered = shrink && shrunkTab < ui::px(52.0f) && static_cast<float>(tabCount) * (ui::px(34.0f) + 4.0f) <= tabRoom;
    const bool compact = namedTabs ? shrink && shrunkTab < ui::px(52.0f) && !numbered : ImGui::GetContentRegionAvail().x < ui::px(1480.0f);
    bool firstTab = true;
    int drawnTabs = 0;
    float narrowestTab = 1.0e9f;
    bool plusDrawn = false;
    ImVec2 plusAt(0.0f, 0.0f);
    auto drawDeckButton = [&](int d, bool inPicker) {
        ImGui::PushID(d);
        const bool used = comp.deckUsed[static_cast<size_t>(d)];
        const bool active = d == comp.activeDeck;
        const bool outgoing = engine_.transitioning() && engine_.transitionSource() == d && !active;
        const bool tab = namedTabs && !inPicker && !numbered;
        int colors = 0;
        if (preparedDeck >= 0 && (active || d == preparedDeck)) {
            const ImVec4& tone = active ? ui::kOnAir : ui::kPrepare;
            ImGui::PushStyleColor(ImGuiCol_Button, tone);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, tone);
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kBlack);
            colors = 3;
        } else if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, tab ? ui::kAccentHover : ui::kAccent);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ui::kAccentHover);
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kBlack);
            colors = 3;
        } else if (outgoing) {
            ImGui::PushStyleColor(ImGuiCol_Button, ui::kAccentDim);
            colors = 1;
        } else if (!used) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.085f, 0.085f, 0.095f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.38f, 0.38f, 0.42f, 1.0f));
            colors = 2;
        } else if (tab) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Tab));
            colors = 1;
        }
        const std::string label = tab ? tabLabel(d) + "###deckTab" : std::to_string(d + 1);
        float width = tab ? std::max(ui::px(112.0f), ImGui::CalcTextSize(tabLabel(d).c_str()).x + ui::px(26.0f)) : (numbered && !inPicker ? ui::px(34.0f) : buttonWidth);
        if (tab && shrink) {
            width = std::min(width, shrunkTab);
        }
        if (!inPicker) {
            ++drawnTabs;
            narrowestTab = std::min(narrowestTab, width);
        }
        if (ImGui::Button(label.c_str(), ImVec2(width, 0.0f))) {
            pickDeckTab(d);
            if (inPicker) {
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::PopStyleColor(colors);
        if (!inPicker && !engine_.transitioning() && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            ImGui::SetDragDropPayload("NVJ_DECK_MOVE", &d, sizeof(int));
            ImGui::TextUnformatted(deckDisplayName(comp, d).c_str());
            ImGui::EndDragDropSource();
        }
        if (!inPicker && ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_DECK_MOVE")) {
                int from = 0;
                std::memcpy(&from, payload->Data, sizeof(int));
                if (from != d && !engine_.transitioning()) {
                    moveDeckTo(from, d);
                }
            }
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_LOOK")) {
                const int look = *static_cast<const int*>(payload->Data);
                if (look >= 0 && look < static_cast<int>(factoryPresets().size())) {
                    fillDeckFromLook(d, factoryPresets()[static_cast<size_t>(look)]);
                    toast(std::string(tr("Loaded ")) + factoryPresets()[static_cast<size_t>(look)].name);
                }
            }
            ImGui::EndDragDropTarget();
        }
        if (comp.deckColors[static_cast<size_t>(d)] > 0) {
            const ImVec2 a = ImGui::GetItemRectMin();
            const ImVec2 b = ImGui::GetItemRectMax();
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(a.x, b.y - ui::px(3.0f)), b, cellPaletteColor(comp.deckColors[static_cast<size_t>(d)], 255));
        }
        if (used && !active && preparedDeck < 0 && ImGui::IsItemHovered()) {
            engine_.deckHint = d;
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
            std::string tip = deckDisplayName(comp, d);
            tip += "\n";
            tip += preparedDeck >= 0 && active ? tr("Goes back to the deck on air. Everything you changed stays in the prepared deck.") : preparedDeck >= 0 ? tr("Opens a deck for editing while the deck on air plays on. Clicks then only choose what will start.") : used ? tr("Click to switch with a smooth transition") : tr("Empty. Click to start a new deck here");
            showHelpText(tip.c_str());
        }
        if (ImGui::BeginPopupContextItem("deckmenu")) {
            ImGui::TextDisabled("%s", deckDisplayName(comp, d).c_str());
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Prepare"), shortcuts::format(shortcuts_.get(shortcuts::Action::PrepareDeck)).c_str(), d == preparedDeck, used && !active)) {
                prepareDeckNumber(d == preparedDeck ? -1 : d);
            }
            ImGui::SetItemTooltip("%s", tr("Opens a deck for editing while the deck on air plays on. Clicks then only choose what will start."));
            if (ImGui::MenuItem(tr("Rename..."))) {
                renameDeck_ = d;
                utf::copyTo(deckNameBuffer_, comp.deckNames[static_cast<size_t>(d)]);
                renameRequested_ = true;
            }
            if (ImGui::MenuItem(tr("Copy the current deck here"), nullptr, false, d != comp.activeDeck)) {
                engine_.duplicateActiveDeckTo(d);
            }
            if (ImGui::BeginMenu(tr("Fill with factory look"))) {
                for (const Composition& look : factoryPresets()) {
                    if (ImGui::MenuItem(look.name.c_str(), isNewPreset(look.name) ? tr("new") : nullptr)) {
                        fillDeckFromLook(d, look);
                    }
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(tr("Take a deck from a saved show"))) {
                static std::vector<std::string> names;
                static double namesAt = -10.0;
                if (ImGui::GetTime() - namesAt > 2.0) {
                    names = listUserPresets();
                    namesAt = ImGui::GetTime();
                }
                if (names.empty()) {
                    ImGui::TextDisabled("%s", tr("No saved shows yet"));
                }
                for (const std::string& name : names) {
                    if (ImGui::BeginMenu(name.c_str())) {
                        static std::string cachedName;
                        static std::string cachedError;
                        static std::unique_ptr<Composition> cached;
                        if (cachedName != name || !cached || ImGui::IsWindowAppearing()) {
                            cached = std::make_unique<Composition>();
                            cachedError.clear();
                            if (!loadUserPreset(name, *cached, cachedError) && cachedError.empty()) {
                                cachedError = "This preset could not be read";
                            }
                            cachedName = name;
                        }
                        Composition* other = cached.get();
                        const std::string& error = cachedError;
                        if (error.empty()) {
                            for (int od = 0; od < kDeckCount; ++od) {
                                if (!other->deckUsed[static_cast<size_t>(od)] && od != other->activeDeck) {
                                    continue;
                                }
                                ImGui::PushID(od);
                                if (ImGui::MenuItem(deckDisplayName(*other, od).c_str(), nullptr, false, d != comp.activeDeck)) {
                                    history_.checkpoint(comp);
                                    if (importDeck(comp, *other, od, d)) {
                                        toast(tr("Deck taken over"));
                                    }
                                }
                                ImGui::PopID();
                            }
                        } else {
                            ImGui::TextDisabled("%s", trMessage(error).c_str());
                        }
                        ImGui::EndMenu();
                    }
                }
                ImGui::EndMenu();
            }
            if (d == comp.activeDeck) {
                ImGui::SetItemTooltip("%s", tr("Switch to another deck first. The deck that plays cannot be replaced."));
            }
            if (ImGui::BeginMenu(tr("Colour"))) {
                for (int color = 0; color < kCellColorCount; ++color) {
                    ImGui::PushID(color);
                    ImGui::ColorButton("##deckColorSwatch", ImGui::ColorConvertU32ToFloat4(cellPaletteColor(color, 255)), ImGuiColorEditFlags_NoTooltip, ImVec2(ImGui::GetFontSize(), ImGui::GetFontSize()));
                    ImGui::SameLine();
                    if (ImGui::MenuItem(tr(cellColorName(color)), nullptr, comp.deckColors[static_cast<size_t>(d)] == color)) {
                        comp.deckColors[static_cast<size_t>(d)] = static_cast<std::uint8_t>(color);
                    }
                    ImGui::PopID();
                }
                ImGui::EndMenu();
            }
            if (ImGui::MenuItem(tr("Insert an empty deck here"), nullptr, false, !comp.deckUsed[static_cast<size_t>(kDeckCount - 1)] && !engine_.transitioning())) {
                insertDeckAt(d);
            }
            if (ImGui::MenuItem(tr("Move left"), nullptr, false, d > 0 && !engine_.transitioning())) {
                moveDeckTo(d, d - 1);
            }
            if (ImGui::MenuItem(tr("Move right"), nullptr, false, d + 1 < kDeckCount && !engine_.transitioning())) {
                moveDeckTo(d, d + 1);
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Clear deck"))) {
                engine_.clearDeck(d);
            }
            if (ImGui::MenuItem(tr("Close deck"), nullptr, false, used && d != comp.activeDeck)) {
                comp.deckClosed[static_cast<size_t>(d)] = true;
            }
            ImGui::SetItemTooltip("%s", tr("Hides the deck but keeps everything in it. The button Closed beside the deck tabs opens it again."));
            if (ImGui::MenuItem(tr("Remove deck"), nullptr, false, used && usedDeckCount(comp) > 1)) {
                comp.deckClosed[static_cast<size_t>(d)] = false;
                engine_.removeDeck(d);
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    };
    if (!compact) {
        for (int d = 0; d < kDeckCount; ++d) {
            if (namedTabs && !comp.deckUsed[static_cast<size_t>(d)] && d != comp.activeDeck) {
                continue;
            }
            if (comp.deckClosed[static_cast<size_t>(d)] && d != comp.activeDeck) {
                continue;
            }
            if (!(namedTabs && firstTab)) {
                ImGui::SameLine(0.0f, 4.0f);
            }
            firstTab = false;
            drawDeckButton(d, false);
        }
        if (namedTabs && firstFree >= 0) {
            ImGui::SameLine(0.0f, 4.0f);
            plusDrawn = true;
            if (ImGui::Button("+##newDeck", ImVec2(ui::px(28.0f), 0.0f))) {
                pickDeckTab(firstFree);
            }
            plusAt = ImGui::GetItemRectMin();
            ImGui::SetItemTooltip("%s", tr("Empty. Click to start a new deck here"));
        }
        int closedCount = 0;
        for (int d = 0; d < kDeckCount; ++d) {
            closedCount += comp.deckClosed[static_cast<size_t>(d)] && comp.deckUsed[static_cast<size_t>(d)] && d != comp.activeDeck ? 1 : 0;
        }
        if (closedCount > 0) {
            ImGui::SameLine(0.0f, 4.0f);
            const std::string closedLabel = std::string(tr("Closed")) + " (" + std::to_string(closedCount) + ")##closedDecks";
            if (ImGui::Button(closedLabel.c_str())) {
                ImGui::OpenPopup("##closedDeckMenu");
            }
            ImGui::SetItemTooltip("%s", tr("Decks you closed. They keep their clips and can be opened again."));
            if (ImGui::BeginPopup("##closedDeckMenu")) {
                for (int d = 0; d < kDeckCount; ++d) {
                    if (!comp.deckClosed[static_cast<size_t>(d)] || !comp.deckUsed[static_cast<size_t>(d)] || d == comp.activeDeck) {
                        continue;
                    }
                    ImGui::PushID(d);
                    if (ImGui::MenuItem(deckDisplayName(comp, d).c_str(), tr("open"))) {
                        comp.deckClosed[static_cast<size_t>(d)] = false;
                    }
                    ImGui::PopID();
                }
                ImGui::EndPopup();
            }
        }
    } else {
        if (!namedTabs) {
            ImGui::SameLine(0.0f, 4.0f);
        }
        const std::string pickLabel = std::string(tr("Deck")) + " " + std::to_string(comp.activeDeck + 1) + "###deckPick";
        if (ImGui::Button(pickLabel.c_str(), ImVec2(ui::px(84.0f), 0.0f))) {
            ImGui::OpenPopup("###deckPicker");
        }
        if (ImGui::BeginPopup("###deckPicker")) {
            for (int d = 0; d < kDeckCount; ++d) {
                if (d % 8 != 0) {
                    ImGui::SameLine(0.0f, 4.0f);
                }
                drawDeckButton(d, true);
            }
            ImGui::EndPopup();
        }
        if (namedTabs && firstFree >= 0) {
            ImGui::SameLine(0.0f, 4.0f);
            plusDrawn = true;
            if (ImGui::Button("+##newDeck", ImVec2(ui::px(28.0f), 0.0f))) {
                pickDeckTab(firstFree);
            }
            plusAt = ImGui::GetItemRectMin();
            ImGui::SetItemTooltip("%s", tr("Empty. Click to start a new deck here"));
        }
    }
    if (interfaceTest_.active) {
        g_deckBarProbe = {drawnTabs, compact, plusDrawn, narrowestTab, numbered, plusAt.x, plusAt.y};
    }

    if (renameRequested_) {
        ImGui::OpenPopup("###renameDeck");
        renameRequested_ = false;
    }
    if (ImGui::BeginPopup("###renameDeck")) {
        ImGui::TextDisabled("%s %d", tr("Deck"), renameDeck_ + 1);
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        if (ImGui::InputText("##deckname", deckNameBuffer_, sizeof(deckNameBuffer_), ImGuiInputTextFlags_EnterReturnsTrue)) {
            if (renameDeck_ >= 0 && renameDeck_ < kDeckCount) {
                comp.deckNames[static_cast<size_t>(renameDeck_)] = deckNameBuffer_;
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine(0.0f, 12.0f);
    const auto stepDeck = [&](int direction) {
        if (preparedDeck >= 0) {
            const int other = deckToPrepare(direction);
            prepareDeckNumber(other >= 0 ? other : preparedDeck);
        } else {
            switchDeckTo(nextUsedDeck(comp, comp.activeDeck, direction));
        }
    };
    if (ImGui::Button("<")) {
        stepDeck(-1);
    }
    ImGui::SetItemTooltip("%s", tr("Previous deck"));
    ImGui::SameLine(0.0f, 4.0f);
    if (ImGui::Button(">")) {
        stepDeck(1);
    }
    ImGui::SetItemTooltip("%s", tr("Next deck"));
    ImGui::SameLine(0.0f, 10.0f);
    if (preparedDeck >= 0) {
        ImGui::PushStyleColor(ImGuiCol_Button, ui::kPrepare);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ui::kPrepare);
        ImGui::PushStyleColor(ImGuiCol_Text, ui::kBlack);
    }
    if (ImGui::Button(trId("Prepare", "deckPrepare"))) {
        toggleDeckPreparing();
    }
    if (preparedDeck >= 0) {
        ImGui::PopStyleColor(3);
    }
    ImGui::SetItemTooltip("%s  %s", tr("Opens a deck for editing while the deck on air plays on. Clicks then only choose what will start."), shortcuts::format(shortcuts_.get(shortcuts::Action::PrepareDeck)).c_str());
}

void App::drawDeck() {
    ImGui::Begin(trId("Deck", "deck"));
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
        deckFocusFrame_ = ImGui::GetFrameCount();
    }
    {
        const ImGuiIO& io = ImGui::GetIO();
        if (io.KeyCtrl && io.MouseWheel != 0.0f && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && !ImGui::IsAnyItemActive()) {
            settings_.deckZoom = std::clamp(settings_.deckZoom * std::pow(1.1f, io.MouseWheel), 0.5f, 2.5f);
            if (std::fabs(settings_.deckZoom - 1.0f) < 0.04f) {
                settings_.deckZoom = 1.0f;
            }
            saveSettings(settings_);
        }
    }
    const float deckZoom = std::clamp(settings_.deckZoom, 0.5f, 2.5f);
    if (ImGui::GetDragDropPayload() == nullptr) {
        dragCell_ = media::Cell{-1, -1};
    }
    const std::vector<ClipDef>& library = clipLibrary();
    Composition& comp = engine_.comp;
    drawPrepareBanner();
    std::optional<PreparedDeckScope> preparedView(std::in_place, engine_);
    const bool preparing = engine_.viewingPreparedDeck();
    const ImVec4 lit = preparing ? ui::kPrepare : ui::kAccentHover;
    const bool flat = ui::kFlatLook;
    const float unit = ui::scale();
    ImGuiTableFlags flags = ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_NoSavedSettings;
    if (!flat) {
        flags |= ImGuiTableFlags_BordersInnerV;
    }

    const ImGuiStyle& deckStyle = ImGui::GetStyle();
    const int extraRows = (cellSelection_.size() >= 2 || !cellBatch_.message.empty() ? 1 : 0) + (importJob_.running() ? 1 : 0);
    const float transportHeight = (ImGui::GetFrameHeight() + deckStyle.ItemSpacing.y) * static_cast<float>(2 + extraRows) + deckStyle.ItemSpacing.y;
    const ImVec2 tableSize(0.0f, std::max(80.0f * unit, ImGui::GetContentRegionAvail().y - transportHeight));

    const float cellPadX = flat ? 1.5f * unit : deckStyle.CellPadding.x;
    const float cellPadY = flat ? 1.5f * unit : deckStyle.CellPadding.y;
    const float columnExtra = flat ? 0.0f : 8.0f * unit;
    const float stripWidth = layerStripWidth(layerStrip_, unit);
    const float cellW = std::round(108.0f * unit * deckZoom);
    const float cellH = std::round(61.0f * unit * std::max(deckZoom, 1.0f));
    const float rowH = flat ? cellH : std::round(84.0f * unit);
    const float labelH = std::ceil(ImGui::GetFontSize() * 1.25f);
    const float headerH = ImGui::GetFrameHeight();
    const float thumbH = cellH;
    const float compH = rowH;
    g_deckGridProbe.cellW = cellW;
    g_deckGridProbe.cellH = cellH;
    g_deckGridProbe.labelH = labelH;
    g_deckGridProbe.headerH = headerH;
    g_deckGridProbe.compH = compH;
    g_deckGridProbe.firstLeft = 0.0f;
    g_deckGridProbe.lastRight = 0.0f;
    g_deckGridProbe.plannedTimeCut = false;

    if (flat) {
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(cellPadX, cellPadY));
    }
    clampShape(comp);
    const int shownColumns = comp.columnCount;
    const int shownLayers = comp.layerCount;
    const bool deckTable = ImGui::BeginTable("deck", shownColumns + 2, flags, tableSize);
    if (flat) {
        ImGui::PopStyleVar();
    }
    if (deckTable) {
        ImGui::TableSetupScrollFreeze(1, 1);
        ImGui::TableSetupColumn("##layers", ImGuiTableColumnFlags_WidthFixed, stripWidth);
        for (int c = 0; c < shownColumns; ++c) {
            ImGui::TableSetupColumn(("##column" + std::to_string(c)).c_str(), ImGuiTableColumnFlags_WidthFixed, cellW + columnExtra);
        }
        ImGui::TableSetupColumn("##addColumn", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight() + columnExtra);

        ImGui::TableSetColumnWidth(0, stripWidth);
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        drawLayerStripHeader(stripWidth);
        for (int c = 0; c < shownColumns; ++c) {
            ImGui::TableSetColumnIndex(c + 1);
            ImGui::PushID(c);
            const std::string& columnName = comp.master.columnNames[static_cast<size_t>(c)];
            const int planned = static_cast<int>(comp.master.columnPlan[static_cast<size_t>(c)]);
            const std::string plannedTime = planned != 0 ? planTimeText(planned - 1) : std::string();
            const float stopW = std::min(headerH, cellW * 0.3f);
            const ImVec2 headerPad(plannedTime.empty() ? ImGui::GetStyle().FramePadding.x : 3.0f * unit, ImGui::GetStyle().FramePadding.y);
            const float headerRoom = cellW - stopW - headerPad.x * 2.0f;
            const std::string header = columnHeader(columnName, c, plannedTime, headerRoom);
            const std::string label = header + "###" + std::string(tr("Column ")) + std::to_string(c + 1);
            if (!plannedTime.empty() && ImGui::CalcTextSize(header.c_str()).x > headerRoom) {
                g_deckGridProbe.plannedTimeCut = true;
            }
            const int columnColor = comp.master.columnColors[static_cast<size_t>(c)];
            bool playing = false;
            for (const Layer& other : comp.layers) {
                playing = playing || other.activeColumn == c;
            }
            int headerColors = 0;
            if (playing && flat) {
                ImGui::PushStyleColor(ImGuiCol_Button, lit);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, lit);
                ImGui::PushStyleColor(ImGuiCol_Text, ui::kBlack);
                headerColors += 3;
            } else {
                if (playing) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ui::kAccentDim);
                    ++headerColors;
                }
                if (c == selectedColumn_) {
                    ImGui::PushStyleColor(ImGuiCol_Text, ui::kAccentHover);
                    ++headerColors;
                }
            }
            unsigned char columnRgb[3];
            if (resolvedLabelColor(columnColor, comp.master.columnColorRgb[static_cast<size_t>(c)], columnRgb) && !(playing && flat)) {
                ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(columnRgb[0], columnRgb[1], columnRgb[2], playing ? 255 : 150));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(columnRgb[0], columnRgb[1], columnRgb[2], 220));
                headerColors += 2;
            }
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, headerPad);
            const bool columnPressed = ImGui::Button(label.c_str(), ImVec2(cellW - stopW, headerH));
            ImGui::PopStyleVar();
            if (columnPressed) {
                if (ImGui::GetIO().KeyShift) {
                    columnPicked_[static_cast<size_t>(c)] = !columnPicked_[static_cast<size_t>(c)];
                } else {
                    columnPicked_.fill(false);
                    engine_.requestTriggerColumn(c);
                }
                selectedColumn_ = c;
            }
            ImGui::PopStyleColor(headerColors);
            if (columnPicked_[static_cast<size_t>(c)]) {
                ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ui::kAccentHover), 0.0f, 0, 2.0f);
            }
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_CLIP")) {
                    selectedColumn_ = c;
                    assignClipToSelectedCell(*static_cast<const int*>(payload->Data));
                }
                ImGui::EndDragDropTarget();
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
                std::string about;
                if (!plannedTime.empty()) {
                    about = columnTitle(columnName, c) + "  " + plannedTime + "\n\n";
                }
                if (!comp.master.columnNotes[static_cast<size_t>(c)].empty()) {
                    about += comp.master.columnNotes[static_cast<size_t>(c)] + "\n\n";
                }
                about += preparing ? tr("Chooses what starts with this deck. Nothing changes on air.") : tr("Plays this column. Drop a clip here to put it into the selected layer. Right click to insert, duplicate, move or remove columns.");
                showHelpText(about.c_str());
            }
            if (ImGui::BeginPopupContextItem("##columnMenu")) {
                const auto shape = [&](bool done, const char* text) {
                    if (done) {
                        toast(text);
                    }
                };
                if (ImGui::IsWindowAppearing()) {
                    utf::copyTo(columnName_, columnName);
                    utf::copyTo(columnPlan_, planTimeText(static_cast<int>(comp.master.columnPlan[static_cast<size_t>(c)]) - 1));
                }
                ImGui::SetNextItemWidth(ui::px(180.0f));
                if (ImGui::InputTextWithHint("##columnName", tr("Name of the column"), columnName_, sizeof(columnName_), ImGuiInputTextFlags_EnterReturnsTrue) || ImGui::IsItemDeactivatedAfterEdit()) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    comp.master.columnNames[static_cast<size_t>(c)] = columnName_;
                }
                ImGui::SetNextItemWidth(ui::px(80.0f));
                if (ImGui::InputTextWithHint("##columnPlan", "21:30", columnPlan_, sizeof(columnPlan_), ImGuiInputTextFlags_EnterReturnsTrue) || ImGui::IsItemDeactivatedAfterEdit()) {
                    const int minutes = parsePlanTime(columnPlan_);
                    if (minutes >= 0 || columnPlan_[0] == '\0') {
                        EditHistory::Transaction batch(history_, engine_.comp);
                        comp.master.columnPlan[static_cast<size_t>(c)] = minutes >= 0 ? static_cast<std::uint16_t>(minutes + 1) : 0;
                    }
                }
                ImGui::SetItemTooltip("%s", tr("The time of day this column should start, for example 21:30. The show schedule in the Timeline menu shows how far ahead or behind you are. Leave it empty for no time."));
                ImGui::SameLine();
                ImGui::TextUnformatted(tr("Planned time"));
                if (ImGui::IsWindowAppearing()) {
                    utf::copyTo(cellNote_, comp.master.columnNotes[static_cast<size_t>(c)]);
                }
                if (ImGui::InputTextMultiline("##columnNote", cellNote_, sizeof(cellNote_), ImVec2(ui::px(240.0f), ui::px(54.0f)))) {
                    std::string note = cellNote_;
                    clampCellNote(note);
                    comp.master.columnNotes[static_cast<size_t>(c)] = note;
                }
                ImGui::SetItemTooltip("%s", tr("A note for this column. It shows when the mouse rests on the column header and in the show schedule."));
                for (int k = 0; k < kCellColorCount; ++k) {
                    ImGui::PushID(k);
                    if (k > 0) {
                        ImGui::SameLine(0.0f, 3.0f);
                    }
                    const ImVec4 swatch = k == 0 ? ImVec4(0.2f, 0.2f, 0.22f, 1.0f) : ImGui::ColorConvertU32ToFloat4(cellPaletteColor(k, 255));
                    if (ImGui::ColorButton("##columnColor", swatch, ImGuiColorEditFlags_NoTooltip, ImVec2(16.0f, 16.0f))) {
                        EditHistory::Transaction batch(history_, engine_.comp);
                        comp.master.columnColors[static_cast<size_t>(c)] = static_cast<std::uint8_t>(k);
                        comp.master.columnColorRgb[static_cast<size_t>(c)] = 0;
                    }
                    ImGui::SetItemTooltip("%s", tr(cellColorName(k)));
                    ImGui::PopID();
                }
                {
                    std::uint32_t& own = comp.master.columnColorRgb[static_cast<size_t>(c)];
                    unsigned char now[3] = {128, 128, 128};
                    resolvedLabelColor(comp.master.columnColors[static_cast<size_t>(c)], own, now);
                    float pick[3] = {now[0] / 255.0f, now[1] / 255.0f, now[2] / 255.0f};
                    ImGui::SameLine(0.0f, 6.0f);
                    if (ImGui::ColorEdit3(tr("Any colour"), pick, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_DisplayHex)) {
                        if (!customColorSet(own)) {
                            history_.checkpoint(comp);
                        }
                        own = packCustomColor(static_cast<int>(pick[0] * 255.0f + 0.5f), static_cast<int>(pick[1] * 255.0f + 0.5f), static_cast<int>(pick[2] * 255.0f + 0.5f));
                    }
                    if (ImGui::IsItemDeactivatedAfterEdit()) {
                        history_.checkpoint(comp);
                    }
                    ImGui::SetItemTooltip("%s", tr("Pick any colour for this column instead of one of the fixed ones."));
                }
                ImGui::SetNextItemWidth(ui::px(180.0f));
                const int ownGrid = static_cast<int>(comp.master.columnQuantize[static_cast<size_t>(c)]) - 1;
                if (ui::beginCombo(tr("Quantize"), columnGridLabel(ownGrid))) {
                    for (int g = -1; g < kQuantizeGridCount; ++g) {
                        if (ImGui::Selectable(columnGridLabel(g), ownGrid == g)) {
                            EditHistory::Transaction batch(history_, engine_.comp);
                            comp.master.columnQuantize[static_cast<size_t>(c)] = static_cast<std::uint8_t>(g + 1);
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SetItemTooltip("%s", tr("When this column starts after a click. Deck setting uses the one from the toolbar."));
                if (ImGui::BeginMenu(tr("Save this column"))) {
                    ImGui::SetNextItemWidth(ui::px(200.0f));
                    if (ImGui::IsWindowAppearing()) {
                        utf::copyTo(savedName_, columnName.empty() ? std::string(tr("Column ")) + std::to_string(c + 1) : columnName);
                    }
                    const bool enter = ImGui::InputText("##saveColumnName", savedName_, sizeof(savedName_), ImGuiInputTextFlags_EnterReturnsTrue);
                    ImGui::SameLine();
                    if (ImGui::Button(tr("Save")) || enter) {
                        std::string error;
                        if (cellfile::saveColumn(cellfile::columnsFolder(), savedName_, comp, c, error)) {
                            toast(std::string(tr("Column saved: ")) + savedName_);
                            ImGui::CloseCurrentPopup();
                        } else {
                            warn(trMessage(error));
                        }
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(tr("Load a saved column"))) {
                    const std::vector<std::string> saved = cellfile::listSaved(cellfile::columnsFolder(), ".nyxcolumn");
                    if (saved.empty()) {
                        ImGui::TextDisabled("%s", tr("No saved columns yet"));
                    }
                    for (const std::string& name : saved) {
                        if (ImGui::MenuItem(name.c_str())) {
                            EditHistory::Transaction batch(history_, engine_.comp);
                            std::string error;
                            if (cellfile::loadColumn(cellfile::columnsFolder(), name, comp, c, error)) {
                                toast(std::string(tr("Column loaded: ")) + name);
                            } else {
                                warn(trMessage(error));
                            }
                        }
                    }
                    ImGui::EndMenu();
                }
                ImGui::SetItemTooltip("%s", tr("Saved columns are files with their clips, effects and settings. They can be loaded into any show; the clips go into this column."));
                if (ImGui::MenuItem(tr("Build a column from the selected cells"), nullptr, false, cellSelection_.size() >= 1 && comp.columnCount < kColumnCount)) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    std::vector<cellfile::PickedCell> picked;
                    for (const media::Cell& cell : cellSelection_.cells()) {
                        picked.push_back({cell.layer, cell.column});
                    }
                    const int built = cellfile::buildColumnFromCells(comp, picked);
                    if (built >= 0) {
                        selectedColumn_ = built;
                        toast(tr("New column built from the selected cells"));
                    }
                }
                ImGui::SetItemTooltip("%s", tr("Copies the selected cells, one per layer, into a new column at the end."));
                if (ImGui::MenuItem(tr("Stop this column"), nullptr, false, playing)) {
                    stopColumn(c);
                }
                int picked = 0;
                bool pickedOnAir = false;
                for (int k = 0; k < comp.columnCount; ++k) {
                    picked += columnPicked_[static_cast<size_t>(k)] ? 1 : 0;
                    pickedOnAir = pickedOnAir || (columnPicked_[static_cast<size_t>(k)] && playsBehindTheView(engine_, -1, k));
                }
                if (picked > 1 && columnPicked_[static_cast<size_t>(c)]) {
                    ImGui::Separator();
                    ImGui::TextDisabled(tr("%d picked columns"), picked);
                    if (ImGui::MenuItem(tr("Duplicate the picked columns"), nullptr, false, comp.columnCount + picked <= kColumnCount)) {
                        EditHistory::Transaction batch(history_, engine_.comp);
                        shape(duplicatePickedColumns(), tr("Columns duplicated"));
                    }
                    if (ImGui::MenuItem(tr("Move the picked columns left"), nullptr, false, !columnPicked_[0])) {
                        EditHistory::Transaction batch(history_, engine_.comp);
                        shape(movePickedColumns(-1), tr("Columns moved"));
                    }
                    if (ImGui::MenuItem(tr("Move the picked columns right"), nullptr, false, !columnPicked_[static_cast<size_t>(comp.columnCount - 1)])) {
                        EditHistory::Transaction batch(history_, engine_.comp);
                        shape(movePickedColumns(1), tr("Columns moved"));
                    }
                    if (ImGui::MenuItem(tr("Remove the picked columns"), nullptr, false, comp.columnCount - picked >= 1 && !pickedOnAir)) {
                        EditHistory::Transaction batch(history_, engine_.comp);
                        shape(removePickedColumns(), tr("Columns removed"));
                    }
                    explainWhyItStays(pickedOnAir);
                }
                ImGui::Separator();
                if (ImGui::MenuItem(tr("Insert a column before"), nullptr, false, comp.columnCount < kColumnCount)) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    shape(insertColumn(comp, c), tr("Column inserted"));
                }
                if (ImGui::MenuItem(tr("Insert a column after"), nullptr, false, comp.columnCount < kColumnCount)) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    shape(insertColumn(comp, c + 1), tr("Column inserted"));
                }
                if (ImGui::MenuItem(tr("Duplicate this column"), nullptr, false, comp.columnCount < kColumnCount)) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    shape(duplicateColumn(comp, c), tr("Column duplicated"));
                }
                if (ImGui::MenuItem(tr("Move left"), nullptr, false, c > 0)) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    shape(moveColumn(comp, c, c - 1), tr("Column moved"));
                }
                if (ImGui::MenuItem(tr("Move right"), nullptr, false, c + 1 < comp.columnCount)) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    shape(moveColumn(comp, c, c + 1), tr("Column moved"));
                }
                ImGui::Separator();
                const bool columnOnAir = playsBehindTheView(engine_, -1, c);
                if (ImGui::MenuItem(tr("Remove this column"), nullptr, false, comp.columnCount > 1 && !columnOnAir)) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    shape(removeColumn(comp, c), tr("Column removed"));
                }
                explainWhyItStays(columnOnAir);
                ImGui::EndPopup();
            }
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::BeginDisabled(!playing);
            if (ImGui::Button("##columnStop", ImVec2(stopW, headerH))) {
                stopColumn(c);
            }
            {
                const ImVec2 a = ImGui::GetItemRectMin();
                const ImVec2 b = ImGui::GetItemRectMax();
                const float s = std::min(b.x - a.x, b.y - a.y) * 0.28f;
                const ImVec2 m((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
                ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(m.x - s, m.y - s), ImVec2(m.x + s, m.y + s), ImGui::GetColorU32(ImGuiCol_Text));
            }
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("%s", tr("Stops the clips of this column"));
            ImGui::PopID();
        }
        ImGui::TableSetColumnIndex(shownColumns + 1);
        ImGui::BeginDisabled(comp.columnCount >= kColumnCount);
        if (ImGui::Button("+##addColumnButton", ImVec2(ImGui::GetFrameHeight(), headerH))) {
            EditHistory::Transaction batch(history_, engine_.comp);
            insertColumn(comp, comp.columnCount);
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip(tr("Add a column at the end (up to %d)"), kColumnCount);

        if (layerStrip_.showComposition && !preparing) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, compH);
            ImGui::TableSetColumnIndex(0);
            drawCompositionStrip(compH);
        }

        for (int row = shownLayers - 1; row >= 0; --row) {
            Layer& layer = comp.layers[static_cast<size_t>(row)];
            const float foldedH = labelH + 4.0f * unit;
            const float thisRowH = layer.folded ? foldedH : rowH;
            const bool keptOnAir = preparing && engine_.layerKeptFromAir(row);
            ImGui::BeginDisabled(keptOnAir);
            ImGui::TableNextRow(ImGuiTableRowFlags_None, thisRowH);
            ImGui::TableSetColumnIndex(0);
            if (row == selectedLayer_) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ImGui::GetColorU32(ui::kSelectionBg));
            }
            drawLayerStrip(row, thisRowH);

            for (int c = 0; c < shownColumns; ++c) {
                ImGui::TableSetColumnIndex(c + 1);
                ImGui::PushID(row * 1000 + c);
                int clip = layer.cells[static_cast<size_t>(c)];
                bool active = layer.activeColumn == c;
                ImVec2 pos = ImGui::GetCursorScreenPos();
                ImVec2 size(cellW, layer.folded ? labelH + 2.0f * unit : cellH);
                if (c == 0) {
                    g_deckGridProbe.firstLeft = pos.x;
                    if (row < static_cast<int>(g_deckGridProbe.rowTop.size())) {
                        g_deckGridProbe.rowTop[static_cast<size_t>(row)] = pos.y;
                    }
                }
                if (c == shownColumns - 1) {
                    g_deckGridProbe.lastRight = std::max(g_deckGridProbe.lastRight, pos.x + size.x);
                }
                const bool clicked = ImGui::InvisibleButton("cell", size);
                const bool rangeClick = clicked && ImGui::GetIO().KeyShift;
                if (rangeClick) {
                    if (ImGui::GetIO().KeyCtrl) {
                        if (!cellSelection_.hasAnchor()) {
                            cellSelection_.set(selectedLayer_, selectedColumn_);
                        }
                        cellSelection_.toggle(row, c);
                    } else {
                        if (!cellSelection_.hasAnchor()) {
                            cellSelection_.set(selectedLayer_, selectedColumn_);
                        }
                        cellSelection_.extend(row, c);
                    }
                    selectedLayer_ = row;
                    selectedColumn_ = c;
                    cellBatch_.message.clear();
                }
                if (clip >= 0 && layer.transport[static_cast<size_t>(c)].mode == TriggerMode::Piano) {
                    if (ImGui::IsItemActivated() && !ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyShift) {
                        engine_.requestTrigger(row, c);
                        pianoLayer_ = row;
                        pianoColumn_ = c;
                        selectedLayer_ = row;
                        selectedColumn_ = c;
                        cellSelection_.set(row, c);
                    }
                    if (ImGui::IsItemDeactivated() && pianoLayer_ == row && pianoColumn_ == c) {
                        engine_.requestRelease(row, c);
                        pianoLayer_ = -1;
                        pianoColumn_ = -1;
                    }
                    if (clicked && ImGui::GetIO().KeyCtrl && !rangeClick) {
                        selectedLayer_ = row;
                        selectedColumn_ = c;
                        cellSelection_.set(row, c);
                    }
                } else if (clicked && !rangeClick) {
                    if (ImGui::GetIO().KeyCtrl) {
                        selectedLayer_ = row;
                        selectedColumn_ = c;
                        cellSelection_.set(row, c);
                    } else {
                        engine_.requestTrigger(row, c);
                        selectedLayer_ = row;
                        selectedColumn_ = c;
                        cellSelection_.set(row, c);
                    }
                }
                if (clip < 0 && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    quickSearchLayer_ = row;
                    quickSearchColumn_ = c;
                    quickSearchText_[0] = '\0';
                    ImGui::OpenPopup("##quickclip");
                }
                if (quickSearchLayer_ == row && quickSearchColumn_ == c) {
                    drawQuickClipSearch(layer, row, c);
                }
                bool hovered = ImGui::IsItemHovered();
                const std::string& cellNote = layer.notes[static_cast<size_t>(c)];
                if (hovered && !cellNote.empty() && !ImGui::IsMouseDown(ImGuiMouseButton_Left) && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
                    showHelpText(cellNote.c_str());
                } else if (hovered && !ImGui::IsMouseDown(ImGuiMouseButton_Left) && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
                    showHelpText(preparing && clip >= 0 ? tr("Chooses what starts with this deck. Nothing changes on air.") : clip >= 0 ? tr("Click to play. Ctrl+click to preview without playing. Shift+click selects a range, Ctrl+Shift+click adds one cell. Drag it to an empty cell to copy it, to a filled cell to swap both. Right click for more.") : tr("Empty cell. Drag a clip here, or double click to search for one."));
                }

                ImDrawList* draw = ImGui::GetWindowDrawList();
                ImVec2 max(pos.x + size.x, pos.y + size.y);
                if (clip >= 0) {
                    GLuint texture = (active && engine_.layerLive(row)) ? engine_.layerPreview(row) : clipThumbnailTexture(clip);
                    ImU32 tint = (active && !preparing && !engine_.layerLive(row)) ? IM_COL32(110, 110, 110, 255) : IM_COL32_WHITE;
                    const ImVec2 thumbMax = max;
                    const float barTop = max.y - labelH;
                    const float sourceAspect = engine_.height() > 0 ? static_cast<float>(engine_.width()) / static_cast<float>(engine_.height()) : 16.0f / 9.0f;
                    const float boxAspect = size.x / std::max(1.0f, thumbH);
                    ImVec2 uvMin(0.0f, 1.0f);
                    ImVec2 uvMax(1.0f, 0.0f);
                    if (boxAspect > sourceAspect * 1.001f) {
                        const float visible = sourceAspect / boxAspect;
                        uvMin.y = 0.5f + visible * 0.5f;
                        uvMax.y = 0.5f - visible * 0.5f;
                    } else if (boxAspect < sourceAspect / 1.001f) {
                        const float visible = boxAspect / sourceAspect;
                        uvMin.x = 0.5f - visible * 0.5f;
                        uvMax.x = 0.5f + visible * 0.5f;
                    }
                    draw->AddImage(ui::texId(texture), pos, thumbMax, uvMin, uvMax, tint);
                    if (layer.transport[static_cast<size_t>(c)].persistent) {
                        const ImVec2 pin(pos.x + 7.0f * unit, pos.y + 7.0f * unit);
                        draw->AddCircleFilled(pin, 4.0f * unit, IM_COL32(0, 0, 0, 180));
                        draw->AddCircleFilled(pin, 2.5f * unit, ImGui::GetColorU32(ui::kAccent));
                    }
                    if (active && layerStrip_.cellCountdown) {
                        drawCellCountdown(draw, layer, c, clip, ImVec2(max.x - 9.0f * unit, pos.y + 9.0f * unit), 6.0f * unit);
                    }
                    const int cellColor = layer.cellColors[static_cast<size_t>(c)];
                    const ImU32 barColor = cellColor > 0 ? cellPaletteColor(cellColor, 200) : (flat ? ImGui::GetColorU32(ImGuiCol_Button) : IM_COL32(0, 0, 0, 170));
                    draw->AddRectFilled(ImVec2(pos.x, barTop), max, barColor);
                    if (cellColor > 0) {
                        draw->AddRectFilled(pos, ImVec2(max.x, pos.y + 3.0f * unit), cellPaletteColor(cellColor, 255));
                    }
                    draw->PushClipRect(ImVec2(pos.x, barTop), max, true);
                    const std::string& cellLabel = layer.labelFor(static_cast<size_t>(c), library[static_cast<size_t>(clip)].name);
                    draw->AddText(ImVec2(pos.x + 5.0f * unit, barTop + (labelH - ImGui::GetFontSize()) * 0.5f), IM_COL32(235, 235, 235, 255), cellLabel.empty() ? library[static_cast<size_t>(clip)].name.c_str() : cellLabel.c_str());
                    draw->PopClipRect();
                } else {
                    draw->AddRectFilled(pos, max, flat ? IM_COL32(27, 26, 25, 255) : IM_COL32(19, 19, 22, 255));
                }
                if (clip >= 0 && library[static_cast<size_t>(clip)].missing) {
                    draw->AddRectFilled(pos, ImVec2(max.x, pos.y + labelH), IM_COL32(150, 40, 35, 220));
                    draw->PushClipRect(pos, max, true);
                    draw->AddText(ImVec2(pos.x + 5.0f * unit, pos.y + (labelH - ImGui::GetFontSize()) * 0.5f), IM_COL32(255, 235, 230, 255), tr("File missing"));
                    draw->PopClipRect();
                }
                if (!cellNote.empty()) {
                    const ImVec2 corner(max.x, pos.y);
                    draw->AddTriangleFilled(corner, ImVec2(corner.x - 12.0f * unit, corner.y), ImVec2(corner.x, corner.y + 12.0f * unit), IM_COL32(245, 200, 70, 255));
                }
                if (cellSelection_.size() >= 2 && cellSelection_.contains(row, c)) {
                    draw->AddRectFilled(pos, max, IM_COL32(90, 170, 255, 45));
                    draw->AddRect(ImVec2(pos.x + 1.0f, pos.y + 1.0f), ImVec2(max.x - 1.0f, max.y - 1.0f), IM_COL32(90, 170, 255, 255), 0.0f, 0, 2.0f);
                }
                if (row == selectedLayer_ && c == selectedColumn_) {
                    draw->AddTriangleFilled(pos, ImVec2(pos.x + 19.0f * unit, pos.y), ImVec2(pos.x, pos.y + 19.0f * unit), IM_COL32(0, 0, 0, 230));
                    draw->AddTriangleFilled(pos, ImVec2(pos.x + 14.0f * unit, pos.y), ImVec2(pos.x, pos.y + 14.0f * unit), ImGui::GetColorU32(ui::kAccentHover));
                }
                if (active) {
                    draw->AddRect(pos, max, ImGui::GetColorU32(preparing ? lit : flat ? ui::kAccentHover : ui::kAccent), 0.0f, 0, 2.5f * std::max(1.0f, unit));
                } else if (hovered) {
                    draw->AddRect(pos, max, IM_COL32(200, 200, 210, 255), 0.0f, 0, 1.5f);
                } else if (!flat) {
                    draw->AddRect(pos, max, IM_COL32(50, 50, 58, 255));
                }

                if (clip >= 0 && ImGui::BeginDragDropSource()) {
                    ImGui::SetDragDropPayload("NVJ_CLIP", &clip, sizeof(int));
                    dragCell_ = media::Cell{row, c};
                    const std::string& dragLabel = layer.labelFor(static_cast<size_t>(c), library[static_cast<size_t>(clip)].name);
                    ImGui::TextUnformatted(dragLabel.empty() ? library[static_cast<size_t>(clip)].name.c_str() : dragLabel.c_str());
                    ImGui::TextDisabled("%s", ImGui::GetIO().KeyShift ? tr("Move with its settings") : ImGui::GetIO().KeyCtrl ? tr("Copy the clip") : tr("Swaps with a filled cell. Ctrl copies, Shift moves with its settings."));
                    ImGui::EndDragDropSource();
                }
                if (ImGui::BeginDragDropTarget()) {
                    const bool insertZone = layer.cells[static_cast<size_t>(c)] >= 0 && ImGui::GetMousePos().x < pos.x + (max.x - pos.x) * 0.2f;
                    if (insertZone && ImGui::GetDragDropPayload() != nullptr && ImGui::GetDragDropPayload()->IsDataType("NVJ_CLIP")) {
                        draw->AddRectFilled(ImVec2(pos.x - 2.0f * unit, pos.y), ImVec2(pos.x + 2.0f * unit, max.y), ImGui::GetColorU32(ui::kAccent));
                    }
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_CLIP", insertZone ? ImGuiDragDropFlags_AcceptNoDrawDefaultRect : 0)) {
                        EditHistory::Transaction drop(history_, comp);
                        const bool room = !insertZone || pushCellsAside(row, c);
                        if (insertZone && room && dragCell_.layer == row && dragCell_.column >= c) {
                            ++dragCell_.column;
                        }
                        const bool fromCell = dragCell_.layer >= 0 && !(dragCell_.layer == row && dragCell_.column == c);
                        if (room && fromCell && ImGui::GetIO().KeyShift) {
                            media::CellSelection single;
                            single.set(dragCell_.layer, dragCell_.column);
                            media::CellSelection placed;
                            if (media::applyCellMove(comp.layers, single, row, c, false, &placed) > 0) {
                                cellSelection_ = placed;
                            } else {
                                toast(tr("A locked cell is in the way"));
                            }
                        } else if (room) {
                            const int dropped = *static_cast<const int*>(payload->Data);
                            const int present = layer.cells[static_cast<size_t>(c)];
                            const bool soundOnPicture = !insertZone && dropped >= 0 && dropped < static_cast<int>(library.size()) && present >= 0 && present < static_cast<int>(library.size()) && library[static_cast<size_t>(dropped)].kind == ClipKind::AudioFile && library[static_cast<size_t>(present)].kind == ClipKind::VideoFile;
                            if (refuseHeldCell(layer, c)) {
                                dragCell_ = media::Cell{-1, -1};
                            } else if (soundOnPicture) {
                                layer.cellAudio[static_cast<size_t>(c)] = dropped;
                                toast(std::string(tr("Sound attached: ")) + library[static_cast<size_t>(dropped)].name);
                            } else if (fromCell && !insertZone && present >= 0 && !ImGui::GetIO().KeyCtrl) {
                                swapDraggedCell(row, c);
                            } else if (!fromCell && !insertZone && present >= 0 && ImGui::GetIO().KeyAlt) {
                                replaceClipInCell(row, c, dropped);
                            } else if (dragCell_.layer != row || dragCell_.column != c) {
                                layer.setCell(static_cast<size_t>(c), dropped);
                            }
                        }
                        selectedLayer_ = row;
                        selectedColumn_ = c;
                    }
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_EFFECT")) {
                        dropEffectOnCell(row, c, *static_cast<const int*>(payload->Data));
                    }
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_EFFECT_PRESET")) {
                        const EffectPresetDrag drag = *static_cast<const EffectPresetDrag*>(payload->Data);
                        dropEffectOnCell(row, c, drag.effect, drag.name);
                    }
                    ImGui::EndDragDropTarget();
                }

                if (ImGui::BeginPopupContextItem("cellmenu")) {
                    if (ImGui::MenuItem(tr("Preview without playing"), nullptr, false, clip >= 0)) {
                        selectedLayer_ = row;
                        selectedColumn_ = c;
                    }
                    if (ImGui::MenuItem(tr("Rename..."), nullptr, false, clip >= 0)) {
                        renameCell_ = media::Cell{row, c};
                        const std::string& ownName = layer.labelFor(static_cast<size_t>(c), library[static_cast<size_t>(clip)].name);
                        utf::copyTo(cellName_, ownName.empty() ? library[static_cast<size_t>(clip)].name : ownName);
                        renameCellRequested_ = true;
                    }
                    if (ImGui::MenuItem(tr("Replace the clip..."), nullptr, false, clip >= 0 && !cellHeld(layer, c))) {
                        replaceCell_ = media::Cell{row, c};
                        replaceCellRequested_ = true;
                    }
                    ImGui::SetItemTooltip("%s", tr("Effects, trim, position and trigger settings of the cell stay."));
                    if (ImGui::BeginMenu(tr("Color"), clip >= 0)) {
                        const bool many = cellSelection_.size() >= 2 && cellSelection_.contains(row, c);
                        for (int k = 0; k < kCellColorCount; ++k) {
                            ImGui::PushID(k);
                            const ImVec2 swatch = ImGui::GetCursorScreenPos();
                            const float side = ImGui::GetTextLineHeight();
                            if (ImGui::Selectable("##swatch", layer.cellColors[static_cast<size_t>(c)] == k, ImGuiSelectableFlags_None, ImVec2(side * 8.0f, side))) {
                                EditHistory::Transaction batch(history_, comp);
                                if (many) {
                                    for (const media::Cell& cell : cellSelection_.cells()) {
                                        Layer& target = comp.layers[static_cast<size_t>(cell.layer)];
                                        if (target.cells[static_cast<size_t>(cell.column)] >= 0) {
                                            target.cellColors[static_cast<size_t>(cell.column)] = static_cast<std::uint8_t>(k);
                                        }
                                    }
                                } else {
                                    layer.cellColors[static_cast<size_t>(c)] = static_cast<std::uint8_t>(k);
                                }
                            }
                            ImDrawList* menuDraw = ImGui::GetWindowDrawList();
                            if (k > 0) {
                                menuDraw->AddRectFilled(ImVec2(swatch.x + 2.0f, swatch.y + 2.0f), ImVec2(swatch.x + side - 2.0f, swatch.y + side - 2.0f), cellPaletteColor(k, 255), 2.0f);
                            } else {
                                menuDraw->AddRect(ImVec2(swatch.x + 2.0f, swatch.y + 2.0f), ImVec2(swatch.x + side - 2.0f, swatch.y + side - 2.0f), IM_COL32(160, 160, 160, 255), 2.0f);
                            }
                            menuDraw->AddText(ImVec2(swatch.x + side + 6.0f, swatch.y), ImGui::GetColorU32(ImGuiCol_Text), tr(cellColorName(k)));
                            ImGui::PopID();
                        }
                        ImGui::Separator();
                        if (ImGui::MenuItem(tr("Same color for the whole layer"))) {
                            EditHistory::Transaction batch(history_, comp);
                            for (size_t k = 0; k < static_cast<size_t>(kColumnCount); ++k) {
                                if (layer.cells[k] >= 0) {
                                    layer.cellColors[k] = layer.cellColors[static_cast<size_t>(c)];
                                }
                            }
                        }
                        if (ImGui::MenuItem(tr("Same color for the whole column"))) {
                            EditHistory::Transaction batch(history_, comp);
                            const std::uint8_t color = layer.cellColors[static_cast<size_t>(c)];
                            for (Layer& other : comp.layers) {
                                if (other.cells[static_cast<size_t>(c)] >= 0) {
                                    other.cellColors[static_cast<size_t>(c)] = color;
                                }
                            }
                        }
                        if (many) {
                            ImGui::TextDisabled("%s", tr("Applies to all selected cells"));
                        }
                        ImGui::EndMenu();
                    }
                    {
                        const int sound = layer.cellAudio[static_cast<size_t>(c)];
                        if (sound >= 0 && sound < static_cast<int>(library.size())) {
                            const std::string soundLabel = std::string(tr("Remove attached sound")) + " (" + library[static_cast<size_t>(sound)].name + ")###removeCellAudio";
                            if (ImGui::MenuItem(soundLabel.c_str())) {
                                layer.cellAudio[static_cast<size_t>(c)] = -1;
                            }
                            ImGui::SetItemTooltip("%s", tr("The video plays its own sound and its own length again."));
                        } else if (clip >= 0 && clip < static_cast<int>(library.size()) && library[static_cast<size_t>(clip)].kind == ClipKind::VideoFile) {
                            ImGui::TextDisabled("%s", tr("Drag a sound file onto this cell to play it with the video"));
                        }
                    }
                    if (ImGui::BeginMenu(tr("Fit"), clip >= 0)) {
                        const bool manyFit = cellSelection_.size() >= 2 && cellSelection_.contains(row, c);
                        for (int f = 0; f < kFitModeCount; ++f) {
                            if (ImGui::MenuItem(tr(fitModeLabel(f)), nullptr, static_cast<int>(layer.clipTransform[static_cast<size_t>(c)].fit) == f)) {
                                EditHistory::Transaction batch(history_, comp);
                                if (manyFit) {
                                    for (const media::Cell& cell : cellSelection_.cells()) {
                                        Layer& target = comp.layers[static_cast<size_t>(cell.layer)];
                                        if (target.cells[static_cast<size_t>(cell.column)] >= 0) {
                                            target.clipTransform[static_cast<size_t>(cell.column)].fit = static_cast<FitMode>(f);
                                        }
                                    }
                                } else {
                                    layer.clipTransform[static_cast<size_t>(c)].fit = static_cast<FitMode>(f);
                                }
                            }
                        }
                        if (manyFit) {
                            ImGui::TextDisabled("%s", tr("Applies to all selected cells"));
                        }
                        ImGui::EndMenu();
                    }
                    if (ImGui::IsWindowAppearing()) {
                        utf::copyTo(cellNote_, layer.notes[static_cast<size_t>(c)]);
                    }
                    ImGui::TextUnformatted(tr("Your note"));
                    if (ImGui::InputTextMultiline("##cellNote", cellNote_, sizeof(cellNote_), ImVec2(ui::px(240.0f), ui::px(54.0f))) ) {
                        std::string note = cellNote_;
                        clampCellNote(note);
                        layer.notes[static_cast<size_t>(c)] = note;
                    }
                    ImGui::SetItemTooltip("%s", tr("A note for this cell, for example what to do when it plays. It shows when the mouse rests on the cell."));
                    if (ImGui::BeginMenu(tr("Save this cell"), clip >= 0)) {
                        ImGui::SetNextItemWidth(ui::px(200.0f));
                        if (ImGui::IsWindowAppearing()) {
                            utf::copyTo(savedName_, library[static_cast<size_t>(clip)].name);
                            for (char& ch : savedName_) {
                                if (ch == ':' || ch == '/' || ch == '\\' || ch == '*' || ch == '?' || ch == '"' || ch == '<' || ch == '>' || ch == '|') {
                                    ch = ' ';
                                }
                            }
                        }
                        const bool enter = ImGui::InputText("##saveCellName", savedName_, sizeof(savedName_), ImGuiInputTextFlags_EnterReturnsTrue);
                        ImGui::SameLine();
                        if (ImGui::Button(tr("Save")) || enter) {
                            std::string error;
                            if (cellfile::saveCell(cellfile::cellsFolder(), savedName_, layer, c, error)) {
                                toast(std::string(tr("Cell saved: ")) + savedName_);
                                ImGui::CloseCurrentPopup();
                            } else {
                                warn(trMessage(error));
                            }
                        }
                        ImGui::EndMenu();
                    }
                    if (ImGui::BeginMenu(tr("Load a saved cell"), !cellHeld(layer, c))) {
                        const std::vector<std::string> saved = cellfile::listSaved(cellfile::cellsFolder(), ".nyxcell");
                        if (saved.empty()) {
                            ImGui::TextDisabled("%s", tr("No saved cells yet"));
                        }
                        for (const std::string& name : saved) {
                            if (ImGui::MenuItem(name.c_str())) {
                                EditHistory::Transaction batch(history_, comp);
                                std::string error;
                                if (!cellfile::loadCell(cellfile::cellsFolder(), name, layer, c, error)) {
                                    warn(trMessage(error));
                                }
                            }
                        }
                        ImGui::EndMenu();
                    }
                    const bool cellIsLocked = cellLocked(layer, c);
                    if (ImGui::MenuItem(tr("Lock this cell"), nullptr, cellIsLocked, clip >= 0)) {
                        EditHistory::Transaction batch(history_, comp);
                        setCellLocked(layer, c, !cellIsLocked);
                    }
                    ImGui::SetItemTooltip("%s", tr("A locked cell cannot be cleared, replaced, moved or pasted over. It still plays."));
                    if (ImGui::MenuItem(tr("Clear cell"), nullptr, false, clip >= 0 && !(active && layer.locked) && !cellIsLocked)) {
                        layer.setCell(static_cast<size_t>(c), -1);
                        if (active && !preparing) {
                            layer.activeColumn = -1;
                        }
                    }
                    if (ImGui::MenuItem(tr("Insert an empty cell here"), nullptr, false, clip >= 0)) {
                        EditHistory::Transaction batch(history_, comp);
                        pushCellsAside(row, c);
                    }
                    ImGui::Separator();
                    {
                        const bool many = cellSelection_.size() >= 2 && cellSelection_.contains(row, c);
                        const auto pick = [&]() {
                            selectedLayer_ = row;
                            selectedColumn_ = c;
                            if (!many) {
                                cellSelection_.set(row, c);
                            }
                        };
                        if (ImGui::MenuItem(tr("Cut"), shortcuts::format(shortcuts_.get(shortcuts::Action::Cut)).c_str(), false, many || (clip >= 0 && !cellIsLocked))) {
                            pick();
                            cutSelection();
                        }
                        if (ImGui::MenuItem(many ? tr("Copy") : tr("Copy cell"), shortcuts::format(shortcuts_.get(shortcuts::Action::Copy)).c_str(), false, many || clip >= 0)) {
                            pick();
                            copySelection();
                        }
                        const editclip::Kind copied = clipboardKind();
                        if (ImGui::MenuItem(copied == editclip::Kind::Cells ? tr("Paste") : tr("Paste cell"), shortcuts::format(shortcuts_.get(shortcuts::Action::Paste)).c_str(), false, copied == editclip::Kind::Cell || copied == editclip::Kind::Cells)) {
                            selectedLayer_ = row;
                            selectedColumn_ = c;
                            pasteSelection();
                        }
                        if (many && ImGui::MenuItem(tr("Clear the selected cells"), shortcuts::format(shortcuts_.get(shortcuts::Action::ClearCells)).c_str())) {
                            clearSelection();
                        }
                    }
                    if (ImGui::MenuItem(tr("Paste a picture from the clipboard"), nullptr, false, clip < 0)) {
                        pastePictureIntoCell(row, c);
                    }
                    if (ImGui::MenuItem(tr("Render this clip to a video file..."), nullptr, false, clip >= 0)) {
                        renderClipToFile(row, c);
                    }
                    drawThumbnailMenu(clip, row);
                    if (clip >= 0 && !library[static_cast<size_t>(clip)].path.empty()) {
                        if (ImGui::MenuItem(tr("Show the file in its folder"))) {
                            revealClipFile(clip);
                        }
                    }
                    ImGui::Separator();
                    if (ImGui::BeginMenu(tr("Assign clip"), !cellHeld(layer, c))) {
                        for (int i = 0; i < static_cast<int>(library.size()); ++i) {
                            if (ImGui::MenuItem(library[static_cast<size_t>(i)].name.c_str(), nullptr, clip == i)) {
                                layer.setCell(static_cast<size_t>(c), i);
                            }
                        }
                        ImGui::EndMenu();
                    }
                    ImGui::EndPopup();
                }
                ImGui::PopID();
            }
            ImGui::EndDisabled();
        }
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::BeginDisabled(comp.layerCount >= kLayerCount);
        if (ImGui::SmallButton(trId("+ Layer", "addLayerButton"))) {
            EditHistory::Transaction batch(history_, engine_.comp);
            if (insertLayer(comp, comp.layerCount)) {
                selectedLayer_ = comp.layerCount - 1;
            }
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip(tr("Add a layer on top (up to %d)"), kLayerCount);
        ImGui::EndTable();
        if (preparing) {
            const ImVec2 low = ImGui::GetItemRectMin();
            const ImVec2 high = ImGui::GetItemRectMax();
            const float out = ui::px(2.0f);
            ImGui::GetWindowDrawList()->AddRect(ImVec2(low.x - out, low.y - out), ImVec2(high.x + out, high.y + out), ImGui::GetColorU32(ui::kPrepare), 0.0f, 0, ui::px(2.0f));
        }
    }
    drawCellBatchBar();
    drawCellRename();
    drawClipReplace();
    preparedView.reset();
    drawImportProgress();
    drawTransportBar();
    ImGui::End();
}

void App::drawOutput() {
    ImGui::Begin(trId("Output", "output"));
    ImVec2 avail = ImGui::GetContentRegionAvail();
    avail.y -= ImGui::GetTextLineHeightWithSpacing();
    if (avail.x > 8.0f && avail.y > 8.0f && engine_.livePicture()) {
        const float aspect = static_cast<float>(engine_.width()) / static_cast<float>(engine_.height());
        ImVec2 size = avail;
        if (size.x / size.y > aspect) {
            size.x = size.y * aspect;
        } else {
            size.y = size.x / aspect;
        }
        ImVec2 cursor = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(cursor.x + (avail.x - size.x) * 0.5f, cursor.y + (avail.y - size.y) * 0.5f));
        ImGui::Image(ui::texId(engine_.livePicture()), size, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        drawStillInset(ImGui::GetItemRectMin(), size);
    }
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetTextLineHeightWithSpacing() - ImGui::GetStyle().WindowPadding.y * 0.5f);
    if (frameRateShown_) {
        ImGui::TextDisabled("%d x %d   %.0f FPS   %.0f BPM", engine_.width(), engine_.height(), ImGui::GetIO().Framerate, engine_.comp.bpm);
    } else {
        ImGui::TextDisabled("%d x %d   %.0f BPM", engine_.width(), engine_.height(), engine_.comp.bpm);
    }
    if (spout_.active()) {
        ImGui::SameLine();
        ImGui::TextColored(ui::kAccent, "Spout");
    }
    ImGui::End();
}

void App::drawQuickClipSearch(Layer& layer, int row, int column) {
    if (!ImGui::BeginPopup("##quickclip")) {
        quickSearchLayer_ = -1;
        quickSearchColumn_ = -1;
        return;
    }
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(ui::px(260.0f));
    const bool entered = ImGui::InputTextWithHint("##quickclipsearch", tr("Search a clip"), quickSearchText_, sizeof(quickSearchText_), ImGuiInputTextFlags_EnterReturnsTrue);
    std::string needle = quickSearchText_;
    std::transform(needle.begin(), needle.end(), needle.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    const std::vector<ClipDef>& library = clipLibrary();
    int first = -1;
    int shown = 0;
    ImGui::BeginChild("##quickcliplist", ImVec2(ui::px(260.0f), ui::px(220.0f)));
    for (int i = 0; i < static_cast<int>(library.size()) && shown < 60; ++i) {
        std::string lowered = library[static_cast<size_t>(i)].name;
        std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        if (!needle.empty() && lowered.find(needle) == std::string::npos) {
            continue;
        }
        if (first < 0) {
            first = i;
        }
        ++shown;
        if (ImGui::Selectable(library[static_cast<size_t>(i)].name.c_str()) && !cellLocked(layer, column)) {
            first = i;
            history_.checkpoint(engine_.comp);
            layer.setCell(static_cast<size_t>(column), i);
            selectedLayer_ = row;
            selectedColumn_ = column;
            ImGui::CloseCurrentPopup();
        }
    }
    if (shown == 0) {
        ImGui::TextDisabled("%s", tr("No clip matches"));
    }
    ImGui::EndChild();
    if (entered && first >= 0 && !cellLocked(layer, column)) {
        history_.checkpoint(engine_.comp);
        layer.setCell(static_cast<size_t>(column), first);
        selectedLayer_ = row;
        selectedColumn_ = column;
        ImGui::CloseCurrentPopup();
    }
    ImGui::TextDisabled("%s", tr("Enter takes the first clip in the list"));
    ImGui::EndPopup();
}

void App::drawPreview() {
    if (!ImGui::Begin(trId("Preview", "preview"))) {
        ImGui::End();
        return;
    }
    if (engine_.preparedDeck() >= 0 && prepareUi_.wholeDeck && engine_.previewEffect() < 0) {
        drawPreparedPreview();
        ImGui::End();
        return;
    }
    const PreparedDeckScope preparedView(engine_);
    selectedLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    selectedColumn_ = std::clamp(selectedColumn_, 0, kColumnCount - 1);
    const Layer& layer = engine_.comp.layers[static_cast<size_t>(selectedLayer_)];
    const int clip = layer.cells[static_cast<size_t>(selectedColumn_)];
    const bool live = layer.activeColumn == selectedColumn_ && engine_.layerLive(selectedLayer_);
    GLuint texture = 0;
    const int previewEffect = engine_.previewEffect();
    if (previewEffect >= 0) {
        texture = engine_.previewTexture();
        if (!texture) {
            texture = engine_.outputTexture();
        }
    } else if (live) {
        texture = engine_.layerPreview(selectedLayer_);
    } else if (clip >= 0) {
        engine_.requestPreview(selectedLayer_, selectedColumn_);
        texture = engine_.previewTexture();
        if (!texture) {
            texture = clipThumbnailTexture(clip);
        }
    }

    ImVec2 avail = ImGui::GetContentRegionAvail();
    avail.y -= ImGui::GetTextLineHeightWithSpacing();
    if (texture && avail.x > 8.0f && avail.y > 8.0f) {
        const float aspect = static_cast<float>(engine_.width()) / static_cast<float>(std::max(1, engine_.height()));
        ImVec2 size = avail;
        if (size.x / size.y > aspect) {
            size.x = size.y * aspect;
        } else {
            size.y = size.x / aspect;
        }
        ImVec2 cursor = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(cursor.x + (avail.x - size.x) * 0.5f, cursor.y + (avail.y - size.y) * 0.5f));
        ImGui::Image(ui::texId(texture), size, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        drawTransformGizmo(ImGui::GetItemRectMin(), size);
    }
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetTextLineHeightWithSpacing() - ImGui::GetStyle().WindowPadding.y * 0.5f);
    if (previewEffect >= 0 && previewEffect < static_cast<int>(effectLibrary().size())) {
        ImGui::TextColored(ui::kAccent, "%s: %s", tr("Effect preview"), effectLibrary()[static_cast<size_t>(previewEffect)].name.c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Stop the effect preview"))) {
            engine_.setPreviewEffect(-1);
        }
        ImGui::End();
        return;
    }
    const std::vector<ClipDef>& library = clipLibrary();
    std::string label = ui::cellLabel(selectedLayer_, selectedColumn_);
    if (clip >= 0) {
        label += "   " + library[static_cast<size_t>(clip)].name;
    }
    if (clip >= 0) {
        if (live) {
            ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_CheckMark), "%s", tr("Live"));
        } else {
            ImGui::TextColored(ImVec4(0.55f, 0.85f, 1.0f, 1.0f), "%s", tr("Preview"));
            ImGui::SameLine();
            if (!engine_.viewingPreparedDeck() && ImGui::SmallButton(tr("Play now"))) {
                engine_.trigger(selectedLayer_, selectedColumn_);
            }
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(96.0f));
        const char* gizmoLabels[3] = {tr("Gizmo off"), tr("Clip gizmo"), tr("Layer gizmo")};
        gizmo_.mode = std::clamp(gizmo_.mode, 0, 2);
        if (ui::beginCombo("##previewGizmo", gizmoLabels[gizmo_.mode])) {
            for (int m = 0; m < 3; ++m) {
                if (ImGui::Selectable(gizmoLabels[m], gizmo_.mode == m)) {
                    gizmo_.mode = m;
                    gizmo_.op = 0;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Move, scale, turn and set the anchor of the clip or the layer by dragging in the picture. Shift snaps the rotation, a double-click on the picture resets."));
        ImGui::SameLine();
    }
    if (engine_.viewingPreparedDeck()) {
        ImGui::Checkbox(trId("Show the whole deck", "previewWholeDeck"), &prepareUi_.wholeDeck);
        ImGui::SameLine();
    }
    ImGui::TextDisabled("%s", label.c_str());
    ImGui::End();
}

}

namespace nvj {

void App::dropEffectOnCell(int layerIndex, int column, int effect, const char* preset) {
    if (layerIndex < 0 || layerIndex >= kLayerCount || column < 0 || column >= kColumnCount || effect < 0 || effect >= static_cast<int>(effectLibrary().size())) {
        return;
    }
    Layer& layer = engine_.comp.layers[static_cast<size_t>(layerIndex)];
    EditHistory::Transaction batch(history_, engine_.comp);
    if (layer.cells[static_cast<size_t>(column)] < 0) {
        if (layer.locked) {
            toast(tr("This layer is locked"));
            return;
        }
        const int effectClip = clipIndexByName(routing::sourceName(routing::Source{routing::SourceKind::Below, 0, false}));
        if (effectClip < 0) {
            return;
        }
        layer.setCell(static_cast<size_t>(column), effectClip);
        layer.transport[static_cast<size_t>(column)].blend = BlendNormal;
    }
    ClipChain& chain = layer.clipFx[static_cast<size_t>(column)];
    size_t free = chain.size();
    for (size_t i = 0; i < chain.size(); ++i) {
        if (chain[i].effect < 0) {
            free = i;
            break;
        }
    }
    if (free >= chain.size() && !chain.grow()) {
        toast(tr("All effect slots are in use"));
        return;
    }
    if (free >= chain.size()) {
        free = chain.size() - 1;
    }
    if (preset == nullptr || !loadEffectPreset(chain[free], effect, preset)) {
        setEffect(chain[free], effect);
    }
    if (ImGui::GetIO().KeyAlt) {
        chain[free].opacity = 0.0f;
    }
    selectedLayer_ = layerIndex;
    selectedColumn_ = column;
    toast(std::string(tr("Clip effect added: ")) + effectLibrary()[static_cast<size_t>(effect)].name);
}

}
