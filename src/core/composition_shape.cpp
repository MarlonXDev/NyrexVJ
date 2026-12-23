#include "core/composition_shape.hpp"

#include "core/routing.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <span>

namespace nvj {

namespace {

std::vector<std::array<Layer, kLayerCount>*> everyLayerSet(Composition& comp) {
    std::vector<std::array<Layer, kLayerCount>*> sets;
    sets.push_back(&comp.layers);
    for (int d = 0; d < kDeckCount; ++d) {
        if (d != comp.activeDeck) {
            sets.push_back(&comp.decks[static_cast<size_t>(d)].layers);
        }
    }
    return sets;
}

template <typename T>
void permute(T& items, const std::vector<int>& from) {
    T copy = items;
    for (size_t i = 0; i < from.size() && i < items.size(); ++i) {
        const int source = from[i];
        items[i] = source >= 0 && source < static_cast<int>(copy.size()) ? copy[static_cast<size_t>(source)] : typename T::value_type{};
    }
}

std::vector<int> inverse(const std::vector<int>& from) {
    std::vector<int> map(from.size(), -1);
    for (size_t i = 0; i < from.size(); ++i) {
        if (from[i] >= 0 && from[i] < static_cast<int>(map.size()) && map[static_cast<size_t>(from[i])] < 0) {
            map[static_cast<size_t>(from[i])] = static_cast<int>(i);
        }
    }
    return map;
}

void followRouteCells(std::array<Layer, kLayerCount>& layers, const std::vector<int>& map) {
    const std::vector<ClipDef>& clips = clipLibrary();
    std::array<std::array<int, 2>, kLayerCount> routeClip{};
    for (auto& pair : routeClip) {
        pair = {-1, -1};
    }
    std::vector<std::pair<int, int>> layerOf(clips.size(), {-1, 0});
    const std::vector<routing::Source>& sources = routing::clipSources();
    for (size_t i = 0; i < clips.size(); ++i) {
        if (clips[i].kind != ClipKind::RouteSource || clips[i].sceneIndex < 0 || clips[i].sceneIndex >= static_cast<int>(sources.size())) {
            continue;
        }
        const routing::Source& source = sources[static_cast<size_t>(clips[i].sceneIndex)];
        if (source.kind == routing::SourceKind::Layer && source.index >= 0 && source.index < kLayerCount) {
            routeClip[static_cast<size_t>(source.index)][source.previousFrame ? 1 : 0] = static_cast<int>(i);
            layerOf[i] = {source.index, source.previousFrame ? 1 : 0};
        }
    }
    for (Layer& layer : layers) {
        for (int& cell : layer.cells) {
            if (cell < 0 || cell >= static_cast<int>(layerOf.size()) || layerOf[static_cast<size_t>(cell)].first < 0) {
                continue;
            }
            const int old = layerOf[static_cast<size_t>(cell)].first;
            const int moved = old < static_cast<int>(map.size()) ? map[static_cast<size_t>(old)] : -1;
            if (moved >= 0 && moved != old) {
                const int replacement = routeClip[static_cast<size_t>(moved)][static_cast<size_t>(layerOf[static_cast<size_t>(cell)].second)];
                if (replacement >= 0) {
                    cell = replacement;
                }
            }
        }
    }
}

void forEachDeckGroups(Composition& comp, const std::function<void(std::array<LayerGroup, kGroupCount>&)>& apply) {
    apply(comp.groups);
    for (int d = 0; d < kDeckCount; ++d) {
        if (d != comp.activeDeck) {
            apply(comp.decks[static_cast<size_t>(d)].groups);
        }
    }
}

void followPilotLayer(ColumnPilot& pilot, const std::vector<int>& map) {
    if (!(pilot == ColumnPilot{}) && pilot.masterLayer >= 0 && pilot.masterLayer < static_cast<int>(map.size())) {
        pilot.masterLayer = std::max(map[static_cast<size_t>(pilot.masterLayer)], 0);
    }
}

template <size_t Count>
void permuteIds(std::array<std::uint32_t, Count>& ids, const std::vector<int>& from) {
    const std::array<std::uint32_t, Count> before = ids;
    std::array<bool, Count> kept{};
    for (size_t i = 0; i < Count && i < from.size(); ++i) {
        const int source = from[i];
        const bool first = source >= 0 && source < static_cast<int>(Count) && !kept[static_cast<size_t>(source)];
        ids[i] = first ? before[static_cast<size_t>(source)] : nextShapeId();
        if (first) {
            kept[static_cast<size_t>(source)] = true;
        }
    }
}

template <size_t Count>
std::vector<int> movedIds(const std::array<std::uint32_t, Count>& before, const std::array<std::uint32_t, Count>& after) {
    std::vector<int> map;
    if (before == after) {
        return map;
    }
    map.assign(Count, -1);
    bool moved = false;
    for (size_t i = 0; i < Count; ++i) {
        const auto found = std::find(after.begin(), after.end(), before[i]);
        if (found != after.end()) {
            map[i] = static_cast<int>(found - after.begin());
            moved = moved || map[i] != static_cast<int>(i);
        }
    }
    if (!moved) {
        map.clear();
    }
    return map;
}

bool readNumber(const std::string& text, size_t& at, int& number) {
    const size_t start = at;
    number = 0;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
        number = number * 10 + (text[at] - '0');
        if (number > 1000) {
            return false;
        }
        ++at;
    }
    return at > start;
}

void applySharedLayerOrder(Composition& comp, const std::vector<int>& from) {
    permute(comp.audioMix.layers, from);
    std::array<AudioPluginSlot, kAudioFxLayerBuses> plugins;
    const auto firstPlugin = comp.audioPlugins.begin() + kAudioFxLayerBusBase;
    std::copy_n(firstPlugin, plugins.size(), plugins.begin());
    permute(plugins, from);
    std::copy(plugins.begin(), plugins.end(), firstPlugin);
    const std::vector<int> map = inverse(from);
    followPilotLayer(comp.columnPilot, map);
    for (Knob& knob : comp.modulators.knobs) {
        if (knob.scope == KnobScope::Layer && knob.scopeIndex >= 0 && knob.scopeIndex < kLayerCount) {
            const int moved = map[static_cast<size_t>(knob.scopeIndex)];
            knob.scopeIndex = moved >= 0 ? moved : 0;
        } else if (knob.scope == KnobScope::Clip) {
            const int layer = knob.scopeIndex / kColumnCount;
            const int moved = layer >= 0 && layer < kLayerCount ? map[static_cast<size_t>(layer)] : -1;
            knob.scopeIndex = (moved >= 0 ? moved : 0) * kColumnCount + knob.scopeIndex % kColumnCount;
        }
        for (KnobBinding& binding : knob.bindings) {
            binding.target = renumberLayerTarget(binding.target, map);
        }
    }
    for (TargetAnimation& item : comp.animations) {
        item.target = renumberLayerTarget(item.target, map);
    }
    if (comp.leadLayer >= 0 && comp.leadLayer < static_cast<int>(map.size())) {
        comp.leadLayer = map[static_cast<size_t>(comp.leadLayer)];
    }
}

void applyLayerOrder(Composition& comp, const std::vector<int>& from, int count, int removed = -1) {
    const std::vector<KeptLayer> held = releaseKeptLayers(comp);
    for (std::array<Layer, kLayerCount>* set : everyLayerSet(comp)) {
        permute(*set, from);
        if (removed >= 0) {
            set->back() = Layer{};
        }
    }
    permute(comp.audioMix.fx.layers, from);
    const std::vector<int> map = inverse(from);
    std::vector<int> routes = map;
    if (removed >= 0) {
        routes[static_cast<size_t>(removed)] = -1;
        comp.audioMix.fx.layers.back() = AudioFxChainSettings{};
        if (comp.leadLayer == removed) {
            comp.leadLayer = -1;
        }
    }
    for (std::array<Layer, kLayerCount>* set : everyLayerSet(comp)) {
        followRouteCells(*set, routes);
    }
    forEachDeckGroups(comp, [&map](std::array<LayerGroup, kGroupCount>& groups) {
        for (LayerGroup& group : groups) {
            followPilotLayer(group.pilot, map);
        }
    });
    applySharedLayerOrder(comp, from);
    permuteIds(comp.order.layers, from);
    std::vector<KeptLayer> kept;
    for (size_t l = 0; l < from.size(); ++l) {
        const auto source = std::find_if(held.begin(), held.end(), [&from, l](const KeptLayer& item) { return item.layer == from[l]; });
        if (source != held.end() && source->layer != removed) {
            kept.push_back({static_cast<int>(l), source->home});
        }
    }
    returnKeptLayers(comp, kept);
    comp.layerCount = std::clamp(count, 1, kLayerCount);
}

bool cellUsedInOtherDeck(const Composition& comp, int layer, int column) {
    for (int d = 0; d < kDeckCount; ++d) {
        if (d != comp.activeDeck && comp.deckUsed[static_cast<size_t>(d)] && comp.decks[static_cast<size_t>(d)].layers[static_cast<size_t>(layer)].cells[static_cast<size_t>(column)] >= 0) {
            return true;
        }
    }
    return false;
}

void permutePilot(ColumnPilot& pilot, const std::vector<int>& from) {
    if (pilot == ColumnPilot{}) {
        return;
    }
    const std::vector<int> map = inverse(from);
    permute(pilot.actions, from);
    permute(pilot.targets, from);
    permute(pilot.beatsAt, from);
    for (size_t c = 0; c < from.size() && c < pilot.actions.size(); ++c) {
        if (from[c] < 0) {
            pilot.actions[c] = 0;
            pilot.beatsAt[c] = 0.0f;
        }
        const int target = pilot.targets[c];
        const int moved = target < kColumnCount ? map[static_cast<size_t>(target)] : -1;
        pilot.targets[c] = static_cast<std::uint8_t>(moved >= 0 ? moved : 0);
    }
}

void applySharedColumnOrder(Composition& comp, const std::vector<int>& from) {
    ShapeChange change;
    change.columns = inverse(from);
    permutePilot(comp.columnPilot, from);
    for (Knob& knob : comp.modulators.knobs) {
        if (knob.scope == KnobScope::Clip) {
            const int column = knob.scopeIndex % kColumnCount;
            const int moved = change.columns[static_cast<size_t>(column)];
            knob.scopeIndex = (knob.scopeIndex / kColumnCount) * kColumnCount + (moved >= 0 ? moved : 0);
        }
        for (KnobBinding& binding : knob.bindings) {
            binding.target = renumberTarget(binding.target, change);
        }
    }
    for (TargetAnimation& item : comp.animations) {
        item.target = renumberTarget(item.target, change);
    }
}

void applySharedDeckOrder(Composition& comp, const std::vector<int>& from) {
    permute(comp.deckColors, from);
    permute(comp.deckClosed, from);
    ShapeChange change;
    change.decks = inverse(from);
    for (Knob& knob : comp.modulators.knobs) {
        if (knob.scope == KnobScope::Deck) {
            knob.scopeIndex = movedIndex(change.decks, knob.scopeIndex);
        }
        for (KnobBinding& binding : knob.bindings) {
            binding.target = renumberTarget(binding.target, change);
        }
    }
    for (TargetAnimation& item : comp.animations) {
        item.target = renumberTarget(item.target, change);
    }
    renumberLineUpDecks(comp.lineup, change.decks);
}

int placeAfter(std::span<const std::uint32_t> before, std::span<const std::uint32_t> after, int index) {
    if (index < 0 || index >= static_cast<int>(before.size())) {
        return index;
    }
    const auto found = std::find(after.begin(), after.end(), before[static_cast<size_t>(index)]);
    return found != after.end() ? static_cast<int>(found - after.begin()) : -1;
}

std::uint32_t permuteBits(std::uint32_t bits, const std::vector<int>& from) {
    std::uint32_t result = 0;
    for (size_t c = 0; c < from.size() && c < 32; ++c) {
        if (from[c] >= 0 && from[c] < 32 && ((bits >> static_cast<unsigned>(from[c])) & 1u) != 0) {
            result |= 1u << static_cast<unsigned>(c);
        }
    }
    return result;
}

void applyColumnOrder(Composition& comp, const std::vector<int>& from, int count, int removed = -1) {
    const std::vector<KeptLayer> held = releaseKeptLayers(comp);
    std::vector<int> map = inverse(from);
    if (removed >= 0) {
        map[static_cast<size_t>(removed)] = -1;
    }
    for (std::array<Layer, kLayerCount>* set : everyLayerSet(comp)) {
        for (Layer& layer : *set) {
            permute(layer.cells, from);
            permute(layer.playback, from);
            permute(layer.transport, from);
            permute(layer.clipTransform, from);
            permute(layer.clipFx, from);
            permute(layer.clipOpacity, from);
            permute(layer.cellAudio, from);
            permute(layer.cellColors, from);
            permute(layer.guestOf, from);
            permute(layer.notes, from);
            permute(layer.cellIds.value, from);
            layer.lockedCells = permuteBits(layer.lockedCells, from);
            shiftFollowTargets(layer, map);
            CellLabels labels;
            for (size_t c = 0; c < from.size(); ++c) {
                if (from[c] >= 0) {
                    const CellLabel& label = layer.labels[static_cast<size_t>(from[c])];
                    if (!label.text.empty()) {
                        labels.set(c, label.text, label.clip);
                    }
                }
            }
            layer.labels = labels;
            for (size_t c = 0; c < from.size(); ++c) {
                if (from[c] < 0 || from[c] == removed) {
                    layer.labels.clear(c);
                    emptyCell(layer, static_cast<int>(c));
                    layer.clipOpacity[c] = 1.0f;
                    layer.cellAudio[c] = -1;
                    setCellLocked(layer, static_cast<int>(c), false);
                }
            }
            if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount) {
                layer.activeColumn = map[static_cast<size_t>(layer.activeColumn)];
            }
        }
    }
    const auto permuteMaster = [&from, removed](Master& master) {
        permute(master.columnNames, from);
        permute(master.columnColors, from);
        permute(master.columnColorRgb, from);
        permute(master.columnQuantize, from);
        permute(master.columnPlan, from);
        permute(master.columnNotes, from);
        if (removed >= 0) {
            master.columnNames.back().clear();
            master.columnColors.back() = 0;
            master.columnColorRgb.back() = 0;
            master.columnQuantize.back() = 0;
            master.columnPlan.back() = 0;
            master.columnNotes.back().clear();
        }
    };
    permuteMaster(comp.master);
    for (int d = 0; d < kDeckCount; ++d) {
        if (d != comp.activeDeck) {
            permuteMaster(comp.decks[static_cast<size_t>(d)].master);
        }
    }
    forEachDeckGroups(comp, [&from](std::array<LayerGroup, kGroupCount>& groups) {
        for (LayerGroup& group : groups) {
            permutePilot(group.pilot, from);
        }
    });
    applySharedColumnOrder(comp, from);
    renumberLineUpColumns(comp.lineup, map);
    permuteIds(comp.order.columns, from);
    returnKeptLayers(comp, held);
    comp.columnCount = std::clamp(count, 1, kColumnCount);
}

int spareColumn(Composition& comp) {
    const std::vector<std::array<Layer, kLayerCount>*> sets = everyLayerSet(comp);
    for (int c = comp.columnCount; c < kColumnCount; ++c) {
        const bool filled = std::any_of(sets.begin(), sets.end(), [c](const std::array<Layer, kLayerCount>* set) {
            return std::any_of(set->begin(), set->end(), [c](const Layer& layer) { return layer.cells[static_cast<size_t>(c)] >= 0; });
        });
        if (!filled) {
            return c;
        }
    }
    return kColumnCount - 1;
}

std::vector<int> identity(int size) {
    std::vector<int> order(static_cast<size_t>(size));
    for (int i = 0; i < size; ++i) {
        order[static_cast<size_t>(i)] = i;
    }
    return order;
}

}

int movedIndex(const std::vector<int>& map, int index) {
    return index >= 0 && index < static_cast<int>(map.size()) && map[static_cast<size_t>(index)] >= 0 ? map[static_cast<size_t>(index)] : index;
}

ShapeChange followShape(const Composition& comp, ShapeWatch& watch) {
    ShapeChange change;
    std::array<CellIds, kLayerCount> cells;
    for (size_t l = 0; l < cells.size(); ++l) {
        cells[l] = comp.layers[l].cellIds;
    }
    if (watch.ready && watch.order.epoch == comp.order.epoch) {
        change.layers = movedIds(watch.order.layers, comp.order.layers);
        change.columns = movedIds(watch.order.columns, comp.order.columns);
        change.decks = movedIds(watch.order.decks, comp.order.decks);
        if (movedIndex(change.decks, watch.deck) == comp.activeDeck) {
            for (int l = 0; l < kLayerCount; ++l) {
                const std::array<std::uint32_t, kColumnCount>& before = watch.cells[static_cast<size_t>(l)].value;
                if (change.layers.empty() && change.columns.empty() && before == cells[static_cast<size_t>(l)].value) {
                    continue;
                }
                for (int c = 0; c < kColumnCount; ++c) {
                    const std::uint32_t id = before[static_cast<size_t>(c)];
                    if (id == 0) {
                        continue;
                    }
                    const CellMove expected{movedIndex(change.layers, l), movedIndex(change.columns, c), 0, 0};
                    if (cells[static_cast<size_t>(expected.fromLayer)].value[static_cast<size_t>(expected.fromColumn)] == id) {
                        continue;
                    }
                    for (int toLayer = 0; toLayer < kLayerCount; ++toLayer) {
                        const auto& row = cells[static_cast<size_t>(toLayer)].value;
                        const auto found = std::find(row.begin(), row.end(), id);
                        if (found != row.end()) {
                            change.cells.push_back({expected.fromLayer, expected.fromColumn, toLayer, static_cast<int>(found - row.begin())});
                            break;
                        }
                    }
                }
            }
            for (CellMove& move : change.cells) {
                move.usedElsewhere = cellUsedInOtherDeck(comp, move.fromLayer, move.fromColumn);
            }
        }
    }
    watch.ready = true;
    watch.order = comp.order;
    watch.deck = comp.activeDeck;
    watch.cells = cells;
    return change;
}

void followCell(const ShapeChange& change, int& layer, int& column, bool ownDeckOnly) {
    layer = movedIndex(change.layers, layer);
    column = movedIndex(change.columns, column);
    for (const CellMove& move : change.cells) {
        if (move.fromLayer == layer && move.fromColumn == column && (ownDeckOnly || !move.usedElsewhere)) {
            layer = move.toLayer;
            column = move.toColumn;
            return;
        }
    }
}

std::string renumberTarget(const std::string& target, const ShapeChange& change) {
    static const std::string soundPrefix = "sound/layer/";
    const bool sound = target.compare(0, soundPrefix.size(), soundPrefix) == 0;
    const std::string layerPrefix = sound ? soundPrefix : "layer/";
    static const std::string columnPrefix = "column/";
    static const std::string deckPrefix = "deck/";
    static const std::string clipPart = "/clip/";
    if (target.compare(0, deckPrefix.size(), deckPrefix) == 0) {
        size_t at = deckPrefix.size();
        int number = 0;
        return readNumber(target, at, number) && at == target.size() ? deckPrefix + std::to_string(movedIndex(change.decks, number - 1) + 1) : target;
    }
    if (target.compare(0, columnPrefix.size(), columnPrefix) == 0) {
        size_t at = columnPrefix.size();
        int number = 0;
        if (!readNumber(target, at, number) || (at < target.size() && target[at] != '/')) {
            return target;
        }
        return columnPrefix + std::to_string(movedIndex(change.columns, number - 1) + 1) + target.substr(at);
    }
    if (target.compare(0, layerPrefix.size(), layerPrefix) != 0) {
        return target;
    }
    size_t at = layerPrefix.size();
    int layer = 0;
    if (!readNumber(target, at, layer) || at >= target.size() || target[at] != '/') {
        return target;
    }
    size_t end = at + clipPart.size();
    int column = 0;
    if (sound || target.compare(at, clipPart.size(), clipPart) != 0 || !readNumber(target, end, column) || end != target.size()) {
        return layerPrefix + std::to_string(movedIndex(change.layers, layer - 1) + 1) + target.substr(at);
    }
    --layer;
    --column;
    followCell(change, layer, column, false);
    return layerPrefix + std::to_string(layer + 1) + clipPart + std::to_string(column + 1);
}

int layerAfter(const ShapeOrder& before, const ShapeOrder& after, int layer) {
    return before.epoch != after.epoch ? layer : placeAfter(before.layers, after.layers, layer);
}

int columnAfter(const ShapeOrder& before, const ShapeOrder& after, int column) {
    return before.epoch != after.epoch ? column : placeAfter(before.columns, after.columns, column);
}

int deckAfter(const ShapeOrder& before, const ShapeOrder& after, int deck) {
    return before.epoch != after.epoch ? deck : placeAfter(before.decks, after.decks, deck);
}

void restoreShapeOrder(Composition& comp, const ShapeOrder& order) {
    if (comp.order.epoch == order.epoch) {
        const auto sources = [](const auto& before, const auto& after) {
            std::vector<int> from(after.size(), -1);
            bool moved = false;
            for (size_t i = 0; i < after.size(); ++i) {
                const auto found = std::find(before.begin(), before.end(), after[i]);
                from[i] = found != before.end() ? static_cast<int>(found - before.begin()) : -1;
                moved = moved || from[i] != static_cast<int>(i);
            }
            return moved ? from : std::vector<int>();
        };
        const std::vector<int> layers = sources(comp.order.layers, order.layers);
        const std::vector<int> columns = sources(comp.order.columns, order.columns);
        const std::vector<int> decks = sources(comp.order.decks, order.decks);
        if (!layers.empty()) {
            applySharedLayerOrder(comp, layers);
        }
        if (!columns.empty()) {
            applySharedColumnOrder(comp, columns);
            renumberLineUpColumns(comp.lineup, inverse(columns));
        }
        if (!decks.empty()) {
            applySharedDeckOrder(comp, decks);
        }
    }
    comp.order = order;
}

std::string renumberLayerTarget(const std::string& target, const std::vector<int>& map) {
    ShapeChange change;
    change.layers = map;
    return renumberTarget(target, change);
}

int usedLayerSpan(const Composition& comp) {
    return std::clamp(comp.layerCount, 1, kLayerCount);
}

int usedColumnSpan(const Composition& comp) {
    return std::clamp(comp.columnCount, 1, kColumnCount);
}

void clampShape(Composition& comp) {
    comp.layerCount = std::clamp(comp.layerCount, 1, kLayerCount);
    comp.columnCount = std::clamp(comp.columnCount, 1, kColumnCount);
}

bool insertLayer(Composition& comp, int at) {
    clampShape(comp);
    if (comp.layerCount >= kLayerCount || at < 0 || at > comp.layerCount) {
        return false;
    }
    std::vector<int> from = identity(kLayerCount);
    for (int i = comp.layerCount; i > at; --i) {
        from[static_cast<size_t>(i)] = i - 1;
    }
    from[static_cast<size_t>(at)] = -1;
    applyLayerOrder(comp, from, comp.layerCount + 1);
    return true;
}

bool duplicateLayer(Composition& comp, int at) {
    clampShape(comp);
    if (comp.layerCount >= kLayerCount || at < 0 || at >= comp.layerCount) {
        return false;
    }
    std::vector<int> from = identity(kLayerCount);
    for (int i = comp.layerCount; i > at; --i) {
        from[static_cast<size_t>(i)] = i - 1;
    }
    from[static_cast<size_t>(at + 1)] = at;
    applyLayerOrder(comp, from, comp.layerCount + 1);
    std::vector<std::array<Layer, kLayerCount>*> sets = everyLayerSet(comp);
    sets.push_back(&comp.decks[static_cast<size_t>(comp.activeDeck)].layers);
    for (std::array<Layer, kLayerCount>* set : sets) {
        Layer& copy = (*set)[static_cast<size_t>(at + 1)];
        copy.activeColumn = -1;
        copy.guestOf = {};
        copy.cellIds = {};
    }
    numberCells(comp);
    return true;
}

bool removeLayer(Composition& comp, int at) {
    clampShape(comp);
    if (comp.layerCount <= 1 || at < 0 || at >= comp.layerCount) {
        return false;
    }
    std::vector<int> from = identity(kLayerCount);
    from.erase(from.begin() + at);
    from.push_back(at);
    applyLayerOrder(comp, from, comp.layerCount - 1, at);
    return true;
}

bool moveLayer(Composition& comp, int from, int to) {
    clampShape(comp);
    if (from < 0 || to < 0 || from >= comp.layerCount || to >= comp.layerCount || from == to) {
        return false;
    }
    std::vector<int> order = identity(kLayerCount);
    order.erase(order.begin() + from);
    order.insert(order.begin() + to, from);
    applyLayerOrder(comp, order, comp.layerCount);
    return true;
}

bool insertColumn(Composition& comp, int at) {
    clampShape(comp);
    if (comp.columnCount >= kColumnCount || at < 0 || at > comp.columnCount) {
        return false;
    }
    std::vector<int> from = identity(kColumnCount);
    for (int i = spareColumn(comp); i > at; --i) {
        from[static_cast<size_t>(i)] = i - 1;
    }
    from[static_cast<size_t>(at)] = -1;
    applyColumnOrder(comp, from, comp.columnCount + 1);
    return true;
}

bool duplicateColumn(Composition& comp, int at) {
    clampShape(comp);
    if (comp.columnCount >= kColumnCount || at < 0 || at >= comp.columnCount) {
        return false;
    }
    std::vector<int> from = identity(kColumnCount);
    for (int i = spareColumn(comp); i > at; --i) {
        from[static_cast<size_t>(i)] = i - 1;
    }
    from[static_cast<size_t>(at + 1)] = at;
    applyColumnOrder(comp, from, comp.columnCount + 1);
    for (std::array<Layer, kLayerCount>* set : everyLayerSet(comp)) {
        for (Layer& layer : *set) {
            layer.guestOf[static_cast<size_t>(at + 1)] = 0;
            layer.cellIds.value[static_cast<size_t>(at + 1)] = 0;
        }
    }
    numberCells(comp);
    return true;
}

bool removeColumn(Composition& comp, int at) {
    clampShape(comp);
    if (comp.columnCount <= 1 || at < 0 || at >= comp.columnCount) {
        return false;
    }
    std::vector<int> from = identity(kColumnCount);
    from.erase(from.begin() + at);
    from.push_back(at);
    applyColumnOrder(comp, from, comp.columnCount - 1, at);
    return true;
}

bool moveColumn(Composition& comp, int from, int to) {
    clampShape(comp);
    if (from < 0 || to < 0 || from >= comp.columnCount || to >= comp.columnCount || from == to) {
        return false;
    }
    std::vector<int> order = identity(kColumnCount);
    order.erase(order.begin() + from);
    order.insert(order.begin() + to, from);
    applyColumnOrder(comp, order, comp.columnCount);
    return true;
}

bool insertDeck(Composition& comp, int at) {
    if (at < 0 || at >= kDeckCount || comp.deckUsed[static_cast<size_t>(kDeckCount - 1)]) {
        return false;
    }
    std::vector<KeptLayer> held = releaseKeptLayers(comp);
    comp.decks[static_cast<size_t>(comp.activeDeck)] = captureDeck(comp);
    for (int d = kDeckCount - 1; d > at; --d) {
        comp.decks[static_cast<size_t>(d)] = comp.decks[static_cast<size_t>(d - 1)];
        comp.deckUsed[static_cast<size_t>(d)] = comp.deckUsed[static_cast<size_t>(d - 1)];
        comp.deckNames[static_cast<size_t>(d)] = comp.deckNames[static_cast<size_t>(d - 1)];
    }
    std::vector<int> order = identity(kDeckCount);
    std::rotate(order.begin() + at, order.end() - 1, order.end());
    applySharedDeckOrder(comp, order);
    permuteIds(comp.order.decks, order);
    comp.decks[static_cast<size_t>(at)] = emptyDeck();
    comp.deckUsed[static_cast<size_t>(at)] = true;
    comp.deckNames[static_cast<size_t>(at)].clear();
    comp.deckColors[static_cast<size_t>(at)] = 0;
    comp.deckClosed[static_cast<size_t>(at)] = false;
    if (comp.activeDeck >= at) {
        ++comp.activeDeck;
    }
    for (KeptLayer& item : held) {
        item.home += item.home >= at ? 1 : 0;
    }
    returnKeptLayers(comp, held);
    return true;
}

bool moveDeck(Composition& comp, int from, int to) {
    if (from < 0 || to < 0 || from >= kDeckCount || to >= kDeckCount || from == to) {
        return false;
    }
    std::vector<KeptLayer> held = releaseKeptLayers(comp);
    comp.decks[static_cast<size_t>(comp.activeDeck)] = captureDeck(comp);
    std::vector<int> order = identity(kDeckCount);
    order.erase(order.begin() + from);
    order.insert(order.begin() + to, from);
    permute(comp.decks, order);
    permute(comp.deckUsed, order);
    permute(comp.deckNames, order);
    applySharedDeckOrder(comp, order);
    permuteIds(comp.order.decks, order);
    const std::vector<int> map = inverse(order);
    comp.activeDeck = map[static_cast<size_t>(comp.activeDeck)];
    for (KeptLayer& item : held) {
        item.home = map[static_cast<size_t>(item.home)];
    }
    returnKeptLayers(comp, held);
    return true;
}

bool importDeck(Composition& comp, const Composition& other, int fromDeck, int toDeck) {
    if (fromDeck < 0 || fromDeck >= kDeckCount || toDeck < 0 || toDeck >= kDeckCount || toDeck == comp.activeDeck) {
        return false;
    }
    const DeckData data = storedDeck(other, fromDeck);
    dropKeptLayers(comp, toDeck);
    comp.decks[static_cast<size_t>(toDeck)] = data;
    bool playing = false;
    for (Layer& layer : comp.decks[static_cast<size_t>(toDeck)].layers) {
        for (size_t c = 0; c < layer.cells.size(); ++c) {
            if (layer.guestOf[c] != 0) {
                layer.setCell(c, -1);
            }
        }
        if (layer.activeColumn < 0 || layer.activeColumn >= kColumnCount || layer.cells[static_cast<size_t>(layer.activeColumn)] < 0) {
            layer.activeColumn = -1;
        }
        playing = playing || layer.activeColumn >= 0;
        layer.cellIds = {};
    }
    if (!playing) {
        startFirstColumn(comp.decks[static_cast<size_t>(toDeck)].layers);
    }
    comp.deckUsed[static_cast<size_t>(toDeck)] = true;
    comp.deckClosed[static_cast<size_t>(toDeck)] = false;
    comp.deckNames[static_cast<size_t>(toDeck)] = other.deckNames[static_cast<size_t>(fromDeck)];
    comp.deckColors[static_cast<size_t>(toDeck)] = other.deckColors[static_cast<size_t>(fromDeck)];
    comp.layerCount = std::max(comp.layerCount, other.layerCount);
    comp.columnCount = std::max(comp.columnCount, other.columnCount);
    clampShape(comp);
    numberCells(comp);
    return true;
}

void startFirstColumn(std::array<Layer, kLayerCount>& layers) {
    for (int c = 0; c < kColumnCount; ++c) {
        const size_t column = static_cast<size_t>(c);
        bool found = false;
        for (Layer& layer : layers) {
            if (layer.cells[column] >= 0 && layer.guestOf[column] == 0 && !layer.ignoreColumn && !layer.transport[column].ignoreColumn) {
                layer.activeColumn = c;
                found = true;
            }
        }
        if (found) {
            return;
        }
    }
}

int stepFilledColumn(const Composition& comp, int from, int direction) {
    const int count = std::clamp(comp.columnCount, 1, kColumnCount);
    const int step = direction < 0 ? -1 : 1;
    int c = from < 0 ? (step > 0 ? -1 : count) : from;
    for (int i = 0; i < count; ++i) {
        c = (c + step + count) % count;
        for (const Layer& layer : comp.layers) {
            if (layer.cells[static_cast<size_t>(c)] >= 0) {
                return c;
            }
        }
    }
    return -1;
}

}
