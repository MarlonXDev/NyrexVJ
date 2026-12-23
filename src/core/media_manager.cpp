#include "core/media_manager.hpp"

#include "core/sha256.hpp"
#include "media/media_image.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>

namespace nvj::media {

namespace fs = std::filesystem;

namespace {

bool decode(const std::string& text, size_t& at, std::uint32_t& cp) {
    const unsigned char lead = static_cast<unsigned char>(text[at]);
    size_t length = 1;
    std::uint32_t value = lead;
    if (lead >= 0xF0 && lead <= 0xF4) {
        length = 4;
        value = lead & 0x07u;
    } else if (lead >= 0xE0) {
        length = 3;
        value = lead & 0x0Fu;
    } else if (lead >= 0xC2 && lead < 0xE0) {
        length = 2;
        value = lead & 0x1Fu;
    } else if (lead >= 0x80) {
        return false;
    }
    if (at + length > text.size()) {
        return false;
    }
    for (size_t i = 1; i < length; ++i) {
        const unsigned char next = static_cast<unsigned char>(text[at + i]);
        if ((next & 0xC0u) != 0x80u) {
            return false;
        }
        value = (value << 6) | (next & 0x3Fu);
    }
    cp = value;
    at += length;
    return true;
}

void encode(std::uint32_t cp, std::string& out) {
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

std::uint32_t lowerCodePoint(std::uint32_t cp) {
    if (cp >= 'A' && cp <= 'Z') {
        return cp + 32;
    }
    if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) {
        return cp + 32;
    }
    if (cp >= 0x100 && cp <= 0x137 && (cp % 2) == 0) {
        return cp + 1;
    }
    if (cp >= 0x139 && cp <= 0x148 && (cp % 2) == 1) {
        return cp + 1;
    }
    if (cp >= 0x14A && cp <= 0x177 && (cp % 2) == 0) {
        return cp + 1;
    }
    if (cp >= 0x391 && cp <= 0x3A9 && cp != 0x3A2) {
        return cp + 32;
    }
    if (cp >= 0x410 && cp <= 0x42F) {
        return cp + 32;
    }
    if (cp >= 0x400 && cp <= 0x40F) {
        return cp + 80;
    }
    return cp;
}

bool hasControl(const std::string& text) {
    for (unsigned char c : text) {
        if (c < 0x20 || c == 0x7f) {
            return true;
        }
    }
    return false;
}

const std::set<std::string>& reservedNames() {
    static const std::set<std::string> names = {"con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"};
    return names;
}

std::string lowerAscii(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c + 32);
        }
    }
    return text;
}

bool isImageExtension(const std::string& ext) {
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga" || ext == ".gif" || ext == ".tif" || ext == ".tiff";
}

bool isVideoExtension(const std::string& ext) {
    return ext == ".mp4" || ext == ".mov" || ext == ".m4v" || ext == ".mkv" || ext == ".avi" || ext == ".webm";
}

bool isAudioExtension(const std::string& ext) {
    return ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".opus" || ext == ".m4a" || ext == ".aac";
}

void collectPlaces(const std::array<Layer, kLayerCount>& layers, int deck, size_t clipCount, std::vector<Usage>& usage) {
    for (int l = 0; l < kLayerCount; ++l) {
        for (int c = 0; c < kColumnCount; ++c) {
            const int clip = layers[static_cast<size_t>(l)].cells[static_cast<size_t>(c)];
            if (clip < 0 || static_cast<size_t>(clip) >= clipCount) {
                continue;
            }
            Usage& item = usage[static_cast<size_t>(clip)];
            ++item.count;
            if (item.places.size() < kMaxPlaces) {
                item.places.push_back({deck, l, c});
            }
        }
    }
}

void collectLineUp(const LineUp& lineup, std::vector<Usage>& usage) {
    for (const LineUpEntry& entry : lineup.entries) {
        for (const std::string* name : {&entry.logo, &entry.source}) {
            const int clip = name->empty() ? -1 : clipIndexByName(*name);
            if (clip >= 0 && static_cast<size_t>(clip) < usage.size()) {
                ++usage[static_cast<size_t>(clip)].count;
            }
        }
    }
}

std::string quickSignature(const fs::path& file, unsigned long long size) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return std::string();
    }
    constexpr size_t kPart = 65536;
    std::vector<unsigned char> buffer(kPart);
    Sha256 hash;
    in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(kPart));
    const std::streamsize head = in.gcount();
    if (head <= 0) {
        return std::string();
    }
    hash.update(buffer.data(), static_cast<size_t>(head));
    if (size > kPart) {
        in.clear();
        const unsigned long long from = size > kPart ? size - kPart : 0;
        in.seekg(static_cast<std::streamoff>(from), std::ios::beg);
        in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(kPart));
        const std::streamsize tail = in.gcount();
        if (tail > 0) {
            hash.update(buffer.data(), static_cast<size_t>(tail));
        }
    }
    return hash.finalHex();
}

bool sameContent(const fs::path& left, const fs::path& right, Cancel cancel) {
    std::string a;
    std::string b;
    const auto keepGoing = [cancel](unsigned long long) { return !cancelled(cancel); };
    if (!sha256FileHex(left, a, keepGoing) || !sha256FileHex(right, b, keepGoing)) {
        return false;
    }
    return a == b;
}

struct SequenceSet {
    std::vector<fs::path> files;
    unsigned long long bytes = 0;
};

SequenceSet sequenceSet(const std::string& pattern) {
    SequenceSet set;
    set.files = sequenceFiles(pattern, kMaxSequenceFrames);
    for (const fs::path& file : set.files) {
        std::error_code ec;
        const auto size = fs::file_size(file, ec);
        set.bytes += ec ? 0 : static_cast<unsigned long long>(size);
    }
    return set;
}

std::string patternIn(const std::string& pattern, const fs::path& folder) {
    const size_t slash = pattern.find_last_of("/\\");
    std::string base = textFromPath(folder);
    if (!base.empty() && base.back() != '/' && base.back() != '\\') {
        base += '/';
    }
    return base + (slash == std::string::npos ? pattern : pattern.substr(slash + 1));
}

bool sameSequence(const SequenceSet& source, const fs::path& folder, Cancel cancel) {
    for (const fs::path& file : source.files) {
        std::error_code ec;
        const fs::path present = folder / file.filename();
        const auto left = fs::file_size(file, ec);
        if (ec) {
            return false;
        }
        const auto right = fs::file_size(present, ec);
        if (ec || left != right || !sameContent(file, present, cancel)) {
            return false;
        }
    }
    return !source.files.empty();
}

CopyOutcome copySequence(const std::string& pattern, const fs::path& folder, Cancel cancel, const Progress& progress, std::string& error) {
    const SequenceSet source = sequenceSet(pattern);
    std::error_code ec;
    if (source.files.empty()) {
        error = "The source file cannot be read";
        return CopyOutcome::Failed;
    }
    if (fs::exists(folder, ec)) {
        error = "A file with this name is already there";
        return CopyOutcome::Failed;
    }
    fs::path staging = folder;
    staging += ".nvj-part";
    fs::remove_all(staging, ec);
    fs::create_directories(staging, ec);
    if (ec) {
        error = "The target file cannot be created";
        return CopyOutcome::Failed;
    }
    unsigned long long finished = 0;
    for (const fs::path& file : source.files) {
        const unsigned long long before = finished;
        const CopyOutcome outcome = copyFileSafely(file, staging / file.filename(), cancel, [&](unsigned long long done, unsigned long long) {
            finished = before + done;
            if (progress) {
                progress(finished, source.bytes);
            }
        }, error);
        if (outcome != CopyOutcome::Done) {
            fs::remove_all(staging, ec);
            return outcome;
        }
    }
    fs::rename(staging, folder, ec);
    if (ec) {
        fs::remove_all(staging, ec);
        error = "The copy cannot be moved into place";
        return CopyOutcome::Failed;
    }
    return CopyOutcome::Done;
}

std::string sequenceFor(const std::string& clipName, const std::string& file) {
    if (kindOfClipName(clipName) != Kind::Video || file.empty() || file.size() > kMaxPathBytes) {
        return std::string();
    }
    std::error_code ec;
    const fs::path path = pathFromText(file);
    const bool folder = fs::is_directory(path, ec) && !ec;
    if (!path.is_absolute() || (!folder && kindOfFileName(file) != Kind::Image)) {
        return std::string();
    }
    ImageSequence sequence;
    return findImageSequence(folder ? path : path.parent_path(), sequence) ? sequence.pattern : std::string();
}

unsigned long long freeSpaceFor(fs::path folder) {
    std::error_code ec;
    while (!folder.empty() && !fs::exists(folder, ec)) {
        const fs::path parent = folder.parent_path();
        if (parent == folder) {
            break;
        }
        folder = parent;
    }
    if (folder.empty()) {
        folder = fs::current_path(ec);
    }
    const fs::space_info info = fs::space(folder, ec);
    return ec ? 0 : static_cast<unsigned long long>(info.available);
}

}

std::string foldName(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    size_t at = 0;
    while (at < text.size()) {
        const size_t start = at;
        std::uint32_t cp = 0;
        if (decode(text, at, cp)) {
            encode(lowerCodePoint(cp), out);
        } else {
            out.push_back(text[start]);
            at = start + 1;
        }
    }
    return out;
}

bool safeFileStem(const std::string& stem) {
    if (stem.empty() || stem.size() > 200 || stem == "." || stem == ".." || hasControl(stem)) {
        return false;
    }
    if (stem.find_first_of("/\\:*?\"<>|") != std::string::npos) {
        return false;
    }
    if (stem.back() == '.' || stem.back() == ' ' || stem.front() == ' ') {
        return false;
    }
    const std::string lower = lowerAscii(stem);
    const size_t dot = lower.find('.');
    return reservedNames().count(dot == std::string::npos ? lower : lower.substr(0, dot)) == 0;
}

Kind kindOfClipName(const std::string& clipName) {
    if (!isFileClipName(clipName)) {
        return Kind::None;
    }
    if (clipName.compare(0, 7, "Video: ") == 0) {
        return Kind::Video;
    }
    if (clipName.compare(0, 7, "Audio: ") == 0) {
        return Kind::Audio;
    }
    return Kind::Image;
}

std::string extensionOf(const std::string& fileName) {
    const size_t dot = fileName.find_last_of('.');
    const size_t slash = fileName.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
        return std::string();
    }
    return lowerAscii(fileName.substr(dot));
}

Kind kindOfFileName(const std::string& fileName) {
    const std::string ext = extensionOf(fileName);
    if (isImageExtension(ext)) {
        return Kind::Image;
    }
    if (isVideoExtension(ext)) {
        return Kind::Video;
    }
    if (isAudioExtension(ext)) {
        return Kind::Audio;
    }
    return Kind::None;
}

std::string stemOfClipName(const std::string& clipName) {
    return isFileClipName(clipName) ? clipName.substr(7) : std::string();
}

fs::path pathFromText(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

std::string textFromPath(const fs::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

std::string findNamedFile(const fs::path& folder, const std::string& stem, Kind kind) {
    std::error_code ec;
    const std::string wanted = foldName(stem);
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc) {
            continue;
        }
        const std::string name = textFromPath(it->path().filename());
        if (kindOfFileName(name) == kind && foldName(textFromPath(it->path().stem())) == wanted) {
            return textFromPath(it->path());
        }
    }
    return std::string();
}

bool CellSelection::inside(int layer, int column) {
    return layer >= 0 && layer < kLayerCount && column >= 0 && column < kColumnCount;
}

void CellSelection::clear() {
    rows_.fill(0);
    anchored_ = false;
}

void CellSelection::set(int layer, int column) {
    clear();
    if (!inside(layer, column)) {
        return;
    }
    rows_[static_cast<size_t>(layer)] = 1u << column;
    anchor_ = {layer, column};
    anchored_ = true;
}

void CellSelection::toggle(int layer, int column) {
    if (!inside(layer, column)) {
        return;
    }
    rows_[static_cast<size_t>(layer)] ^= 1u << column;
    anchor_ = {layer, column};
    anchored_ = true;
}

void CellSelection::extend(int layer, int column) {
    if (!inside(layer, column)) {
        return;
    }
    if (!anchored_) {
        set(layer, column);
        return;
    }
    const Cell from = anchor_;
    rows_.fill(0);
    for (int l = std::min(from.layer, layer); l <= std::max(from.layer, layer); ++l) {
        for (int c = std::min(from.column, column); c <= std::max(from.column, column); ++c) {
            rows_[static_cast<size_t>(l)] |= 1u << c;
        }
    }
    anchor_ = from;
}

bool CellSelection::contains(int layer, int column) const {
    return inside(layer, column) && (rows_[static_cast<size_t>(layer)] & (1u << column)) != 0;
}

size_t CellSelection::size() const {
    size_t total = 0;
    for (std::uint32_t row : rows_) {
        for (int c = 0; c < kColumnCount; ++c) {
            total += (row >> c) & 1u;
        }
    }
    return total;
}

std::vector<Cell> CellSelection::cells() const {
    std::vector<Cell> out;
    for (int l = 0; l < kLayerCount; ++l) {
        for (int c = 0; c < kColumnCount; ++c) {
            if (contains(l, c)) {
                out.push_back({l, c});
            }
        }
    }
    return out;
}

MovePlan planCellMove(const std::array<Layer, kLayerCount>& layers, const CellSelection& selection, int toLayer, int toColumn, bool duplicate) {
    MovePlan plan;
    const std::vector<Cell> cells = selection.cells();
    if (cells.empty()) {
        plan.error = "Nothing is selected";
        return plan;
    }
    int minLayer = kLayerCount;
    int minColumn = kColumnCount;
    for (const Cell& cell : cells) {
        minLayer = std::min(minLayer, cell.layer);
        minColumn = std::min(minColumn, cell.column);
    }
    const int dLayer = toLayer - minLayer;
    const int dColumn = toColumn - minColumn;
    plan.cells = cells.size();
    for (const Cell& cell : cells) {
        const Layer& source = layers[static_cast<size_t>(cell.layer)];
        if (source.cells[static_cast<size_t>(cell.column)] < 0) {
            continue;
        }
        ++plan.filled;
        const int l = cell.layer + dLayer;
        const int c = cell.column + dColumn;
        if (l < 0 || l >= kLayerCount || c < 0 || c >= kColumnCount) {
            plan.error = "The selection does not fit at that place";
            return plan;
        }
        const bool vacated = !duplicate && selection.contains(l, c);
        const Layer& target = layers[static_cast<size_t>(l)];
        const bool leavesLayer = !duplicate && dLayer != 0;
        const bool goesAlong = !duplicate && dLayer == 0 && selection.contains(l, c);
        if ((!duplicate && (leavesLayer ? cellHeld(source, cell.column) : cellLocked(source, cell.column))) || (goesAlong ? cellLocked(target, c) : cellHeld(target, c))) {
            plan.error = "A locked cell is in the way";
            return plan;
        }
        if (layers[static_cast<size_t>(l)].cells[static_cast<size_t>(c)] >= 0 && !vacated) {
            ++plan.overwrites;
        }
        if (!duplicate && dLayer != 0 && source.activeColumn == cell.column) {
            ++plan.stopsPlaying;
        }
    }
    if (plan.filled == 0) {
        plan.error = "The selected cells are empty";
        return plan;
    }
    if (dLayer == 0 && dColumn == 0) {
        plan.error = "The selection is already at that place";
        return plan;
    }
    plan.ok = true;
    return plan;
}

size_t applyCellMove(std::array<Layer, kLayerCount>& layers, const CellSelection& selection, int toLayer, int toColumn, bool duplicate, CellSelection* moved) {
    const MovePlan plan = planCellMove(layers, selection, toLayer, toColumn, duplicate);
    if (!plan.ok) {
        return 0;
    }
    struct Held {
        Cell from;
        CellData data;
    };
    int minLayer = kLayerCount;
    int minColumn = kColumnCount;
    const std::vector<Cell> cells = selection.cells();
    for (const Cell& cell : cells) {
        minLayer = std::min(minLayer, cell.layer);
        minColumn = std::min(minColumn, cell.column);
    }
    const int dLayer = toLayer - minLayer;
    const int dColumn = toColumn - minColumn;
    std::vector<Held> held;
    std::array<std::uint32_t, kLayerCount> heldColumns{};
    for (const Cell& cell : cells) {
        const Layer& layer = layers[static_cast<size_t>(cell.layer)];
        if (layer.cells[static_cast<size_t>(cell.column)] >= 0) {
            held.push_back({cell, readCell(layer, cell.column)});
            heldColumns[static_cast<size_t>(cell.layer)] |= 1u << cell.column;
        }
    }
    for (Held& item : held) {
        FollowAction& follow = item.data.transport.follow;
        if (follow.target >= 0 && follow.target < kColumnCount && ((heldColumns[static_cast<size_t>(item.from.layer)] >> follow.target) & 1u) != 0) {
            follow.target += dColumn;
        }
        if (duplicate) {
            item.data.id = 0;
        }
    }
    if (!duplicate) {
        for (const Held& item : held) {
            Layer& layer = layers[static_cast<size_t>(item.from.layer)];
            emptyCell(layer, item.from.column);
            if (layer.activeColumn == item.from.column) {
                layer.activeColumn = dLayer == 0 ? item.from.column + dColumn + kColumnCount : -1;
            }
        }
        for (Layer& layer : layers) {
            layer.activeColumn -= layer.activeColumn >= kColumnCount ? kColumnCount : 0;
        }
        for (int l = 0; dLayer == 0 && l < kLayerCount; ++l) {
            if (heldColumns[static_cast<size_t>(l)] == 0) {
                continue;
            }
            std::vector<int> map(static_cast<size_t>(kColumnCount), -1);
            for (int c = 0; c < kColumnCount; ++c) {
                if (((heldColumns[static_cast<size_t>(l)] >> c) & 1u) != 0) {
                    map[static_cast<size_t>(c)] = c + dColumn;
                }
            }
            shiftFollowTargets(layers[static_cast<size_t>(l)], map);
        }
    }
    CellSelection result;
    bool first = true;
    for (const Held& item : held) {
        const int l = item.from.layer + dLayer;
        const int c = item.from.column + dColumn;
        Layer& layer = layers[static_cast<size_t>(l)];
        writeCell(layer, c, item.data);
        if (first) {
            result.set(l, c);
            first = false;
        } else {
            result.toggle(l, c);
        }
    }
    if (moved != nullptr) {
        *moved = result;
    }
    return held.size();
}

bool swapCells(std::array<Layer, kLayerCount>& layers, int layerA, int columnA, int layerB, int columnB) {
    if (layerA < 0 || layerA >= kLayerCount || layerB < 0 || layerB >= kLayerCount || columnA < 0 || columnA >= kColumnCount || columnB < 0 || columnB >= kColumnCount) {
        return false;
    }
    if (layerA == layerB && columnA == columnB) {
        return false;
    }
    Layer& a = layers[static_cast<size_t>(layerA)];
    Layer& b = layers[static_cast<size_t>(layerB)];
    const bool stays = layerA == layerB;
    if (cellLocked(a, columnA) || cellLocked(b, columnB) || (!stays && (cellHeld(a, columnA) || cellHeld(b, columnB)))) {
        return false;
    }
    const CellData first = readCell(a, columnA);
    const CellData second = readCell(b, columnB);
    emptyCell(a, columnA);
    emptyCell(b, columnB);
    writeCell(a, columnA, second);
    writeCell(b, columnB, first);
    if (layerA == layerB) {
        std::vector<int> map(static_cast<size_t>(kColumnCount), -1);
        map[static_cast<size_t>(columnA)] = columnB;
        map[static_cast<size_t>(columnB)] = columnA;
        shiftFollowTargets(a, map);
        if (a.activeColumn == columnA) {
            a.activeColumn = columnB;
        } else if (a.activeColumn == columnB) {
            a.activeColumn = columnA;
        }
    } else {
        if (a.activeColumn == columnA) {
            a.activeColumn = -1;
        }
        if (b.activeColumn == columnB) {
            b.activeColumn = -1;
        }
    }
    return true;
}

size_t clearCells(std::array<Layer, kLayerCount>& layers, const CellSelection& selection) {
    size_t cleared = 0;
    for (const Cell& cell : selection.cells()) {
        Layer& layer = layers[static_cast<size_t>(cell.layer)];
        const bool active = layer.activeColumn == cell.column;
        if (layer.cells[static_cast<size_t>(cell.column)] < 0 || cellHeld(layer, cell.column)) {
            continue;
        }
        emptyCell(layer, cell.column);
        if (active) {
            layer.activeColumn = -1;
        }
        ++cleared;
    }
    return cleared;
}

bool pushCells(std::array<Layer, kLayerCount>& layers, int layer, int column) {
    if (layer < 0 || layer >= kLayerCount || column < 0 || column >= kColumnCount) {
        return false;
    }
    const std::array<int, kColumnCount>& row = layers[static_cast<size_t>(layer)].cells;
    if (row[static_cast<size_t>(column)] < 0) {
        return true;
    }
    if (row.back() >= 0) {
        return false;
    }
    CellSelection pushed;
    for (int c = column; c < kColumnCount; ++c) {
        if (row[static_cast<size_t>(c)] >= 0) {
            pushed.toggle(layer, c);
        }
    }
    return applyCellMove(layers, pushed, layer, column + 1, false, nullptr) > 0;
}

bool CellPatch::empty() const {
    return !(setLoop || setSpeed || setSync || setTrigger || setStart || setQuantize || setIgnoreColumn);
}

SharedSettings sharedSettings(const std::array<Layer, kLayerCount>& layers, const CellSelection& selection) {
    SharedSettings shared;
    bool first = true;
    for (const Cell& cell : selection.cells()) {
        const Layer& layer = layers[static_cast<size_t>(cell.layer)];
        const size_t c = static_cast<size_t>(cell.column);
        if (layer.cells[c] < 0) {
            continue;
        }
        const ClipPlayback& playback = layer.playback[c];
        const ClipTransport& transport = layer.transport[c];
        if (first) {
            shared.loop = playback.loop;
            shared.speed = playback.speed;
            shared.syncBeats = playback.syncBeats;
            shared.trigger = transport.mode;
            shared.start = transport.start;
            shared.quantize = transport.quantize;
            shared.ignoreColumn = transport.ignoreColumn;
            first = false;
        } else {
            shared.loopMixed = shared.loopMixed || playback.loop != shared.loop;
            shared.speedMixed = shared.speedMixed || playback.speed != shared.speed;
            shared.syncMixed = shared.syncMixed || playback.syncBeats != shared.syncBeats;
            shared.triggerMixed = shared.triggerMixed || transport.mode != shared.trigger;
            shared.startMixed = shared.startMixed || transport.start != shared.start;
            shared.quantizeMixed = shared.quantizeMixed || transport.quantize != shared.quantize;
            shared.ignoreMixed = shared.ignoreMixed || transport.ignoreColumn != shared.ignoreColumn;
        }
        ++shared.cells;
    }
    return shared;
}

size_t applyPatch(std::array<Layer, kLayerCount>& layers, const CellSelection& selection, const CellPatch& patch) {
    if (patch.empty()) {
        return 0;
    }
    size_t changed = 0;
    for (const Cell& cell : selection.cells()) {
        Layer& layer = layers[static_cast<size_t>(cell.layer)];
        const size_t c = static_cast<size_t>(cell.column);
        if (layer.cells[c] < 0) {
            continue;
        }
        ClipPlayback playback = layer.playback[c];
        ClipTransport transport = layer.transport[c];
        if (patch.setLoop) {
            playback.loop = patch.loop;
        }
        if (patch.setSpeed) {
            playback.speed = patch.speed;
        }
        if (patch.setSync) {
            playback.syncBeats = patch.syncBeats;
        }
        if (patch.setTrigger) {
            transport.mode = patch.trigger;
        }
        if (patch.setStart) {
            transport.start = patch.start;
        }
        if (patch.setQuantize) {
            transport.quantize = patch.quantize;
        }
        if (patch.setIgnoreColumn) {
            transport.ignoreColumn = patch.ignoreColumn;
        }
        playback = clampedPlayback(playback);
        transport = clampedTransport(transport, kColumnCount);
        if (!(playback == layer.playback[c]) || !(transport == layer.transport[c])) {
            layer.playback[c] = playback;
            layer.transport[c] = transport;
            ++changed;
        }
    }
    return changed;
}

std::vector<Usage> usageByClip(const Composition& comp, size_t clipCount) {
    std::vector<Usage> usage(clipCount);
    collectLineUp(comp.lineup, usage);
    const int active = std::clamp(comp.activeDeck, 0, kDeckCount - 1);
    if (hasKeptLayers(comp)) {
        for (int d = 0; d < kDeckCount; ++d) {
            if (d == active || comp.deckUsed[static_cast<size_t>(d)]) {
                collectPlaces(storedDeck(comp, d).layers, d, clipCount, usage);
            }
        }
        return usage;
    }
    collectPlaces(comp.layers, active, clipCount, usage);
    for (int d = 0; d < kDeckCount; ++d) {
        if (d != active) {
            collectPlaces(comp.decks[static_cast<size_t>(d)].layers, d, clipCount, usage);
        }
    }
    return usage;
}

std::vector<MissingItem> missingItems(const Composition& comp, const std::vector<ClipDef>& library) {
    std::vector<MissingItem> out;
    const std::vector<Usage> usage = usageByClip(comp, library.size());
    for (size_t i = 0; i < library.size(); ++i) {
        const ClipDef& clip = library[i];
        if (!clip.missing) {
            continue;
        }
        MissingItem item;
        item.clip = static_cast<int>(i);
        item.name = clip.name;
        item.kind = clip.kind == ClipKind::VideoFile ? Kind::Video : (clip.kind == ClipKind::AudioFile ? Kind::Audio : Kind::Image);
        item.placeholder = clip.isFilePlaceholder();
        item.path = clip.path;
        item.references = usage[i].count;
        item.places = usage[i].places;
        out.push_back(std::move(item));
    }
    return out;
}

std::string checkLink(const std::string& clipName, const std::string& file) {
    const Kind kind = kindOfClipName(clipName);
    if (kind == Kind::None) {
        return "This is not the name of an image, video or audio clip";
    }
    if (file.empty() || file.size() > kMaxPathBytes || hasControl(file)) {
        return "The path is not valid";
    }
    if (kindOfFileName(file) != kind) {
        return "The file is not the same kind of media as the clip";
    }
    std::error_code ec;
    const fs::path path = pathFromText(file);
    if (!path.is_absolute()) {
        return "The path has to be absolute";
    }
    if (!fs::is_regular_file(path, ec) || ec) {
        return "The file does not exist";
    }
    const auto size = fs::file_size(path, ec);
    if (ec || size == 0) {
        return "The file is empty or cannot be read";
    }
    return std::string();
}

namespace {

RelinkResult relinkSequence(const std::string& clipName, const std::string& pattern, const fs::path& mediaFolder, Cancel cancel, const Progress& progress) {
    RelinkResult result;
    const std::string stem = stemOfClipName(clipName);
    if (!safeFileStem(stem)) {
        result.error = "The name of the clip cannot be used as a file name";
        return result;
    }
    const fs::path target = mediaFolder / pathFromText(stem);
    result.target = patternIn(pattern, target);
    std::error_code ec;
    if (fs::exists(target, ec)) {
        const bool same = fs::equivalent(sequenceFolder(pattern), target, ec) || sameSequence(sequenceSet(pattern), target, cancel);
        result.cancelled = cancelled(cancel);
        result.ok = same && !result.cancelled;
        result.alreadyThere = result.ok;
        if (!result.ok) {
            result.error = result.cancelled ? "Cancelled" : "A different file with this name is already in the media folder";
        }
        return result;
    }
    fs::create_directories(mediaFolder, ec);
    if (freeSpaceFor(mediaFolder) < sequenceSet(pattern).bytes + kReserveBytes) {
        result.error = "There is not enough free space in that folder.";
        return result;
    }
    const CopyOutcome outcome = copySequence(pattern, target, cancel, progress, result.error);
    result.ok = outcome == CopyOutcome::Done;
    result.cancelled = outcome == CopyOutcome::Cancelled;
    if (result.cancelled) {
        result.error = "Cancelled";
    }
    return result;
}

}

RelinkResult relinkClip(const std::string& clipName, const std::string& sourceFile, const fs::path& mediaFolder, Cancel cancel, const Progress& progress) {
    const std::string pattern = sequenceFor(clipName, sourceFile);
    if (!pattern.empty()) {
        return relinkSequence(clipName, pattern, mediaFolder, cancel, progress);
    }
    RelinkResult result;
    const std::string problem = checkLink(clipName, sourceFile);
    if (!problem.empty()) {
        result.error = problem;
        return result;
    }
    const std::string stem = stemOfClipName(clipName);
    if (!safeFileStem(stem)) {
        result.error = "The name of the clip cannot be used as a file name";
        return result;
    }
    const fs::path source = pathFromText(sourceFile);
    std::error_code ec;
    const std::string existing = findNamedFile(mediaFolder, stem, kindOfClipName(clipName));
    if (!existing.empty()) {
        result.target = existing;
        const fs::path present = pathFromText(existing);
        if (fs::equivalent(source, present, ec) || sameContent(source, present, cancel)) {
            if (cancelled(cancel)) {
                result.cancelled = true;
                result.error = "Cancelled";
                return result;
            }
            result.ok = true;
            result.alreadyThere = true;
            return result;
        }
        result.error = "A different file with this name is already in the media folder";
        return result;
    }
    const fs::path target = mediaFolder / pathFromText(stem + textFromPath(source.extension()));
    result.target = textFromPath(target);
    fs::create_directories(mediaFolder, ec);
    std::string error;
    const CopyOutcome outcome = copyFileSafely(source, target, cancel, progress, error);
    if (outcome == CopyOutcome::Cancelled) {
        result.cancelled = true;
        result.error = "Cancelled";
        return result;
    }
    if (outcome == CopyOutcome::Failed) {
        result.error = error;
        return result;
    }
    result.ok = true;
    return result;
}

FolderScan scanFolder(const fs::path& folder, int maxDepth, size_t maxEntries, size_t maxFiles, Cancel cancel) {
    FolderScan scan;
    std::error_code ec;
    if (!fs::is_directory(folder, ec) || ec) {
        scan.error = "The folder does not exist";
        return scan;
    }
    fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec);
    const fs::recursive_directory_iterator end;
    if (ec) {
        scan.error = "The folder cannot be read";
        return scan;
    }
    while (it != end) {
        if (cancelled(cancel)) {
            scan.cancelled = true;
            break;
        }
        if (++scan.visited > maxEntries) {
            scan.truncated = true;
            break;
        }
        const fs::directory_entry& entry = *it;
        std::error_code entryEc;
        const bool symlink = entry.is_symlink(entryEc);
        if (!symlink && entry.is_directory(entryEc)) {
            ImageSequence sequence;
            if (scan.files.size() < maxFiles && findImageSequence(entry.path(), sequence)) {
                FoundFile found;
                found.path = textFromPath(entry.path());
                found.name = textFromPath(entry.path().filename());
                found.kind = Kind::Video;
                found.depth = it.depth();
                found.sequence = true;
                scan.files.push_back(std::move(found));
            }
            if (it.depth() >= maxDepth) {
                it.disable_recursion_pending();
            }
        } else if (!symlink && entry.is_regular_file(entryEc)) {
            const std::string name = textFromPath(entry.path().filename());
            const Kind kind = kindOfFileName(name);
            if (kind != Kind::None) {
                if (scan.files.size() >= maxFiles) {
                    scan.truncated = true;
                    break;
                }
                FoundFile found;
                found.path = textFromPath(entry.path());
                found.name = name;
                found.kind = kind;
                found.depth = it.depth();
                const auto size = entry.file_size(entryEc);
                found.bytes = entryEc ? 0 : static_cast<unsigned long long>(size);
                scan.files.push_back(std::move(found));
            }
        }
        it.increment(ec);
        if (ec) {
            scan.error = "A part of the folder cannot be read";
            break;
        }
    }
    return scan;
}

std::vector<Candidate> matchMissing(const std::vector<MissingItem>& missing, const FolderScan& scan) {
    std::map<std::string, std::vector<const FoundFile*>> byKey;
    for (const FoundFile& file : scan.files) {
        const std::string stem = textFromPath(pathFromText(file.name).stem());
        byKey[std::to_string(static_cast<int>(file.kind)) + ":" + foldName(stem)].push_back(&file);
    }
    for (auto& entry : byKey) {
        std::sort(entry.second.begin(), entry.second.end(), [](const FoundFile* a, const FoundFile* b) {
            if (a->depth != b->depth) {
                return a->depth < b->depth;
            }
            return a->path < b->path;
        });
    }
    std::vector<Candidate> out;
    for (const MissingItem& item : missing) {
        if (item.kind == Kind::None) {
            continue;
        }
        const auto found = byKey.find(std::to_string(static_cast<int>(item.kind)) + ":" + foldName(stemOfClipName(item.name)));
        if (found == byKey.end() || found->second.empty()) {
            continue;
        }
        Candidate candidate;
        candidate.clip = item.clip;
        candidate.clipName = item.name;
        candidate.path = found->second.front()->path;
        candidate.bytes = found->second.front()->bytes;
        candidate.alternatives = found->second.size() - 1;
        out.push_back(std::move(candidate));
    }
    return out;
}

DuplicateScan findDuplicates(const std::vector<HashInput>& inputs, size_t maxFiles, Cancel cancel, const Progress& progress) {
    DuplicateScan scan;
    struct Info {
        const HashInput* input = nullptr;
        unsigned long long bytes = 0;
    };
    std::map<unsigned long long, std::vector<Info>> bySize;
    for (const HashInput& input : inputs) {
        if (scan.files >= maxFiles) {
            scan.truncated = true;
            break;
        }
        if (isSequencePattern(input.path)) {
            continue;
        }
        std::error_code ec;
        const fs::path path = pathFromText(input.path);
        const auto size = fs::file_size(path, ec);
        if (ec) {
            ++scan.unreadable;
            continue;
        }
        ++scan.files;
        if (size == 0) {
            continue;
        }
        bySize[static_cast<unsigned long long>(size)].push_back({&input, static_cast<unsigned long long>(size)});
    }
    size_t total = 0;
    for (const auto& entry : bySize) {
        if (entry.second.size() > 1) {
            total += entry.second.size();
        }
    }
    size_t done = 0;
    std::map<std::string, DuplicateGroup> groups;
    for (const auto& sizeGroup : bySize) {
        if (sizeGroup.second.size() < 2) {
            continue;
        }
        std::map<std::string, std::vector<Info>> bySignature;
        for (const Info& info : sizeGroup.second) {
            if (cancelled(cancel)) {
                scan.cancelled = true;
                break;
            }
            const std::string signature = quickSignature(pathFromText(info.input->path), info.bytes);
            if (signature.empty()) {
                ++scan.unreadable;
            } else {
                bySignature[signature].push_back(info);
            }
            ++done;
            if (progress) {
                progress(done, total * 2);
            }
        }
        if (scan.cancelled) {
            break;
        }
        for (const auto& signatureGroup : bySignature) {
            if (signatureGroup.second.size() < 2) {
                continue;
            }
            for (const Info& info : signatureGroup.second) {
                if (cancelled(cancel)) {
                    scan.cancelled = true;
                    break;
                }
                std::string hex;
                const bool ok = sha256FileHex(pathFromText(info.input->path), hex, [cancel](unsigned long long) { return !cancelled(cancel); });
                if (cancelled(cancel)) {
                    scan.cancelled = true;
                    break;
                }
                if (!ok) {
                    ++scan.unreadable;
                    continue;
                }
                ++scan.hashed;
                scan.hashedBytes += info.bytes;
                DuplicateGroup& group = groups[hex];
                group.hash = hex;
                group.bytes = info.bytes;
                group.members.push_back({info.input->index, info.input->name, info.input->path});
                ++done;
                if (progress) {
                    progress(done, total * 2);
                }
            }
            if (scan.cancelled) {
                break;
            }
        }
        if (scan.cancelled) {
            break;
        }
    }
    for (auto& entry : groups) {
        if (entry.second.members.size() < 2) {
            continue;
        }
        std::sort(entry.second.members.begin(), entry.second.members.end(), [](const DuplicateMember& a, const DuplicateMember& b) { return a.name < b.name; });
        scan.groups.push_back(std::move(entry.second));
    }
    std::sort(scan.groups.begin(), scan.groups.end(), [](const DuplicateGroup& a, const DuplicateGroup& b) {
        if (a.bytes != b.bytes) {
            return a.bytes > b.bytes;
        }
        return a.hash < b.hash;
    });
    return scan;
}

size_t CollectPlan::count(CollectState state) const {
    size_t total = 0;
    for (const CollectItem& item : items) {
        if (item.state == state) {
            ++total;
        }
    }
    return total;
}

namespace {

void planSequence(CollectItem& item, const fs::path& folder, Cancel cancel) {
    item.sequence = true;
    const SequenceSet source = sequenceSet(item.source);
    item.bytes = source.bytes;
    if (source.files.empty()) {
        item.state = CollectState::Missing;
        item.detail = "The file is not there";
        return;
    }
    const std::string stem = stemOfClipName(item.name);
    if (!safeFileStem(stem)) {
        item.state = CollectState::Blocked;
        item.detail = "The name cannot be used as a file name";
        return;
    }
    const fs::path target = folder / pathFromText(stem);
    item.target = patternIn(item.source, target);
    std::error_code ec;
    if (!fs::exists(target, ec)) {
        item.state = CollectState::Copy;
        return;
    }
    if (fs::equivalent(sequenceFolder(item.source), target, ec)) {
        item.state = CollectState::AlreadyThere;
        item.detail = "The file is already in the folder";
    } else if (sameSequence(source, target, cancel)) {
        item.state = CollectState::AlreadyThere;
        item.detail = "The same file is already in the folder";
    } else {
        item.state = CollectState::Blocked;
        item.detail = "A different file with this name is already in the folder";
    }
}

}

CollectPlan planCollect(const std::vector<CollectInput>& inputs, const fs::path& folder, Cancel cancel) {
    CollectPlan plan;
    plan.folder = folder;
    for (const CollectInput& input : inputs) {
        if (cancelled(cancel)) {
            plan.cancelled = true;
            break;
        }
        CollectItem item;
        item.index = input.index;
        item.name = input.name;
        item.source = input.path;
        item.references = input.references;
        std::error_code ec;
        if (isSequencePattern(input.path)) {
            planSequence(item, folder, cancel);
            plan.copyBytes += item.state == CollectState::Copy ? item.bytes : 0;
            plan.items.push_back(std::move(item));
            continue;
        }
        const fs::path source = pathFromText(input.path);
        if (input.path.empty() || !fs::is_regular_file(source, ec) || ec) {
            item.state = CollectState::Missing;
            item.detail = "The file is not there";
            plan.items.push_back(std::move(item));
            continue;
        }
        const auto size = fs::file_size(source, ec);
        item.bytes = ec ? 0 : static_cast<unsigned long long>(size);
        const std::string stem = stemOfClipName(input.name);
        if (!safeFileStem(stem)) {
            item.state = CollectState::Blocked;
            item.detail = "The name cannot be used as a file name";
            plan.items.push_back(std::move(item));
            continue;
        }
        const std::string existing = findNamedFile(folder, stem, kindOfClipName(input.name));
        if (!existing.empty()) {
            const fs::path present = pathFromText(existing);
            item.target = existing;
            if (fs::equivalent(source, present, ec)) {
                item.state = CollectState::AlreadyThere;
                item.detail = "The file is already in the folder";
            } else {
                const auto presentSize = fs::file_size(present, ec);
                if (!ec && static_cast<unsigned long long>(presentSize) == item.bytes && sameContent(source, present, cancel)) {
                    item.state = CollectState::AlreadyThere;
                    item.detail = "The same file is already in the folder";
                } else {
                    item.state = CollectState::Blocked;
                    item.detail = "A different file with this name is already in the folder";
                }
            }
        } else {
            item.target = textFromPath(folder / pathFromText(stem + textFromPath(source.extension())));
            item.state = CollectState::Copy;
            plan.copyBytes += item.bytes;
        }
        plan.items.push_back(std::move(item));
    }
    plan.freeBytes = freeSpaceFor(folder);
    plan.enoughSpace = plan.copyBytes + kReserveBytes <= plan.freeBytes;
    return plan;
}

CopyOutcome copyFileSafely(const fs::path& from, const fs::path& to, Cancel cancel, const Progress& progress, std::string& error) {
    std::error_code ec;
    if (fs::exists(to, ec)) {
        error = "A file with this name is already there";
        return CopyOutcome::Failed;
    }
    const auto total = fs::file_size(from, ec);
    if (ec) {
        error = "The source file cannot be read";
        return CopyOutcome::Failed;
    }
    fs::path temporary = to;
    temporary += ".nvj-part";
    std::ifstream in(from, std::ios::binary);
    if (!in) {
        error = "The source file cannot be opened";
        return CopyOutcome::Failed;
    }
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "The target file cannot be created";
            return CopyOutcome::Failed;
        }
        std::vector<char> buffer(1024 * 1024);
        unsigned long long done = 0;
        while (in) {
            if (cancelled(cancel)) {
                out.close();
                fs::remove(temporary, ec);
                return CopyOutcome::Cancelled;
            }
            in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            const std::streamsize got = in.gcount();
            if (got <= 0) {
                break;
            }
            out.write(buffer.data(), got);
            if (!out) {
                out.close();
                fs::remove(temporary, ec);
                error = "The target file cannot be written, the disk may be full";
                return CopyOutcome::Failed;
            }
            done += static_cast<unsigned long long>(got);
            if (progress) {
                progress(done, static_cast<unsigned long long>(total));
            }
        }
        out.flush();
        if (!out || in.bad()) {
            out.close();
            fs::remove(temporary, ec);
            error = "The file could not be copied completely";
            return CopyOutcome::Failed;
        }
    }
    const auto written = fs::file_size(temporary, ec);
    if (ec || written != total) {
        fs::remove(temporary, ec);
        error = "The copy has the wrong size";
        return CopyOutcome::Failed;
    }
    if (fs::exists(to, ec)) {
        fs::remove(temporary, ec);
        error = "A file with this name is already there";
        return CopyOutcome::Failed;
    }
    fs::rename(temporary, to, ec);
    if (ec) {
        fs::remove(temporary, ec);
        error = "The copy cannot be moved into place";
        return CopyOutcome::Failed;
    }
    return CopyOutcome::Done;
}

CollectResult runCollect(const CollectPlan& plan, Cancel cancel, const Progress& progress) {
    CollectResult result;
    std::error_code ec;
    unsigned long long finished = 0;
    for (const CollectItem& item : plan.items) {
        if (item.state == CollectState::AlreadyThere) {
            ++result.skipped;
            result.placed.emplace_back(item.index, item.target);
            continue;
        }
        if (item.state != CollectState::Copy) {
            ++result.skipped;
            continue;
        }
        if (cancelled(cancel)) {
            result.cancelled = true;
            break;
        }
        fs::create_directories(plan.folder, ec);
        std::string error;
        const unsigned long long before = finished;
        const Progress relay = [&](unsigned long long done, unsigned long long) {
            if (progress) {
                progress(before + done, plan.copyBytes);
            }
        };
        const CopyOutcome outcome = item.sequence ? copySequence(item.source, sequenceFolder(item.target), cancel, relay, error) : copyFileSafely(pathFromText(item.source), pathFromText(item.target), cancel, relay, error);
        if (outcome == CopyOutcome::Cancelled) {
            result.cancelled = true;
            break;
        }
        if (outcome == CopyOutcome::Failed) {
            ++result.failed;
            result.errors.push_back(item.name + ": " + error);
            continue;
        }
        finished += item.bytes;
        result.bytes += item.bytes;
        ++result.copied;
        result.placed.emplace_back(item.index, item.target);
    }
    return result;
}

}
