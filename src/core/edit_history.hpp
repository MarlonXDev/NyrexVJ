#pragma once

#include "core/composition.hpp"
#include "core/edit_fields.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <unordered_set>
#include <variant>
#include <vector>

namespace nvj {

struct PlayingColumns {
    int deck = 0;
    std::array<int, kLayerCount> kept = noKeptLayers();
    std::array<std::array<std::int8_t, kLayerCount>, kDeckCount> columns{};
    ColumnPilot pilot;
    int leadLayer = -1;
};

PlayingColumns playingColumns(const Composition& comp);

class EditHistory {
public:
    static constexpr size_t kLimit = 64;
    static constexpr size_t kMaxBytes = 16u * 1024u * 1024u;
    static constexpr double kSettleSeconds = 0.35;
    static constexpr double kFullScanSeconds = 0.1;

    struct Result {
        bool done = false;
        size_t changed = 0;
        size_t skipped = 0;
        int size = -1;
        int deck = -1;
        bool lineup = false;
    };

    struct Project {
        std::string name;
        float tempo = 128.0f;
        int size = kDefaultResolution;
        bool operator==(const Project&) const = default;
    };

    static Project projectOf(const Composition& comp);
    static void restoreRest(Composition& comp, const Composition& from);

    class Transaction {
    public:
        Transaction(EditHistory& history, const Composition& comp) : history_(history), comp_(comp) { history_.beginTransaction(comp_); }
        ~Transaction() { history_.endTransaction(comp_); }
        Transaction(const Transaction&) = delete;
        Transaction& operator=(const Transaction&) = delete;

    private:
        EditHistory& history_;
        const Composition& comp_;
    };

    void reset(const Composition& comp);
    void observe(const Composition& comp, double dt, bool interacting);
    void checkpoint(const Composition& comp);
    void adopt(const Composition& comp);
    void beginAutomation(const Composition& comp);
    void endAutomation(const Composition& comp);
    void followAudioFx(const Composition& comp, int bus, AudioFxParam param);
    void checkpointProject(const Composition& comp, const Project& before);
    void beginTransaction(const Composition& comp);
    void endTransaction(const Composition& comp);
    bool inTransaction() const { return depth_ > 0; }
    bool undo(Composition& comp, int clipCount, int onlyDeck = -1);
    bool redo(Composition& comp, int clipCount, int onlyDeck = -1);
    bool canUndo() const { return !undo_.empty() || dirty_; }
    bool canRedo() const { return !redo_.empty(); }
    size_t undoCount() const { return undo_.size(); }
    size_t redoCount() const { return redo_.size(); }
    size_t bytes() const;
    const Result& lastResult() const { return last_result_; }

private:
    struct State {
        DeckSettings deckSettings;
        LookBook looks;
        std::array<Lfo, kLfoCount> lfos;
        int beatsPerBar = 4;
        std::array<bool, kDeckCount> deckUsed{};
        std::array<std::string, kDeckCount> deckNames;
        std::array<DeckData, kDeckCount> decks;
        Project project;
        AudioFxSettings audioFx;
        int shape = 0;
        ShapeOrder order;
        LineUp lineup;
        PlayingColumns playing;
        bool operator==(const State& other) const {
            return deckSettings == other.deckSettings && looks == other.looks && lfos == other.lfos && beatsPerBar == other.beatsPerBar && deckUsed == other.deckUsed && deckNames == other.deckNames && decks == other.decks && audioFx == other.audioFx && shape == other.shape && order == other.order && lineup == other.lineup;
        }
    };

    enum class PartKind {
        Master,
        Layer,
        Group,
        Lfo,
        Settings,
        Looks,
        Name,
        Used,
        Bars,
        ProjectName,
        ProjectTempo,
        ProjectSize,
        AudioFx,
        Shape,
        Order,
        LineUp
    };

    struct PartId {
        PartKind kind = PartKind::Master;
        int deck = 0;
        int index = 0;
    };

    using PartValue = std::variant<Master, Layer, LayerGroup, Lfo, DeckSettings, LookBook, std::string, bool, int, float, ShapeOrder, LineUp>;

    struct Change {
        PartId id;
        PartValue before;
        PartValue after;
    };

    struct Step {
        std::vector<Change> changes;
        PlayingColumns before;
        PlayingColumns after;
        size_t bytes = 0;
    };

    static void capture(const Composition& comp, State& out);
    static void captureShared(const Composition& comp, State& out);
    static void captureActive(const Composition& comp, State& out);
    static void captureKept(const Composition& comp, State& out);
    static bool sameActive(const State& a, const State& b, size_t active, const std::array<int, kLayerCount>& keptHome);
    static std::vector<Change> difference(const State& from, const State& to);
    static PartValue read(const State& state, const PartId& id);
    static void write(Composition& comp, const PartId& id, const PartValue& value);
    static void finish(Composition& comp, int clipCount);
    static size_t stepBytes(const Step& step);

    static constexpr size_t kLiveParts = static_cast<size_t>(kLayerCount + kGroupCount + 1);
    struct LivePart {
        PartKind kind = PartKind::Layer;
        int index = 0;
    };
    static LivePart livePart(size_t part);
    static void readLive(const Composition& comp, size_t part, std::vector<LiveValue>& out);
    static std::uint64_t packTouched(const PartId& id, const LiveKey& key);
    static void unpackTouched(std::uint64_t packed, PartId& id, LiveKey& key);
    void absorb(const PartId& id, const LiveKey& key, double value);
    void settleAutomation();

    void ensure();
    void commit(const State& current, std::vector<Change> extra = {});
    bool step(Composition& comp, int clipCount, bool undoing, int onlyDeck);
    static bool takeStep(std::deque<Step>& steps, int onlyDeck, Step& taken);
    static bool deckPart(PartKind kind);
    void trim();

    std::deque<Step> undo_;
    std::deque<Step> redo_;
    std::unique_ptr<State> baseline_;
    std::unique_ptr<State> last_;
    std::unique_ptr<State> scratch_;
    PlayingColumns edited_;
    bool ready_ = false;
    bool dirty_ = false;
    double settle_ = 0.0;
    double sinceFull_ = 0.0;
    int scanDeck_ = -1;
    bool scratchSynced_ = false;
    int depth_ = 0;
    int automationDeck_ = -1;
    std::array<std::vector<LiveValue>, kLiveParts> liveBefore_;
    std::vector<LiveValue> liveAfter_;
    std::unordered_set<std::uint64_t> touched_;
    Result last_result_;
};

}
