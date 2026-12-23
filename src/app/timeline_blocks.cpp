#include "app/timeline_blocks.hpp"

#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <cstdlib>

namespace nvj {

namespace {

constexpr double kWarmSeconds = 3.0;

EffectChain* chainOf(Composition& comp, int target) {
    if (target == 0) {
        return &comp.master.fx;
    }
    return target >= 1 && target <= kLayerCount ? &comp.layers[static_cast<size_t>(target - 1)].fx : nullptr;
}

void takeAway(EffectChain& chain) {
    for (EffectSlot& slot : chain) {
        if (slot.loose) {
            slot = EffectSlot{};
        }
    }
}

void takeAway(DeckData& deck) {
    takeAway(deck.master.fx);
    for (Layer& layer : deck.layers) {
        takeAway(layer.fx);
        for (int column = 0; column < kColumnCount; ++column) {
            const size_t c = static_cast<size_t>(column);
            if (layer.guestOf[c] != Engine::kLooseGuest) {
                continue;
            }
            layer.setCell(c, -1);
            layer.playback[c] = ClipPlayback{};
            layer.transport[c] = ClipTransport{};
            if (layer.activeColumn == column) {
                layer.activeColumn = -1;
            }
        }
    }
}

int columnOf(const TimelineBlock& block) {
    return std::atoi(block.source.c_str()) - 1;
}

template <class Run>
void forget(Run& run) {
    const BlockFollower follower = run.follower;
    run = Run{};
    run.follower = follower;
}

template <class Item>
std::array<Item, kLayerCount> placed(const std::array<Item, kLayerCount>& items, const std::vector<int>& map) {
    std::array<Item, kLayerCount> after{};
    for (size_t i = 0; i < items.size() && i < map.size(); ++i) {
        if (map[i] >= 0) {
            after[static_cast<size_t>(map[i])] = items[i];
        }
    }
    return after;
}

int looseSlot(EffectChain& chain, int rank) {
    int seen = 0;
    for (int s = 0; s < kMaxEffectSlots; ++s) {
        if (s >= static_cast<int>(chain.size()) && !chain.grow()) {
            return -1;
        }
        const EffectSlot& slot = chain[static_cast<size_t>(s)];
        if ((slot.effect < 0 || slot.loose) && seen++ == rank) {
            return s;
        }
    }
    return -1;
}

}

unsigned long long TimelineBlocks::seeks() const {
    unsigned long long total = 0;
    for (const LayerRun& run : layers_) {
        total += run.follower.seeks();
    }
    return total;
}

bool TimelineBlocks::playing(int layer) const {
    const LayerRun& run = layers_[static_cast<size_t>(layer)];
    return run.column >= 0 && engine_.triggerCount(layer) == run.stamp && engine_.comp.layers[static_cast<size_t>(layer)].activeColumn == run.column;
}

bool TimelineBlocks::owns(int layer) const {
    return playing(layer) && engine_.comp.layers[static_cast<size_t>(layer)].guestOf[static_cast<size_t>(layers_[static_cast<size_t>(layer)].column)] == Engine::kLooseGuest;
}

void TimelineBlocks::followContent() {
    Composition& comp = engine_.comp;
    if (content_ == engine_.contentCount() && deck_ == comp.activeDeck) {
        return;
    }
    if (deck_ != comp.activeDeck && !idle_) {
        takeAway(comp.decks[static_cast<size_t>(std::clamp(deck_, 0, kDeckCount - 1))]);
    }
    content_ = engine_.contentCount();
    deck_ = comp.activeDeck;
    for (int layer = 0; layer < kLayerCount; ++layer) {
        if (!owns(layer)) {
            forget(layers_[static_cast<size_t>(layer)]);
        }
    }
    for (EffectRun& run : effects_) {
        run = EffectRun{};
    }
    for (ColumnRun& run : columns_) {
        run.started.fill(false);
    }
}

bool TimelineBlocks::takenOver(int layer, std::uint32_t stamp) const {
    const std::uint32_t now = engine_.triggerCount(layer);
    return now != stamp && now == ours_[static_cast<size_t>(layer)];
}

void TimelineBlocks::stopLayer(int layer) {
    LayerRun& run = layers_[static_cast<size_t>(layer)];
    if (owns(layer)) {
        engine_.stopLooseClip(layer, run.column);
    }
    forget(run);
}

void TimelineBlocks::showLayer(int layer, const TimelineBlock& block, const FollowStep& step, const FollowTick& tick) {
    const LayerRun& run = layers_[static_cast<size_t>(layer)];
    engine_.driveLayer(layer, Engine::LayerDrive{step.seconds, step.step, step.jump, step.held});
    engine_.comp.layers[static_cast<size_t>(layer)].clipOpacity[static_cast<size_t>(run.column)] = blockFade(block, std::max(tick.position, block.start));
}

void TimelineBlocks::followLayer(const ShowTimeline& timeline, int layer, const FollowTick& tick, bool steady) {
    LayerRun& run = layers_[static_cast<size_t>(layer)];
    const LayerBlock wanted = layerBlock(timeline, layer, tick.position);
    if (wanted.track < 0) {
        if (run.block != 0) {
            stopLayer(layer);
        }
        return;
    }
    const TimelineBlock& block = timeline.tracks[static_cast<size_t>(wanted.track)].blocks[static_cast<size_t>(wanted.block)];
    const Start start{block.start, wanted.track, layer, &block};
    const bool sameClip = run.block != 0 && run.source == block.source;
    const bool sameBlock = sameClip && run.block == block.id && run.track == wanted.track;
    if (!sameBlock && !(sameClip && owns(layer) && run.follower.continues(block, tick))) {
        if (steady || !run.follower.early(tick)) {
            starts_.push_back(start);
        } else if (owns(layer)) {
            engine_.driveLayer(layer, Engine::LayerDrive{run.follower.seconds(), 0.0, false, true});
        }
        return;
    }
    run.block = block.id;
    run.track = wanted.track;
    const double before = run.follower.seconds();
    const FollowStep step = run.follower.follow(block, tick);
    if (owns(layer)) {
        showLayer(layer, block, step, tick);
    } else if (playing(layer) || (step.jump && step.seconds < before && takenOver(layer, run.stamp))) {
        starts_.push_back(start);
    }
}

bool TimelineBlocks::startLayer(const Start& start, const FollowTick& tick) {
    LayerRun& run = layers_[static_cast<size_t>(start.layer)];
    const int previous = owns(start.layer) ? run.column : -1;
    forget(run);
    run.block = start.block->id;
    run.track = start.track;
    run.source = start.block->source;
    run.clip = clipIndexByName(start.block->source);
    const FollowStep step = run.follower.start(*start.block, tick);
    if (run.clip >= 0) {
        run.column = engine_.playLooseClip(start.layer, run.clip);
        run.stamp = engine_.triggerCount(start.layer);
    }
    if (!owns(start.layer)) {
        if (previous >= 0) {
            engine_.stopLooseClip(start.layer, previous);
        }
        return false;
    }
    ours_[static_cast<size_t>(start.layer)] = run.stamp;
    showLayer(start.layer, *start.block, step, tick);
    return true;
}

void TimelineBlocks::driveColumn(const ColumnRun& run, const FollowStep& step) {
    for (int layer = 0; layer < kLayerCount; ++layer) {
        const size_t li = static_cast<size_t>(layer);
        if (run.started[li] && engine_.triggerCount(layer) == run.stamps[li] && engine_.comp.layers[li].activeColumn == run.column) {
            engine_.driveLayer(layer, Engine::LayerDrive{step.seconds, step.step, step.jump, step.held, run.clocks[li], true});
        }
    }
}

void TimelineBlocks::followColumn(const ShowTimeline& timeline, int track, const FollowTick& tick, bool steady) {
    ColumnRun& run = columns_[static_cast<size_t>(track)];
    const TimelineTrack& source = timeline.tracks[static_cast<size_t>(track)];
    const int index = source.kind == TrackKind::Column ? playingBlock(source, tick.position) : -1;
    if (index < 0) {
        if (run.block != 0) {
            forget(run);
        }
        return;
    }
    const TimelineBlock& block = source.blocks[static_cast<size_t>(index)];
    const Start start{block.start, track, -1, &block};
    const bool sameColumn = run.block != 0 && run.column == columnOf(block);
    if (!sameColumn || (run.block != block.id && !run.follower.continues(block, tick))) {
        if (steady || !run.follower.early(tick)) {
            starts_.push_back(start);
        } else {
            driveColumn(run, FollowStep{run.follower.seconds(), 0.0, false, true});
        }
        return;
    }
    run.block = block.id;
    const double before = run.follower.seconds();
    const FollowStep step = run.follower.follow(block, tick);
    bool lost = false;
    for (int layer = 0; layer < kLayerCount && step.jump && step.seconds < before; ++layer) {
        lost = lost || (run.started[static_cast<size_t>(layer)] && takenOver(layer, run.stamps[static_cast<size_t>(layer)]));
    }
    if (lost) {
        starts_.push_back(start);
        return;
    }
    driveColumn(run, step);
}

bool TimelineBlocks::startColumn(const Start& start, const FollowTick& tick) {
    ColumnRun& run = columns_[static_cast<size_t>(start.track)];
    forget(run);
    run.block = start.block->id;
    run.column = columnOf(*start.block);
    const FollowStep step = run.follower.start(*start.block, tick);
    if (run.column < 0 || run.column >= engine_.comp.columnCount) {
        return false;
    }
    beforeCue();
    engine_.triggerColumn(run.column);
    for (int layer = 0; layer < kLayerCount; ++layer) {
        const size_t li = static_cast<size_t>(layer);
        run.stamps[li] = engine_.triggerCount(layer);
        run.started[li] = run.stamps[li] != stamps_[li];
        run.clocks[li] = engine_.layerClock(layer);
        ours_[li] = run.started[li] ? run.stamps[li] : ours_[li];
    }
    driveColumn(run, step);
    return true;
}

void TimelineBlocks::stopEffect(EffectRun& run) {
    EffectChain* chain = chainOf(engine_.comp, run.target);
    if (chain != nullptr && run.slot >= 0 && run.slot < static_cast<int>(chain->size()) && (*chain)[static_cast<size_t>(run.slot)].loose) {
        (*chain)[static_cast<size_t>(run.slot)] = EffectSlot{};
    }
    run = EffectRun{};
}

bool TimelineBlocks::updateEffect(const ShowTimeline& timeline, size_t track, const FollowTick& tick) {
    const TimelineTrack& source = timeline.tracks[track];
    EffectRun& run = effects_[track];
    const int index = source.kind == TrackKind::Effect ? playingBlock(source, tick.position) : -1;
    if (index < 0) {
        if (run.block != 0) {
            stopEffect(run);
        }
        return false;
    }
    const TimelineBlock& block = source.blocks[static_cast<size_t>(index)];
    EffectChain* chain = chainOf(engine_.comp, source.target);
    if (chain == nullptr) {
        return false;
    }
    const int slot = looseSlot(*chain, effectTrackRank(timeline, track));
    if (run.block != 0 && (run.block != block.id || run.target != source.target || run.slot != slot)) {
        stopEffect(run);
    }
    const int effect = effectIndexByName(block.source);
    if (slot < 0 || effect < 0) {
        return false;
    }
    EffectSlot& target = (*chain)[static_cast<size_t>(slot)];
    const bool begins = run.block == 0 || target.effect != effect;
    if (begins) {
        target = EffectSlot{};
        setEffect(target, effect);
        target.loose = true;
        target.label = block.label.empty() ? std::string("Timeline") : block.label;
        run = EffectRun{block.id, source.target, slot};
    }
    target.opacity = blockFade(block, std::max(tick.position, block.start));
    return begins;
}

void TimelineBlocks::tidyEffects() {
    for (int target = 0; target <= kLayerCount; ++target) {
        EffectChain& chain = *chainOf(engine_.comp, target);
        for (size_t s = 0; s < chain.size(); ++s) {
            const bool wanted = !chain[s].loose || std::any_of(effects_.begin(), effects_.end(), [target, s](const EffectRun& run) { return run.block != 0 && run.target == target && run.slot == static_cast<int>(s); });
            if (!wanted) {
                chain[s] = EffectSlot{};
            }
        }
    }
}

void TimelineBlocks::warm(const ShowTimeline& timeline, const FollowTick& tick) {
    if (!tick.advancing || tick.exact) {
        return;
    }
    for (const TimelineTrack& track : timeline.tracks) {
        if (!blockSounds(track.kind)) {
            continue;
        }
        const TimelineBlock* next = nextBlock(track, tick.position, kWarmSeconds);
        const int clip = next != nullptr ? clipIndexByName(next->source) : -1;
        if (clip >= 0) {
            engine_.warmClip(clip, next->offset * engine_.layerRate(std::clamp(track.target, 1, kLayerCount) - 1));
        }
    }
}

bool TimelineBlocks::update(const ShowTimeline& timeline, const FollowTick& tick, bool live) {
    wall_ = tick.wall;
    followContent();
    if (!live) {
        clear();
        return false;
    }
    if (timeline.tracks.empty() && idle_) {
        return false;
    }
    idle_ = timeline.tracks.empty();
    for (size_t t = timeline.tracks.size(); t < effects_.size(); ++t) {
        stopEffect(effects_[t]);
    }
    effects_.resize(timeline.tracks.size());
    columns_.resize(timeline.tracks.size());
    const bool steady = clock_.steady(tick);
    starts_.clear();
    for (size_t t = 0; t < timeline.tracks.size(); ++t) {
        followColumn(timeline, static_cast<int>(t), tick, steady);
    }
    for (int layer = 0; layer < kLayerCount; ++layer) {
        followLayer(timeline, layer, tick, steady);
    }
    std::sort(starts_.begin(), starts_.end(), [](const Start& a, const Start& b) { return a.at != b.at ? a.at < b.at : a.track < b.track; });
    bool started = false;
    for (const Start& start : starts_) {
        started = (start.layer < 0 ? startColumn(start, tick) : startLayer(start, tick)) || started;
    }
    starts_.clear();
    for (size_t t = 0; t < timeline.tracks.size(); ++t) {
        started = updateEffect(timeline, t, tick) || started;
    }
    tidyEffects();
    warm(timeline, tick);
    return started;
}

void TimelineBlocks::clear() {
    if (idle_) {
        return;
    }
    for (int layer = 0; layer < kLayerCount; ++layer) {
        if (layers_[static_cast<size_t>(layer)].block != 0) {
            stopLayer(layer);
        }
    }
    for (EffectRun& run : effects_) {
        if (run.block != 0) {
            stopEffect(run);
        }
    }
    effects_.clear();
    columns_.clear();
    tidyEffects();
    clock_.reset();
    idle_ = true;
}

void TimelineBlocks::followShape(const ShapeChange& change) {
    deck_ = movedIndex(change.decks, deck_);
    if (!change.layers.empty()) {
        const std::array<LayerRun, kLayerCount> before = layers_;
        layers_ = placed(before, change.layers);
        for (size_t l = 0; l < before.size() && l < change.layers.size(); ++l) {
            if (change.layers[l] < 0 && layers_[l].block == 0) {
                layers_[l] = before[l];
                layers_[l].column = -1;
            }
        }
        ours_ = placed(ours_, change.layers);
        for (EffectRun& run : effects_) {
            run.target = run.target >= 1 ? movedIndex(change.layers, run.target - 1) + 1 : run.target;
        }
        for (ColumnRun& run : columns_) {
            run.started = placed(run.started, change.layers);
            run.stamps = placed(run.stamps, change.layers);
            run.clocks = placed(run.clocks, change.layers);
        }
    }
    for (LayerRun& run : layers_) {
        run.column = movedIndex(change.columns, run.column);
    }
    for (ColumnRun& run : columns_) {
        run.column = movedIndex(change.columns, run.column);
    }
}

void TimelineBlocks::beforeCue() {
    for (int layer = 0; layer < kLayerCount; ++layer) {
        stamps_[static_cast<size_t>(layer)] = engine_.triggerCount(layer);
    }
}

void TimelineBlocks::afterCue(double late) {
    for (int layer = 0; layer < kLayerCount; ++layer) {
        if (engine_.triggerCount(layer) != stamps_[static_cast<size_t>(layer)]) {
            ours_[static_cast<size_t>(layer)] = engine_.triggerCount(layer);
            engine_.startLayerAt(layer, late);
        }
    }
}

}
