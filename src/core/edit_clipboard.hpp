#pragma once

#include "core/composition.hpp"

#include <string>
#include <vector>

namespace nvj::editclip {

constexpr int kVersion = 1;
constexpr size_t kMaxBytes = 1024u * 1024u;

enum class Kind {
    None,
    Cell,
    Effect,
    Layer,
    Chain
};

struct Pasted {
    Kind kind = Kind::None;
    Layer layer;
    EffectSlot effect;
    std::array<EffectSlot, kEffectSlots> chain{};
    std::vector<std::string> warnings;
    std::string error;
    bool ok() const { return kind != Kind::None && error.empty(); }
};

std::string copyCell(const Layer& layer, size_t column);
std::string copyEffect(const EffectSlot& slot);
std::string copyLayer(const Layer& layer);
std::string copyChain(const std::array<EffectSlot, kEffectSlots>& slots);

Kind kindOf(const std::string& text);
Pasted parse(const std::string& text);

bool pasteCell(Layer& target, size_t column, const Pasted& pasted);
bool pasteEffect(EffectSlot& target, const Pasted& pasted);
bool pasteLayer(Layer& target, const Pasted& pasted);
bool chainFromPasted(const Pasted& pasted, std::array<EffectSlot, kEffectSlots>& out);
bool pasteChain(std::array<EffectSlot, kEffectSlots>& target, const Pasted& pasted);
int appendChain(std::array<EffectSlot, kEffectSlots>& target, const Pasted& pasted);

}
