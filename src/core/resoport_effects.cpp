#include "core/resoport_effects.hpp"

#include "core/resoport.hpp"
#include "core/resoport_xml_util.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <map>
#include <tuple>
#include <unordered_map>

namespace nvj::resoport {

namespace {

std::string effectTextOf(const ChainEffect& effect) {
    for (const EffectParam& param : effect.params) {
        if (param.kind == "ParamText" && param.name == "Text" && param.hasValue && !param.animated) {
            std::string text = param.value.substr(0, 240);
            while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0u) == 0x80u) {
                text.pop_back();
            }
            if (!text.empty() && static_cast<unsigned char>(text.back()) >= 0xC0u) {
                text.pop_back();
            }
            return text;
        }
    }
    return std::string();
}

using namespace xmlutil;

std::string numberText(double value) {
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%.10g", value);
    return buffer;
}

bool animatedParam(const XmlDocument& xml, int node) {
    for (int item : xml.nodes[static_cast<size_t>(node)].children) {
        const std::string& tag = xml.nodes[static_cast<size_t>(item)].tag;
        if (tag.rfind("PhaseSource", 0) == 0 && tag != "PhaseSourceStatic") {
            return true;
        }
        if (tag.rfind("Behaviour", 0) == 0) {
            return true;
        }
    }
    return false;
}


}

const char* effectOutcomeName(EffectOutcome outcome) {
    switch (outcome) {
    case EffectOutcome::Applied:
        return "taken over";
    case EffectOutcome::NotApplied:
        return "not taken over";
    case EffectOutcome::Unsupported:
        return "not supported";
    case EffectOutcome::PluginMissing:
        return "plugin missing";
    case EffectOutcome::NoSlot:
        return "no effect slot";
    case EffectOutcome::Discarded:
        return "left out with its owner";
    }
    return "not supported";
}

const char* paramOutcomeName(ParamOutcome outcome) {
    switch (outcome) {
    case ParamOutcome::Taken:
        return "taken over";
    case ParamOutcome::Clamped:
        return "taken over, clamped";
    case ParamOutcome::Default:
        return "left at the default";
    }
    return "left at the default";
}

OwnerIndex buildOwnerIndex(const Document& doc) {
    OwnerIndex index;
    for (size_t i = 0; i < doc.clips.size(); ++i) {
        if (doc.clips[i].xmlNode >= 0) {
            index.clip[doc.clips[i].xmlNode] = static_cast<int>(i);
        }
    }
    for (size_t i = 0; i < doc.layers.size(); ++i) {
        if (doc.layers[i].xmlNode >= 0) {
            index.layer[doc.layers[i].xmlNode] = static_cast<int>(i);
        }
    }
    for (size_t i = 0; i < doc.groups.size(); ++i) {
        if (doc.groups[i].xmlNode >= 0) {
            index.group[doc.groups[i].xmlNode] = static_cast<int>(i);
        }
    }
    return index;
}

OwnerSpot ownerSpotOf(const XmlDocument& xml, const Document& doc, const OwnerIndex& index, int node) {
    OwnerSpot spot;
    int owner = node;
    while (owner > 0) {
        const std::string& tag = xml.nodes[static_cast<size_t>(owner)].tag;
        if (tag == "Clip" || tag == "Layer" || tag == "Group") {
            break;
        }
        owner = xml.nodes[static_cast<size_t>(owner)].parent;
    }
    owner = std::max(owner, 0);
    if (owner == 0) {
        spot.scope = kScopeComposition;
    } else if (index.clip.count(owner) > 0) {
        const int ordinal = index.clip.at(owner);
        const ClipInfo& clip = doc.clips[static_cast<size_t>(ordinal)];
        spot.scope = kScopeClip;
        spot.clipOrdinal = ordinal;
        spot.deck = clip.deck;
        spot.layer = clip.layer;
        spot.column = clip.column;
    } else if (index.layer.count(owner) > 0) {
        spot.scope = kScopeLayer;
        spot.layer = doc.layers[static_cast<size_t>(index.layer.at(owner))].index;
    } else if (index.group.count(owner) > 0) {
        spot.scope = kScopeGroup;
        spot.group = index.group.at(owner);
    } else {
        spot.scope = kScopeClip;
    }
    return spot;
}

void readEffects(const XmlDocument& xml, Document& doc) {
    doc.chain.clear();
    doc.chainTotal = 0;
    doc.chainDropped = 0;
    const OwnerIndex index = buildOwnerIndex(doc);
    for (size_t i = 1; i < xml.nodes.size(); ++i) {
        const XmlNode& node = xml.nodes[i];
        const int self = static_cast<int>(i);
        if (node.tag != "RenderPass" || attrOf(xml, self, "baseType") != "Effect") {
            continue;
        }
        const int parent = node.parent;
        const bool wrapper = parent >= 0 && attrOf(xml, parent, "type") == "DryWetEffect";
        const bool wrapped = wrapper || attrOf(xml, self, "dwType") == "Effect";
        const std::string& type = attrOf(xml, self, "type");
        if (!wrapped && type == "TransformEffect") {
            continue;
        }
        ++doc.chainTotal;
        if (doc.chain.size() >= kMaxChainEffects) {
            ++doc.chainDropped;
            continue;
        }
        ChainEffect effect;
        effect.xmlNode = self;
        effect.wrapped = wrapped;
        effect.name = shortText(attrOf(xml, self, "name"), 48);
        effect.type = shortText(type, 48);
        effect.uniqueTypeId = shortText(attrOf(xml, self, "uniqueTypeId"), 48);
        effect.plugin = shortText(attrOf(xml, childOf(xml, self, "FFGLPlugin"), "uniqueId"), 48);

        const OwnerSpot spot = ownerSpotOf(xml, doc, index, parent);
        effect.scope = spot.scope;
        effect.deck = spot.deck;
        effect.layer = spot.layer;
        effect.column = spot.column;
        effect.group = spot.group;
        effect.clipOrdinal = spot.clipOrdinal;

        const int placed = wrapper ? parent : self;
        const int container = xml.nodes[static_cast<size_t>(placed)].parent;
        if (container >= 0) {
            for (int sibling : xml.nodes[static_cast<size_t>(container)].children) {
                if (sibling == placed) {
                    break;
                }
                if (xml.nodes[static_cast<size_t>(sibling)].tag == "RenderPass") {
                    ++effect.chainIndex;
                }
            }
        }
        if (wrapper) {
            const int mixer = childOf(xml, parent, "ChoosableMixer");
            if (mixer >= 0) {
                effect.hasMixer = true;
                const int pass = childOf(xml, mixer, "RenderPass");
                effect.mixerType = shortText(attrOf(xml, pass, "type"), 48);
                effect.mixerParams = pass >= 0 ? paramsBelow(xml, pass) : 0;
            }
        }
        effect.paramsTotal = static_cast<size_t>(paramsBelow(xml, self));
        const int params = childOf(xml, self, "Params");
        if (params >= 0) {
            for (int item : xml.nodes[static_cast<size_t>(params)].children) {
                const XmlNode& param = xml.nodes[static_cast<size_t>(item)];
                if (!paramTag(param.tag) || effect.params.size() >= kMaxChainParameters) {
                    continue;
                }
                EffectParam entry;
                entry.kind = param.tag;
                entry.name = shortText(attrOf(xml, item, "name"), 48);
                entry.type = shortText(attrOf(xml, item, "T"), 16);
                entry.hasValue = param.attribute("value") != nullptr;
                entry.hasDefault = param.attribute("default") != nullptr;
                entry.value = shortText(attrOf(xml, item, "value"), 80);
                entry.defaultValue = shortText(attrOf(xml, item, "default"), 80);
                entry.animated = animatedParam(xml, item);
                entry.nested = paramsBelow(xml, item);
                effect.params.push_back(std::move(entry));
            }
        }
        const int animation = childOf(xml, self, "AnimationSettings");
        if (animation >= 0) {
            for (int item : xml.nodes[static_cast<size_t>(animation)].children) {
                if (xml.nodes[static_cast<size_t>(item)].tag == "Setting" && effect.animationSettings.size() < kMaxChainNotes) {
                    effect.animationSettings.push_back(shortText(attrOf(xml, item, "name"), 48) + " (flags " + shortText(attrOf(xml, item, "flags"), 8) + ")");
                }
            }
        }
        doc.chain.push_back(std::move(effect));
    }
}

namespace {

struct Place {
    bool placed = true;
    std::string why;
};

Place placeOf(const ChainEffect& effect, const FieldBuild& build) {
    Place place;
    if (effect.scope == kScopeLayer && (effect.layer < 0 || effect.layer >= kLayerCount)) {
        place.placed = false;
        place.why = "NyrexVJ has 16 layers, this layer is not in the composition";
    } else if (effect.scope == kScopeGroup && (effect.group < 0 || effect.group >= kGroupCount || !build.groupTaken[static_cast<size_t>(effect.group)])) {
        place.placed = false;
        place.why = "this layer group is not one of the groups NyrexVJ took over";
    } else if (effect.scope == kScopeClip && (effect.clipOrdinal < 0 || static_cast<size_t>(effect.clipOrdinal) >= build.clipPlaced.size() || build.clipPlaced[static_cast<size_t>(effect.clipOrdinal)] == 0)) {
        place.placed = false;
        place.why = "the clip is not in the composition, so its effects have nothing to act on";
    }
    return place;
}

bool plainMixer(const ChainEffect& effect) {
    if (!effect.wrapped) {
        return true;
    }
    return effect.hasMixer && effect.mixerType == "Alpha" && effect.mixerParams == 0;
}

const EffectParamRule* ruleFor(const EffectRow& row, const EffectParam& param) {
    for (const EffectParamRule& rule : row.params) {
        if (param.name == rule.xmlName && param.kind == rule.xmlKind) {
            return &rule;
        }
    }
    return nullptr;
}

bool usableRule(const EffectParamRule& rule) {
    return rule.target >= 0 && rule.target < kParamCount && rule.fileMax > rule.fileMin && std::isfinite(rule.fileMin) && std::isfinite(rule.fileMax);
}

double convert(const EffectParamRule& rule, double value, bool& clamped) {
    const double wanted = (value - rule.fileMin) / (rule.fileMax - rule.fileMin);
    const double limited = std::clamp(wanted, 0.0, 1.0);
    clamped = limited != wanted;
    return limited;
}

struct Counters {
    std::map<std::tuple<unsigned, int, int, int, int>, int> used;
};

EffectChain* chainOf(DeckData& deck, const ChainEffect& effect) {
    if (effect.scope == kScopeComposition) {
        return &deck.master.fx;
    }
    if (effect.scope == kScopeGroup) {
        return &deck.groups[static_cast<size_t>(effect.group)].fx;
    }
    if (effect.scope == kScopeLayer) {
        return &deck.layers[static_cast<size_t>(effect.layer)].fx;
    }
    return nullptr;
}

void convertParameters(const ChainEffect& effect, const EffectRow& row, std::array<float, kParamCount>& values, EffectResult& result, ChainCounts& counts, bool countThem) {
    std::vector<bool> present(row.params.size(), false);
    for (const EffectParam& param : effect.params) {
        EffectParamResult item;
        item.name = param.name;
        item.value = param.value;
        const EffectParamRule* rule = ruleFor(row, param);
        if (rule == nullptr || !usableRule(*rule)) {
            item.reason = "no counterpart in NyrexVJ, the parameter keeps its default";
            counts.parametersLeft += countThem ? 1 : 0;
            result.params.push_back(std::move(item));
            continue;
        }
        if (!param.hasValue && !param.animated) {
            continue;
        }
        present[static_cast<size_t>(rule - row.params.data())] = true;
        if (param.animated) {
            item.reason = "the value is animated in the file, animations are not imported";
            if (countThem) {
                ++counts.parametersAnimated;
                ++counts.parametersLeft;
            }
            result.params.push_back(std::move(item));
            continue;
        }
        double number = 0.0;
        if (!parseNumber(param.value, number)) {
            item.reason = "the value is not a number, the parameter keeps its default";
            if (countThem) {
                ++counts.parametersInvalid;
                ++counts.parametersLeft;
            }
            result.params.push_back(std::move(item));
            continue;
        }
        bool clamped = false;
        const double converted = convert(*rule, number, clamped);
        values[static_cast<size_t>(rule->target)] = static_cast<float>(converted);
        item.target = "parameter " + std::to_string(rule->target + 1) + " = " + numberText(converted);
        item.outcome = clamped ? ParamOutcome::Clamped : ParamOutcome::Taken;
        if (clamped) {
            item.reason = "the value lies outside " + numberText(rule->fileMin) + " to " + numberText(rule->fileMax) + " and was clamped";
        }
        if (countThem) {
            ++counts.parametersTaken;
            counts.parametersClamped += clamped ? 1 : 0;
        }
        result.params.push_back(std::move(item));
    }
    for (size_t i = 0; i < row.params.size(); ++i) {
        const EffectParamRule& rule = row.params[i];
        if (present[i] || !usableRule(rule) || result.notes.size() >= kMaxChainNotes) {
            continue;
        }
        if (rule.hasDefault) {
            bool clamped = false;
            const double converted = convert(rule, rule.fileDefault, clamped);
            values[static_cast<size_t>(rule.target)] = static_cast<float>(converted);
            result.notes.push_back(std::string(rule.xmlName) + " is not in the file, the default " + numberText(rule.fileDefault) + " of the table was taken as parameter " + std::to_string(rule.target + 1) + " = " + numberText(converted));
        } else {
            result.notes.push_back(std::string(rule.xmlName) + " is not in the file, the NyrexVJ default is kept");
        }
    }
}

EffectResult evaluate(const ChainEffect& effect, const std::vector<EffectRow>& rows, const FieldBuild& build, Counters& counters, std::vector<DeckData>& decks, ChainCounts& counts) {
    EffectResult result;
    const bool insertedTransform = effect.wrapped && effect.type == "TransformEffect";
    if (insertedTransform) {
        ++counts.transformsInserted;
    }
    const auto count = [&](int& field) {
        if (!insertedTransform) {
            ++field;
        }
    };
    const Place place = placeOf(effect, build);
    const EffectRow* row = findEffectRow(rows, effect.type, effect.uniqueTypeId);
    if (row != nullptr) {
        result.rowId = row->id;
        result.accuracy = row->accuracy;
    }
    if (!place.placed) {
        result.outcome = EffectOutcome::Discarded;
        result.reason = place.why;
        count(counts.discarded);
        return result;
    }
    if (row == nullptr) {
        result.outcome = EffectOutcome::Unsupported;
        result.reason = "the table has no row for this effect";
        count(counts.unsupported);
        return result;
    }
    const std::string target = row->target;
    if (row->accuracy == MapAccuracy::NotSupported || target.empty() || target == "-") {
        result.outcome = row->plugin ? EffectOutcome::PluginMissing : EffectOutcome::Unsupported;
        result.reason = row->reason;
        count(row->plugin ? counts.pluginMissing : counts.unsupported);
        return result;
    }
    const int index = effectIndexByName(target);
    if (index < 0) {
        result.outcome = EffectOutcome::Unsupported;
        result.reason = "NyrexVJ has no effect named " + target;
        count(counts.unsupported);
        return result;
    }
    if (row->accuracy == MapAccuracy::Approximate && !build.applyApproximate) {
        result.outcome = EffectOutcome::NotApplied;
        result.reason = "approximate values are switched off";
        count(counts.notApplied);
        return result;
    }
    if (!plainMixer(effect)) {
        result.outcome = EffectOutcome::NotApplied;
        result.reason = "its mixer is not the plain Alpha mixer without parameters, and what another mixer does to an effect is not verified";
        count(counts.notApplied);
        count(counts.mixersNotPlain);
        return result;
    }
    const bool clipScope = effect.scope == kScopeClip;
    if (clipScope && (effect.clipOrdinal < 0 || effect.deck < 0 || effect.deck >= static_cast<int>(decks.size()) || effect.layer < 0 || effect.layer >= kLayerCount || effect.column < 0 || effect.column >= kColumnCount)) {
        result.outcome = EffectOutcome::Discarded;
        result.reason = "the clip is not in the composition";
        count(counts.discarded);
        return result;
    }
    const std::tuple<unsigned, int, int, int, int> key(effect.scope, effect.layer, effect.group, clipScope ? effect.deck : -1, clipScope ? effect.column : -1);
    int& next = counters.used[key];
    if (next >= kMaxEffectSlots) {
        result.outcome = EffectOutcome::NoSlot;
        result.reason = "the 32 effect slots of this owner are taken by earlier effects";
        count(counts.noSlot);
        return result;
    }
    const int slot = next++;
    std::array<float, kParamCount> values = effectLibrary()[static_cast<size_t>(index)].defaults;
    convertParameters(effect, *row, values, result, counts, !insertedTransform);
    const auto fill = [&](EffectChain& chain) {
        if (static_cast<int>(chain.size()) <= slot) {
            chain.resize(static_cast<size_t>(slot) + 1);
        }
        EffectSlot& item = chain[static_cast<size_t>(slot)];
        setEffect(item, index);
        item.params = values;
        if (target == "Text") {
            item.resource = effectTextOf(effect);
        }
    };
    if (clipScope) {
        fill(decks[static_cast<size_t>(effect.deck)].layers[static_cast<size_t>(effect.layer)].clipFx[static_cast<size_t>(effect.column)]);
    } else {
        for (DeckData& deck : decks) {
            EffectChain* chain = chainOf(deck, effect);
            if (chain != nullptr) {
                fill(*chain);
            }
        }
    }
    result.outcome = EffectOutcome::Applied;
    result.target = target;
    result.slot = slot;
    count(counts.applied);
    if (row->accuracy == MapAccuracy::Approximate) {
        count(counts.appliedApproximate);
    }
    return result;
}

std::string where(const ChainEffect& effect) {
    std::string out = scopeName(effect.scope);
    if (effect.scope == kScopeGroup) {
        out += " " + std::to_string(effect.group + 1);
    } else if (effect.scope == kScopeLayer) {
        out += " " + std::to_string(effect.layer + 1);
    } else if (effect.scope == kScopeClip) {
        if (effect.clipOrdinal >= 0) {
            out += " deck " + std::to_string(effect.deck + 1) + ", layer " + std::to_string(effect.layer + 1) + ", column " + std::to_string(effect.column + 1);
        } else {
            out += " (not in the composition)";
        }
    }
    return out;
}

}

void applyEffects(const Document& doc, const FieldBuild& build, const std::vector<EffectRow>& rows, std::vector<DeckData>& decks, Report& report) {
    report.chainCounts = ChainCounts{};
    report.chainResults.clear();
    report.chainResults.reserve(doc.chain.size());
    Counters counters;
    for (const ChainEffect& effect : doc.chain) {
        report.chainResults.push_back(evaluate(effect, rows, build, counters, decks, report.chainCounts));
    }
}

std::string chainEffectLine(const ChainEffect& effect, const EffectResult* result) {
    std::string out = where(effect) + ", position " + std::to_string(effect.chainIndex + 1) + ": " + effect.name + " (" + effect.type;
    if (!effect.uniqueTypeId.empty()) {
        out += ", id " + effect.uniqueTypeId;
    }
    if (!effect.plugin.empty()) {
        out += ", plugin " + effect.plugin;
    }
    out += effect.wrapped ? ", in the effect list" : ", not in a wrapper";
    out += ")";
    if (effect.hasMixer) {
        out += ", mixer " + (effect.mixerType.empty() ? std::string("unknown") : effect.mixerType);
        if (effect.mixerParams > 0) {
            out += " with " + std::to_string(effect.mixerParams) + " parameters";
        }
    }
    out += ", " + std::to_string(effect.paramsTotal) + (effect.paramsTotal == 1 ? " parameter" : " parameters");
    if (result != nullptr) {
        out += std::string(": ") + effectOutcomeName(result->outcome);
        if (result->outcome == EffectOutcome::Applied) {
            out += " as " + result->target + " in slot " + std::to_string(result->slot + 1);
        }
        if (!result->reason.empty()) {
            out += " (" + result->reason + ")";
        }
    }
    return out;
}

void appendEffectClasses(const Document& doc, const Report& report, std::vector<Classification>& out) {
    const ChainCounts& c = report.chainCounts;
    const auto add = [&out](const char* object, Fidelity fidelity, int count, const char* reason) {
        if (count > 0) {
            out.push_back(Classification{object, fidelity, count, reason});
        }
    };
    add("effects taken over into effect slots", Fidelity::Exact, c.applied - c.appliedApproximate, "the table says this counterpart is exact");
    add("effects taken over into effect slots", Fidelity::Approximate, c.appliedApproximate, "taken over because approximate values were switched on; the ranges of the parameters are not in the file and were not compared with a picture from Resolume");
    add("effects", Fidelity::NotSupported, c.unsupported, "no verified counterpart: no real file holds a built-in Resolume effect, and text is a clip source in NyrexVJ; the type, the parameters and the values are in the report");
    add("effects that need an FFGL plugin", Fidelity::NotSupported, c.pluginMissing, "the plugin comes from another program and the import does not connect it to the FFGL plugins of NyrexVJ; it is named in the report and nothing runs in its place");
    add("effects not taken over", Fidelity::NotSupported, c.notApplied, "approximate values are switched off, or the mixer of the effect is not the plain Alpha mixer; the values are in the report");
    add("effects without an effect slot", Fidelity::NotSupported, c.noSlot, "every clip, layer, group and the composition has up to 32 effect slots");
    add("effects of cells, layers and groups that are not in the composition", Fidelity::NotSupported, c.discarded, "they were left out together with their owner");
    add("effect parameters left at the default", Fidelity::NotSupported, c.parametersLeft, "no counterpart, animated or not a number; the values are in the report");
    if (doc.chainDropped > 0) {
        out.push_back(Classification{"effects beyond the limit of the report", Fidelity::NotSupported, static_cast<int>(std::min<size_t>(doc.chainDropped, 2000000000u)), "only the first 4,096 effects are read in detail, the rest is counted"});
    }
    int none = 0;
    for (const MappingRow& row : effectSettingRows()) {
        none += std::string(row.evidence) == "none" ? 1 : 0;
    }
    for (const EffectRow& row : effectRows()) {
        none += std::string(row.evidence) == "none" ? 1 : 0;
    }
    add("effect settings that have no field in the files (bypass, a mixer with parameters, built-in effects)", Fidelity::NotSupported, none, "nothing was read for them and nothing is guessed");
}

nlohmann::json effectsJson(const Document& doc, const Report& report) {
    nlohmann::json root;
    root["mappingVersion"] = 1;
    root["approximateRequested"] = report.approximateRequested;
    const ChainCounts& c = report.chainCounts;
    nlohmann::json counts;
    counts["applied"] = c.applied;
    counts["appliedApproximate"] = c.appliedApproximate;
    counts["notApplied"] = c.notApplied;
    counts["unsupported"] = c.unsupported;
    counts["pluginMissing"] = c.pluginMissing;
    counts["noSlot"] = c.noSlot;
    counts["discarded"] = c.discarded;
    counts["transformsInserted"] = c.transformsInserted;
    counts["mixersNotPlain"] = c.mixersNotPlain;
    counts["parametersTaken"] = c.parametersTaken;
    counts["parametersClamped"] = c.parametersClamped;
    counts["parametersLeft"] = c.parametersLeft;
    counts["parametersInvalid"] = c.parametersInvalid;
    counts["parametersAnimated"] = c.parametersAnimated;
    root["counts"] = std::move(counts);
    root["total"] = doc.chainTotal;
    root["listed"] = doc.chain.size();
    root["beyondLimit"] = doc.chainDropped;

    const auto one = [](int value) { return value < 0 ? -1 : value + 1; };
    nlohmann::json entries = nlohmann::json::array();
    for (size_t i = 0; i < doc.chain.size(); ++i) {
        const ChainEffect& effect = doc.chain[i];
        nlohmann::json entry;
        entry["scope"] = scopeName(effect.scope);
        entry["deck"] = one(effect.deck);
        entry["layer"] = one(effect.layer);
        entry["column"] = one(effect.column);
        entry["group"] = one(effect.group);
        entry["position"] = effect.chainIndex + 1;
        entry["wrapped"] = effect.wrapped;
        entry["name"] = effect.name;
        entry["type"] = effect.type;
        entry["uniqueTypeId"] = effect.uniqueTypeId;
        if (!effect.plugin.empty()) {
            entry["plugin"] = effect.plugin;
        }
        if (effect.hasMixer) {
            entry["mixer"] = {{"type", effect.mixerType}, {"parameters", effect.mixerParams}};
        }
        entry["parametersTotal"] = effect.paramsTotal;
        entry["parametersListed"] = effect.params.size();
        nlohmann::json parameters = nlohmann::json::array();
        for (const EffectParam& param : effect.params) {
            nlohmann::json item;
            item["kind"] = param.kind;
            item["name"] = param.name;
            item["type"] = param.type;
            item["value"] = param.value;
            item["default"] = param.defaultValue;
            item["animated"] = param.animated;
            item["nested"] = param.nested;
            parameters.push_back(std::move(item));
        }
        entry["parameters"] = std::move(parameters);
        if (!effect.animationSettings.empty()) {
            entry["animationSettings"] = effect.animationSettings;
        }
        if (i < report.chainResults.size()) {
            const EffectResult& result = report.chainResults[i];
            entry["outcome"] = effectOutcomeName(result.outcome);
            if (!result.rowId.empty()) {
                entry["row"] = result.rowId;
            }
            entry["accuracy"] = accuracyName(result.accuracy);
            if (result.outcome == EffectOutcome::Applied) {
                entry["target"] = result.target;
                entry["slot"] = result.slot + 1;
            }
            if (!result.reason.empty()) {
                entry["reason"] = result.reason;
            }
            if (!result.params.empty()) {
                nlohmann::json list = nlohmann::json::array();
                for (const EffectParamResult& item : result.params) {
                    nlohmann::json p;
                    p["name"] = item.name;
                    p["value"] = item.value;
                    if (!item.target.empty()) {
                        p["target"] = item.target;
                    }
                    p["outcome"] = paramOutcomeName(item.outcome);
                    if (!item.reason.empty()) {
                        p["reason"] = item.reason;
                    }
                    list.push_back(std::move(p));
                }
                entry["parameterResults"] = std::move(list);
            }
            if (!result.notes.empty()) {
                entry["notes"] = result.notes;
            }
        } else {
            entry["outcome"] = "not evaluated";
        }
        entries.push_back(std::move(entry));
    }
    root["entries"] = std::move(entries);

    nlohmann::json absent = nlohmann::json::array();
    for (const MappingRow& row : effectSettingRows()) {
        if (std::string(row.evidence) == "none") {
            absent.push_back({{"id", row.id}, {"target", row.target}, {"reason", row.reason}});
        }
    }
    for (const EffectRow& row : effectRows()) {
        if (std::string(row.evidence) == "none") {
            absent.push_back({{"id", row.id}, {"target", row.target}, {"reason", row.reason}});
        }
    }
    root["notInFiles"] = std::move(absent);
    return root;
}

std::string effectsText(const Document& doc, const Report& report) {
    std::string out;
    out += "\nEffect chains (" + std::to_string(doc.chainTotal) + " found, " + std::to_string(doc.chain.size()) + " listed, approximate values " + (report.approximateRequested ? "switched on" : "switched off") + ")\n";
    for (size_t i = 0; i < doc.chain.size(); ++i) {
        const ChainEffect& effect = doc.chain[i];
        out += "- " + chainEffectLine(effect, i < report.chainResults.size() ? &report.chainResults[i] : nullptr) + "\n";
        size_t shown = 0;
        for (const EffectParam& param : effect.params) {
            if (shown++ >= 12) {
                break;
            }
            out += "    " + param.kind + " " + param.name + " = " + param.value + (param.hasDefault ? " (default " + param.defaultValue + ")" : std::string()) + (param.animated ? ", animated" : "") + "\n";
        }
        if (effect.params.size() > 12 || effect.paramsTotal > effect.params.size()) {
            out += "    " + std::to_string(effect.paramsTotal) + " parameters in total, " + std::to_string(std::min<size_t>(effect.params.size(), 12)) + " shown here, the report file lists " + std::to_string(effect.params.size()) + "\n";
        }
        for (const std::string& setting : effect.animationSettings) {
            out += "    animation setting " + setting + "\n";
        }
        if (i < report.chainResults.size()) {
            for (const EffectParamResult& item : report.chainResults[i].params) {
                out += "    " + item.name + ": " + paramOutcomeName(item.outcome) + (item.target.empty() ? std::string() : " as " + item.target) + (item.reason.empty() ? std::string() : " (" + item.reason + ")") + "\n";
            }
            for (const std::string& note : report.chainResults[i].notes) {
                out += "    " + note + "\n";
            }
        }
    }
    if (doc.chainDropped > 0) {
        out += "- " + std::to_string(doc.chainDropped) + " more effects beyond the limit of " + std::to_string(kMaxChainEffects) + " are counted and not listed\n";
    }
    out += "No field in the files, so nothing was read or guessed:";
    bool first = true;
    for (const MappingRow& row : effectSettingRows()) {
        if (std::string(row.evidence) == "none") {
            out += std::string(first ? " " : ", ") + row.id;
            first = false;
        }
    }
    for (const EffectRow& row : effectRows()) {
        if (std::string(row.evidence) == "none") {
            out += std::string(first ? " " : ", ") + row.id;
            first = false;
        }
    }
    out += "\n";
    return out;
}

}
