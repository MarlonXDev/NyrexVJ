#pragma once

#include "core/composition.hpp"

#include <utility>
#include <vector>

namespace nvj {

struct DeckView {
    int air = -1;
    ShapeOrder order;
    std::vector<KeptLayer> kept;
    std::vector<std::pair<int, Layer>> guarded;

    bool on() const { return air >= 0; }
};

bool deckCanBeViewed(const Composition& comp, int deck);
bool openDeckView(Composition& comp, int deck, DeckView& view);
void closeDeckView(Composition& comp, DeckView& view);

int movedDeckIndex(int deck, int from, int to);
int insertedDeckIndex(int deck, int at);

}
