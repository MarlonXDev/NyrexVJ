#pragma once

#include "core/composition.hpp"
#include "core/resoport_effect_map.hpp"
#include "core/resoport_fields.hpp"

#include <nlohmann/json.hpp>

#include <string>
#include <unordered_map>
#include <vector>

namespace nvj::resoport {

struct XmlDocument;
struct Document;
struct Report;
struct Classification;

constexpr size_t kMaxChainEffects = 4096;
constexpr size_t kMaxChainParameters = 64;
constexpr size_t kMaxChainNotes = 64;

struct EffectParam {
    std::string kind;
    std::string name;
    std::string type;
    std::string value;
    std::string defaultValue;
    bool hasValue = false;
    bool hasDefault = false;
    bool animated = false;
    int nested = 0;
};

struct OwnerSpot {
    unsigned scope = kScopeComposition;
    int deck = -1;
    int layer = -1;
    int column = -1;
    int group = -1;
    int clipOrdinal = -1;
};

struct OwnerIndex {
    std::unordered_map<int, int> clip;
    std::unordered_map<int, int> layer;
    std::unordered_map<int, int> group;
};

OwnerIndex buildOwnerIndex(const Document& doc);
OwnerSpot ownerSpotOf(const XmlDocument& xml, const Document& doc, const OwnerIndex& index, int node);

struct ChainEffect {
    int xmlNode = -1;
    unsigned scope = 0;
    int deck = -1;
    int layer = -1;
    int column = -1;
    int group = -1;
    int clipOrdinal = -1;
    int chainIndex = 0;
    bool wrapped = false;
    std::string name;
    std::string type;
    std::string uniqueTypeId;
    std::string plugin;
    bool hasMixer = false;
    std::string mixerType;
    int mixerParams = 0;
    std::vector<EffectParam> params;
    size_t paramsTotal = 0;
    std::vector<std::string> animationSettings;
};

enum class EffectOutcome { Applied, NotApplied, Unsupported, PluginMissing, NoSlot, Discarded };
enum class ParamOutcome { Taken, Clamped, Default };

struct EffectParamResult {
    std::string name;
    std::string value;
    std::string target;
    ParamOutcome outcome = ParamOutcome::Default;
    std::string reason;
};

struct EffectResult {
    EffectOutcome outcome = EffectOutcome::Unsupported;
    std::string rowId;
    std::string target;
    int slot = -1;
    MapAccuracy accuracy = MapAccuracy::NotSupported;
    std::string reason;
    std::vector<EffectParamResult> params;
    std::vector<std::string> notes;
};

struct ChainCounts {
    int applied = 0;
    int appliedApproximate = 0;
    int notApplied = 0;
    int unsupported = 0;
    int pluginMissing = 0;
    int noSlot = 0;
    int discarded = 0;
    int transformsInserted = 0;
    int parametersTaken = 0;
    int parametersClamped = 0;
    int parametersLeft = 0;
    int parametersInvalid = 0;
    int parametersAnimated = 0;
    int mixersNotPlain = 0;
};

const char* effectOutcomeName(EffectOutcome outcome);
const char* paramOutcomeName(ParamOutcome outcome);
std::string chainEffectLine(const ChainEffect& effect, const EffectResult* result);

void readEffects(const XmlDocument& xml, Document& doc);
void applyEffects(const Document& doc, const FieldBuild& build, const std::vector<EffectRow>& rows, std::vector<DeckData>& decks, Report& report);
void appendEffectClasses(const Document& doc, const Report& report, std::vector<Classification>& out);
nlohmann::json effectsJson(const Document& doc, const Report& report);
std::string effectsText(const Document& doc, const Report& report);

}
