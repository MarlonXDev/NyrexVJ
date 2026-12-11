#include "core/resoport_conflicts.hpp"

#include "core/resoport_blend.hpp"

#include <cstdio>
#include <set>

namespace nvj::resoport {

namespace {

std::string shown(const std::string& name) {
    return name.empty() ? std::string("(no name)") : name;
}

void blendLines(const Document& doc, std::vector<std::string>& out) {
    std::set<int> usedGroups;
    for (const LayerInfo& layer : doc.layers) {
        if (layer.index < 0 || layer.index >= kLayerCount) {
            continue;
        }
        if (layer.group >= 0 && layer.group < kGroupCount && layer.group < static_cast<int>(doc.groups.size())) {
            usedGroups.insert(layer.group);
        }
    }
    const auto line = [&out](const std::string& owner, const std::string& blend) {
        if (blend.empty()) {
            return;
        }
        const BlendRow* row = findBlendRow(blend);
        if (row == nullptr) {
            out.push_back(owner + ": the blend mode " + shown(blend) + " has no counterpart, Normal is used");
        } else if (!blendSeenInRealFile(*row)) {
            out.push_back(owner + ": the blend mode " + shown(blend) + " is taken over by its name as " + row->targetName + ", no real Resolume file shows this mixer, so the look may differ");
        }
    };
    for (const LayerInfo& layer : doc.layers) {
        if (layer.index >= 0 && layer.index < kLayerCount) {
            line("Layer " + std::to_string(layer.index + 1), layer.blend);
        }
    }
    for (const int group : usedGroups) {
        line("Layer group " + std::to_string(group + 1), doc.groups[static_cast<size_t>(group)].blend);
    }
}

void cellLines(const Report& report, std::vector<std::string>& out) {
    size_t listed = 0;
    size_t found = 0;
    for (const CellResult& cell : report.cells) {
        if (cell.state != CellState::Outside && cell.state != CellState::Collided) {
            continue;
        }
        ++found;
        if (listed >= kMaxConflictCells) {
            continue;
        }
        ++listed;
        const std::string where = "Deck " + std::to_string(cell.deck + 1) + ", layer " + std::to_string(cell.layer + 1) + ", column " + std::to_string(cell.column + 1);
        const std::string clip = cell.name.empty() ? std::string("a clip") : "the clip '" + cell.name + "'";
        std::string reason = " shares its cell with an earlier clip and is not placed";
        if (cell.state == CellState::Outside) {
            reason = cell.deck < 0 || cell.deck >= kDeckCount ? " belongs to a deck beyond the 16 decks of NyrexVJ and is not placed" : " lies outside the 16 layers and 32 columns of NyrexVJ and is not placed";
        }
        out.push_back(where + ": " + clip + reason);
    }
    if (found > listed) {
        out.push_back(std::to_string(found - listed) + " more cells are not placed, they are all in the report");
    }
    const size_t counted = static_cast<size_t>(report.clipsSkippedPosition + report.cellsCollided);
    if (counted > found) {
        out.push_back(std::to_string(counted - found) + " more cells are not placed, they are beyond the cells that are listed");
    }
}

}

std::vector<std::string> conflictLines(const Document& doc, const Report& report) {
    std::vector<std::string> out;
    blendLines(doc, out);
    cellLines(report, out);
    if (!report.merged && doc.tempoOutOfRange && !report.tempoTaken) {
        char buffer[200];
        std::snprintf(buffer, sizeof(buffer), "The tempo of the file, %.2f BPM, is outside 40 to 240 BPM and is not taken over, the tempo of the open composition stays", static_cast<double>(doc.tempoRejected));
        out.push_back(buffer);
    }
    if (report.deckNamesCut > 0) {
        out.push_back(std::to_string(report.deckNamesCut) + " deck names are longer than 40 bytes and are cut");
    }
    return out;
}

}
