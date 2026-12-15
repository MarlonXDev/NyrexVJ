#pragma once

#include "core/composition.hpp"

#include <string>
#include <vector>

namespace nvj {

constexpr size_t kMaxDeckColors = kDeckCount;

bool insertLayer(Composition& comp, int at);
bool duplicateLayer(Composition& comp, int at);
bool removeLayer(Composition& comp, int at);
bool moveLayer(Composition& comp, int from, int to);

bool insertColumn(Composition& comp, int at);
bool duplicateColumn(Composition& comp, int at);
bool removeColumn(Composition& comp, int at);
bool moveColumn(Composition& comp, int from, int to);
int stepFilledColumn(const Composition& comp, int from, int direction);

int usedLayerSpan(const Composition& comp);
int usedColumnSpan(const Composition& comp);
void clampShape(Composition& comp);

std::string renumberLayerTarget(const std::string& target, const std::vector<int>& map);

struct LayerOrderWatch {
    std::vector<std::uint32_t> previous;
    std::uint32_t next = 1;
};

std::vector<int> followLayerOrder(Composition& comp, LayerOrderWatch& watch);

bool insertDeck(Composition& comp, int at);
bool moveDeck(Composition& comp, int from, int to);
bool importDeck(Composition& comp, const Composition& other, int fromDeck, int toDeck);

}
