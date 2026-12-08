#pragma once

#include "core/composition.hpp"
#include "core/resoport_automation.hpp"
#include "core/resoport_effects.hpp"
#include "core/resoport_fields.hpp"

#include <atomic>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nvj::resoport {

constexpr unsigned long long kMaxFileBytes = 192ull * 1024ull * 1024ull;
constexpr int kMaxDepth = 96;
constexpr size_t kMaxNodes = 3000000;
constexpr size_t kMaxAttributes = 256;
constexpr size_t kMaxValueLength = 8192;
constexpr size_t kMaxSearchEntries = 60000;
constexpr int kMaxSearchDepth = 6;
constexpr size_t kMaxListed = 12;
constexpr size_t kMaxReportNames = 4096;
constexpr size_t kMaxCandidates = 16;
constexpr size_t kMaxImportedText = 4096;
constexpr size_t kMaxExternalFolders = 256;
constexpr size_t kMaxRecordedPath = 4096;
constexpr size_t kMaxTrackedPaths = 4096;
constexpr size_t kMaxInventoryPaths = kMaxTrackedPaths;
constexpr size_t kMaxPathAttributes = 12;
constexpr size_t kMaxPathSamples = 3;
constexpr size_t kMaxSampleLength = 160;
constexpr size_t kMaxEffectEntries = 512;
constexpr size_t kMaxEffectParameters = 16;
constexpr size_t kMaxCellEntries = 8192;
constexpr size_t kMaxReportFiles = 20;
constexpr size_t kMaxBackups = 5;

struct XmlNode {
    std::string tag;
    std::vector<std::pair<std::string, std::string>> attributes;
    std::vector<int> children;
    int parent = -1;

    const std::string* attribute(const std::string& name) const;
};

struct XmlDocument {
    std::vector<XmlNode> nodes;
};

bool parseXml(const std::string& text, XmlDocument& out, std::string& error);

enum class SourceKind { Media, Generator, Router, Other };

struct ClipInfo {
    std::string id;
    int deck = 0;
    int layer = 0;
    int column = 0;
    std::string name;
    std::string path;
    SourceKind source = SourceKind::Other;
    int xmlNode = -1;
    std::string generatorType;
    std::string text;
    bool textFound = false;
    std::vector<std::string> generatorParams;
};

bool isTextGenerator(const std::string& type);

struct LayerInfo {
    int index = 0;
    std::string blend;
    float opacity = 1.0f;
    int group = -1;
    int xmlNode = -1;
};

struct GroupInfo {
    std::string blend;
    float opacity = 1.0f;
    int xmlNode = -1;
};

struct DeckInfo {
    std::string name;
};

struct PathSummary {
    std::string path;
    int count = 0;
    std::vector<std::string> attributes;
    std::vector<std::string> samples;
};

struct EffectEntry {
    int group = -1;
    int deck = -1;
    int layer = -1;
    int column = -1;
    std::string name;
    std::string type;
    std::vector<std::pair<std::string, std::string>> parameters;
};

struct Inventory {
    size_t nodes = 0;
    size_t readNodes = 0;
    size_t unreadNodes = 0;
    size_t unreadPaths = 0;
    bool pathsCapped = false;
    std::vector<PathSummary> unread;
    size_t effectsTotal = 0;
    size_t transformsTotal = 0;
    std::vector<EffectEntry> effects;
    std::vector<std::pair<std::string, int>> sourceTypes;
};

struct AdapterInfo {
    std::string id;
    bool verified = false;
    std::string versions;
    std::string note;
};

AdapterInfo adapterFor(const std::string& application, int major, int minor, int micro);

struct Document {
    AdapterInfo adapter;
    std::string name;
    std::string application;
    int versionMajor = 0;
    int versionMinor = 0;
    int versionMicro = 0;
    int width = 0;
    int height = 0;
    float bpm = 0.0f;
    bool tempoControllerEmpty = false;
    bool tempoOutOfRange = false;
    float tempoRejected = 0.0f;
    int declaredDecks = 0;
    int declaredLayers = 0;
    int declaredColumns = 0;
    int effectPasses = 0;
    std::vector<DeckInfo> decks;
    std::vector<LayerInfo> layers;
    std::vector<GroupInfo> groups;
    std::vector<ClipInfo> clips;
    Inventory inventory;
    std::vector<ScopeFields> fields;
    size_t fieldScopesDropped = 0;
    int fieldPassesUnattached = 0;
    std::vector<ChainEffect> chain;
    size_t chainTotal = 0;
    size_t chainDropped = 0;
    AutomationInventory automation;
};

bool parseDocument(const std::string& text, Document& out, std::string& error);
bool loadDocument(const std::string& fileUtf8, Document& out, std::string& error);

int blendModeFor(const std::string& resolumeName, bool& known);

struct RecordedPath {
    std::string original;
    std::string native;
    std::vector<std::string> components;
    std::string name;
    bool absolute = false;
    bool uri = false;
    bool windowsStyle = false;
    bool parentSteps = false;
};

RecordedPath parseRecordedPath(const std::string& recorded);
std::string foldName(const std::string& utf8);

struct MediaCandidate {
    std::string file;
    std::string relative;
    unsigned long long size = 0;
    int score = 0;
};

enum class MatchState { Found, Ambiguous, Missing };

struct MediaMatch {
    MatchState state = MatchState::Missing;
    std::string file;
    std::vector<MediaCandidate> candidates;
    bool external = false;
    std::string how;
};

class MediaFinder {
public:
    MediaFinder(const std::string& compositionFileUtf8, const std::vector<std::string>& extraFoldersUtf8);

    MediaMatch lookup(const std::string& recordedPath);
    std::string find(const std::string& recordedPath);
    bool insideRoots(const std::string& fileUtf8) const;

private:
    void buildIndex();

    std::vector<std::string> roots_;
    std::unordered_map<std::string, std::vector<MediaCandidate>> byName_;
    bool indexed_ = false;
    int linksSkipped_ = 0;

public:
    int linksSkipped() const { return linksSkipped_; }
    bool indexCapped() const { return capped_; }
    void setCancel(const std::atomic<bool>* cancel) { cancel_ = cancel; }
    bool cancelled() const { return cancel_ != nullptr && cancel_->load(); }

private:
    bool capped_ = false;
    const std::atomic<bool>* cancel_ = nullptr;
};

enum class CellState { Imported, Missing, Unsupported, Generator, Router, Other, Outside, Ambiguous, External, Deselected, Collided, TextClip };

struct CellResult {
    std::string id;
    std::string how;
    std::vector<std::string> candidates;
    bool placeholder = false;
    int deck = 0;
    int layer = 0;
    int column = 0;
    CellState state = CellState::Other;
    std::string name;
    std::string recordedPath;
    std::string file;
    std::string text;
    std::vector<std::string> notTakenOver;
};

enum class Fidelity { Exact, Approximate, NotSupported };

struct Classification {
    std::string object;
    Fidelity fidelity = Fidelity::Exact;
    int count = 0;
    std::string reason;
};

struct Report {
    int decksImported = 0;
    int decksSkipped = 0;
    int layersSkipped = 0;
    int clipsImported = 0;
    int clipsSkippedPosition = 0;
    int clipsMissing = 0;
    int clipsUnsupported = 0;
    int clipsGenerator = 0;
    int clipsText = 0;
    int textClipsHeldBack = 0;
    int clipsRouter = 0;
    int clipsOther = 0;
    int clipsAmbiguous = 0;
    int clipsExternal = 0;
    int clipsDeselected = 0;
    int cellsCollided = 0;
    int columnsSkipped = 0;
    int decksDeselected = 0;
    int decksEmpty = 0;
    int placeholders = 0;
    int placeholdersLost = 0;
    int labelsKept = 0;
    int transformPasses = 0;
    bool merged = false;
    std::vector<std::string> ambiguous;
    std::vector<std::string> external;
    std::vector<std::string> neededFiles;
    int effectPasses = 0;
    int layerBlendsMapped = 0;
    int layerBlendsNameOnly = 0;
    int deckNamesCut = 0;
    int groupsTaken = 0;
    int groupsSkipped = 0;
    int layersGrouped = 0;
    int layersGroupLost = 0;
    bool resolutionMatched = false;
    bool tempoTaken = false;
    std::vector<std::string> missing;
    std::vector<std::string> unsupported;
    std::vector<std::string> unknownBlends;
    std::vector<std::string> blendsNameOnly;
    std::vector<CellResult> cells;
    size_t cellsTotal = 0;
    bool approximateRequested = false;
    FieldCounts fieldCounts;
    std::vector<FieldResult> fields;
    size_t fieldsTotal = 0;
    ChainCounts chainCounts;
    std::vector<EffectResult> chainResults;
};

struct ResolvedClip {
    std::string file;
    bool missing = false;
    bool unsupported = false;
    bool ambiguous = false;
    bool external = false;
    std::string how;
    std::vector<MediaCandidate> candidates;
};

bool chooseCandidate(std::vector<ResolvedClip>& resolved, const Document& doc, const std::string& recordedPath, const std::string& file);
std::vector<std::string> externalFolders(const Document& doc, const std::vector<ResolvedClip>& resolved);

struct DedupeResult {
    std::unordered_map<std::string, std::string> canonical;
    int merged = 0;
    unsigned long long bytesSaved = 0;
    int unreadable = 0;
};

std::vector<ResolvedClip> resolveClips(const Document& doc, MediaFinder& finder);

struct BuildOptions {
    std::vector<bool> deckSelected;
    bool allowExternal = true;
    std::function<int(const std::string& mediaFileName)> placeholderFor;
    std::function<std::string(int clipIndex)> clipNameAt;
    bool applyApproximate = false;
    const std::vector<EffectRow>* effectRows = nullptr;
    std::function<int(const ClipInfo& clip)> textClipFor;
};

nvj::Composition buildComposition(const Document& doc, const std::vector<ResolvedClip>& resolved, const std::function<int(const std::string& file)>& clipIndexFor, Report& report);
nvj::Composition buildComposition(const Document& doc, const std::vector<ResolvedClip>& resolved, const std::function<int(const std::string& file)>& clipIndexFor, Report& report, const BuildOptions& options);

struct MergeResult {
    int decksPlaced = 0;
    int decksNoRoom = 0;
    std::vector<int> slots;
};

MergeResult mergeDecks(nvj::Composition& target, const nvj::Composition& imported, const std::vector<int>& importedDecks);
std::vector<int> usedDecks(const nvj::Composition& imported);

std::vector<Classification> classify(const Document& doc, const Report& report);
const char* fidelityName(Fidelity fidelity);
const char* cellStateName(CellState state);

DedupeResult dedupeByContent(const std::vector<std::string>& files);

struct ReportContext {
    std::string sourceFile;
    std::string sourceSha256;
    std::string stamp;
    int duplicatesMerged = 0;
    unsigned long long duplicateBytes = 0;
    int linksSkipped = 0;
    bool indexCapped = false;
    std::string mode;
    std::string outcome;
    std::vector<std::string> failures;
    std::string backupName;
    const std::unordered_map<std::string, std::string>* libraryNames = nullptr;
};

std::string reportJson(const Document& doc, const Report& report, const ReportContext& context);
std::string reportText(const Document& doc, const Report& report, const ReportContext& context);

struct ReportFiles {
    std::string json;
    std::string text;
};

bool writeReportFiles(const std::string& folderUtf8, const std::string& compositionName, const std::string& stamp, const std::string& json, const std::string& text, ReportFiles& written, std::string& error);

std::string stampNow();
std::string backupPresetName(const std::string& stamp);
bool isBackupPresetName(const std::string& name);
std::vector<std::string> backupsToRemove(const std::vector<std::string>& presetNames, size_t keep);

}
