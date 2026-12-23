#pragma once

#include "core/composition.hpp"

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace nvj::editclip {

constexpr int kVersion = 1;
constexpr size_t kMaxBytes = 8u * 1024u * 1024u;

enum class Kind {
    None,
    Cell,
    Effect,
    Layer,
    Chain,
    Cells
};

struct GridCell {
    int layer = 0;
    int column = 0;
    CellData data;
};

struct PasteResult {
    size_t placed = 0;
    size_t locked = 0;
    size_t outside = 0;
    std::vector<std::pair<int, int>> cells;
};

struct Pasted {
    Kind kind = Kind::None;
    Layer layer;
    EffectSlot effect;
    EffectChain chain{};
    std::vector<GridCell> cells;
    std::vector<std::string> warnings;
    std::string error;
    bool ok() const { return kind != Kind::None && error.empty(); }
};

std::string copyCell(const Layer& layer, size_t column);
std::string copyCells(const std::array<Layer, kLayerCount>& layers, const std::vector<std::pair<int, int>>& cells);
std::string copyEffect(const EffectSlot& slot);
std::string copyLayer(const Layer& layer);
std::string copyChain(const EffectChain& slots);

Kind kindOf(const std::string& text);
Pasted parse(const std::string& text);

bool pasteCell(Layer& target, size_t column, const Pasted& pasted);
PasteResult pasteCells(Composition& comp, int layer, int column, const Pasted& pasted);
bool pasteEffect(EffectSlot& target, const Pasted& pasted);
bool pasteLayer(Layer& target, const Pasted& pasted);
bool chainFromPasted(const Pasted& pasted, EffectChain& out);
bool pasteChain(EffectChain& target, const Pasted& pasted);
int appendChain(EffectChain& target, const Pasted& pasted);

}
