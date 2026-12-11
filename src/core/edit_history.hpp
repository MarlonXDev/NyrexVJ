#pragma once

#include "core/composition.hpp"

#include <array>
#include <cstddef>
#include <deque>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace nvj {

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
    };

    struct Project {
        std::string name;
        float tempo = 128.0f;
        int size = kDefaultResolution;
        bool operator==(const Project&) const = default;
    };

    static Project projectOf(const Composition& comp);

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
    void followAudioFx(const Composition& comp, int bus, AudioFxParam param);
    void checkpointProject(const Composition& comp, const Project& before);
    void beginTransaction(const Composition& comp);
    void endTransaction(const Composition& comp);
    bool inTransaction() const { return depth_ > 0; }
    bool undo(Composition& comp, int clipCount);
    bool redo(Composition& comp, int clipCount);
    bool canUndo() const { return !undo_.empty() || dirty_; }
    bool canRedo() const { return !redo_.empty(); }
    size_t undoCount() const { return undo_.size(); }
    size_t redoCount() const { return redo_.size(); }
    size_t bytes() const;
    const Result& lastResult() const { return last_result_; }

private:
    struct State {
        DeckSettings deckSettings;
        std::array<Lfo, kLfoCount> lfos;
        int beatsPerBar = 4;
        std::array<bool, kDeckCount> deckUsed{};
        std::array<std::string, kDeckCount> deckNames;
        std::array<DeckData, kDeckCount> decks;
        Project project;
        AudioFxSettings audioFx;
        int shape = 0;
        bool operator==(const State& other) const {
            return deckSettings == other.deckSettings && lfos == other.lfos && beatsPerBar == other.beatsPerBar && deckUsed == other.deckUsed && deckNames == other.deckNames && decks == other.decks && audioFx == other.audioFx && shape == other.shape;
        }
    };

    enum class PartKind {
        Master,
        Layer,
        Group,
        Lfo,
        Settings,
        Name,
        Used,
        Bars,
        ProjectName,
        ProjectTempo,
        ProjectSize,
        AudioFx,
        Shape
    };

    struct PartId {
        PartKind kind = PartKind::Master;
        int deck = 0;
        int index = 0;
    };

    using PartValue = std::variant<Master, Layer, LayerGroup, Lfo, DeckSettings, std::string, bool, int, float>;

    struct Change {
        PartId id;
        PartValue before;
        PartValue after;
    };

    struct Step {
        std::vector<Change> changes;
        size_t bytes = 0;
    };

    static void capture(const Composition& comp, State& out);
    static void captureShared(const Composition& comp, State& out);
    static void captureActive(const Composition& comp, State& out);
    static bool sameActive(const State& a, const State& b, size_t active);
    static std::vector<Change> difference(const State& from, const State& to);
    static PartValue read(const State& state, const PartId& id);
    static void write(Composition& comp, const PartId& id, const PartValue& value);
    static void finish(Composition& comp, int clipCount);
    static size_t stepBytes(const Step& step);

    void ensure();
    void commit(const State& current, std::vector<Change> extra = {});
    bool step(Composition& comp, int clipCount, bool undoing);
    void trim();

    std::deque<Step> undo_;
    std::deque<Step> redo_;
    std::unique_ptr<State> baseline_;
    std::unique_ptr<State> last_;
    std::unique_ptr<State> scratch_;
    bool ready_ = false;
    bool dirty_ = false;
    double settle_ = 0.0;
    double sinceFull_ = 0.0;
    int scanDeck_ = -1;
    bool scratchSynced_ = false;
    int depth_ = 0;
    Result last_result_;
};

}
