#include "core/edit_history.hpp"

#include "core/composition_shape.hpp"
#include "core/looks.hpp"

#include <algorithm>
#include <iterator>
#include <type_traits>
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

void tidyLayer(Layer& layer) {
    layer.activeColumn = -1;
    for (size_t c = 0; c < layer.cells.size(); ++c) {
        if (layer.guestOf[c] != 0) {
            layer.setCell(c, -1);
            layer.playback[c] = ClipPlayback{};
            layer.transport[c] = ClipTransport{};
        }
    }
    tidySlots(layer.fx);
}

void tidyDeck(DeckData& deck) {
    for (Layer& layer : deck.layers) {
        tidyLayer(layer);
    }
    for (LayerGroup& group : deck.groups) {
        tidySlots(group.fx);
    }
    tidySlots(deck.master.fx);
}

template <typename Part>
bool sameEffect(const Part& a, const Part& b, const LiveKey& key) {
    return key.slot < a.fx.size() && key.slot < b.fx.size() && a.fx[key.slot].effect == b.fx[key.slot].effect;
}

bool effectKey(const LiveKey& key) {
    return key.field == LiveField::EffectEnabled || key.field == LiveField::EffectOpacity || key.field == LiveField::EffectParam || key.field == LiveField::EffectMove;
}

template <typename Part>
bool sameSubject(const Part& a, const Part& b, const LiveKey& key) {
    if (effectKey(key)) {
        return sameEffect(a, b, key);
    }
    if constexpr (std::is_same_v<Part, Layer>) {
        if (key.field == LiveField::ClipOpacity || key.field == LiveField::ClipSpeed || key.field == LiveField::ClipLoop || key.field == LiveField::ClipMove || key.field == LiveField::ClipValue) {
            return key.slot < a.cells.size() && a.cells[key.slot] == b.cells[key.slot];
        }
    }
    return true;
}

size_t activeIndex(const Composition& comp) {
    return static_cast<size_t>(std::clamp(comp.activeDeck, 0, kDeckCount - 1));
}

}

void EditHistory::captureShared(const Composition& comp, State& state) {
    state.deckSettings = comp.deckSettings;
    if (!(state.looks == comp.looks)) {
        state.looks = comp.looks;
    }
    state.lfos = comp.modulators.lfos;
    state.beatsPerBar = comp.beatsPerBar;
    state.deckUsed = comp.deckUsed;
    state.deckNames = comp.deckNames;
    state.project = projectOf(comp);
    state.audioFx = comp.audioMix.fx;
    state.shape = comp.layerCount * 100 + comp.columnCount;
    state.order = comp.order;
    state.lineup = comp.lineup;
}

void EditHistory::captureActive(const Composition& comp, State& state) {
    captureShared(comp, state);
    DeckData& deck = state.decks[activeIndex(comp)];
    deck = captureDeck(comp);
    tidyDeck(deck);
    captureKept(comp, state);
}

void EditHistory::captureKept(const Composition& comp, State& state) {
    for (size_t i = 0; i < comp.keptHome.size(); ++i) {
        const int home = comp.keptHome[i];
        if (home >= 0 && home < kDeckCount) {
            Layer& layer = state.decks[static_cast<size_t>(home)].layers[i];
            layer = comp.layers[i];
            tidyLayer(layer);
        }
    }
}

void EditHistory::capture(const Composition& comp, State& state) {
    captureShared(comp, state);
    state.decks = comp.decks;
    const size_t active = activeIndex(comp);
    state.decks[active] = captureDeck(comp);
    for (DeckData& deck : state.decks) {
        tidyDeck(deck);
    }
    captureKept(comp, state);
}

bool EditHistory::sameActive(const State& a, const State& b, size_t active, const std::array<int, kLayerCount>& keptHome) {
    for (size_t i = 0; i < keptHome.size(); ++i) {
        const int home = keptHome[i];
        if (home >= 0 && home < kDeckCount && !(a.decks[static_cast<size_t>(home)].layers[i] == b.decks[static_cast<size_t>(home)].layers[i])) {
            return false;
        }
    }
    return a.deckSettings == b.deckSettings && a.looks == b.looks && a.lfos == b.lfos && a.beatsPerBar == b.beatsPerBar && a.deckUsed == b.deckUsed && a.deckNames == b.deckNames && a.audioFx == b.audioFx && a.shape == b.shape && a.order == b.order && a.lineup == b.lineup && a.decks[active] == b.decks[active];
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
    if (!(from.looks == to.looks)) {
        add(PartKind::Looks, 0, 0, from.looks, to.looks);
    }
    if (from.beatsPerBar != to.beatsPerBar) {
        add(PartKind::Bars, 0, 0, from.beatsPerBar, to.beatsPerBar);
    }
    if (from.shape != to.shape) {
        add(PartKind::Shape, 0, 0, from.shape, to.shape);
    }
    if (!(from.order == to.order)) {
        add(PartKind::Order, 0, 0, from.order, to.order);
    }
    if (!(from.lineup == to.lineup)) {
        add(PartKind::LineUp, 0, 0, from.lineup, to.lineup);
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
    case PartKind::Looks:
        return state.looks;
    case PartKind::Name:
        return state.deckNames[deck];
    case PartKind::Used:
        return static_cast<bool>(state.deckUsed[deck]);
    case PartKind::Bars:
        return state.beatsPerBar;
    case PartKind::Shape:
        return state.shape;
    case PartKind::Order:
        return state.order;
    case PartKind::LineUp:
        return state.lineup;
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
    case PartKind::Looks:
        if (const LookBook* looks = std::get_if<LookBook>(&value)) {
            comp.looks = *looks;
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
    case PartKind::Order:
        if (const ShapeOrder* order = std::get_if<ShapeOrder>(&value)) {
            restoreShapeOrder(comp, *order);
        }
        break;
    case PartKind::LineUp:
        if (const LineUp* lineup = std::get_if<LineUp>(&value)) {
            comp.lineup = *lineup;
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
                total += settings->customTransition.size() + settings->transitionSetups.size() * sizeof(TransitionSetup);
            } else if (const LookBook* looks = std::get_if<LookBook>(value)) {
                total += lookBytes(*looks);
            } else if (const LineUp* lineup = std::get_if<LineUp>(value)) {
                total += lineup->entries.size() * sizeof(LineUpEntry);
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
    automationDeck_ = -1;
    touched_.clear();
    last_result_ = Result{};
}

void EditHistory::commit(const State& current, std::vector<Change> extra) {
    std::vector<Change> changes = difference(*baseline_, current);
    for (Change& change : extra) {
        changes.push_back(std::move(change));
    }
    if (!changes.empty()) {
        settleAutomation();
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
        same = sameActive(*scratch_, *last_, static_cast<size_t>(active), comp.keptHome);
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

EditHistory::LivePart EditHistory::livePart(size_t part) {
    if (part < static_cast<size_t>(kLayerCount)) {
        return {PartKind::Layer, static_cast<int>(part)};
    }
    if (part < static_cast<size_t>(kLayerCount + kGroupCount)) {
        return {PartKind::Group, static_cast<int>(part) - kLayerCount};
    }
    return {PartKind::Master, 0};
}

void EditHistory::readLive(const Composition& comp, size_t part, std::vector<LiveValue>& out) {
    out.clear();
    const LivePart where = livePart(part);
    if (where.kind == PartKind::Layer) {
        readLiveValues(comp.layers[static_cast<size_t>(where.index)], out);
    } else if (where.kind == PartKind::Group) {
        readLiveValues(comp.groups[static_cast<size_t>(where.index)], out);
    } else {
        readLiveValues(comp.master, out);
    }
}

std::uint64_t EditHistory::packTouched(const PartId& id, const LiveKey& key) {
    std::uint64_t packed = static_cast<std::uint64_t>(id.kind);
    packed = (packed << 8) | static_cast<std::uint64_t>(id.deck & 255);
    packed = (packed << 8) | static_cast<std::uint64_t>(id.index & 255);
    packed = (packed << 8) | static_cast<std::uint64_t>(key.field);
    packed = (packed << 8) | key.slot;
    return (packed << 8) | key.param;
}

void EditHistory::unpackTouched(std::uint64_t packed, PartId& id, LiveKey& key) {
    key.param = static_cast<std::uint8_t>(packed & 255u);
    key.slot = static_cast<std::uint8_t>((packed >> 8) & 255u);
    key.field = static_cast<LiveField>((packed >> 16) & 255u);
    id.index = static_cast<int>((packed >> 24) & 255u);
    id.deck = static_cast<int>((packed >> 32) & 255u);
    id.kind = static_cast<PartKind>((packed >> 40) & 255u);
}

void EditHistory::beginAutomation(const Composition& comp) {
    automationDeck_ = -1;
    if (!ready_) {
        return;
    }
    automationDeck_ = static_cast<int>(activeIndex(comp));
    for (size_t part = 0; part < kLiveParts; ++part) {
        readLive(comp, part, liveBefore_[part]);
    }
}

void EditHistory::endAutomation(const Composition& comp) {
    const int deck = automationDeck_;
    automationDeck_ = -1;
    if (!ready_ || deck < 0 || deck != static_cast<int>(activeIndex(comp))) {
        return;
    }
    for (size_t part = 0; part < kLiveParts; ++part) {
        const std::vector<LiveValue>& before = liveBefore_[part];
        readLive(comp, part, liveAfter_);
        const LivePart where = livePart(part);
        const int home = where.kind == PartKind::Layer ? comp.keptHome[static_cast<size_t>(where.index)] : -1;
        const PartId id{where.kind, home >= 0 && home < kDeckCount ? home : deck, where.index};
        size_t at = 0;
        for (const LiveValue& now : liveAfter_) {
            if (at >= before.size() || !(before[at].key == now.key)) {
                const auto found = std::find_if(before.begin(), before.end(), [&now](const LiveValue& item) { return item.key == now.key; });
                if (found == before.end()) {
                    continue;
                }
                at = static_cast<size_t>(found - before.begin());
            }
            if (before[at].value != now.value) {
                absorb(id, now.key, now.value);
            }
            ++at;
        }
    }
}

void EditHistory::absorb(const PartId& id, const LiveKey& key, double value) {
    const size_t deck = static_cast<size_t>(id.deck);
    const size_t index = static_cast<size_t>(id.index);
    DeckData& base = baseline_->decks[deck];
    DeckData& seen = last_->decks[deck];
    if (id.kind == PartKind::Layer) {
        if (sameSubject(base.layers[index], seen.layers[index], key)) {
            setLiveValue(base.layers[index], key, value);
        }
        setLiveValue(seen.layers[index], key, value);
    } else if (id.kind == PartKind::Group) {
        if (sameSubject(base.groups[index], seen.groups[index], key)) {
            setLiveValue(base.groups[index], key, value);
        }
        setLiveValue(seen.groups[index], key, value);
    } else {
        if (sameSubject(base.master, seen.master, key)) {
            setLiveValue(base.master, key, value);
        }
        setLiveValue(seen.master, key, value);
    }
    const std::uint64_t packed = packTouched(id, key);
    if (touched_.find(packed) == touched_.end()) {
        touched_.insert(packed);
    }
}

void EditHistory::settleAutomation() {
    if (touched_.empty()) {
        return;
    }
    const auto spread = [](std::deque<Step>& steps, bool newestSide, const PartId& id, const LiveKey& key, const auto& now, double value) {
        using Part = std::decay_t<decltype(now)>;
        for (auto step = steps.rbegin(); step != steps.rend(); ++step) {
            const bool moved = std::any_of(step->changes.begin(), step->changes.end(), [](const Change& change) { return change.id.kind == PartKind::Order; });
            for (Change& change : step->changes) {
                if (change.id.kind != id.kind || change.id.deck != id.deck || change.id.index != id.index) {
                    continue;
                }
                Part* near = std::get_if<Part>(newestSide ? &change.after : &change.before);
                Part* far = std::get_if<Part>(newestSide ? &change.before : &change.after);
                double nearValue = 0.0;
                double farValue = 0.0;
                if (near == nullptr || far == nullptr || !sameSubject(*near, now, key) || !liveValue(*near, key, nearValue)) {
                    return;
                }
                const bool untouched = sameSubject(*far, now, key) && liveValue(*far, key, farValue) && farValue == nearValue;
                setLiveValue(*near, key, value);
                if (!untouched || moved) {
                    return;
                }
                setLiveValue(*far, key, value);
            }
            if (moved) {
                return;
            }
        }
    };
    const auto settle = [&](const PartId& id, const LiveKey& key, const auto& now) {
        double value = 0.0;
        if (liveValue(now, key, value)) {
            spread(undo_, true, id, key, now, value);
            spread(redo_, false, id, key, now, value);
        }
    };
    for (const std::uint64_t packed : touched_) {
        PartId id;
        LiveKey key;
        unpackTouched(packed, id, key);
        const DeckData& deck = baseline_->decks[static_cast<size_t>(std::clamp(id.deck, 0, kDeckCount - 1))];
        if (id.kind == PartKind::Layer) {
            settle(id, key, deck.layers[static_cast<size_t>(std::clamp(id.index, 0, kLayerCount - 1))]);
        } else if (id.kind == PartKind::Group) {
            settle(id, key, deck.groups[static_cast<size_t>(std::clamp(id.index, 0, kGroupCount - 1))]);
        } else {
            settle(id, key, deck.master);
        }
    }
    touched_.clear();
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

bool EditHistory::deckPart(PartKind kind) {
    return kind == PartKind::Master || kind == PartKind::Layer || kind == PartKind::Group || kind == PartKind::Name || kind == PartKind::Used;
}

bool EditHistory::takeStep(std::deque<Step>& steps, int onlyDeck, Step& taken) {
    if (steps.empty()) {
        return false;
    }
    if (onlyDeck < 0) {
        taken = std::move(steps.back());
        steps.pop_back();
        return true;
    }
    const auto own = [onlyDeck](const Change& change) { return change.id.kind == PartKind::LineUp || (deckPart(change.id.kind) && change.id.deck == onlyDeck); };
    for (size_t i = steps.size(); i > 0; --i) {
        const auto place = steps.begin() + static_cast<std::ptrdiff_t>(i - 1);
        std::vector<Change>& changes = place->changes;
        const bool moved = std::any_of(changes.begin(), changes.end(), [](const Change& change) { return change.id.kind == PartKind::Order || change.id.kind == PartKind::Shape; });
        if (!moved && std::none_of(changes.begin(), changes.end(), own)) {
            continue;
        }
        const auto rest = moved ? changes.end() : std::stable_partition(changes.begin(), changes.end(), own);
        taken.changes.assign(std::make_move_iterator(changes.begin()), std::make_move_iterator(rest));
        changes.erase(changes.begin(), rest);
        if (changes.empty()) {
            steps.erase(place);
        } else {
            place->bytes = stepBytes(*place);
        }
        return true;
    }
    return false;
}

bool EditHistory::step(Composition& comp, int clipCount, bool undoing, int onlyDeck) {
    last_result_ = Result{};
    if (depth_ > 0) {
        return false;
    }
    if (!ready_) {
        reset(comp);
    }
    checkpoint(comp);
    settleAutomation();
    std::deque<Step>& from = undoing ? undo_ : redo_;
    std::deque<Step>& to = undoing ? redo_ : undo_;
    Step taken;
    if (!takeStep(from, onlyDeck, taken)) {
        return false;
    }
    capture(comp, *scratch_);
    scratchSynced_ = false;
    std::vector<KeptLayer> held = releaseKeptLayers(comp);
    const ShapeOrder orderBefore = comp.order;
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
            last_result_.lineup = last_result_.lineup || change.id.kind == PartKind::LineUp;
            last_result_.deck = last_result_.deck < 0 && deckPart(change.id.kind) ? change.id.deck : last_result_.deck;
        } else if (current == target) {
            applied.changes.push_back(change);
        } else {
            ++last_result_.skipped;
        }
    }
    for (KeptLayer& item : held) {
        item.layer = layerAfter(orderBefore, comp.order, item.layer);
    }
    returnKeptLayers(comp, held);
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

bool EditHistory::undo(Composition& comp, int clipCount, int onlyDeck) {
    return step(comp, clipCount, true, onlyDeck);
}

bool EditHistory::redo(Composition& comp, int clipCount, int onlyDeck) {
    return step(comp, clipCount, false, onlyDeck);
}

}
