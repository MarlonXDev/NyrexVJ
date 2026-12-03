#pragma once

#include "core/resoport_mapping.hpp"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace nvj::resoport {

struct XmlDocument;
struct Document;
struct Report;
struct Classification;

constexpr size_t kMaxEnvelopes = 256;
constexpr size_t kMaxEnvelopePoints = 1024;
constexpr size_t kMaxGeneratorEntries = 512;
constexpr size_t kMaxAreaExamples = 5;
constexpr size_t kMaxSettingEntries = 16;

struct EnvelopePoint {
    std::string x;
    std::string y;
    std::string curve;
    bool valid = false;
};

struct EnvelopeEntry {
    unsigned scope = kScopeComposition;
    int deck = -1;
    int layer = -1;
    int column = -1;
    int group = -1;
    int clipOrdinal = -1;
    std::string ownerTag;
    std::string ownerBase;
    std::string ownerType;
    std::string ownerName;
    std::string ownerTypeId;
    int chainIndex = -1;
    std::string param;
    std::string paramKind;
    std::string paramKey;
    std::string paramValue;
    std::string paramDefault;
    std::string altName;
    std::string uniqueId;
    std::string durationDefault;
    std::string durationUser;
    std::string phase;
    std::string beatsDuration;
    std::string manualBeats;
    std::string detectedBeats;
    std::string playMode;
    std::vector<EnvelopePoint> points;
    size_t pointsTotal = 0;
    int pointsInvalid = 0;
    std::vector<std::string> curves;
};

enum class GeneratorKind { Wire, Ffgl, Other };

struct GeneratorEntry {
    GeneratorKind kind = GeneratorKind::Other;
    unsigned scope = kScopeComposition;
    int deck = -1;
    int layer = -1;
    int column = -1;
    int group = -1;
    int clipOrdinal = -1;
    std::string type;
    std::string name;
    std::string uniqueTypeId;
    std::string plugin;
    size_t paramsTotal = 0;
    int envelopes = 0;
    std::vector<std::string> otherChildren;
};

struct SettingEntry {
    std::string name;
    std::string value;
    std::string defaultValue;
};

struct CompositionSettings {
    bool hasSpeed = false;
    std::string speed;
    std::string speedDefault;
    std::vector<SettingEntry> presets;
    int notesTotal = 0;
    int notesWithText = 0;
    std::vector<std::string> notes;
    bool hasRelative = false;
    std::string relative;
    bool tempoPresent = false;
    int tempoChildren = 0;
    bool crossfaderPresent = false;
    std::string crossfaderMixer;
    int columnsWithGroup = 0;
    int audioTracks = 0;
    int audioTracksWithEffects = 0;
    int foldStates = 0;
    int foldDashboard = 0;
};

struct AreaFinding {
    std::string id;
    int count = 0;
    std::vector<std::string> examples;
};

struct AutomationInventory {
    std::vector<EnvelopeEntry> envelopes;
    size_t envelopesTotal = 0;
    size_t envelopesDropped = 0;
    size_t pointsTotal = 0;
    std::vector<GeneratorEntry> generators;
    size_t generatorsTotal = 0;
    size_t generatorsDropped = 0;
    int wireGenerators = 0;
    int ffglGenerators = 0;
    int otherGenerators = 0;
    CompositionSettings composition;
    std::vector<AreaFinding> areas;
};

struct AutomationRow {
    const char* id;
    const char* xmlName;
    const char* xmlPath;
    const char* target;
    MapAccuracy accuracy;
    const char* state;
    const char* evidence;
    const char* reason;
    const char* probes;
};

const std::vector<AutomationRow>& automationRows();
const AutomationRow& automationRow(const char* id);
std::vector<std::string> automationTableLines();
std::vector<std::string> automationTableProblems(const std::vector<AutomationRow>& rows);
std::vector<std::string> nameTokens(const std::string& name);
bool probeMatches(const std::string& probes, const std::vector<std::string>& tokens);

void readAutomation(const XmlDocument& xml, Document& doc);
void appendAutomationClasses(const Document& doc, const Report& report, std::vector<Classification>& out);
nlohmann::json automationJson(const Document& doc, const Report& report);
std::string automationText(const Document& doc, const Report& report);
std::string envelopeReason(const Document& doc, const Report& report, const EnvelopeEntry& entry);
std::string envelopeLine(const Document& doc, const Report& report, const EnvelopeEntry& entry);
std::string generatorLine(const GeneratorEntry& entry);
std::vector<std::string> automationLines(const Document& doc, const Report& report);
int settingsFound(const Document& doc);
int areasNotFound(const Document& doc);
int areasFound(const Document& doc);

}
