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

struct CellMove {
    int fromLayer = 0;
    int fromColumn = 0;
    int toLayer = 0;
    int toColumn = 0;
};

struct ShapeChange {
    std::vector<int> layers;
    std::vector<int> columns;
    std::vector<CellMove> cells;
    bool empty() const { return layers.empty() && columns.empty() && cells.empty(); }
};

struct ShapeWatch {
    bool ready = false;
    ShapeOrder order;
    int deck = -1;
    std::array<CellIds, kLayerCount> cells{};
};

ShapeChange followShape(const Composition& comp, ShapeWatch& watch);
int movedIndex(const std::vector<int>& map, int index);
std::string renumberTarget(const std::string& target, const ShapeChange& change);
void restoreShapeOrder(Composition& comp, const ShapeOrder& order);
int layerAfter(const ShapeOrder& before, const ShapeOrder& after, int layer);
int columnAfter(const ShapeOrder& before, const ShapeOrder& after, int column);
int deckAfter(const ShapeOrder& before, const ShapeOrder& after, int deck);

bool insertDeck(Composition& comp, int at);
bool moveDeck(Composition& comp, int from, int to);
bool importDeck(Composition& comp, const Composition& other, int fromDeck, int toDeck);
void startFirstColumn(std::array<Layer, kLayerCount>& layers);

}
