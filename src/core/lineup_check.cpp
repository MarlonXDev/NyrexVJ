#include "core/lineup_check.hpp"

#include <algorithm>
#include <utility>

namespace nvj {

namespace {

bool followsColumns(const Layer& layer, const std::array<LayerGroup, kGroupCount>& groups, int column) {
    const size_t c = static_cast<size_t>(column);
    const bool groupIgnores = layer.group > 0 && layer.group <= kGroupCount && groups[static_cast<size_t>(layer.group - 1)].ignoreColumn;
    return layer.cells[c] >= 0 && layer.guestOf[c] == 0 && !layer.ignoreColumn && !layer.transport[c].ignoreColumn && !groupIgnores;
}

int startingColumn(const Layer& layer, const std::array<LayerGroup, kGroupCount>& groups, int column) {
    if (column >= 0 && column < kColumnCount && followsColumns(layer, groups, column)) {
        return column;
    }
    if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount && layer.cells[static_cast<size_t>(layer.activeColumn)] >= 0) {
        return layer.activeColumn;
    }
    return layer.triggerFirst ? firstFilledColumn(layer) : -1;
}

}

bool lineUpIssueBlocks(LineUpProblem problem) {
    return problem != LineUpProblem::NoDeck && problem != LineUpProblem::Loading;
}

int deckOfLineUpEntry(const LineUpEntry& entry, const Composition& comp) {
    return entry.deck >= 0 && entry.deck < kDeckCount ? entry.deck : comp.activeDeck;
}

std::vector<int> startingClips(const std::array<Layer, kLayerCount>& layers, const std::array<LayerGroup, kGroupCount>& groups, int column) {
    std::vector<int> clips;
    for (const Layer& layer : layers) {
        const int start = layer.bypass ? -1 : startingColumn(layer, groups, column);
        const int clip = start >= 0 ? layer.cells[static_cast<size_t>(start)] : -1;
        if (clip >= 0 && std::find(clips.begin(), clips.end(), clip) == clips.end()) {
            clips.push_back(clip);
        }
    }
    return clips;
}

bool prepareStartColumn(DeckData& deck, int column) {
    if (column < 0 || column >= kColumnCount) {
        return false;
    }
    bool found = false;
    for (Layer& layer : deck.layers) {
        if (!followsColumns(layer, deck.groups, column) || (layer.locked && layer.activeColumn >= 0 && layer.activeColumn != column)) {
            continue;
        }
        layer.activeColumn = column;
        found = true;
    }
    return found;
}

std::vector<LineUpIssue> checkLineUpEntry(const LineUpEntry& entry, const Composition& comp, const LineUpFacts& facts) {
    std::vector<LineUpIssue> issues;
    const auto add = [&issues](LineUpProblem problem, int count = 0, std::string detail = {}) { issues.push_back({problem, count, std::move(detail)}); };
    if (entry.deck < 0) {
        add(LineUpProblem::NoDeck);
    }
    const int deck = deckOfLineUpEntry(entry, comp);
    const bool active = deck == comp.activeDeck;
    const DeckData& stored = std::as_const(comp.decks)[static_cast<size_t>(deck)];
    const std::array<Layer, kLayerCount>& layers = active ? comp.layers : stored.layers;
    const std::array<LayerGroup, kGroupCount>& groups = active ? comp.groups : stored.groups;
    const bool used = active || comp.deckUsed[static_cast<size_t>(deck)];
    const bool anyClip = used && std::any_of(layers.begin(), layers.end(), [](const Layer& layer) { return firstFilledColumn(layer) >= 0; });
    if (!used) {
        add(LineUpProblem::DeckMissing);
    } else if (!anyClip) {
        add(LineUpProblem::DeckEmpty);
    } else {
        const bool columnFilled = entry.column < 0 || std::any_of(layers.begin(), layers.end(), [&](const Layer& layer) { return followsColumns(layer, groups, entry.column); });
        const std::vector<int> starting = startingClips(layers, groups, entry.column);
        if (!columnFilled) {
            add(LineUpProblem::ColumnEmpty, entry.column + 1);
        } else if (starting.empty()) {
            add(LineUpProblem::NothingStarts);
        }
        int missing = 0;
        std::vector<int> seen;
        for (const Layer& layer : layers) {
            for (const int clip : layer.cells) {
                if (clip < 0 || std::find(seen.begin(), seen.end(), clip) != seen.end()) {
                    continue;
                }
                seen.push_back(clip);
                missing += facts.fileMissing && facts.fileMissing(clip) ? 1 : 0;
            }
        }
        if (missing > 0) {
            add(LineUpProblem::FilesMissing, missing);
        }
        const auto loading = std::count_if(starting.begin(), starting.end(), [&facts](int clip) { return facts.loading && facts.loading(clip); });
        if (loading > 0) {
            add(LineUpProblem::Loading, static_cast<int>(loading));
        }
    }
    if (!entry.logo.empty()) {
        const int logo = facts.clipByName ? facts.clipByName(entry.logo) : -1;
        if (logo < 0 || (facts.fileMissing && facts.fileMissing(logo))) {
            add(LineUpProblem::LogoMissing, 0, entry.logo);
        }
    }
    if (!entry.source.empty()) {
        switch (facts.source ? facts.source(entry.source) : LineUpSourceState::Missing) {
        case LineUpSourceState::Missing:
            add(LineUpProblem::SourceMissing, 0, entry.source);
            break;
        case LineUpSourceState::Off:
            add(LineUpProblem::SourceOff, 0, entry.source);
            break;
        case LineUpSourceState::NoPicture:
            add(LineUpProblem::SourceNoPicture, 0, entry.source);
            break;
        case LineUpSourceState::Live:
            break;
        }
    }
    return issues;
}

}
