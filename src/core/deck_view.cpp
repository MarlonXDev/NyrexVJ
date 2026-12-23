#include "core/deck_view.hpp"

#include "core/composition_shape.hpp"

#include <utility>

namespace nvj {

namespace {

void swapDeck(Composition& comp, DeckData& deck) {
    std::swap(comp.master, deck.master);
    std::swap(comp.groups, deck.groups);
    for (size_t i = 0; i < comp.layers.size(); ++i) {
        std::swap(comp.layers[i], deck.layers[i]);
    }
}

}

bool deckCanBeViewed(const Composition& comp, int deck) {
    return deck >= 0 && deck < kDeckCount && deck != comp.activeDeck && comp.deckUsed[static_cast<size_t>(deck)];
}

bool openDeckView(Composition& comp, int deck, DeckView& view) {
    if (view.on() || !deckCanBeViewed(comp, deck)) {
        return false;
    }
    view.air = comp.activeDeck;
    view.order = comp.order;
    view.guarded.clear();
    for (int l = 0; l < kLayerCount; ++l) {
        if (comp.keptHome[static_cast<size_t>(l)] == deck) {
            view.guarded.emplace_back(l, comp.layers[static_cast<size_t>(l)]);
        }
    }
    view.kept = releaseKeptLayers(comp);
    swapDeck(comp, comp.decks[static_cast<size_t>(view.air)]);
    swapDeck(comp, comp.decks[static_cast<size_t>(deck)]);
    comp.activeDeck = deck;
    return true;
}

void closeDeckView(Composition& comp, DeckView& view) {
    if (!view.on()) {
        return;
    }
    swapDeck(comp, comp.decks[static_cast<size_t>(comp.activeDeck)]);
    swapDeck(comp, comp.decks[static_cast<size_t>(view.air)]);
    comp.activeDeck = view.air;
    const bool moved = !(view.order == comp.order);
    if (moved) {
        for (KeptLayer& item : view.kept) {
            item.layer = layerAfter(view.order, comp.order, item.layer);
        }
    }
    returnKeptLayers(comp, view.kept);
    for (auto& [layer, saved] : view.guarded) {
        const int place = moved ? layerAfter(view.order, comp.order, layer) : layer;
        if (!moved && place >= 0 && place < kLayerCount) {
            comp.layers[static_cast<size_t>(place)] = std::move(saved);
        }
    }
    view = DeckView{};
}

int movedDeckIndex(int deck, int from, int to) {
    if (deck < 0) {
        return deck;
    }
    if (deck == from) {
        return to;
    }
    if (from < to) {
        return deck > from && deck <= to ? deck - 1 : deck;
    }
    return deck >= to && deck < from ? deck + 1 : deck;
}

int insertedDeckIndex(int deck, int at) {
    return deck >= at ? deck + 1 : deck;
}

}
