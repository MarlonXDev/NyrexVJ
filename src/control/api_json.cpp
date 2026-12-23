#include "control/api_json.hpp"

#include <cmath>

namespace nvj::api {

double num(float value) {
    if (!std::isfinite(value)) {
        return 0.0;
    }
    return std::round(static_cast<double>(value) * 1e6) / 1e6;
}

bool jsonDepthOk(const std::string& text) {
    int depth = 0;
    bool inString = false;
    bool escaped = false;
    for (const char c : text) {
        if (inString) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inString = false;
            }
            continue;
        }
        if (c == '"') {
            inString = true;
        } else if (c == '[' || c == '{') {
            if (++depth > kMaxJsonDepth) {
                return false;
            }
        } else if (c == ']' || c == '}') {
            --depth;
        }
    }
    return true;
}

const char* kindName(ControlKind kind) {
    switch (kind) {
    case ControlKind::Continuous:
        return "continuous";
    case ControlKind::Toggle:
        return "toggle";
    case ControlKind::Trigger:
        return "trigger";
    }
    return "continuous";
}

json nameOrNull(const Snapshot& snapshot, int clip) {
    if (snapshot.library && clip >= 0 && static_cast<size_t>(clip) < snapshot.library->clips.size()) {
        return snapshot.library->clips[static_cast<size_t>(clip)].name;
    }
    return nullptr;
}

json slotJson(const Snapshot& snapshot, const SlotInfo& slot, int number) {
    json node;
    node["slot"] = number;
    if (snapshot.library && slot.effect >= 0 && static_cast<size_t>(slot.effect) < snapshot.library->effects.size()) {
        node["effect"] = snapshot.library->effects[static_cast<size_t>(slot.effect)].name;
    } else {
        node["effect"] = nullptr;
    }
    node["enabled"] = slot.enabled;
    node["params"] = json::array();
    for (const float param : slot.params) {
        node["params"].push_back(num(param));
    }
    return node;
}

json layerJson(const Snapshot& snapshot, int index) {
    const LayerInfo& layer = snapshot.layers[static_cast<size_t>(index)];
    json node;
    node["index"] = index + 1;
    node["opacity"] = num(layer.opacity);
    node["bypass"] = layer.bypass;
    node["solo"] = layer.solo;
    node["speed"] = num(layer.speed);
    node["scale"] = num(layer.scale);
    if (layer.activeColumn >= 0) {
        node["activeColumn"] = layer.activeColumn + 1;
    } else {
        node["activeColumn"] = nullptr;
    }
    node["clips"] = json::array();
    for (int column = 0; column < std::clamp(snapshot.columnCount, 1, kColumns); ++column) {
        json cell;
        cell["column"] = column + 1;
        cell["clip"] = nameOrNull(snapshot, layer.cells[static_cast<size_t>(column)]);
        node["clips"].push_back(cell);
    }
    node["effects"] = json::array();
    for (size_t slot = 0; slot < layer.fx.size(); ++slot) {
        node["effects"].push_back(slotJson(snapshot, layer.fx[slot], static_cast<int>(slot) + 1));
    }
    return node;
}

json deckJson(const Snapshot& snapshot, int deck) {
    json node;
    node["index"] = deck + 1;
    node["name"] = snapshot.deckNames[static_cast<size_t>(deck)];
    node["used"] = snapshot.deckUsed[static_cast<size_t>(deck)];
    node["active"] = deck == snapshot.activeDeck;
    return node;
}

json outputJson(const OutputInfo& output, int number) {
    json item;
    item["index"] = number;
    item["name"] = output.name;
    item["enabled"] = output.enabled;
    item["open"] = output.open;
    item["fullscreen"] = output.fullscreen;
    item["monitor"] = output.monitor + 1;
    item["ndi"] = output.ndi;
    if (output.ndi) {
        item["ndiName"] = output.ndiName;
    }
    return item;
}

json statusJson(const Snapshot& snapshot) {
    json node;
    node["app"] = "NyrexVJ";
    node["version"] = snapshot.appVersion;
    node["apiVersion"] = kApiVersion;
    node["revision"] = snapshot.revision;
    node["composition"] = snapshot.composition;
    node["bpm"] = num(snapshot.bpm);
    node["beatsPerBar"] = snapshot.beatsPerBar;
    node["activeDeck"] = snapshot.activeDeck + 1;
    node["blackout"] = snapshot.blackout;
    node["masterLevel"] = num(snapshot.masterLevel);
    node["fps"] = num(snapshot.fps);
    node["output"]["width"] = snapshot.width;
    node["output"]["height"] = snapshot.height;
    node["audioActive"] = snapshot.audioActive;
    node["layers"] = std::clamp(snapshot.layerCount, 1, kLayers);
    node["columns"] = std::clamp(snapshot.columnCount, 1, kColumns);
    node["decks"] = kDecks;
    return node;
}

bool titleFromJson(const json& body, std::string& title, std::string& error) {
    const auto text = [&](const char* key, std::string& out) {
        const auto it = body.find(key);
        if (it == body.end() || it->is_null()) {
            return true;
        }
        if (!it->is_string() || it->get_ref<const std::string&>().size() > kMaxTitleBytes) {
            return false;
        }
        out = it->get<std::string>();
        return true;
    };
    std::string artist;
    std::string name;
    if (!body.is_object() || !body.contains("title") || !text("title", name) || !text("artist", artist)) {
        error = "Send {\"title\": \"...\"} and optionally \"artist\", each a text of at most " + std::to_string(kMaxTitleBytes) + " bytes";
        return false;
    }
    title = artist.empty() || name.empty() ? name : artist + " - " + name;
    return true;
}

}
