#pragma once

#include "core/composition.hpp"
#include "core/lineup.hpp"

#include <functional>
#include <string>
#include <vector>

namespace nvj {

enum class LineUpProblem {
    NoDeck,
    DeckMissing,
    DeckEmpty,
    ColumnEmpty,
    NothingStarts,
    FilesMissing,
    LogoMissing,
    SourceMissing,
    SourceOff,
    SourceNoPicture,
    Loading
};

struct LineUpIssue {
    LineUpProblem problem = LineUpProblem::NoDeck;
    int count = 0;
    std::string detail;
    bool operator==(const LineUpIssue&) const = default;
};

enum class LineUpSourceState { Missing, Off, NoPicture, Live };

struct LineUpFacts {
    std::function<int(const std::string& name)> clipByName;
    std::function<bool(int clip)> fileMissing;
    std::function<bool(int clip)> loading;
    std::function<LineUpSourceState(const std::string& name)> source;
};

bool lineUpIssueBlocks(LineUpProblem problem);
std::vector<LineUpIssue> checkLineUpEntry(const LineUpEntry& entry, const Composition& comp, const LineUpFacts& facts);
std::vector<int> startingClips(const std::array<Layer, kLayerCount>& layers, const std::array<LayerGroup, kGroupCount>& groups, int column);
bool prepareStartColumn(DeckData& deck, int column);
int deckOfLineUpEntry(const LineUpEntry& entry, const Composition& comp);

}
