#include "core/edit_clipboard.hpp"

#include "core/effect_json.hpp"
#include "core/preset_json.hpp"
#include "render/clip_library.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>

namespace nvj::editclip {

namespace {

using json = nlohmann::json;

constexpr const char* kMagic = "nyrexvj-clipboard";

const char* kindName(Kind kind) {
    switch (kind) {
    case Kind::Cell:
        return "cell";
    case Kind::Effect:
        return "effect";
    case Kind::Layer:
        return "layer";
    case Kind::Chain:
        return "chain";
    case Kind::Cells:
        return "cells";
    case Kind::None:
        break;
    }
    return "";
}

Kind kindFromName(const std::string& name) {
    if (name == "cell") {
        return Kind::Cell;
    }
    if (name == "effect") {
        return Kind::Effect;
    }
    if (name == "layer") {
        return Kind::Layer;
    }
    if (name == "chain") {
        return Kind::Chain;
    }
    if (name == "cells") {
        return Kind::Cells;
    }
    return Kind::None;
}

std::string wrap(Kind kind, const char* key, json payload) {
    json doc;
    doc[kMagic] = kVersion;
    doc["kind"] = kindName(kind);
    doc[key] = std::move(payload);
    return doc.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

json layerEntry(const Layer& layer) {
    std::array<Layer, kLayerCount> holder{};
    holder[0] = layer;
    holder[0].activeColumn = -1;
    json list = presetLayersJson(holder);
    if (list.is_array() && !list.empty()) {
        return list[0];
    }
    return json::object();
}

bool open(const std::string& text, json& doc, Kind& kind, std::string& error) {
    if (text.empty() || text.size() > kMaxBytes || text.find(kMagic) == std::string::npos) {
        error = "The clipboard holds nothing that can be pasted here";
        return false;
    }
    doc = json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        error = "The clipboard holds nothing that can be pasted here";
        return false;
    }
    auto version = doc.find(kMagic);
    if (version == doc.end() || !version->is_number_integer()) {
        error = "The clipboard holds nothing that can be pasted here";
        return false;
    }
    if (version->get<int>() > kVersion || version->get<int>() < 1) {
        error = "The clipboard comes from a newer version";
        return false;
    }
    auto name = doc.find("kind");
    if (name == doc.end() || !name->is_string()) {
        error = "The clipboard holds nothing that can be pasted here";
        return false;
    }
    kind = kindFromName(name->get<std::string>());
    if (kind == Kind::None) {
        error = "The clipboard holds nothing that can be pasted here";
        return false;
    }
    return true;
}

json cellPayload(const Layer& layer, size_t column) {
    Layer single;
    writeCell(single, 0, readCell(layer, static_cast<int>(column)));
    const json entry = layerEntry(single);
    json payload = json::object();
    for (const char* key : {"cells", "playback", "transport", "clipTransforms", "cellColors", "clipEffects", "clipOpacity", "labels", "notes", "cellAudio"}) {
        auto it = entry.find(key);
        if (it != entry.end()) {
            payload[key] = *it;
        }
    }
    return payload;
}

int readPlace(const json& item, const char* key) {
    const auto found = item.is_object() ? item.find(key) : item.end();
    return found != item.end() && found->is_number_integer() ? static_cast<int>(std::clamp<long long>(found->get<long long>(), -1, 1000)) : -1;
}

size_t clearUnknownClips(json& entry, std::vector<std::string>& warnings) {
    size_t cleared = 0;
    auto cells = entry.find("cells");
    if (cells == entry.end() || !cells->is_array()) {
        return cleared;
    }
    for (json& cell : *cells) {
        if (cell.is_string() && clipIndexByName(cell.get<std::string>()) < 0) {
            warnings.push_back("Unknown clip '" + cell.get<std::string>() + "'");
            cell = nullptr;
            ++cleared;
        }
    }
    return cleared;
}

bool readLayerEntry(const json& entry, Layer& out, std::vector<std::string>& warnings) {
    if (!entry.is_object()) {
        return false;
    }
    json copy = entry;
    clearUnknownClips(copy, warnings);
    std::array<Layer, kLayerCount> holder{};
    presetLayersFromJson(json::array({copy}), holder, &warnings);
    out = holder[0];
    return true;
}

}

std::string copyCell(const Layer& layer, size_t column) {
    if (column >= layer.cells.size()) {
        return std::string();
    }
    return wrap(Kind::Cell, "layer", cellPayload(layer, column));
}

std::string copyCells(const std::array<Layer, kLayerCount>& layers, const std::vector<std::pair<int, int>>& cells) {
    std::vector<std::pair<int, int>> filled;
    for (const auto& [layer, column] : cells) {
        if (layer >= 0 && layer < kLayerCount && column >= 0 && column < kColumnCount && layers[static_cast<size_t>(layer)].cells[static_cast<size_t>(column)] >= 0) {
            filled.emplace_back(layer, column);
        }
    }
    if (filled.empty()) {
        return std::string();
    }
    if (filled.size() == 1) {
        return copyCell(layers[static_cast<size_t>(filled.front().first)], static_cast<size_t>(filled.front().second));
    }
    int top = 0;
    int left = kColumnCount;
    for (const auto& [layer, column] : filled) {
        top = std::max(top, layer);
        left = std::min(left, column);
    }
    json list = json::array();
    for (const auto& [layer, column] : filled) {
        json item;
        item["down"] = top - layer;
        item["right"] = column - left;
        item["layer"] = cellPayload(layers[static_cast<size_t>(layer)], static_cast<size_t>(column));
        list.push_back(std::move(item));
    }
    return wrap(Kind::Cells, "cells", std::move(list));
}

std::string copyEffect(const EffectSlot& slot) {
    EffectChain holder{};
    holder[0] = slot;
    json list = effectsToJson(holder);
    return wrap(Kind::Effect, "effect", list.is_array() && !list.empty() ? list[0] : json::object());
}

std::string copyLayer(const Layer& layer) {
    return wrap(Kind::Layer, "layer", layerEntry(layer));
}

std::string copyChain(const EffectChain& slots) {
    json list = effectsToJson(slots);
    return wrap(Kind::Chain, "chain", list.is_array() ? list : json::array());
}

Kind kindOf(const std::string& text) {
    json doc;
    Kind kind = Kind::None;
    std::string error;
    if (!open(text, doc, kind, error)) {
        return Kind::None;
    }
    return kind;
}

Pasted parse(const std::string& text) {
    Pasted result;
    json doc;
    Kind kind = Kind::None;
    if (!open(text, doc, kind, result.error)) {
        return result;
    }
    if (kind == Kind::Effect) {
        auto node = doc.find("effect");
        if (node == doc.end() || !node->is_object()) {
            result.error = "The clipboard holds nothing that can be pasted here";
            return result;
        }
        EffectChain holder{};
        effectsFromJson(json::array({*node}), holder, &result.warnings);
        if (holder[0].effect < 0) {
            result.error = "The effect on the clipboard is not available in this version";
            return result;
        }
        result.effect = holder[0];
        result.kind = Kind::Effect;
        return result;
    }
    if (kind == Kind::Chain) {
        auto chain = doc.find("chain");
        if (chain == doc.end() || !chain->is_array() || chain->size() > static_cast<size_t>(kMaxEffectSlots)) {
            result.error = "The clipboard holds nothing that can be pasted here";
            return result;
        }
        effectsFromJson(*chain, result.chain, &result.warnings);
        result.kind = Kind::Chain;
        return result;
    }
    if (kind == Kind::Cells) {
        const auto list = doc.find("cells");
        if (list == doc.end() || !list->is_array() || list->size() > static_cast<size_t>(kLayerCount * kColumnCount)) {
            result.error = "The clipboard holds nothing that can be pasted here";
            return result;
        }
        for (const json& item : *list) {
            const auto node = item.is_object() ? item.find("layer") : item.end();
            const int down = readPlace(item, "down");
            const int right = readPlace(item, "right");
            Layer single;
            if (down < 0 || down >= kLayerCount || right < 0 || right >= kColumnCount || node == item.end() || !readLayerEntry(*node, single, result.warnings) || single.cells[0] < 0) {
                continue;
            }
            CellData data = readCell(single, 0);
            data.id = 0;
            result.cells.push_back({down, right, std::move(data)});
        }
        if (result.cells.empty()) {
            result.error = "The clip on the clipboard is not in this library";
            return result;
        }
        result.kind = Kind::Cells;
        return result;
    }
    auto node = doc.find("layer");
    if (node == doc.end() || !readLayerEntry(*node, result.layer, result.warnings)) {
        result.error = "The clipboard holds nothing that can be pasted here";
        return result;
    }
    if (kind == Kind::Cell && result.layer.cells[0] < 0) {
        result.error = "The clip on the clipboard is not in this library";
        return result;
    }
    result.kind = kind;
    return result;
}

bool pasteCell(Layer& target, size_t column, const Pasted& pasted) {
    if (!pasted.ok() || pasted.kind != Kind::Cell || column >= target.cells.size() || pasted.layer.cells[0] < 0) {
        return false;
    }
    CellData data = readCell(pasted.layer, 0);
    data.id = 0;
    writeCell(target, static_cast<int>(column), data);
    return true;
}

PasteResult pasteCells(Composition& comp, int layer, int column, const Pasted& pasted) {
    PasteResult result;
    if (!pasted.ok() || pasted.kind != Kind::Cells || layer < 0 || layer >= kLayerCount || column < 0 || column >= kColumnCount) {
        return result;
    }
    int lowest = 0;
    for (const GridCell& cell : pasted.cells) {
        lowest = std::max(lowest, cell.layer);
    }
    const int top = std::max(layer, lowest);
    for (const GridCell& cell : pasted.cells) {
        const int l = top - cell.layer;
        const int c = column + cell.column;
        if (l < 0 || l >= kLayerCount || c >= kColumnCount) {
            ++result.outside;
            continue;
        }
        Layer& target = comp.layers[static_cast<size_t>(l)];
        if (cellHeld(target, c)) {
            ++result.locked;
            continue;
        }
        writeCell(target, c, cell.data);
        target.cellIds.value[static_cast<size_t>(c)] = nextShapeId();
        comp.layerCount = std::max(comp.layerCount, l + 1);
        comp.columnCount = std::max(comp.columnCount, c + 1);
        result.cells.emplace_back(l, c);
        ++result.placed;
    }
    return result;
}

bool pasteEffect(EffectSlot& target, const Pasted& pasted) {
    if (!pasted.ok() || pasted.kind != Kind::Effect) {
        return false;
    }
    target = pasted.effect;
    return true;
}

bool pasteLayer(Layer& target, const Pasted& pasted) {
    if (!pasted.ok() || pasted.kind != Kind::Layer) {
        return false;
    }
    const int keep = target.activeColumn;
    target = pasted.layer;
    for (size_t c = 0; c < target.cells.size(); ++c) {
        target.cellIds.value[c] = target.cells[c] >= 0 ? nextShapeId() : 0;
    }
    const bool valid = keep >= 0 && keep < kColumnCount && target.cells[static_cast<size_t>(keep)] >= 0;
    target.activeColumn = valid ? keep : -1;
    return true;
}

bool chainFromPasted(const Pasted& pasted, EffectChain& out) {
    if (!pasted.ok()) {
        return false;
    }
    if (pasted.kind == Kind::Chain) {
        out = pasted.chain;
        return true;
    }
    if (pasted.kind == Kind::Layer) {
        out = pasted.layer.fx;
        return true;
    }
    if (pasted.kind == Kind::Effect) {
        out = {};
        out[0] = pasted.effect;
        return true;
    }
    return false;
}

bool pasteChain(EffectChain& target, const Pasted& pasted) {
    EffectChain chain{};
    if (!chainFromPasted(pasted, chain)) {
        return false;
    }
    target = chain;
    return true;
}

int appendChain(EffectChain& target, const Pasted& pasted) {
    EffectChain chain{};
    if (!chainFromPasted(pasted, chain)) {
        return -1;
    }
    int added = 0;
    size_t free = 0;
    for (const EffectSlot& slot : chain) {
        if (slot.effect < 0) {
            continue;
        }
        while (free < target.size() && target[free].effect >= 0) {
            ++free;
        }
        if (free >= target.size() && !target.grow()) {
            break;
        }
        target[free++] = slot;
        ++added;
    }
    return added;
}

}
