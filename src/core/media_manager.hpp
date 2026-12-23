#pragma once

#include "core/composition.hpp"
#include "render/clip_library.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace nvj::media {

constexpr size_t kMaxPlaces = 16;
constexpr size_t kMaxFolders = 8;
constexpr size_t kMaxPathBytes = 1024;
constexpr int kScanDepth = 6;
constexpr size_t kScanEntries = 20000;
constexpr size_t kScanFiles = 8192;
constexpr size_t kMaxHashFiles = 1024;
constexpr unsigned long long kReserveBytes = 64ull * 1024ull * 1024ull;

using Cancel = const std::atomic<bool>*;
using Progress = std::function<void(unsigned long long done, unsigned long long total)>;

inline bool cancelled(Cancel cancel) {
    return cancel != nullptr && cancel->load(std::memory_order_relaxed);
}

enum class Kind { None, Image, Video, Audio };

std::string foldName(const std::string& text);
bool safeFileStem(const std::string& stem);
Kind kindOfClipName(const std::string& clipName);
Kind kindOfFileName(const std::string& fileName);
std::string stemOfClipName(const std::string& clipName);
std::string extensionOf(const std::string& fileName);
std::filesystem::path pathFromText(const std::string& text);
std::string textFromPath(const std::filesystem::path& path);
std::string findNamedFile(const std::filesystem::path& folder, const std::string& stem, Kind kind);

struct Cell {
    int layer = 0;
    int column = 0;
    bool operator==(const Cell&) const = default;
};

class CellSelection {
public:
    void clear();
    void set(int layer, int column);
    void toggle(int layer, int column);
    void extend(int layer, int column);
    bool contains(int layer, int column) const;
    bool empty() const { return size() == 0; }
    size_t size() const;
    std::vector<Cell> cells() const;
    bool hasAnchor() const { return anchored_; }
    Cell anchor() const { return anchor_; }
    bool operator==(const CellSelection& other) const { return rows_ == other.rows_; }

private:
    static bool inside(int layer, int column);

    std::array<std::uint32_t, kLayerCount> rows_{};
    Cell anchor_;
    bool anchored_ = false;
};

struct MovePlan {
    bool ok = false;
    std::string error;
    size_t cells = 0;
    size_t filled = 0;
    size_t overwrites = 0;
    size_t stopsPlaying = 0;
};

MovePlan planCellMove(const std::array<Layer, kLayerCount>& layers, const CellSelection& selection, int toLayer, int toColumn, bool duplicate);
size_t applyCellMove(std::array<Layer, kLayerCount>& layers, const CellSelection& selection, int toLayer, int toColumn, bool duplicate, CellSelection* moved);
bool swapCells(std::array<Layer, kLayerCount>& layers, int layerA, int columnA, int layerB, int columnB);
size_t clearCells(std::array<Layer, kLayerCount>& layers, const CellSelection& selection);
bool pushCells(std::array<Layer, kLayerCount>& layers, int layer, int column);

struct CellPatch {
    bool setLoop = false;
    LoopMode loop = LoopMode::Loop;
    bool setSpeed = false;
    float speed = 1.0f;
    bool setSync = false;
    float syncBeats = 0.0f;
    bool setTrigger = false;
    TriggerMode trigger = TriggerMode::Normal;
    bool setStart = false;
    StartMode start = StartMode::Restart;
    bool setQuantize = false;
    int quantize = kTransportGridInherit;
    bool setIgnoreColumn = false;
    bool ignoreColumn = false;

    bool empty() const;
};

struct SharedSettings {
    size_t cells = 0;
    LoopMode loop = LoopMode::Loop;
    bool loopMixed = false;
    float speed = 1.0f;
    bool speedMixed = false;
    float syncBeats = 0.0f;
    bool syncMixed = false;
    TriggerMode trigger = TriggerMode::Normal;
    bool triggerMixed = false;
    StartMode start = StartMode::Restart;
    bool startMixed = false;
    int quantize = kTransportGridInherit;
    bool quantizeMixed = false;
    bool ignoreColumn = false;
    bool ignoreMixed = false;
};

SharedSettings sharedSettings(const std::array<Layer, kLayerCount>& layers, const CellSelection& selection);
size_t applyPatch(std::array<Layer, kLayerCount>& layers, const CellSelection& selection, const CellPatch& patch);

struct Place {
    int deck = 0;
    int layer = 0;
    int column = 0;
};

struct Usage {
    size_t count = 0;
    std::vector<Place> places;
};

std::vector<Usage> usageByClip(const Composition& comp, size_t clipCount);

struct MissingItem {
    int clip = -1;
    std::string name;
    Kind kind = Kind::None;
    bool placeholder = false;
    std::string path;
    size_t references = 0;
    std::vector<Place> places;
};

std::vector<MissingItem> missingItems(const Composition& comp, const std::vector<ClipDef>& library);

enum class CopyOutcome { Done, Cancelled, Failed };

CopyOutcome copyFileSafely(const std::filesystem::path& from, const std::filesystem::path& to, Cancel cancel, const Progress& progress, std::string& error);

struct RelinkResult {
    bool ok = false;
    bool alreadyThere = false;
    bool cancelled = false;
    std::string target;
    std::string error;
};

RelinkResult relinkClip(const std::string& clipName, const std::string& sourceFile, const std::filesystem::path& mediaFolder, Cancel cancel, const Progress& progress);

struct FoundFile {
    std::string path;
    std::string name;
    unsigned long long bytes = 0;
    Kind kind = Kind::None;
    int depth = 0;
    bool sequence = false;
};

struct FolderScan {
    std::vector<FoundFile> files;
    size_t visited = 0;
    bool truncated = false;
    bool cancelled = false;
    std::string error;
};

FolderScan scanFolder(const std::filesystem::path& folder, int maxDepth, size_t maxEntries, size_t maxFiles, Cancel cancel);

struct Candidate {
    int clip = -1;
    std::string clipName;
    std::string path;
    unsigned long long bytes = 0;
    size_t alternatives = 0;
};

std::vector<Candidate> matchMissing(const std::vector<MissingItem>& missing, const FolderScan& scan);

struct HashInput {
    size_t index = 0;
    std::string name;
    std::string path;
};

struct DuplicateMember {
    size_t index = 0;
    std::string name;
    std::string path;
};

struct DuplicateGroup {
    std::string hash;
    unsigned long long bytes = 0;
    std::vector<DuplicateMember> members;
};

struct DuplicateScan {
    std::vector<DuplicateGroup> groups;
    size_t files = 0;
    size_t hashed = 0;
    size_t unreadable = 0;
    unsigned long long hashedBytes = 0;
    bool cancelled = false;
    bool truncated = false;
};

DuplicateScan findDuplicates(const std::vector<HashInput>& inputs, size_t maxFiles, Cancel cancel, const Progress& progress);

enum class CollectState { Copy, AlreadyThere, Missing, Blocked };

struct CollectInput {
    size_t index = 0;
    std::string name;
    std::string path;
    size_t references = 0;
};

struct CollectItem {
    size_t index = 0;
    std::string name;
    std::string source;
    std::string target;
    unsigned long long bytes = 0;
    size_t references = 0;
    CollectState state = CollectState::Copy;
    std::string detail;
    bool sequence = false;
};

struct CollectPlan {
    std::filesystem::path folder;
    std::vector<CollectItem> items;
    unsigned long long copyBytes = 0;
    unsigned long long freeBytes = 0;
    bool enoughSpace = true;
    bool cancelled = false;

    size_t count(CollectState state) const;
};

CollectPlan planCollect(const std::vector<CollectInput>& inputs, const std::filesystem::path& folder, Cancel cancel);

struct CollectResult {
    size_t copied = 0;
    size_t skipped = 0;
    size_t failed = 0;
    unsigned long long bytes = 0;
    bool cancelled = false;
    std::vector<std::string> errors;
    std::vector<std::pair<size_t, std::string>> placed;
};

CollectResult runCollect(const CollectPlan& plan, Cancel cancel, const Progress& progress);

}
