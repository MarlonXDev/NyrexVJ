#include "core/effect_json.hpp"

#include "render/effect_library.hpp"

#include <algorithm>

namespace nvj {

namespace {

using json = nlohmann::json;

float readNumber(const json& node, const char* key, float fallback, float low, float high) {
    if (!node.is_object()) {
        return fallback;
    }
    auto it = node.find(key);
    if (it == node.end() || !it->is_number()) {
        return fallback;
    }
    return std::clamp(it->get<float>(), low, high);
}

bool readBool(const json& node, const char* key, bool fallback) {
    if (!node.is_object()) {
        return fallback;
    }
    auto it = node.find(key);
    if (it == node.end() || !it->is_boolean()) {
        return fallback;
    }
    return it->get<bool>();
}

std::string readString(const json& node, const char* key) {
    if (!node.is_object()) {
        return std::string();
    }
    auto it = node.find(key);
    if (it == node.end() || !it->is_string()) {
        return std::string();
    }
    return it->get<std::string>();
}

}

nlohmann::json effectsToJson(const std::array<EffectSlot, kEffectSlots>& slots) {
    nlohmann::json list = json::array();
    const std::vector<EffectDef>& library = effectLibrary();
    for (const EffectSlot& stored : slots) {
        const EffectSlot slot = stored.loose ? EffectSlot{} : stored;
        nlohmann::json entry;
        if (slot.effect >= 0 && slot.effect < static_cast<int>(library.size())) {
            entry["effect"] = library[static_cast<size_t>(slot.effect)].name;
        } else {
            entry["effect"] = nullptr;
        }
        entry["enabled"] = slot.enabled;
        if (slot.opacity != 1.0f) {
            entry["opacity"] = slot.opacity;
        }
        if (slot.blend != BlendNormal) {
            entry["blend"] = blendName(slot.blend);
        }
        entry["params"] = json::array({slot.params[0], slot.params[1], slot.params[2], slot.params[3]});
        entry["react"] = nlohmann::json{{"band", audioBandName(slot.reactBand)}, {"param", slot.reactParam}, {"amount", slot.reactAmount}, {"mode", reactModeName(slot.reactMode)}};
        if (slot.effect >= 0 && slot.effect < static_cast<int>(library.size()) && library[static_cast<size_t>(slot.effect)].transformKind != 0) {
            entry["transform"] = transformToJson(slot.transform);
            if (library[static_cast<size_t>(slot.effect)].transformKind == kSliceTransformEffect) {
                entry["slice"] = nlohmann::json{{"output", slot.sliceOutput}, {"id", slot.sliceId}};
            }
        }
        if (!slot.resource.empty()) {
            entry["resource"] = slot.resource;
        }
        if (!slot.label.empty()) {
            entry["label"] = slot.label;
        }
        if (slot.color != 0) {
            entry["color"] = slot.color;
        }
        json animations = json::array();
        for (size_t p = 0; p < slot.animations.size(); ++p) {
            if (!slot.animations[p].active()) {
                continue;
            }
            json anim = json::parse(animationToJson(slot.animations[p]), nullptr, false);
            if (!anim.is_object()) {
                continue;
            }
            anim.erase("version");
            anim["param"] = static_cast<int>(p);
            anim["band"] = audioBandName(slot.animations[p].band);
            animations.push_back(anim);
        }
        if (!animations.empty()) {
            entry["animations"] = animations;
        }
        list.push_back(entry);
    }
    return list;
}

void effectsFromJson(const nlohmann::json& node, std::array<EffectSlot, kEffectSlots>& slots, std::vector<std::string>* warnings) {
    slots = std::array<EffectSlot, kEffectSlots>{};
    if (!node.is_array()) {
        return;
    }
    const std::vector<EffectDef>& library = effectLibrary();
    for (size_t i = 0; i < node.size() && i < static_cast<size_t>(kEffectSlots); ++i) {
        const json& entry = node[i];
        EffectSlot& slot = slots[i];
        std::string name = readString(entry, "effect");
        if (name.empty()) {
            continue;
        }
        int index = effectIndexByName(name);
        if (index < 0) {
            index = registerPluginEffectPlaceholder(name);
        }
        if (index < 0 && name.rfind("FFGL: ", 0) == 0 && name.size() > 6) {
            index = registerFfglEffect(name.substr(6), name.substr(6), {}, {0.5f, 0.5f, 0.5f, 0.5f}, "This FFGL plugin is not loaded");
        }
        if (index < 0) {
            if (warnings) {
                warnings->push_back("Unknown effect '" + name + "'");
            }
            continue;
        }
        setEffect(slot, index);
        slot.enabled = readBool(entry, "enabled", true);
        slot.opacity = readNumber(entry, "opacity", 1.0f, 0.0f, 1.0f);
        slot.blend = blendFromName(readString(entry, "blend"));
        if (slot.blend >= kEffectBlendModeCount) {
            slot.blend = BlendNormal;
        }
        auto params = entry.find("params");
        if (params != entry.end() && params->is_array()) {
            for (size_t p = 0; p < params->size() && p < static_cast<size_t>(kParamCount); ++p) {
                if ((*params)[p].is_number()) {
                    slot.params[p] = std::clamp((*params)[p].get<float>(), 0.0f, 1.0f);
                }
            }
        }
        slot.resource = readString(entry, "resource");
        if (slot.resource.size() > kMaxEffectResource || slot.resource.find('\0') != std::string::npos) {
            slot.resource.clear();
        }
        slot.label = readString(entry, "label");
        if (slot.label.size() > kMaxEffectLabel || slot.label.find('\0') != std::string::npos) {
            slot.label.clear();
        }
        slot.color = static_cast<std::uint8_t>(readNumber(entry, "color", 0.0f, 0.0f, static_cast<float>(kCellColorCount - 1)));
        auto animations = entry.find("animations");
        if (animations != entry.end() && animations->is_array()) {
            for (const json& item : *animations) {
                if (!item.is_object() || !item.contains("param") || !item["param"].is_number_integer()) {
                    continue;
                }
                const int param = item["param"].get<int>();
                if (param < 0 || param >= kParamCount) {
                    continue;
                }
                json copy = item;
                const std::string band = copy.contains("band") && copy["band"].is_string() ? copy["band"].get<std::string>() : std::string();
                copy.erase("band");
                ParamAnimation anim;
                if (animationFromJson(copy.dump(), anim)) {
                    const int bandIndex = audioBandFromName(band);
                    anim.band = bandIndex > 0 ? bandIndex : 1;
                    slot.animations[static_cast<size_t>(param)] = anim;
                } else if (warnings) {
                    warnings->push_back("A damaged animation of the effect '" + name + "' was left out");
                }
            }
        }
        auto react = entry.find("react");
        if (react != entry.end() && react->is_object()) {
            slot.reactBand = audioBandFromName(readString(*react, "band"));
            slot.reactParam = static_cast<int>(readNumber(*react, "param", 0.0f, 0.0f, static_cast<float>(kParamCount - 1)));
            slot.reactAmount = readNumber(*react, "amount", 0.5f, 0.0f, 1.0f);
            slot.reactMode = reactModeFromName(readString(*react, "mode"));
        }
        if (library[static_cast<size_t>(index)].transformKind != 0) {
            auto transform = entry.find("transform");
            if (transform != entry.end()) {
                slot.transform = transformFromJson(*transform);
            }
            auto slice = entry.find("slice");
            if (slice != entry.end() && slice->is_object()) {
                slot.sliceOutput = static_cast<int>(readNumber(*slice, "output", 0.0f, 0.0f, 3.0f));
                slot.sliceId = static_cast<std::uint32_t>(readNumber(*slice, "id", 0.0f, 0.0f, 1000000.0f));
            }
        }
    }
}

}
