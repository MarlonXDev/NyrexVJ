#include "core/look_json.hpp"

#include "core/looks.hpp"
#include "core/utf.hpp"
#include "scene3d/scene_look.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace nvj {

namespace {

using nlohmann::json;

constexpr size_t kMaxLookParts = static_cast<size_t>(kLayerCount + kGroupCount + 1);

struct FieldName {
    LiveField field;
    const char* name;
};

constexpr FieldName kFields[] = {
    {LiveField::Opacity, "opacity"},
    {LiveField::Mix, "mix"},
    {LiveField::Speed, "speed"},
    {LiveField::Scale, "scale"},
    {LiveField::Bypass, "bypass"},
    {LiveField::Solo, "solo"},
    {LiveField::Hue, "hue"},
    {LiveField::Saturation, "saturation"},
    {LiveField::Brightness, "brightness"},
    {LiveField::Contrast, "contrast"},
    {LiveField::CameraOrbit, "cameraOrbit"},
    {LiveField::CameraTilt, "cameraTilt"},
    {LiveField::CameraFov, "cameraFov"},
    {LiveField::GlassRefraction, "glassRefraction"},
    {LiveField::GlassDispersion, "glassDispersion"},
    {LiveField::WorldX, "worldX"},
    {LiveField::WorldY, "worldY"},
    {LiveField::WorldZ, "worldZ"},
    {LiveField::WorldYaw, "worldYaw"},
    {LiveField::WorldScale, "worldScale"},
    {LiveField::MoveX, "x"},
    {LiveField::MoveY, "y"},
    {LiveField::SizeX, "scaleX"},
    {LiveField::SizeY, "scaleY"},
    {LiveField::Rotation, "rotation"},
    {LiveField::RotationX, "rotationX"},
    {LiveField::RotationY, "rotationY"},
};

struct ShareName {
    LookShare share;
    const char* name;
};

constexpr ShareName kShares[] = {
    {LookFaders, "faders"},
    {LookColors, "colors"},
    {LookPlace, "place"},
    {LookEffects, "effects"},
    {LookGroups, "groups"},
    {LookMaster, "master"},
};

const char* fieldName(LiveField field) {
    for (const FieldName& item : kFields) {
        if (item.field == field) {
            return item.name;
        }
    }
    return nullptr;
}

std::string textOf(const json& node, const char* key, size_t limit) {
    const auto it = node.find(key);
    if (it == node.end() || !it->is_string()) {
        return std::string();
    }
    std::string text = it->get<std::string>();
    if (text.find('\0') != std::string::npos) {
        return std::string();
    }
    utf::clamp(text, limit);
    return text;
}

double numberOf(const json& node, const char* key, double fallback) {
    const auto it = node.find(key);
    if (it == node.end() || !it->is_number()) {
        return fallback;
    }
    const double value = it->get<double>();
    return std::isfinite(value) ? value : fallback;
}

bool flagOf(const json& node, const char* key, bool fallback) {
    const auto it = node.find(key);
    return it != node.end() && it->is_boolean() ? it->get<bool>() : fallback;
}

json partToJson(const LookPart& part) {
    json node = json::object();
    json values = json::object();
    json fx = json::array();
    std::array<int, kMaxEffectSlots> effects{};
    effects.fill(-1);
    for (const LookEffect& effect : part.effects) {
        if (effect.slot < effects.size()) {
            effects[effect.slot] = static_cast<int>(fx.size());
            fx.push_back({{"slot", effect.slot}, {"name", effect.name}, {"params", json::array()}});
        }
    }
    for (const LiveValue& item : part.values) {
        const LiveKey& key = item.key;
        if (key.field == LiveField::ColorA || key.field == LiveField::ColorB) {
            json& color = node[key.field == LiveField::ColorA ? "colorA" : "colorB"];
            if (color.is_null()) {
                color = json::array({0.0, 0.0, 0.0});
            }
            if (key.slot < 3) {
                color[key.slot] = item.value;
            }
        } else if (key.field == LiveField::SceneLookPart) {
            if (key.param < sceneLayerControls().size()) {
                values[sceneLayerControls()[key.param].key] = item.value;
            }
        } else if (key.field == LiveField::Blend) {
            values["blend"] = blendName(static_cast<int>(item.value));
        } else if (const char* name = fieldName(key.field)) {
            if (key.field == LiveField::Bypass || key.field == LiveField::Solo) {
                values[name] = item.value != 0.0;
            } else {
                values[name] = item.value;
            }
        } else if (key.slot < effects.size() && effects[key.slot] >= 0) {
            json& effect = fx[static_cast<size_t>(effects[key.slot])];
            if (key.field == LiveField::EffectEnabled) {
                effect["on"] = item.value != 0.0;
            } else if (key.field == LiveField::EffectOpacity) {
                effect["opacity"] = item.value;
            } else if (key.field == LiveField::EffectParam) {
                effect["params"].push_back(item.value);
            } else if (key.field == LiveField::EffectMove) {
                effect["move"].push_back(item.value);
            }
        }
    }
    node["values"] = values;
    if (!fx.empty()) {
        node["fx"] = fx;
    }
    if (!part.name.empty()) {
        node["name"] = part.name;
    }
    if (!part.used) {
        node["used"] = false;
    }
    return node;
}

void addValue(LookPart& part, const LiveKey& key, double value) {
    part.values.push_back({key, clampedLiveValue(key, value)});
}

LookPart partFromJson(const json& node, LookWhere where, std::uint32_t id, int row) {
    LookPart part;
    part.where = where;
    part.id = id;
    part.row = row;
    part.name = textOf(node, "name", kMaxLayerName);
    part.used = flagOf(node, "used", true);
    const auto values = node.find("values");
    if (values != node.end() && values->is_object()) {
        for (const FieldName& item : kFields) {
            const auto it = values->find(item.name);
            if (it == values->end() || lookShareOf(where, item.field) == 0) {
                continue;
            }
            if (it->is_boolean()) {
                addValue(part, {item.field, 0, 0}, it->get<bool>() ? 1.0 : 0.0);
            } else if (it->is_number()) {
                addValue(part, {item.field, 0, 0}, it->get<double>());
            }
        }
        for (size_t c = 0; where == LookWhere::Layer && c < sceneLayerControls().size(); ++c) {
            const auto it = values->find(sceneLayerControls()[c].key);
            if (it != values->end() && it->is_number()) {
                addValue(part, {LiveField::SceneLookPart, 0, static_cast<std::uint8_t>(c)}, it->get<double>());
            }
        }
        if (where != LookWhere::Master && values->contains("blend")) {
            addValue(part, {LiveField::Blend, 0, 0}, blendFromName(textOf(*values, "blend", 64)));
        }
    }
    if (where == LookWhere::Layer) {
        for (const LiveField field : {LiveField::ColorA, LiveField::ColorB}) {
            const auto it = node.find(field == LiveField::ColorA ? "colorA" : "colorB");
            for (std::uint8_t i = 0; it != node.end() && it->is_array() && i < 3 && i < it->size(); ++i) {
                if ((*it)[i].is_number()) {
                    addValue(part, {field, i, 0}, (*it)[i].get<double>());
                }
            }
        }
    }
    const auto fx = node.find("fx");
    if (fx == node.end() || !fx->is_array()) {
        return part;
    }
    for (size_t e = 0; e < fx->size() && e < static_cast<size_t>(kMaxEffectSlots); ++e) {
        const json& effect = (*fx)[e];
        const std::string name = effect.is_object() ? textOf(effect, "name", kMaxEffectResource) : std::string();
        const double slotNumber = effect.is_object() ? numberOf(effect, "slot", -1.0) : -1.0;
        if (name.empty() || slotNumber < 0.0 || slotNumber >= kMaxEffectSlots) {
            continue;
        }
        const std::uint8_t slot = static_cast<std::uint8_t>(slotNumber);
        part.effects.push_back({slot, name});
        addValue(part, {LiveField::EffectEnabled, slot, 0}, flagOf(effect, "on", true) ? 1.0 : 0.0);
        addValue(part, {LiveField::EffectOpacity, slot, 0}, numberOf(effect, "opacity", 1.0));
        const auto list = [&](const char* key, LiveField field, size_t limit) {
            const auto it = effect.find(key);
            for (size_t p = 0; it != effect.end() && it->is_array() && p < it->size() && p < limit; ++p) {
                if ((*it)[p].is_number()) {
                    addValue(part, {field, slot, static_cast<std::uint8_t>(p)}, (*it)[p].get<double>());
                }
            }
        };
        list("params", LiveField::EffectParam, static_cast<size_t>(kParamCount));
        list("move", LiveField::EffectMove, static_cast<size_t>(kEffectMoveCount));
    }
    return part;
}

int rowNow(const Composition& comp, std::uint32_t id) {
    for (int i = 0; i < kLayerCount; ++i) {
        if (comp.order.layers[static_cast<size_t>(i)] == id) {
            return i;
        }
    }
    return -1;
}

json lookToJson(const Composition& comp, const Look& look) {
    json node{{"name", look.name}, {"time", look.time}};
    if (look.color != 0) {
        node["color"] = look.color;
    }
    if (look.beats) {
        node["beats"] = true;
    }
    if (look.even) {
        node["even"] = true;
    }
    for (const ShareName& item : kShares) {
        if ((look.shares & item.share) == 0) {
            node["without"].push_back(item.name);
        }
    }
    for (const LookPart& part : look.data->parts) {
        json entry = partToJson(part);
        if (part.where == LookWhere::Master) {
            node["master"] = entry;
            continue;
        }
        const int row = part.where == LookWhere::Layer ? rowNow(comp, part.id) : static_cast<int>(part.id);
        if (row < 0) {
            continue;
        }
        entry["index"] = row;
        node[part.where == LookWhere::Layer ? "layers" : "groups"].push_back(entry);
    }
    return node;
}

void partsFromJson(const json& node, const char* key, LookWhere where, const Composition& comp, LookData& data) {
    const auto list = node.find(key);
    if (list == node.end() || !list->is_array()) {
        return;
    }
    const int limit = where == LookWhere::Layer ? kLayerCount : kGroupCount;
    for (const json& entry : *list) {
        const double index = entry.is_object() ? numberOf(entry, "index", -1.0) : -1.0;
        if (index < 0.0 || index >= limit || data.parts.size() >= kMaxLookParts) {
            continue;
        }
        const int row = static_cast<int>(index);
        const std::uint32_t id = where == LookWhere::Layer ? comp.order.layers[static_cast<size_t>(row)] : static_cast<std::uint32_t>(row);
        const bool known = std::any_of(data.parts.begin(), data.parts.end(), [&](const LookPart& part) { return part.where == where && part.id == id; });
        if (!known) {
            data.parts.push_back(partFromJson(entry, where, id, row));
        }
    }
}

}

json looksToJson(const Composition& comp) {
    json list = json::array();
    json pair = json::array({-1, -1});
    for (const Look& look : comp.looks.list) {
        if (!look.data) {
            continue;
        }
        if (look.id == comp.looks.from) {
            pair[0] = list.size();
        }
        if (look.id == comp.looks.to) {
            pair[1] = list.size();
        }
        list.push_back(lookToJson(comp, look));
    }
    return {{"list", list}, {"blend", pair}};
}

void looksFromJson(const json& node, Composition& comp, std::vector<std::string>* warnings) {
    comp.looks = LookBook{};
    if (!node.is_object()) {
        return;
    }
    const auto list = node.find("list");
    if (list == node.end() || !list->is_array()) {
        return;
    }
    if (list->size() > kMaxLooks && warnings) {
        warnings->push_back("Only the first " + std::to_string(kMaxLooks) + " looks were loaded");
    }
    for (size_t i = 0; i < list->size() && i < kMaxLooks; ++i) {
        const json& entry = (*list)[i];
        if (!entry.is_object()) {
            continue;
        }
        Look look;
        look.id = static_cast<std::uint32_t>(i) + 1;
        look.name = textOf(entry, "name", kMaxLookName);
        look.color = static_cast<std::uint8_t>(std::clamp(numberOf(entry, "color", 0.0), 0.0, static_cast<double>(kCellColorCount - 1)));
        look.beats = flagOf(entry, "beats", false);
        look.even = flagOf(entry, "even", false);
        look.time = static_cast<float>(std::clamp(numberOf(entry, "time", 2.0), 0.0, 1000.0));
        const auto without = entry.find("without");
        for (const ShareName& item : kShares) {
            if (without != entry.end() && without->is_array() && std::find(without->begin(), without->end(), json(item.name)) != without->end()) {
                look.shares &= ~static_cast<std::uint32_t>(item.share);
            }
        }
        auto data = std::make_shared<LookData>();
        partsFromJson(entry, "layers", LookWhere::Layer, comp, *data);
        partsFromJson(entry, "groups", LookWhere::Group, comp, *data);
        const auto master = entry.find("master");
        if (master != entry.end() && master->is_object()) {
            data->parts.push_back(partFromJson(*master, LookWhere::Master, 0, 0));
        }
        look.data = std::move(data);
        comp.looks.list.push_back(std::move(look));
    }
    const auto pair = node.find("blend");
    if (pair != node.end() && pair->is_array() && pair->size() == 2 && (*pair)[0].is_number_integer() && (*pair)[1].is_number_integer()) {
        const auto idAt = [&comp](int index) { return index >= 0 && index < static_cast<int>(kMaxLooks) && lookIndex(comp.looks, static_cast<std::uint32_t>(index) + 1) >= 0 ? static_cast<std::uint32_t>(index) + 1 : 0u; };
        comp.looks.from = idAt((*pair)[0].get<int>());
        comp.looks.to = idAt((*pair)[1].get<int>());
    }
    normalizeLooks(comp.looks);
}

}
