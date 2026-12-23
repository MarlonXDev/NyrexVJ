#include "core/effect_json.hpp"
#include "core/effect_chain.hpp"
#include "core/output_map.hpp"

#include "render/effect_library.hpp"
#include "render/strobe_look.hpp"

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

nlohmann::json effectsToJson(const EffectChain& slots) {
    nlohmann::json list = json::array();
    const std::vector<EffectDef>& library = effectLibrary();
    size_t count = slots.minimum();
    for (size_t i = 0; i < slots.size(); ++i) {
        if (slots[i].effect >= 0 && !slots[i].loose) {
            count = std::max(count, i + 1);
        }
    }
    for (size_t index = 0; index < count && index < slots.size(); ++index) {
        const EffectSlot& stored = slots[index];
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
        {
            size_t paramCount = static_cast<size_t>(kBaseParamCount);
            if (slot.effect >= 0 && slot.effect < static_cast<int>(library.size())) {
                paramCount = std::max(paramCount, static_cast<size_t>(library[static_cast<size_t>(slot.effect)].paramCount()));
            }
            json params = json::array();
            for (size_t p = 0; p < paramCount && p < slot.params.size(); ++p) {
                params.push_back(slot.params[p]);
            }
            entry["params"] = params;
        }
        entry["react"] = nlohmann::json{{"band", audioBandName(slot.reactBand)}, {"param", slot.reactParam}, {"amount", slot.reactAmount}, {"mode", reactModeName(slot.reactMode)}};
        if (slot.effect >= 0 && slot.effect < static_cast<int>(library.size()) && library[static_cast<size_t>(slot.effect)].transformKind != 0) {
            entry["transform"] = transformToJson(slot.transform);
            entry["live"] = true;
            if (library[static_cast<size_t>(slot.effect)].transformKind == kSliceTransformEffect) {
                entry["slice"] = nlohmann::json{{"output", slot.sliceOutput}, {"id", slot.sliceId}};
                if (slot.sliceTarget != 0) {
                    entry["slice"]["target"] = slot.sliceTarget == 1 ? "all" : (slot.sliceTarget == 3 ? "group" : "output");
                }
                if (slot.sliceTarget == 3) {
                    entry["slice"]["group"] = slot.sliceGroup;
                }
                if (slot.sliceSkip != 0) {
                    entry["slice"]["skip"] = slot.sliceSkip;
                }
                if (slot.sliceMirror != 0) {
                    entry["slice"]["mirror"] = slot.sliceMirror;
                }
                if (slot.sliceMode != 0) {
                    entry["slice"]["mode"] = slot.sliceMode == 1 ? "mask" : "inverted";
                }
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
        if (slot.rackSize > 0) {
            json rack{{"size", static_cast<int>(slot.rackSize)}};
            if (slot.rackOpacity != 1.0f) {
                rack["opacity"] = slot.rackOpacity;
            }
            if (slot.rackBlend != BlendNormal) {
                rack["blend"] = blendName(slot.rackBlend);
            }
            if (slot.rackBypass) {
                rack["bypass"] = true;
            }
            if (!slot.rackName.empty()) {
                rack["name"] = slot.rackName;
            }
            entry["rack"] = rack;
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

void effectsFromJson(const nlohmann::json& node, EffectChain& slots, std::vector<std::string>* warnings) {
    slots = EffectChain(slots.minimum());
    if (!node.is_array()) {
        return;
    }
    const std::vector<EffectDef>& library = effectLibrary();
    if (node.size() > static_cast<size_t>(kMaxEffectSlots) && warnings) {
        warnings->push_back("Only the first " + std::to_string(kMaxEffectSlots) + " effects of a chain were loaded");
    }
    for (size_t i = 0; i < node.size() && i < static_cast<size_t>(kMaxEffectSlots); ++i) {
        const json& entry = node[i];
        std::string effectName = readString(entry, "effect");
        if (effectName.empty()) {
            continue;
        }
        if (i >= slots.size()) {
            slots.resize(i + 1);
        }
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
        if (slot.blend >= BlendModeCount) {
            slot.blend = BlendNormal;
        }
        auto params = entry.find("params");
        if (params != entry.end() && params->is_array()) {
            for (size_t p = 0; p < params->size() && p < static_cast<size_t>(kParamCount); ++p) {
                if ((*params)[p].is_number()) {
                    slot.params[p] = std::clamp((*params)[p].get<float>(), 0.0f, 1.0f);
                }
            }
            if (name == kStrobeName) {
                settleOldStrobe(params->size(), slot.params);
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
        const auto rack = entry.find("rack");
        if (rack != entry.end() && rack->is_object()) {
            slot.rackSize = static_cast<std::uint8_t>(readNumber(*rack, "size", 0.0f, 0.0f, static_cast<float>(kMaxEffectSlots)));
            slot.rackOpacity = readNumber(*rack, "opacity", 1.0f, 0.0f, 1.0f);
            slot.rackBlend = blendFromName(readString(*rack, "blend"));
            if (slot.rackBlend >= BlendModeCount) {
                slot.rackBlend = BlendNormal;
            }
            slot.rackBypass = readBool(*rack, "bypass", false);
            slot.rackName = readString(*rack, "name");
            if (slot.rackName.size() > kMaxRackName || slot.rackName.find('\0') != std::string::npos) {
                slot.rackName.clear();
            }
        }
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
            if (!readBool(entry, "live", false)) {
                slot.opacity = 1.0f;
                slot.blend = BlendNormal;
                slot.reactBand = BandOff;
                slot.animations = {};
            }
            auto transform = entry.find("transform");
            if (transform != entry.end()) {
                slot.transform = transformFromJson(*transform);
            }
            auto slice = entry.find("slice");
            if (slice != entry.end() && slice->is_object()) {
                slot.sliceOutput = static_cast<int>(readNumber(*slice, "output", 0.0f, 0.0f, 3.0f));
                slot.sliceId = static_cast<std::uint32_t>(readNumber(*slice, "id", 0.0f, 0.0f, 1000000.0f));
                const std::string target = readString(*slice, "target");
                slot.sliceTarget = target == "all" ? 1 : (target == "output" ? 2 : (target == "group" ? 3 : 0));
                slot.sliceGroup = static_cast<int>(readNumber(*slice, "group", 0.0f, 0.0f, 31.0f));
                auto skip = slice->find("skip");
                slot.sliceSkip = skip != slice->end() && skip->is_number_unsigned() ? static_cast<std::uint32_t>(skip->get<std::uint64_t>() & ((1ull << kMaxSlices) - 1ull)) : 0u;
                slot.sliceMirror = static_cast<int>(readNumber(*slice, "mirror", 0.0f, 0.0f, 3.0f));
                const std::string mode = readString(*slice, "mode");
                slot.sliceMode = mode == "mask" ? 1 : (mode == "inverted" ? 2 : 0);
            }
        }
    }
    chain::tidyRacks(slots);
}

}
