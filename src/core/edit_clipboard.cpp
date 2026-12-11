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
    return Kind::None;
}

std::string wrap(Kind kind, const char* key, json payload) {
    json doc;
    doc[kMagic] = kVersion;
    doc["kind"] = kindName(kind);
    doc[key] = std::move(payload);
    return doc.dump();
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
    Layer single;
    single.cells[0] = layer.cells[column];
    single.playback[0] = layer.playback[column];
    single.transport[0] = layer.transport[column];
    single.clipTransform[0] = layer.clipTransform[column];
    single.clipFx[0] = layer.clipFx[column];
    single.clipOpacity[0] = layer.clipOpacity[column];
    single.cellColors[0] = layer.cellColors[column];
    const json entry = layerEntry(single);
    json payload = json::object();
    for (const char* key : {"cells", "playback", "transport", "clipTransforms", "cellColors", "clipEffects", "clipOpacity"}) {
        auto it = entry.find(key);
        if (it != entry.end()) {
            payload[key] = *it;
        }
    }
    return wrap(Kind::Cell, "layer", payload);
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
    target.cells[column] = pasted.layer.cells[0];
    target.playback[column] = pasted.layer.playback[0];
    target.transport[column] = pasted.layer.transport[0];
    target.clipTransform[column] = pasted.layer.clipTransform[0];
    target.clipFx[column] = pasted.layer.clipFx[0];
    target.clipOpacity[column] = pasted.layer.clipOpacity[0];
    target.cellColors[column] = pasted.layer.cellColors[0];
    return true;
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
