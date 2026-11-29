#pragma once

#include "core/collab_session.hpp"
#include "core/composition.hpp"
#include "core/cue_list.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace nvj::collab {

constexpr size_t kMaxUndoEntries = 64;
constexpr size_t kMaxListedPaths = 64;

struct CueTable {
    std::vector<Cue> cues;
    std::vector<std::string> ids;
};

std::vector<std::string> matchCueIds(const CueTable& known, const std::vector<Cue>& now, const RandomSource& random);

struct ProjectCache {
    std::array<DeckData, kDeckCount> source;
    std::array<Json, kDeckCount> master;
    std::array<Json, kDeckCount> layers;
    std::array<bool, kDeckCount> valid{};
};

Json projectFromShow(const Composition& comp, const CueTable& cues, ProjectCache* cache = nullptr);
bool applyProjectToShow(Composition& comp, CueTable& cues, const Json& root, std::vector<std::string>& warnings, std::string& error);

bool livePath(const Path& path, int activeDeck);

struct BridgeConfig {
    bool protectLive = true;
    bool autoShare = false;
    size_t maxOpsPerSubmit = 64;
    double interval = 0.25;
};

enum class JoinMode { TakeShared, KeepMine, Host };

struct PendingChange {
    Path path;
    Json mine;
    Json theirs;
    bool mineMissing = false;
    bool theirsMissing = false;
};

struct BridgeStatus {
    size_t held = 0;
    size_t outgoing = 0;
    size_t conflicts = 0;
    size_t unmatched = 0;
    size_t refused = 0;
    std::uint64_t appliedRemote = 0;
    std::uint64_t shared = 0;
    std::uint64_t refusedOps = 0;
    std::uint64_t conflictOps = 0;
    std::uint64_t runs = 0;
    double lastMicros = 0.0;
    double worstMicros = 0.0;
    std::vector<PendingChange> heldList;
    std::vector<PendingChange> outgoingList;
    std::vector<PendingChange> conflictList;
};

struct UndoResult {
    size_t changed = 0;
    size_t skipped = 0;
};

class Bridge {
public:
    Bridge(const RandomSource& random, const BridgeConfig& config);

    void configure(const BridgeConfig& config) { config_ = config; }
    const BridgeConfig& config() const { return config_; }

    void reset();
    bool joined() const { return joined_; }
    void join(const Composition& comp, const std::vector<Cue>& cues, const Json& theirs, JoinMode mode);
    Json capture(const Composition& comp, const std::vector<Cue>& cues);

    void update(Composition& comp, std::vector<Cue>& cues, Endpoint& endpoint, double now);

    void requestShare() { shareRequested_ = true; wake_ = true; }
    void requestTakeLive() { takeLive_ = true; wake_ = true; }
    void takeTheirs(const Path& path);
    void keepMine(const Path& path);
    UndoResult undo(Composition& comp, std::vector<Cue>& cues, const Endpoint& endpoint);
    UndoResult redo(Composition& comp, std::vector<Cue>& cues, const Endpoint& endpoint);
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }

    const BridgeStatus& status() const { return status_; }
    const Json& base() const { return base_; }
    const std::vector<std::string>& warnings() const { return warnings_; }

private:
    struct Slot {
        Json value;
        bool missing = true;
    };
    struct Change {
        Path path;
        Json prev;
        Json next;
        bool prevMissing = false;
        bool nextMissing = false;
    };
    struct Entry {
        std::vector<Change> changes;
    };
    struct Flight {
        std::vector<Op> ops;
        std::vector<Json> values;
        std::vector<bool> missing;
        bool active = false;
    };

    bool unchanged(const Composition& comp, const std::vector<Cue>& cues) const;
    bool applyPaths(Composition& comp, std::vector<Cue>& cues, const Json& mine, const Json& theirs, const std::vector<Path>& paths);
    void setBase(const Path& path, const Json& value, bool missing);
    void processReport(const SubmitReport& report, const Endpoint& endpoint);
    UndoResult step(Composition& comp, std::vector<Cue>& cues, const Endpoint& endpoint, std::vector<Entry>& from, std::vector<Entry>& to);
    void pushUndo(Entry entry);

    RandomSource random_;
    BridgeConfig config_;
    Json base_;
    bool joined_ = false;
    CueTable known_;
    Flight flight_;
    std::vector<Entry> undo_;
    std::vector<Entry> redo_;
    std::map<Path, Slot> unmatched_;
    std::map<Path, Slot> refused_;
    std::vector<Path> takePaths_;
    std::vector<Path> mineOverrides_;
    std::vector<Path> historyPaths_;
    double now_ = 0.0;
    Composition last_;
    std::vector<Cue> lastCues_;
    bool haveLast_ = false;
    bool shareRequested_ = false;
    bool takeLive_ = false;
    bool wake_ = false;
    double lastRun_ = -1.0e9;
    std::uint64_t lastSeq_ = ~0ull;
    double backoffUntil_ = 0.0;
    BridgeStatus status_;
    std::vector<std::string> warnings_;
    ProjectCache cache_;
};

}
