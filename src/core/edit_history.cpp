#include "core/edit_history.hpp"

#include <algorithm>
#include <utility>

namespace nvj {

EditHistory::Project EditHistory::projectOf(const Composition& comp) {
    Project project;
    project.name = comp.name;
    project.tempo = comp.bpm;
    project.size = comp.resolution;
    return project;
}

namespace {

void tidySlots(EffectChain& slots) {
    for (EffectSlot& slot : slots) {
        if (slot.loose) {
            slot = EffectSlot{};
        }
    }
}

void tidyDeck(DeckData& deck) {
    for (Layer& layer : deck.layers) {
        layer.activeColumn = -1;
        for (size_t c = 0; c < layer.cells.size(); ++c) {
            if (layer.guestOf[c] != 0) {
                layer.cells[c] = -1;
                layer.guestOf[c] = 0;
            }
        }
        tidySlots(layer.fx);
    }
    for (LayerGroup& group : deck.groups) {
        tidySlots(group.fx);
    }
    tidySlots(deck.master.fx);
}

size_t activeIndex(const Composition& comp) {
    return static_cast<size_t>(std::clamp(comp.activeDeck, 0, kDeckCount - 1));
}

}

void EditHistory::captureShared(const Composition& comp, State& state) {
    state.deckSettings = comp.deckSettings;
    state.lfos = comp.modulators.lfos;
    state.beatsPerBar = comp.beatsPerBar;
    state.deckUsed = comp.deckUsed;
    state.deckNames = comp.deckNames;
    state.project = projectOf(comp);
    state.audioFx = comp.audioMix.fx;
    state.shape = comp.layerCount * 100 + comp.columnCount;
}

void EditHistory::captureActive(const Composition& comp, State& state) {
    captureShared(comp, state);
    DeckData& deck = state.decks[activeIndex(comp)];
    deck = captureDeck(comp);
    tidyDeck(deck);
}

void EditHistory::capture(const Composition& comp, State& state) {
    captureShared(comp, state);
    state.decks = comp.decks;
    const size_t active = activeIndex(comp);
    state.decks[active] = captureDeck(comp);
    for (DeckData& deck : state.decks) {
        tidyDeck(deck);
    }
}

bool EditHistory::sameActive(const State& a, const State& b, size_t active) {
    return a.deckSettings == b.deckSettings && a.lfos == b.lfos && a.beatsPerBar == b.beatsPerBar && a.deckUsed == b.deckUsed && a.deckNames == b.deckNames && a.audioFx == b.audioFx && a.shape == b.shape && a.decks[active] == b.decks[active];
}

std::vector<EditHistory::Change> EditHistory::difference(const State& from, const State& to) {
    std::vector<Change> changes;
    const auto add = [&changes](PartKind kind, int deck, int index, PartValue before, PartValue after) {
        changes.push_back(Change{PartId{kind, deck, index}, std::move(before), std::move(after)});
    };
    for (int d = 0; d < kDeckCount; ++d) {
        const size_t di = static_cast<size_t>(d);
        if (from.deckUsed[di] != to.deckUsed[di]) {
            add(PartKind::Used, d, 0, from.deckUsed[di], to.deckUsed[di]);
        }
        if (from.deckNames[di] != to.deckNames[di]) {
            add(PartKind::Name, d, 0, from.deckNames[di], to.deckNames[di]);
        }
        if (!(from.decks[di].master == to.decks[di].master)) {
            add(PartKind::Master, d, 0, from.decks[di].master, to.decks[di].master);
        }
        for (int l = 0; l < kLayerCount; ++l) {
            const size_t li = static_cast<size_t>(l);
            if (!(from.decks[di].layers[li] == to.decks[di].layers[li])) {
                add(PartKind::Layer, d, l, from.decks[di].layers[li], to.decks[di].layers[li]);
            }
        }
        for (int g = 0; g < kGroupCount; ++g) {
            const size_t gi = static_cast<size_t>(g);
            if (!(from.decks[di].groups[gi] == to.decks[di].groups[gi])) {
                add(PartKind::Group, d, g, from.decks[di].groups[gi], to.decks[di].groups[gi]);
            }
        }
    }
    for (int i = 0; i < kLfoCount; ++i) {
        const size_t ii = static_cast<size_t>(i);
        if (!(from.lfos[ii] == to.lfos[ii])) {
            add(PartKind::Lfo, 0, i, from.lfos[ii], to.lfos[ii]);
        }
    }
    if (!(from.deckSettings == to.deckSettings)) {
        add(PartKind::Settings, 0, 0, from.deckSettings, to.deckSettings);
    }
    if (from.beatsPerBar != to.beatsPerBar) {
        add(PartKind::Bars, 0, 0, from.beatsPerBar, to.beatsPerBar);
    }
    if (from.shape != to.shape) {
        add(PartKind::Shape, 0, 0, from.shape, to.shape);
    }
    for (int bus = 0; bus < kAudioFxBuses; ++bus) {
        if (from.audioFx.bus(bus) == to.audioFx.bus(bus)) {
            continue;
        }
        for (int p = 0; p < kAudioFxParamCount; ++p) {
            const AudioFxParam param = static_cast<AudioFxParam>(p);
            const float before = audioFxParamValue(from.audioFx.bus(bus), param);
            const float after = audioFxParamValue(to.audioFx.bus(bus), param);
            if (before != after) {
                add(PartKind::AudioFx, 0, bus * kAudioFxParamCount + p, before, after);
            }
        }
    }
    return changes;
}

EditHistory::PartValue EditHistory::read(const State& state, const PartId& id) {
    const size_t deck = static_cast<size_t>(std::clamp(id.deck, 0, kDeckCount - 1));
    switch (id.kind) {
    case PartKind::Master:
        return state.decks[deck].master;
    case PartKind::Layer:
        return state.decks[deck].layers[static_cast<size_t>(std::clamp(id.index, 0, kLayerCount - 1))];
    case PartKind::Group:
        return state.decks[deck].groups[static_cast<size_t>(std::clamp(id.index, 0, kGroupCount - 1))];
    case PartKind::Lfo:
        return state.lfos[static_cast<size_t>(std::clamp(id.index, 0, kLfoCount - 1))];
    case PartKind::Settings:
        return state.deckSettings;
    case PartKind::Name:
        return state.deckNames[deck];
    case PartKind::Used:
        return static_cast<bool>(state.deckUsed[deck]);
    case PartKind::Bars:
        return state.beatsPerBar;
    case PartKind::Shape:
        return state.shape;
    case PartKind::ProjectName:
        return state.project.name;
    case PartKind::ProjectTempo:
        return state.project.tempo;
    case PartKind::ProjectSize:
        return state.project.size;
    case PartKind::AudioFx: {
        const int bus = std::clamp(id.index / kAudioFxParamCount, 0, kAudioFxBuses - 1);
        const int param = std::clamp(id.index % kAudioFxParamCount, 0, kAudioFxParamCount - 1);
        return audioFxParamValue(state.audioFx.bus(bus), static_cast<AudioFxParam>(param));
    }
    }
    return 0;
}

void EditHistory::write(Composition& comp, const PartId& id, const PartValue& value) {
    const size_t deck = static_cast<size_t>(std::clamp(id.deck, 0, kDeckCount - 1));
    const bool active = id.deck == std::clamp(comp.activeDeck, 0, kDeckCount - 1);
    switch (id.kind) {
    case PartKind::Master:
        if (const Master* master = std::get_if<Master>(&value)) {
            comp.decks[deck].master = *master;
            if (active) {
                comp.master = *master;
            }
        }
        break;
    case PartKind::Layer:
        if (const Layer* layer = std::get_if<Layer>(&value)) {
            const size_t index = static_cast<size_t>(std::clamp(id.index, 0, kLayerCount - 1));
            const int keepStored = comp.decks[deck].layers[index].activeColumn;
            comp.decks[deck].layers[index] = *layer;
            comp.decks[deck].layers[index].activeColumn = keepStored;
            if (active) {
                const int keepLive = comp.layers[index].activeColumn;
                comp.layers[index] = *layer;
                comp.layers[index].activeColumn = keepLive;
            }
        }
        break;
    case PartKind::Group:
        if (const LayerGroup* group = std::get_if<LayerGroup>(&value)) {
            const size_t index = static_cast<size_t>(std::clamp(id.index, 0, kGroupCount - 1));
            comp.decks[deck].groups[index] = *group;
            if (active) {
                comp.groups[index] = *group;
            }
        }
        break;
    case PartKind::Lfo:
        if (const Lfo* lfo = std::get_if<Lfo>(&value)) {
            comp.modulators.lfos[static_cast<size_t>(std::clamp(id.index, 0, kLfoCount - 1))] = *lfo;
        }
        break;
    case PartKind::Settings:
        if (const DeckSettings* settings = std::get_if<DeckSettings>(&value)) {
            comp.deckSettings = *settings;
        }
        break;
    case PartKind::Name:
        if (const std::string* name = std::get_if<std::string>(&value)) {
            comp.deckNames[deck] = *name;
        }
        break;
    case PartKind::Used:
        if (const bool* used = std::get_if<bool>(&value)) {
            comp.deckUsed[deck] = *used;
        }
        break;
    case PartKind::Bars:
        if (const int* bars = std::get_if<int>(&value)) {
            comp.beatsPerBar = *bars;
        }
        break;
    case PartKind::Shape:
        if (const int* shape = std::get_if<int>(&value)) {
            comp.layerCount = std::clamp(*shape / 100, 1, kLayerCount);
            comp.columnCount = std::clamp(*shape % 100, 1, kColumnCount);
        }
        break;
    case PartKind::ProjectName:
        if (const std::string* name = std::get_if<std::string>(&value)) {
            comp.name = *name;
        }
        break;
    case PartKind::ProjectTempo:
        if (const float* tempo = std::get_if<float>(&value)) {
            comp.bpm = *tempo;
        }
        break;
    case PartKind::ProjectSize:
        break;
    case PartKind::AudioFx:
        if (const float* amount = std::get_if<float>(&value)) {
            const int bus = std::clamp(id.index / kAudioFxParamCount, 0, kAudioFxBuses - 1);
            const int param = std::clamp(id.index % kAudioFxParamCount, 0, kAudioFxParamCount - 1);
            setAudioFxParam(comp.audioMix.fx.bus(bus), static_cast<AudioFxParam>(param), *amount);
        }
        break;
    }
}

void EditHistory::finish(Composition& comp, int clipCount) {
    const auto sanitize = [clipCount](Layer& layer) {
        for (size_t c = 0; c < layer.cells.size(); ++c) {
            if (layer.cells[c] >= clipCount) {
                layer.setCell(c, -1);
            }
        }
    };
    for (Layer& layer : comp.layers) {
        sanitize(layer);
    }
    for (DeckData& deck : comp.decks) {
        for (Layer& layer : deck.layers) {
            sanitize(layer);
        }
    }
    normalizeDecks(comp);
}

size_t EditHistory::stepBytes(const Step& step) {
    size_t total = sizeof(Step);
    for (const Change& change : step.changes) {
        total += sizeof(Change);
        for (const PartValue* value : {&change.before, &change.after}) {
            if (const std::string* text = std::get_if<std::string>(value)) {
                total += text->size();
            } else if (const DeckSettings* settings = std::get_if<DeckSettings>(value)) {
                total += settings->customTransition.size();
            }
        }
    }
    return total;
}

size_t EditHistory::bytes() const {
    size_t total = 0;
    for (const Step& step : undo_) {
        total += step.bytes;
    }
    for (const Step& step : redo_) {
        total += step.bytes;
    }
    return total;
}

void EditHistory::trim() {
    while (undo_.size() > kLimit || (undo_.size() > 1 && bytes() > kMaxBytes)) {
        undo_.pop_front();
    }
    while (redo_.size() > kLimit || (redo_.size() > 1 && bytes() > kMaxBytes)) {
        redo_.pop_front();
    }
}

void EditHistory::ensure() {
    if (!baseline_) {
        baseline_ = std::make_unique<State>();
        last_ = std::make_unique<State>();
        scratch_ = std::make_unique<State>();
    }
}

void EditHistory::reset(const Composition& comp) {
    ensure();
    undo_.clear();
    redo_.clear();
    capture(comp, *baseline_);
    *last_ = *baseline_;
    scratchSynced_ = false;
    ready_ = true;
    dirty_ = false;
    settle_ = 0.0;
    depth_ = 0;
    last_result_ = Result{};
}

void EditHistory::commit(const State& current, std::vector<Change> extra) {
    std::vector<Change> changes = difference(*baseline_, current);
    for (Change& change : extra) {
        changes.push_back(std::move(change));
    }
    if (!changes.empty()) {
        Step step;
        step.changes = std::move(changes);
        step.bytes = stepBytes(step);
        undo_.push_back(std::move(step));
        redo_.clear();
        *baseline_ = current;
        trim();
    }
    if (&current != last_.get()) {
        *last_ = current;
        scratchSynced_ = false;
    }
    dirty_ = false;
    settle_ = 0.0;
}

void EditHistory::observe(const Composition& comp, double dt, bool interacting) {
    if (!ready_) {
        reset(comp);
        return;
    }
    const int active = static_cast<int>(activeIndex(comp));
    sinceFull_ += dt;
    bool same = false;
    if (sinceFull_ >= kFullScanSeconds || active != scanDeck_ || !scratchSynced_) {
        sinceFull_ = 0.0;
        capture(comp, *scratch_);
        same = *scratch_ == *last_;
    } else {
        captureActive(comp, *scratch_);
        same = sameActive(*scratch_, *last_, static_cast<size_t>(active));
    }
    scanDeck_ = active;
    scratchSynced_ = same;
    if (!same) {
        std::swap(last_, scratch_);
        settle_ = 0.0;
        dirty_ = !(*last_ == *baseline_);
        return;
    }
    settle_ += dt;
    if (dirty_ && !interacting && depth_ == 0 && settle_ >= kSettleSeconds) {
        commit(*last_);
    }
}

void EditHistory::checkpoint(const Composition& comp) {
    if (!ready_) {
        reset(comp);
        return;
    }
    capture(comp, *scratch_);
    scratchSynced_ = false;
    commit(*scratch_);
}

void EditHistory::checkpointProject(const Composition& comp, const Project& before) {
    if (!ready_) {
        reset(comp);
        return;
    }
    capture(comp, *scratch_);
    scratchSynced_ = false;
    const Project& after = scratch_->project;
    std::vector<Change> extra;
    if (before.name != after.name) {
        extra.push_back(Change{PartId{PartKind::ProjectName, 0, 0}, before.name, after.name});
    }
    if (before.tempo != after.tempo) {
        extra.push_back(Change{PartId{PartKind::ProjectTempo, 0, 0}, before.tempo, after.tempo});
    }
    if (before.size != after.size) {
        extra.push_back(Change{PartId{PartKind::ProjectSize, 0, 0}, before.size, after.size});
    }
    commit(*scratch_, std::move(extra));
}

void EditHistory::adopt(const Composition& comp) {
    if (!ready_) {
        reset(comp);
        return;
    }
    capture(comp, *baseline_);
    scratchSynced_ = false;
    *last_ = *baseline_;
    dirty_ = false;
    settle_ = 0.0;
}

void EditHistory::followAudioFx(const Composition& comp, int bus, AudioFxParam param) {
    if (!ready_ || bus < 0 || bus >= kAudioFxBuses || static_cast<int>(param) >= kAudioFxParamCount) {
        return;
    }
    const float value = audioFxParamValue(comp.audioMix.fx.bus(bus), param);
    setAudioFxParam(baseline_->audioFx.bus(bus), param, value);
    scratchSynced_ = false;
    setAudioFxParam(last_->audioFx.bus(bus), param, value);
    dirty_ = !(*last_ == *baseline_);
}

void EditHistory::beginTransaction(const Composition& comp) {
    if (depth_ == 0) {
        checkpoint(comp);
    }
    ++depth_;
}

void EditHistory::endTransaction(const Composition& comp) {
    if (depth_ <= 0) {
        return;
    }
    --depth_;
    if (depth_ == 0) {
        checkpoint(comp);
    }
}

bool EditHistory::step(Composition& comp, int clipCount, bool undoing) {
    last_result_ = Result{};
    if (depth_ > 0) {
        return false;
    }
    if (!ready_) {
        reset(comp);
    }
    checkpoint(comp);
    std::deque<Step>& from = undoing ? undo_ : redo_;
    std::deque<Step>& to = undoing ? redo_ : undo_;
    if (from.empty()) {
        return false;
    }
    Step taken = std::move(from.back());
    from.pop_back();
    capture(comp, *scratch_);
    scratchSynced_ = false;
    Step applied;
    for (const Change& change : taken.changes) {
        const PartValue& expected = undoing ? change.after : change.before;
        const PartValue& target = undoing ? change.before : change.after;
        const PartValue current = read(*scratch_, change.id);
        if (current == expected) {
            write(comp, change.id, target);
            if (change.id.kind == PartKind::ProjectSize) {
                if (const int* size = std::get_if<int>(&target)) {
                    last_result_.size = *size;
                }
            }
            applied.changes.push_back(change);
            ++last_result_.changed;
        } else if (current == target) {
            applied.changes.push_back(change);
        } else {
            ++last_result_.skipped;
        }
    }
    finish(comp, clipCount);
    const bool consumed = !applied.changes.empty();
    if (consumed) {
        applied.bytes = stepBytes(applied);
        to.push_back(std::move(applied));
        trim();
    }
    capture(comp, *baseline_);
    *last_ = *baseline_;
    scratchSynced_ = false;
    dirty_ = false;
    settle_ = 0.0;
    last_result_.done = consumed;
    return consumed;
}

bool EditHistory::undo(Composition& comp, int clipCount) {
    return step(comp, clipCount, true);
}

bool EditHistory::redo(Composition& comp, int clipCount) {
    return step(comp, clipCount, false);
}

}
