#pragma once

#include "core/composition.hpp"
#include "core/resoport_mapping.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace nvj::resoport {

struct XmlDocument;
struct Document;
struct Report;
struct Classification;

constexpr size_t kMaxFieldScopes = 16384;
constexpr size_t kMaxFieldEntries = 8192;

struct FieldValue {
    bool present = false;
    bool animated = false;
    bool invalid = false;
    double value = 0.0;
    double defaultValue = 0.0;
};

struct TransformFields {
    FieldValue positionX;
    FieldValue positionY;
    FieldValue scale;
    FieldValue rotationZ;
    FieldValue anchorX;
    FieldValue anchorY;
    FieldValue anchorZ;
};

struct TransportFields {
    bool present = false;
    FieldValue type;
    FieldValue rangeMin;
    FieldValue rangeMax;
    FieldValue startMin;
    FieldValue startMax;
    FieldValue tempoSynced;
    FieldValue durationScalable;
};

struct ScopeFields {
    unsigned scope = 0;
    int deck = -1;
    int layer = -1;
    int column = -1;
    int group = -1;
    int clipOrdinal = -1;
    int builtinPasses = 0;
    int insertedPasses = 0;
    TransformFields transform;
    TransportFields transport;
    std::vector<std::pair<std::string, std::string>> invalid;
};

enum class FieldOutcome { Applied, NotApplied, Unsupported, Discarded };

struct FieldResult {
    unsigned scope = 0;
    int deck = -1;
    int layer = -1;
    int column = -1;
    int group = -1;
    std::string id;
    std::string name;
    std::string value;
    std::string target;
    MapAccuracy accuracy = MapAccuracy::NotSupported;
    FieldOutcome outcome = FieldOutcome::Unsupported;
    std::string reason;
};

struct FieldCounts {
    int applied = 0;
    int notApplied = 0;
    int unsupportedTransform = 0;
    int unsupportedTransport = 0;
    int discarded = 0;
    int neutral = 0;
    int invalid = 0;
    int animated = 0;
    int clamped = 0;
    int switchedOff = 0;
    int heldBack = 0;
    int passesBuiltin = 0;
    int passesInserted = 0;
    int passesEmpty = 0;
    int passesUnattached = 0;
};

struct FieldBuild {
    bool applyApproximate = false;
    std::vector<char> clipPlaced;
    std::array<bool, kGroupCount> groupTaken{};
};

const char* fieldOutcomeName(FieldOutcome outcome);
const char* scopeName(unsigned scope);
std::string fieldLine(const FieldResult& result);

void readFields(const XmlDocument& xml, Document& doc);
void applyFields(const Document& doc, const FieldBuild& build, std::vector<DeckData>& decks, Report& report);
void appendFieldClasses(const Document& doc, const Report& report, std::vector<Classification>& out);
nlohmann::json fieldsJson(const Document& doc, const Report& report);
std::string fieldsText(const Document& doc, const Report& report);

}
