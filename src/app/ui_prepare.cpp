#include "app/app.hpp"

#include "app/prepared_scope.hpp"
#include "app/ui_common.hpp"
#include "core/composition_shape.hpp"
#include "core/deck_view.hpp"
#include "core/i18n.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <string>

namespace nvj {

bool playsBehindTheView(const Engine& engine, int layer, int column) {
    const Composition& comp = engine.comp;
    for (int d = 0; d < kDeckCount && engine.viewingPreparedDeck(); ++d) {
        const std::array<Layer, kLayerCount>& layers = d == comp.activeDeck ? comp.layers : comp.decks[static_cast<size_t>(d)].layers;
        for (int l = 0; l < kLayerCount; ++l) {
            const Layer& own = layers[static_cast<size_t>(l)];
            const int active = own.activeColumn;
            const bool meant = (layer < 0 || layer == l) && (column < 0 || column == active) && active >= 0 && active < kColumnCount;
            if (meant && (d != comp.activeDeck || engine.layerKeptFromAir(l)) && own.cells[static_cast<size_t>(active)] >= 0 && engine.clipOnAir(own.cells[static_cast<size_t>(active)])) {
                return true;
            }
        }
    }
    return false;
}

void explainWhyItStays(bool playsOnAir) {
    if (playsOnAir) {
        ImGui::SetItemTooltip("%s", tr("A clip on air plays there. Columns and layers belong to all decks, so removing it would stop that clip."));
    }
}

int App::deckToPrepare(int direction) const {
    const Composition& comp = engine_.comp;
    const int from = engine_.preparedDeck() >= 0 ? engine_.preparedDeck() : comp.activeDeck;
    int deck = from;
    for (int i = 0; i < kDeckCount; ++i) {
        deck = nextUsedDeck(comp, deck, direction);
        if (deck != from && deckCanBeViewed(comp, deck)) {
            return deck;
        }
    }
    return -1;
}

void App::prepareDeckNumber(int index) {
    Composition& comp = engine_.comp;
    const int before = engine_.preparedDeck();
    if (index == before) {
        return;
    }
    if (index >= 0 && !deckCanBeViewed(comp, index)) {
        toast(tr("The deck is empty"));
        return;
    }
    history_.checkpoint(comp);
    const int next = upcomingDj();
    if (index >= 0 && next >= 0 && comp.lineup.entries[static_cast<size_t>(next)].deck == index) {
        prepareStartColumn(comp.decks[static_cast<size_t>(index)], comp.lineup.entries[static_cast<size_t>(next)].column);
    }
    if (!engine_.prepareDeck(index)) {
        return;
    }
    cellSelection_.clear();
    pianoLayer_ = -1;
    pianoColumn_ = -1;
    if (before < 0) {
        prepareUi_.airLayer = selectedLayer_;
        prepareUi_.airColumn = selectedColumn_;
        prepareUi_.wholeDeck = true;
    } else if (index < 0) {
        selectedLayer_ = prepareUi_.airLayer;
        selectedColumn_ = prepareUi_.airColumn;
    }
    lineUpRun_.shownAt = -10.0;
}

void App::toggleDeckPreparing() {
    if (engine_.preparedDeck() >= 0) {
        prepareDeckNumber(-1);
        return;
    }
    const Composition& comp = engine_.comp;
    const int next = upcomingDj();
    int deck = next >= 0 ? comp.lineup.entries[static_cast<size_t>(next)].deck : -1;
    if (!deckCanBeViewed(comp, deck)) {
        deck = deckToPrepare(1);
    }
    if (deck < 0) {
        deck = (comp.activeDeck + 1) % kDeckCount;
        history_.checkpoint(comp);
        engine_.clearDeck(deck);
    }
    prepareDeckNumber(deck);
}

void App::takeDeckOnAir() {
    const int deck = engine_.preparedDeck();
    if (deck < 0) {
        return;
    }
    const int next = upcomingDj();
    if (next >= 0 && engine_.comp.lineup.entries[static_cast<size_t>(next)].deck == deck) {
        nextDj();
        return;
    }
    engine_.takePreparedDeck();
}

void App::pickDeckTab(int index) {
    Composition& comp = engine_.comp;
    if (engine_.preparedDeck() < 0) {
        engine_.requestSwitchDeck(index);
        return;
    }
    if (index == comp.activeDeck) {
        prepareDeckNumber(-1);
        return;
    }
    if (index >= 0 && index < kDeckCount && !comp.deckUsed[static_cast<size_t>(index)]) {
        history_.checkpoint(comp);
        engine_.clearDeck(index);
    }
    prepareDeckNumber(index);
}

void App::moveDeckTo(int from, int to) {
    Composition& comp = engine_.comp;
    history_.checkpoint(comp);
    if (moveDeck(comp, from, to)) {
        followShapeChange();
    }
}

void App::insertDeckAt(int index) {
    Composition& comp = engine_.comp;
    history_.checkpoint(comp);
    if (insertDeck(comp, index)) {
        followShapeChange();
    }
}

void App::drawPrepareBanner() {
    const int deck = engine_.preparedDeck();
    if (deck < 0) {
        return;
    }
    const Composition& comp = engine_.comp;
    const int next = upcomingDj();
    const bool forDj = next >= 0 && comp.lineup.entries[static_cast<size_t>(next)].deck == deck;
    const std::string take = engine_.takingDeck() || engine_.quantizer().pendingDeck() == deck ? std::string(tr("Waiting")) : forDj ? std::string(tr("Next DJ")) + ": " + comp.lineup.entries[static_cast<size_t>(next)].name : std::string(tr("Take on air"));
    const std::string prepared = std::string(tr("PREPARING")) + "  " + deckDisplayName(comp, deck);
    const std::string air = std::string(tr("ON AIR")) + "  " + deckDisplayName(comp, comp.activeDeck);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float buttons = ImGui::CalcTextSize(take.c_str()).x + ImGui::CalcTextSize(tr("Done")).x + style.FramePadding.x * 4.0f + style.ItemSpacing.x * 3.0f;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float labels = ImGui::CalcTextSize(prepared.c_str()).x + ImGui::CalcTextSize(air.c_str()).x + ui::px(50.0f);
    const bool twoRows = labels + buttons > width;
    const float pad = ui::px(3.0f);
    const float height = ImGui::GetFrameHeight() * (twoRows ? 2.0f : 1.0f) + pad * 2.0f + (twoRows ? style.ItemSpacing.y : 0.0f);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at, ImVec2(at.x + width, at.y + height), ImGui::GetColorU32(ui::kPrepareDim));
    draw->AddRectFilled(at, ImVec2(at.x + ui::px(4.0f), at.y + height), ImGui::GetColorU32(ui::kPrepare));
    ImGui::SetCursorScreenPos(ImVec2(at.x + ui::px(12.0f), at.y + pad));
    ImGui::BeginGroup();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ui::kPrepareText, "%s", prepared.c_str());
    ImGui::SameLine(0.0f, ui::px(20.0f));
    ImGui::TextColored(ui::kOnAir, "%s", air.c_str());
    if (!twoRows) {
        ImGui::SameLine(std::max(width - buttons, ImGui::GetCursorPosX()));
    }
    const bool waiting = engine_.takingDeck() || engine_.quantizer().pendingDeck() == deck || lineUpRun_.wanted != 0;
    ImGui::BeginDisabled(waiting);
    if (ui::accentButton((take + "###takeDeck").c_str(), true)) {
        takeDeckOnAir();
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", shortcuts::format(shortcuts_.get(shortcuts::Action::TakeDeck)).c_str());
    ImGui::SameLine();
    if (ImGui::Button(trId("Done", "prepareDone"))) {
        prepareDeckNumber(-1);
    }
    ImGui::SetItemTooltip("%s", tr("Goes back to the deck on air. Everything you changed stays in the prepared deck."));
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + height + style.ItemSpacing.y));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

void App::drawPreparedHint() {
    if (engine_.viewingPreparedDeck()) {
        ImGui::TextColored(ui::kPrepareText, "%s  %s", tr("PREPARING"), deckDisplayName(engine_.comp, engine_.comp.activeDeck).c_str());
    }
}

void App::drawPreparedPreview() {
    const int deck = engine_.preparedDeck();
    engine_.requestPreparedPicture();
    const GLuint texture = engine_.preparedPicture();
    ImVec2 room = ImGui::GetContentRegionAvail();
    room.y -= ImGui::GetFrameHeightWithSpacing();
    if (room.x > 8.0f && room.y > 8.0f) {
        const float aspect = static_cast<float>(engine_.width()) / static_cast<float>(std::max(1, engine_.height()));
        ImVec2 size = room;
        if (size.x / size.y > aspect) {
            size.x = size.y * aspect;
        } else {
            size.y = size.x / aspect;
        }
        const ImVec2 cursor = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(cursor.x + (room.x - size.x) * 0.5f, cursor.y + (room.y - size.y) * 0.5f));
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        if (texture != 0) {
            ImGui::Image(ui::texId(texture), size, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        } else {
            ImGui::Dummy(size);
            draw->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), IM_COL32(12, 12, 14, 255));
        }
        draw->AddRect(at, ImVec2(at.x + size.x, at.y + size.y), ImGui::GetColorU32(ui::kPrepare), 0.0f, 0, 2.0f);
        ImGui::SetCursorPos(ImVec2(cursor.x, cursor.y + room.y));
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ui::kPrepareText, "%s  %s", tr("PREPARING"), deckDisplayName(engine_.comp, deck).c_str());
    ImGui::SameLine();
    ImGui::Checkbox(trId("Show the whole deck", "previewWholeDeck"), &prepareUi_.wholeDeck);
}

}
