#include "core/cell_files.hpp"

#include "core/composition_shape.hpp"
#include "core/edit_clipboard.hpp"
#include "core/log.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <iterator>

namespace nvj::cellfile {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

fs::path utf8Path(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

std::string utf8Text(const fs::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

bool writeText(const fs::path& path, const std::string& text, std::string& error) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    const fs::path temporary = path.string() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "The file could not be written";
            return false;
        }
        out << text;
        if (!out) {
            error = "The file could not be written";
            return false;
        }
    }
    fs::rename(temporary, path, ec);
    if (ec) {
        fs::remove(temporary, ec);
        error = "The file could not be written";
        return false;
    }
    return true;
}

bool readText(const fs::path& path, std::string& text, std::string& error) {
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec) {
        error = "The file does not exist";
        return false;
    }
    if (size > kMaxFileBytes) {
        error = "The file is too large";
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    text.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return true;
}

bool hasContent(const Layer& layer, int column) {
    return layer.cells[static_cast<size_t>(column)] >= 0;
}

}

fs::path cellsFolder() {
    return utf8Path(userDataDir()) / "saved_cells";
}

fs::path columnsFolder() {
    return utf8Path(userDataDir()) / "saved_columns";
}

bool validName(const std::string& name) {
    if (name.empty() || name.size() > 80 || name.front() == ' ' || name.back() == ' ' || name.back() == '.' || name == "." || name == "..") {
        return false;
    }
    for (const char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 32 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            return false;
        }
    }
    return true;
}

std::string columnToText(const Composition& comp, int column) {
    if (column < 0 || column >= kColumnCount) {
        return std::string();
    }
    json doc;
    doc["format"] = "nyrexvj-column";
    doc["version"] = 1;
    const size_t c = static_cast<size_t>(column);
    if (!comp.master.columnNames[c].empty()) {
        doc["name"] = comp.master.columnNames[c];
    }
    if (comp.master.columnColors[c] != 0) {
        doc["color"] = comp.master.columnColors[c];
    }
    if (customColorSet(comp.master.columnColorRgb[c])) {
        doc["colorRgb"] = customColorHex(comp.master.columnColorRgb[c]);
    }
    if (!comp.master.columnNotes[c].empty()) {
        doc["note"] = comp.master.columnNotes[c];
    }
    json cells = json::array();
    const int layers = std::clamp(comp.layerCount, 1, kLayerCount);
    for (int l = 0; l < layers; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (!hasContent(layer, column)) {
            cells.push_back(nullptr);
            continue;
        }
        json cell = json::parse(editclip::copyCell(layer, c), nullptr, false);
        if (!layer.notes[c].empty() && cell.is_object()) {
            cell["note"] = layer.notes[c];
        }
        cells.push_back(cell.is_discarded() ? json(nullptr) : cell);
    }
    doc["layers"] = cells;
    return doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool columnFromText(const std::string& text, Composition& comp, int column, std::string& error, std::vector<std::string>* warnings) {
    if (column < 0 || column >= kColumnCount) {
        error = "The column does not exist";
        return false;
    }
    const json doc = json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object() || doc.value("format", std::string()) != "nyrexvj-column") {
        error = "This is not a saved column";
        return false;
    }
    if (doc.value("version", 0) > 1) {
        error = "The column was saved with a newer version of NyrexVJ";
        return false;
    }
    const auto layers = doc.find("layers");
    if (layers == doc.end() || !layers->is_array()) {
        error = "This is not a saved column";
        return false;
    }
    const size_t c = static_cast<size_t>(column);
    int placed = 0;
    for (size_t l = 0; l < layers->size() && l < static_cast<size_t>(kLayerCount); ++l) {
        Layer& layer = comp.layers[l];
        if (cellLocked(layer, column)) {
            if (warnings) {
                warnings->push_back("A locked cell was kept on layer " + std::to_string(l + 1));
            }
            continue;
        }
        const json& entry = (*layers)[l];
        if (!entry.is_object()) {
            continue;
        }
        const editclip::Pasted pasted = editclip::parse(entry.dump());
        if (!pasted.ok() || pasted.kind != editclip::Kind::Cell) {
            if (warnings) {
                warnings->push_back("A cell could not be read on layer " + std::to_string(l + 1));
            }
            continue;
        }
        if (warnings) {
            warnings->insert(warnings->end(), pasted.warnings.begin(), pasted.warnings.end());
        }
        if (editclip::pasteCell(layer, c, pasted)) {
            const auto note = entry.find("note");
            if (note != entry.end() && note->is_string()) {
                std::string value = note->get<std::string>();
                clampCellNote(value);
                layer.notes[c] = value;
            }
            ++placed;
            comp.layerCount = std::max(comp.layerCount, static_cast<int>(l) + 1);
        }
    }
    const auto name = doc.find("name");
    if (name != doc.end() && name->is_string()) {
        comp.master.columnNames[c] = utf::cut(name->get<std::string>(), 40);
    }
    const auto color = doc.find("color");
    if (color != doc.end() && color->is_number_integer()) {
        comp.master.columnColors[c] = static_cast<std::uint8_t>(std::clamp(color->get<int>(), 0, kCellColorCount - 1));
    }
    const auto colorRgb = doc.find("colorRgb");
    comp.master.columnColorRgb[c] = colorRgb != doc.end() && colorRgb->is_string() ? customColorFromHex(colorRgb->get<std::string>()) : 0u;
    const auto note = doc.find("note");
    if (note != doc.end() && note->is_string()) {
        std::string value = note->get<std::string>();
        clampCellNote(value);
        comp.master.columnNotes[c] = value;
    }
    comp.columnCount = std::max(comp.columnCount, column + 1);
    if (placed == 0 && warnings) {
        warnings->push_back("The saved column has no clips");
    }
    return true;
}

bool saveCell(const fs::path& folder, const std::string& name, const Layer& layer, int column, std::string& error) {
    if (!validName(name)) {
        error = "The name is not usable as a file name";
        return false;
    }
    if (column < 0 || column >= kColumnCount || !hasContent(layer, column)) {
        error = "The cell is empty";
        return false;
    }
    json cell = json::parse(editclip::copyCell(layer, static_cast<size_t>(column)), nullptr, false);
    if (cell.is_discarded()) {
        error = "The cell could not be saved";
        return false;
    }
    if (!layer.notes[static_cast<size_t>(column)].empty()) {
        cell["note"] = layer.notes[static_cast<size_t>(column)];
    }
    return writeText(folder / utf8Path(name + ".nyxcell"), cell.dump(2, ' ', false, nlohmann::json::error_handler_t::replace), error);
}

bool loadCell(const fs::path& folder, const std::string& name, Layer& layer, int column, std::string& error) {
    if (!validName(name) || column < 0 || column >= kColumnCount) {
        error = "The name is not usable as a file name";
        return false;
    }
    if (cellLocked(layer, column)) {
        error = "This cell is locked";
        return false;
    }
    std::string text;
    if (!readText(folder / utf8Path(name + ".nyxcell"), text, error)) {
        return false;
    }
    const editclip::Pasted pasted = editclip::parse(text);
    if (!pasted.ok() || pasted.kind != editclip::Kind::Cell) {
        error = "This is not a saved cell";
        return false;
    }
    if (!editclip::pasteCell(layer, static_cast<size_t>(column), pasted)) {
        error = "This is not a saved cell";
        return false;
    }
    const json doc = json::parse(text, nullptr, false);
    if (doc.is_object() && doc.contains("note") && doc["note"].is_string()) {
        std::string value = doc["note"].get<std::string>();
        clampCellNote(value);
        layer.notes[static_cast<size_t>(column)] = value;
    }
    return true;
}

bool saveColumn(const fs::path& folder, const std::string& name, const Composition& comp, int column, std::string& error) {
    if (!validName(name)) {
        error = "The name is not usable as a file name";
        return false;
    }
    const std::string text = columnToText(comp, column);
    if (text.empty()) {
        error = "The column does not exist";
        return false;
    }
    return writeText(folder / utf8Path(name + ".nyxcolumn"), text, error);
}

bool loadColumn(const fs::path& folder, const std::string& name, Composition& comp, int column, std::string& error) {
    if (!validName(name)) {
        error = "The name is not usable as a file name";
        return false;
    }
    std::string text;
    if (!readText(folder / utf8Path(name + ".nyxcolumn"), text, error)) {
        return false;
    }
    std::vector<std::string> warnings;
    if (!columnFromText(text, comp, column, error, &warnings)) {
        return false;
    }
    for (const std::string& warning : warnings) {
        logLine("Loading the column: " + warning);
    }
    return true;
}

std::vector<std::string> listSaved(const fs::path& folder, const char* extension) {
    std::vector<std::string> names;
    std::error_code ec;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || it->path().extension() != extension) {
            continue;
        }
        names.push_back(utf8Text(it->path().stem()));
        if (names.size() >= 500) {
            break;
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

int buildColumnFromCells(Composition& comp, const std::vector<PickedCell>& picked) {
    if (picked.empty() || comp.columnCount >= kColumnCount) {
        return -1;
    }
    const int target = std::clamp(comp.columnCount, 1, kColumnCount);
    if (!insertColumn(comp, target)) {
        return -1;
    }
    std::array<bool, kLayerCount> used{};
    for (const PickedCell& cell : picked) {
        if (cell.layer < 0 || cell.layer >= kLayerCount || cell.column < 0 || cell.column >= kColumnCount || cell.column == target || used[static_cast<size_t>(cell.layer)]) {
            continue;
        }
        Layer& layer = comp.layers[static_cast<size_t>(cell.layer)];
        if (layer.cells[static_cast<size_t>(cell.column)] < 0) {
            continue;
        }
        const editclip::Pasted pasted = editclip::parse(editclip::copyCell(layer, static_cast<size_t>(cell.column)));
        if (pasted.ok() && editclip::pasteCell(layer, static_cast<size_t>(target), pasted)) {
            layer.notes[static_cast<size_t>(target)] = layer.notes[static_cast<size_t>(cell.column)];
            used[static_cast<size_t>(cell.layer)] = true;
        }
    }
    return target;
}

SlideshowResult placeSlideshow(Layer& layer, const std::vector<int>& clips, int startColumn, int beats, float fadeSeconds) {
    SlideshowResult result;
    int column = std::clamp(startColumn, 0, kColumnCount - 1);
    for (const int clip : clips) {
        while (column < kColumnCount && (layer.cells[static_cast<size_t>(column)] >= 0 || cellLocked(layer, column))) {
            ++column;
        }
        if (column >= kColumnCount || clip < 0) {
            break;
        }
        layer.setCell(static_cast<size_t>(column), clip);
        FollowAction& follow = layer.transport[static_cast<size_t>(column)].follow;
        follow.kind = FollowKind::Next;
        follow.time = FollowTime::Beats;
        follow.amount = std::clamp(beats, 1, kMaxFollowAmount);
        follow.repeats = 1;
        if (result.first < 0) {
            result.first = column;
        }
        result.last = column;
        ++result.placed;
        ++column;
    }
    if (result.placed > 1) {
        FollowAction& back = layer.transport[static_cast<size_t>(result.last)].follow;
        back.kind = FollowKind::Target;
        back.target = result.first;
    } else if (result.placed == 1) {
        layer.transport[static_cast<size_t>(result.first)].follow = FollowAction{};
    }
    if (result.placed > 0) {
        layer.transitionType = TransitionFade;
        layer.transitionSeconds = std::clamp(fadeSeconds, 0.0f, 10.0f);
    }
    return result;
}

}
