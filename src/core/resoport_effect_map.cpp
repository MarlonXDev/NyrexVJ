#include "core/resoport_effect_map.hpp"

#include <cmath>
#include <cstring>
#include <set>

namespace nvj::resoport {

namespace {

const std::vector<EffectRow>& table() {
    static const std::vector<EffectRow> rows = {
        {"effect.transform_inserted", "TransformEffect", "17122039101699797593", "-", MapAccuracy::NotSupported, false, "7.22.4:59",
         "a transform that was inserted into the effect list; its position, scale, rotation and anchor are the values of the transform mapping (RESOPORT_MAPPING.md, row transform.inserted), none of which is exact, so no effect slot of type Transform is made from it; it is listed with its place in the chain", {}},
        {"effect.text", "TextEffect", "742517306102898930", "Text", MapAccuracy::Approximate, false, "7.22.4:82",
         "the text is taken over word for word into the Text effect; the units of the size, the position and the colour of Resolume text are not verified, so they stay at the defaults of the Text effect", {}},
        {"effect.text_block", "TextBlock", "920556808353999712", "Text", MapAccuracy::Approximate, false, "7.22.4:166",
         "the text is taken over word for word into the Text effect; the box, the size, the position and the colour of the Resolume text block are not verified, so they stay at the defaults of the Text effect", {}},
        {"effect.ffgl", "FFGLEffect", "", "-", MapAccuracy::NotSupported, true, "7.29.0:40",
         "an FFGL plugin that comes from another program; the import does not connect it to the FFGL plugins of NyrexVJ, so the plugin is named in the report and nothing runs in its place; add it again by hand", {}},
        {"effect.builtin_other", "", "", "-", MapAccuracy::NotSupported, false, "none",
         "no real file holds a built-in Resolume effect such as Blur, Vignette or Hue Rotate, so the type strings, the parameter names, the value ranges and the defaults are not known; no effect is matched by its name", {}},
    };
    return rows;
}

const std::vector<MappingRow>& settings() {
    static const std::vector<MappingRow> rows = {
        {"effect.order", kScopeAll, "RenderPassChain", "RenderPassChain/RenderPass", "list position", "the effect slots in the same order, first slot first", MapAccuracy::Approximate, "7.22.4:37",
         "the effects of an owner are taken in the order of the file, the built-in transform first; that Resolume applies the list in this order was not compared with a picture; there is no other order to choose, so the option for approximate values does not switch it"},
        {"effect.mixer_type", kScopeAll, "Mixer", "RenderPass[DryWetEffect]/ChoosableMixer/RenderPass@type", "mixer name", "Normal blend at opacity 1, the defaults of an effect slot", MapAccuracy::Approximate, "7.22.4:76",
         "in all 8 wrappers of both files the mixer is the plain Alpha mixer, which is read as neutral and writes nothing; an effect with any other mixer is not taken over; the option for approximate values does not switch it"},
        {"effect.mixer_params", kScopeAll, "", "-", "-", "opacity and blend of an effect slot", MapAccuracy::NotSupported, "none",
         "the mixer of an effect holds no parameters in any file, so an opacity or a blend inside it is not read and an effect whose mixer has parameters is not taken over"},
        {"effect.bypass", kScopeAll, "", "-", "-", "EffectSlot::enabled", MapAccuracy::NotSupported, "none",
         "no effect in the files has a bypass or enabled field; the only field about switching off is View bCanBeDisabled, which is 0 on all 31 views of both files and so does not tell an effect that is on from one that is off; every taken effect is on"},
        {"param.range", kScopeAll, "ParamRange", "RenderPass[Effect]/Params/ParamRange", "unit of the parameter", "EffectSlot::params[i] after a linear conversion by the range of the table row", MapAccuracy::Approximate, "7.22.4:90",
         "the file holds a value and a default but not the smallest and largest value of the parameter, so the range comes from the table and cannot be exact without a picture from Resolume; a value outside the range is clamped and listed, a value that is not a number is left at the default and listed"},
        {"param.choice", kScopeAll, "ParamChoice", "RenderPass[Effect]/Params/ParamChoice", "choice number", "-", MapAccuracy::NotSupported, "7.29.0:40",
         "the choices are not stored (storeChoices=0), so the numbers have no names and no meaning in the file"},
        {"param.color", kScopeAll, "ParamColor", "RenderPass[Effect]/Params/ParamColor", "32 bit number", "-", MapAccuracy::NotSupported, "7.22.4:89",
         "the channel order and the colour space of the number are not verified"},
        {"param.text", kScopeAll, "ParamText", "RenderPass[Effect]/Params/ParamText", "text", "the text of the Text effect", MapAccuracy::Approximate, "7.22.4:84",
         "the parameter named Text of a TextEffect or a TextBlock is copied as it is, cut after 240 bytes; ParamText of any other effect is not read"},
    };
    return rows;
}

std::string pipeSafe(const std::string& text) {
    std::string out;
    for (char c : text) {
        out += c == '|' ? '/' : c;
    }
    return out;
}

}

const std::vector<EffectRow>& effectRows() {
    return table();
}

const EffectRow& effectRow(const char* id) {
    for (const EffectRow& row : table()) {
        if (std::strcmp(row.id, id) == 0) {
            return row;
        }
    }
    return table().front();
}

const std::vector<MappingRow>& effectSettingRows() {
    return settings();
}

const MappingRow& effectSettingRow(const char* id) {
    for (const MappingRow& row : settings()) {
        if (std::strcmp(row.id, id) == 0) {
            return row;
        }
    }
    return settings().front();
}

std::vector<std::string> effectTableLines(const std::vector<EffectRow>& rows) {
    std::vector<std::string> lines;
    for (const EffectRow& row : rows) {
        const std::string type = row.xmlType[0] == '\0' ? std::string("(any other type)") : "`" + std::string(row.xmlType) + "`";
        const std::string uid = row.uniqueTypeId[0] == '\0' ? std::string("(any)") : "`" + std::string(row.uniqueTypeId) + "`";
        lines.push_back("| `" + std::string(row.id) + "` | " + type + " | " + uid + " | " + pipeSafe(row.target) + " | " + accuracyName(row.accuracy) + " | " + (row.plugin ? "yes" : "no") + " | " + row.evidence + " | " + pipeSafe(row.reason) + " |");
    }
    return lines;
}

std::vector<std::string> effectSettingLines() {
    std::vector<std::string> lines;
    for (const MappingRow& row : settings()) {
        const std::string name = row.xmlName[0] == '\0' ? std::string("(none in the files)") : "`" + std::string(row.xmlName) + "`";
        lines.push_back("| `" + std::string(row.id) + "` | " + name + " | " + row.xmlPath + " | " + row.unit + " | " + row.target + " | " + accuracyName(row.accuracy) + " | " + row.evidence + " | " + row.reason + " |");
    }
    return lines;
}

const EffectRow* findEffectRow(const std::vector<EffectRow>& rows, const std::string& type, const std::string& uniqueTypeId) {
    const EffectRow* fallback = nullptr;
    for (const EffectRow& row : rows) {
        if (row.xmlType[0] == '\0') {
            if (fallback == nullptr) {
                fallback = &row;
            }
            continue;
        }
        if (type == row.xmlType && (row.uniqueTypeId[0] == '\0' || uniqueTypeId == row.uniqueTypeId)) {
            return &row;
        }
    }
    return fallback;
}

std::vector<std::string> effectTableProblems(const std::vector<EffectRow>& rows) {
    std::vector<std::string> problems;
    std::set<std::string> ids;
    for (const EffectRow& row : rows) {
        const std::string id = row.id;
        if (!ids.insert(id).second) {
            problems.push_back(id + ": the id is used twice");
        }
        if (std::string(row.reason).empty()) {
            problems.push_back(id + ": no reason");
        }
        const std::string evidence = row.evidence;
        if (evidence == "none") {
            if (row.accuracy != MapAccuracy::NotSupported) {
                problems.push_back(id + ": no evidence but not marked as not supported");
            }
        } else if (!parseEvidence(evidence).valid) {
            problems.push_back(id + ": the evidence is not file:line");
        }
        const bool mapped = row.accuracy != MapAccuracy::NotSupported;
        const std::string target = row.target;
        if (mapped && (target.empty() || target == "-")) {
            problems.push_back(id + ": mapped without a NyrexVJ effect");
        }
        if (!mapped && !row.params.empty()) {
            problems.push_back(id + ": parameter rules on a row that is not mapped");
        }
        if (row.plugin && mapped) {
            problems.push_back(id + ": a plugin row cannot be mapped");
        }
        std::set<std::string> names;
        for (const EffectParamRule& rule : row.params) {
            const std::string name = std::string(rule.xmlKind) + "/" + rule.xmlName;
            if (!names.insert(name).second) {
                problems.push_back(id + ": parameter " + name + " is ruled twice");
            }
            if (rule.target < 0 || rule.target >= 4) {
                problems.push_back(id + ": parameter " + name + " has no slot parameter between 0 and 3");
            }
            if (!(rule.fileMax > rule.fileMin) || !std::isfinite(rule.fileMin) || !std::isfinite(rule.fileMax)) {
                problems.push_back(id + ": parameter " + name + " has no usable range");
            }
            if (rule.hasDefault && !std::isfinite(rule.fileDefault)) {
                problems.push_back(id + ": parameter " + name + " has no usable default");
            }
            if (!parseEvidence(rule.evidence).valid) {
                problems.push_back(id + ": parameter " + name + " has no evidence line");
            }
        }
    }
    return problems;
}

bool effectTableMapsAnything(const std::vector<EffectRow>& rows) {
    for (const EffectRow& row : rows) {
        if (row.accuracy != MapAccuracy::NotSupported) {
            return true;
        }
    }
    return false;
}

}
