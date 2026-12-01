#pragma once

#include "core/composition.hpp"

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
constexpr size_t kMaxTrackedPaths = 4096;
constexpr size_t kMaxInventoryPaths = 64;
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
    int deck = 0;
    int layer = 0;
    int column = 0;
    std::string name;
    std::string path;
    SourceKind source = SourceKind::Other;
};

struct LayerInfo {
    int index = 0;
    std::string blend;
    float opacity = 1.0f;
    int group = -1;
};

struct GroupInfo {
    std::string blend;
    float opacity = 1.0f;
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

struct Document {
    std::string name;
    std::string application;
    int versionMajor = 0;
    int versionMinor = 0;
    int versionMicro = 0;
    int width = 0;
    int height = 0;
    float bpm = 0.0f;
    bool tempoControllerEmpty = false;
    int declaredDecks = 0;
    int declaredLayers = 0;
    int declaredColumns = 0;
    int effectPasses = 0;
    std::vector<DeckInfo> decks;
    std::vector<LayerInfo> layers;
    std::vector<GroupInfo> groups;
    std::vector<ClipInfo> clips;
    Inventory inventory;
};

bool parseDocument(const std::string& text, Document& out, std::string& error);
bool loadDocument(const std::string& fileUtf8, Document& out, std::string& error);

int blendModeFor(const std::string& resolumeName, bool& known);

class MediaFinder {
public:
    MediaFinder(const std::string& compositionFileUtf8, const std::vector<std::string>& extraFoldersUtf8);

    std::string find(const std::string& recordedPath);

private:
    void buildIndex();

    std::vector<std::string> roots_;
    std::unordered_map<std::string, std::string> byName_;
    bool indexed_ = false;
    int linksSkipped_ = 0;

public:
    int linksSkipped() const { return linksSkipped_; }
};

enum class CellState { Imported, Missing, Unsupported, Generator, Router, Other, Outside };

struct CellResult {
    int deck = 0;
    int layer = 0;
    int column = 0;
    CellState state = CellState::Other;
    std::string name;
    std::string recordedPath;
    std::string file;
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
    int clipsRouter = 0;
    int clipsOther = 0;
    int effectPasses = 0;
    int layerBlendsMapped = 0;
    int groupsTaken = 0;
    int groupsSkipped = 0;
    int layersGrouped = 0;
    int layersGroupLost = 0;
    bool resolutionMatched = false;
    bool tempoTaken = false;
    std::vector<std::string> missing;
    std::vector<std::string> unsupported;
    std::vector<std::string> unknownBlends;
    std::vector<CellResult> cells;
    size_t cellsTotal = 0;
};

struct ResolvedClip {
    std::string file;
    bool missing = false;
    bool unsupported = false;
};

struct DedupeResult {
    std::unordered_map<std::string, std::string> canonical;
    int merged = 0;
    unsigned long long bytesSaved = 0;
    int unreadable = 0;
};

std::vector<ResolvedClip> resolveClips(const Document& doc, MediaFinder& finder);

nvj::Composition buildComposition(const Document& doc, const std::vector<ResolvedClip>& resolved, const std::function<int(const std::string& file)>& clipIndexFor, Report& report);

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
