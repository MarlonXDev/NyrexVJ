#include "core/composition_shape.hpp"

#include "core/routing.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <array>

namespace nvj {

namespace {

std::array<Layer, kLayerCount>* deckLayers(Composition& comp, int deck) {
    return deck == comp.activeDeck ? &comp.layers : &comp.decks[static_cast<size_t>(deck)].layers;
}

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
        if (from[i] >= 0 && from[i] < static_cast<int>(map.size())) {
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

void applyLayerOrder(Composition& comp, const std::vector<int>& from, int count) {
    for (std::array<Layer, kLayerCount>* set : everyLayerSet(comp)) {
        permute(*set, from);
    }
    permute(comp.audioMix.layers, from);
    permute(comp.audioMix.fx.layers, from);
    const std::vector<int> map = inverse(from);
    for (std::array<Layer, kLayerCount>* set : everyLayerSet(comp)) {
        followRouteCells(*set, map);
    }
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
    comp.layerCount = std::clamp(count, 1, kLayerCount);
}

void applyColumnOrder(Composition& comp, const std::vector<int>& from, int count) {
    const std::vector<int> map = inverse(from);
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
                if (from[c] < 0) {
                    layer.cells[c] = -1;
                    layer.clipOpacity[c] = 1.0f;
                    layer.cellAudio[c] = -1;
                }
            }
            if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount) {
                layer.activeColumn = map[static_cast<size_t>(layer.activeColumn)];
            }
        }
    }
    const auto permuteMaster = [&from](Master& master) {
        permute(master.columnNames, from);
        permute(master.columnColors, from);
        permute(master.columnColorRgb, from);
        permute(master.columnQuantize, from);
        permute(master.columnPlan, from);
        permute(master.columnNotes, from);
    };
    permuteMaster(comp.master);
    for (int d = 0; d < kDeckCount; ++d) {
        if (d != comp.activeDeck) {
            permuteMaster(comp.decks[static_cast<size_t>(d)].master);
        }
    }
    const auto permutePilot = [&from, &map](ColumnPilot& pilot) {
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
    };
    permutePilot(comp.columnPilot);
    for (LayerGroup& group : comp.groups) {
        permutePilot(group.pilot);
    }
    for (Knob& knob : comp.modulators.knobs) {
        if (knob.scope == KnobScope::Clip) {
            const int column = knob.scopeIndex % kColumnCount;
            const int moved = map[static_cast<size_t>(column)];
            knob.scopeIndex = (knob.scopeIndex / kColumnCount) * kColumnCount + (moved >= 0 ? moved : 0);
        }
    }
    comp.columnCount = std::clamp(count, 1, kColumnCount);
}

std::vector<int> identity(int size) {
    std::vector<int> order(static_cast<size_t>(size));
    for (int i = 0; i < size; ++i) {
        order[static_cast<size_t>(i)] = i;
    }
    return order;
}

}

std::vector<int> followLayerOrder(Composition& comp, LayerOrderWatch& watch) {
    std::vector<std::uint32_t> current(static_cast<size_t>(kLayerCount), 0u);
    for (size_t i = 0; i < current.size(); ++i) {
        std::uint32_t& uid = comp.layers[i].uid.value;
        const bool taken = uid != 0 && std::find(current.begin(), current.begin() + static_cast<std::ptrdiff_t>(i), uid) != current.begin() + static_cast<std::ptrdiff_t>(i);
        if (uid == 0 || taken) {
            uid = watch.next++;
            if (watch.next == 0) {
                watch.next = 1;
            }
        }
        current[i] = uid;
    }
    std::vector<int> map;
    if (watch.previous.size() == current.size() && watch.previous != current) {
        map.assign(current.size(), -1);
        bool moved = false;
        for (size_t i = 0; i < current.size(); ++i) {
            const auto found = std::find(current.begin(), current.end(), watch.previous[i]);
            if (found != current.end()) {
                map[i] = static_cast<int>(found - current.begin());
                moved = moved || map[i] != static_cast<int>(i);
            }
        }
        if (!moved) {
            map.clear();
        }
    }
    watch.previous = std::move(current);
    return map;
}

std::string renumberLayerTarget(const std::string& target, const std::vector<int>& map) {
    static const std::string prefix = "layer/";
    if (target.compare(0, prefix.size(), prefix) != 0) {
        return target;
    }
    const size_t slash = target.find('/', prefix.size());
    if (slash == std::string::npos) {
        return target;
    }
    int number = 0;
    for (size_t i = prefix.size(); i < slash; ++i) {
        if (target[i] < '0' || target[i] > '9') {
            return target;
        }
        number = number * 10 + (target[i] - '0');
        if (number > 1000) {
            return target;
        }
    }
    const int index = number - 1;
    if (index < 0 || index >= static_cast<int>(map.size()) || map[static_cast<size_t>(index)] < 0) {
        return target;
    }
    return prefix + std::to_string(map[static_cast<size_t>(index)] + 1) + target.substr(slash);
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
    for (int i = kLayerCount - 1; i > at; --i) {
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
    for (int i = kLayerCount - 1; i > at; --i) {
        from[static_cast<size_t>(i)] = i - 1;
    }
    from[static_cast<size_t>(at + 1)] = at;
    std::vector<std::array<Layer, kLayerCount>*> sets = everyLayerSet(comp);
    applyLayerOrder(comp, from, comp.layerCount + 1);
    for (std::array<Layer, kLayerCount>* set : sets) {
        Layer& copy = (*set)[static_cast<size_t>(at + 1)];
        copy.activeColumn = -1;
        copy.guestOf = {};
    }
    return true;
}

bool removeLayer(Composition& comp, int at) {
    clampShape(comp);
    if (comp.layerCount <= 1 || at < 0 || at >= comp.layerCount) {
        return false;
    }
    std::vector<int> from = identity(kLayerCount);
    for (int i = at; i < kLayerCount - 1; ++i) {
        from[static_cast<size_t>(i)] = i + 1;
    }
    from[static_cast<size_t>(kLayerCount - 1)] = -1;
    applyLayerOrder(comp, from, comp.layerCount - 1);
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
    for (int i = kColumnCount - 1; i > at; --i) {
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
    for (int i = kColumnCount - 1; i > at; --i) {
        from[static_cast<size_t>(i)] = i - 1;
    }
    from[static_cast<size_t>(at + 1)] = at;
    applyColumnOrder(comp, from, comp.columnCount + 1);
    for (std::array<Layer, kLayerCount>* set : everyLayerSet(comp)) {
        for (Layer& layer : *set) {
            if (layer.activeColumn == at + 1) {
                layer.activeColumn = at;
            }
            layer.guestOf[static_cast<size_t>(at + 1)] = 0;
        }
    }
    return true;
}

bool removeColumn(Composition& comp, int at) {
    clampShape(comp);
    if (comp.columnCount <= 1 || at < 0 || at >= comp.columnCount) {
        return false;
    }
    std::vector<int> from = identity(kColumnCount);
    for (int i = at; i < kColumnCount - 1; ++i) {
        from[static_cast<size_t>(i)] = i + 1;
    }
    from[static_cast<size_t>(kColumnCount - 1)] = -1;
    applyColumnOrder(comp, from, comp.columnCount - 1);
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
    comp.decks[static_cast<size_t>(comp.activeDeck)] = captureDeck(comp);
    for (int d = kDeckCount - 1; d > at; --d) {
        comp.decks[static_cast<size_t>(d)] = comp.decks[static_cast<size_t>(d - 1)];
        comp.deckUsed[static_cast<size_t>(d)] = comp.deckUsed[static_cast<size_t>(d - 1)];
        comp.deckNames[static_cast<size_t>(d)] = comp.deckNames[static_cast<size_t>(d - 1)];
        comp.deckColors[static_cast<size_t>(d)] = comp.deckColors[static_cast<size_t>(d - 1)];
    }
    comp.decks[static_cast<size_t>(at)] = emptyDeck();
    comp.deckUsed[static_cast<size_t>(at)] = true;
    comp.deckNames[static_cast<size_t>(at)].clear();
    comp.deckColors[static_cast<size_t>(at)] = 0;
    if (comp.activeDeck >= at) {
        ++comp.activeDeck;
    }
    return true;
}

bool moveDeck(Composition& comp, int from, int to) {
    if (from < 0 || to < 0 || from >= kDeckCount || to >= kDeckCount || from == to) {
        return false;
    }
    comp.decks[static_cast<size_t>(comp.activeDeck)] = captureDeck(comp);
    std::vector<int> order = identity(kDeckCount);
    order.erase(order.begin() + from);
    order.insert(order.begin() + to, from);
    permute(comp.decks, order);
    permute(comp.deckUsed, order);
    permute(comp.deckNames, order);
    permute(comp.deckColors, order);
    permute(comp.deckClosed, order);
    const std::vector<int> map = inverse(order);
    comp.activeDeck = map[static_cast<size_t>(comp.activeDeck)];
    return true;
}

bool importDeck(Composition& comp, const Composition& other, int fromDeck, int toDeck) {
    if (fromDeck < 0 || fromDeck >= kDeckCount || toDeck < 0 || toDeck >= kDeckCount || toDeck == comp.activeDeck) {
        return false;
    }
    const DeckData data = fromDeck == other.activeDeck ? captureDeck(other) : other.decks[static_cast<size_t>(fromDeck)];
    comp.decks[static_cast<size_t>(toDeck)] = data;
    for (Layer& layer : comp.decks[static_cast<size_t>(toDeck)].layers) {
        layer.activeColumn = -1;
        layer.guestOf = {};
    }
    comp.deckUsed[static_cast<size_t>(toDeck)] = true;
    comp.deckNames[static_cast<size_t>(toDeck)] = other.deckNames[static_cast<size_t>(fromDeck)];
    comp.deckColors[static_cast<size_t>(toDeck)] = other.deckColors[static_cast<size_t>(fromDeck)];
    comp.layerCount = std::max(comp.layerCount, other.layerCount);
    comp.columnCount = std::max(comp.columnCount, other.columnCount);
    clampShape(comp);
    return true;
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
