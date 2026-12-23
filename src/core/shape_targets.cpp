#include "core/shape_targets.hpp"

#include <cstdlib>
#include <string>

namespace nvj {

namespace {

bool follow(std::string& target, const ShapeChange& change) {
    std::string moved = renumberTarget(target, change);
    if (moved == target) {
        return false;
    }
    target = std::move(moved);
    return true;
}

int movedIndex(const std::vector<int>& map, int index) {
    return index >= 0 && index < static_cast<int>(map.size()) && map[static_cast<size_t>(index)] >= 0 ? map[static_cast<size_t>(index)] : index;
}

bool followColumnBlock(std::string& source, const ShapeChange& change) {
    const int column = std::atoi(source.c_str());
    if (column < 1 || column > kColumnCount) {
        return false;
    }
    const int moved = movedIndex(change.columns, column - 1) + 1;
    if (moved == column) {
        return false;
    }
    source = std::to_string(moved);
    return true;
}

}

bool renumberTimeline(TimelineDoc& doc, const ShapeChange& change) {
    bool changed = false;
    for (Lane& lane : doc.timeline.lanes) {
        changed = follow(lane.target, change) || changed;
    }
    for (TimelineTrack& track : doc.timeline.tracks) {
        if (track.kind == TrackKind::Column) {
            for (TimelineBlock& block : track.blocks) {
                changed = followColumnBlock(block.source, change) || changed;
            }
            continue;
        }
        if (track.target < 1) {
            continue;
        }
        const int moved = movedIndex(change.layers, track.target - 1) + 1;
        changed = changed || moved != track.target;
        track.target = moved;
    }
    for (Cue& cue : doc.cues) {
        changed = follow(cue.target, change) || changed;
    }
    return changed;
}

bool renumberEvents(EventGraph& graph, const ShapeChange& change) {
    bool changed = false;
    for (EventNode& node : graph.nodes) {
        if (node.type == EventNodeType::Action && node.action == ActionMode::Url) {
            continue;
        }
        changed = follow(node.target, change) || changed;
    }
    return changed;
}

bool renumberDjLibrary(DjLibrary& library, const ShapeChange& change) {
    bool changed = false;
    for (DjSet& set : library.sets) {
        for (DjCueSet& cues : set.cueSets) {
            for (DjCue& cue : cues.cues) {
                changed = follow(cue.target, change) || changed;
            }
        }
    }
    return changed;
}

}
