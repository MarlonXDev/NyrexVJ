#include "core/resoport_conflicts.hpp"

#include "core/i18n.hpp"
#include "core/resoport_blend.hpp"

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <set>

namespace nvj::resoport {

namespace {

struct Words {
    bool localized;
    const char* tr(const char* english) const { return localized ? nvj::tr(english) : english; }
};

std::string filled(std::string text, std::initializer_list<std::string> values) {
    size_t from = 0;
    for (const std::string& value : values) {
        const size_t at = text.find("%s", from);
        if (at == std::string::npos) {
            break;
        }
        text.replace(at, 2, value);
        from = at + value.size();
    }
    return text;
}

std::string shown(const std::string& name) {
    return name.empty() ? std::string("(no name)") : name;
}

void blendLines(const Document& doc, const Words& words, std::vector<std::string>& out) {
    std::set<int> usedGroups;
    for (const LayerInfo& layer : doc.layers) {
        if (layer.index < 0 || layer.index >= kLayerCount) {
            continue;
        }
        if (layer.group >= 0 && layer.group < kGroupCount && layer.group < static_cast<int>(doc.groups.size())) {
            usedGroups.insert(layer.group);
        }
    }
    const auto line = [&out, &words](const std::string& owner, const std::string& blend) {
        if (blend.empty()) {
            return;
        }
        const BlendRow* row = findBlendRow(blend);
        if (row == nullptr) {
            out.push_back(filled(words.tr("%s: the blend mode %s has no counterpart, Normal is used"), {owner, shown(blend)}));
        } else if (!blendSeenInRealFile(*row)) {
            out.push_back(filled(words.tr("%s: the blend mode %s is taken over by its name as %s, no real Resolume file shows this mixer, so the look may differ"), {owner, shown(blend), row->targetName}));
        }
    };
    for (const LayerInfo& layer : doc.layers) {
        if (layer.index >= 0 && layer.index < kLayerCount) {
            line(std::string(words.tr("Layer")) + " " + std::to_string(layer.index + 1), layer.blend);
        }
    }
    for (const int group : usedGroups) {
        line(std::string(words.tr("Layer group")) + " " + std::to_string(group + 1), doc.groups[static_cast<size_t>(group)].blend);
    }
}

void cellLines(const Report& report, const Words& words, std::vector<std::string>& out) {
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
        const std::string clip = cell.name.empty() ? std::string(words.tr("a clip")) : filled(words.tr("the clip '%s'"), {cell.name});
        const char* text = words.tr("Deck %s, layer %s, column %s: %s shares its cell with an earlier clip and is not placed");
        if (cell.state == CellState::Outside) {
            text = cell.deck < 0 || cell.deck >= kDeckCount ? words.tr("Deck %s, layer %s, column %s: %s belongs to a deck beyond the 16 decks of NyrexVJ and is not placed") : words.tr("Deck %s, layer %s, column %s: %s lies outside the 16 layers and 32 columns of NyrexVJ and is not placed");
        }
        out.push_back(filled(text, {std::to_string(cell.deck + 1), std::to_string(cell.layer + 1), std::to_string(cell.column + 1), clip}));
    }
    const size_t counted = std::max(found, static_cast<size_t>(report.clipsSkippedPosition + report.cellsCollided));
    if (counted > listed) {
        out.push_back(filled(words.tr("%s more cells are not placed"), {std::to_string(counted - listed)}));
    }
}

}

std::vector<std::string> conflictLines(const Document& doc, const Report& report, bool localized) {
    const Words words{localized};
    std::vector<std::string> out;
    blendLines(doc, words, out);
    cellLines(report, words, out);
    if (!report.merged && doc.tempoOutOfRange && !report.tempoTaken) {
        char tempo[48];
        std::snprintf(tempo, sizeof(tempo), "%.2f", static_cast<double>(doc.tempoRejected));
        out.push_back(filled(words.tr("The tempo of the file, %s BPM, is outside 40 to 240 BPM and is not taken over, the tempo of the open composition stays"), {tempo}));
    }
    if (report.deckNamesCut > 0) {
        out.push_back(filled(words.tr("%s deck names are longer than 40 bytes and are cut"), {std::to_string(report.deckNamesCut)}));
    }
    return out;
}

}
