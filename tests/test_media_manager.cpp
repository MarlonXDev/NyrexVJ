#include "check.hpp"

#include "core/composition.hpp"
#include "core/library_gate.hpp"
#include "core/media_manager.hpp"
#include "core/preset.hpp"
#include "media/media_file_state.hpp"
#include "media/media_image.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <atomic>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <sstream>
#include <thread>

namespace {

namespace fs = std::filesystem;
using namespace nvj;
using namespace nvj::media;

fs::path asPath(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

fs::path scratch(const std::string& name) {
    const fs::path path = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
    return path;
}

void writeBytes(const fs::path& file, const std::string& data) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
}

std::string readBytes(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

std::string pattern(size_t size, unsigned seed) {
    std::string data(size, '\0');
    unsigned state = seed * 2654435761u + 99u;
    for (char& c : data) {
        state = state * 1664525u + 1013904223u;
        c = static_cast<char>(state >> 24);
    }
    return data;
}

std::string picture(size_t size, unsigned seed) {
    return pattern(size, seed) + std::string("\0\0\0\0IEND\xae\x42\x60\x82", 12);
}

size_t fileCount(const fs::path& folder) {
    size_t count = 0;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file()) {
            ++count;
        }
    }
    return count;
}

bool hasPartFiles(const fs::path& folder) {
    std::error_code ec;
    for (fs::recursive_directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() == ".nvj-part") {
            return true;
        }
    }
    return false;
}

std::unique_ptr<std::array<Layer, kLayerCount>> makeLayers() {
    return std::make_unique<std::array<Layer, kLayerCount>>();
}

void fill(Layer& layer, int column, int clip, double in, float speed) {
    layer.cells[static_cast<size_t>(column)] = clip;
    layer.playback[static_cast<size_t>(column)].in = in;
    layer.playback[static_cast<size_t>(column)].speed = speed;
    layer.transport[static_cast<size_t>(column)].mode = TriggerMode::Toggle;
    layer.clipTransform[static_cast<size_t>(column)].x = static_cast<float>(column) + 0.5f;
}

void testNames() {
    CHECK(foldName("ABC") == "abc");
    CHECK(foldName("Café") == foldName("CAFÉ"));
    CHECK(foldName("Ünïcode") == foldName("üNÏCODE"));
    CHECK(foldName("Привет") == foldName("ПРИВЕТ"));
    CHECK(foldName("日本語") == "日本語");
    CHECK(foldName("bad\xff" "byte") == "bad\xff" "byte");
    CHECK(safeFileStem("Sonnenuntergang"));
    CHECK(safeFileStem("Café Ünïcode 日本"));
    CHECK(!safeFileStem(""));
    CHECK(!safeFileStem(".."));
    CHECK(!safeFileStem("a/b"));
    CHECK(!safeFileStem("a\\b"));
    CHECK(!safeFileStem("a:b"));
    CHECK(!safeFileStem("name."));
    CHECK(!safeFileStem(" name"));
    CHECK(!safeFileStem("con"));
    CHECK(!safeFileStem("NUL"));
    CHECK(!safeFileStem("lpt1.final"));
    CHECK(!safeFileStem(std::string(201, 'a')));
    CHECK(!safeFileStem(std::string("a\x01" "b")));
    CHECK(kindOfClipName("Image: a") == Kind::Image);
    CHECK(kindOfClipName("Video: a") == Kind::Video);
    CHECK(kindOfClipName("Audio: a") == Kind::Audio);
    CHECK(kindOfClipName("Shader: a") == Kind::None);
    CHECK(kindOfClipName("Image:a") == Kind::None);
    CHECK(kindOfFileName("clip.MP4") == Kind::Video);
    CHECK(kindOfFileName("bild.JPeG") == Kind::Image);
    CHECK(kindOfFileName("ton.flac") == Kind::Audio);
    CHECK(kindOfFileName("text.txt") == Kind::None);
    CHECK(kindOfFileName("noext") == Kind::None);
    CHECK(stemOfClipName("Video: Café") == "Café");
    CHECK(stemOfClipName("Nope") == "");
    CHECK(extensionOf("a/b.d/c") == "");
    CHECK(extensionOf("a/b.d/c.PNG") == ".png");
}

void testSelection() {
    CellSelection selection;
    CHECK(selection.empty());
    selection.set(1, 2);
    CHECK(selection.size() == 1);
    CHECK(selection.contains(1, 2));
    CHECK(selection.hasAnchor());
    selection.extend(2, 4);
    CHECK(selection.size() == 6);
    CHECK(selection.contains(1, 3));
    CHECK(selection.contains(2, 4));
    CHECK(!selection.contains(0, 2));
    CHECK((selection.anchor() == Cell{1, 2}));
    selection.extend(0, 0);
    CHECK(selection.size() == 6);
    CHECK(selection.contains(0, 0));
    CHECK(selection.contains(1, 2));
    CHECK(!selection.contains(2, 4));
    selection.toggle(3, 7);
    CHECK(selection.contains(3, 7));
    CHECK(selection.size() == 7);
    selection.toggle(3, 7);
    CHECK(!selection.contains(3, 7));
    selection.set(99, 0);
    CHECK(selection.empty());
    selection.set(0, 0);
    selection.toggle(-1, 0);
    selection.toggle(0, kColumnCount);
    selection.extend(0, 99);
    CHECK(selection.size() == 1);
    CHECK(!selection.contains(-1, 0));
    CHECK(!selection.contains(0, kColumnCount));
    const std::vector<Cell> cells = selection.cells();
    CHECK(cells.size() == 1);
    selection.clear();
    CHECK(selection.empty());
    CHECK(!selection.hasAnchor());
    selection.extend(1, 1);
    CHECK(selection.size() == 1);
    CellSelection full;
    full.set(0, 0);
    full.extend(kLayerCount - 1, kColumnCount - 1);
    CHECK(full.size() == static_cast<size_t>(kLayerCount * kColumnCount));
}

void testMove() {
    auto layers = makeLayers();
    fill((*layers)[0], 0, 5, 1.0, 2.0f);
    fill((*layers)[0], 1, 6, 2.0, 0.5f);
    fill((*layers)[1], 0, 7, 3.0, -1.0f);
    (*layers)[0].activeColumn = 1;

    CellSelection selection;
    selection.set(0, 0);
    selection.extend(1, 1);
    CHECK(selection.size() == 4);

    MovePlan plan = planCellMove(*layers, selection, 2, 3, false);
    CHECK(plan.ok);
    CHECK(plan.cells == 4);
    CHECK(plan.filled == 3);
    CHECK(plan.overwrites == 0);
    CHECK(plan.stopsPlaying == 1);

    fill((*layers)[2], 3, 40, 9.0, 3.0f);
    plan = planCellMove(*layers, selection, 2, 3, false);
    CHECK(plan.ok);
    CHECK(plan.overwrites == 1);

    setCellLocked((*layers)[2], 3, true);
    CHECK(cellLocked((*layers)[2], 3) && !cellLocked((*layers)[2], 4));
    plan = planCellMove(*layers, selection, 2, 3, false);
    CHECK(!plan.ok && plan.error == "A locked cell is in the way");
    setCellLocked((*layers)[2], 3, false);
    setCellLocked((*layers)[0], 0, true);
    CHECK(!planCellMove(*layers, selection, 2, 3, false).ok);
    CHECK(planCellMove(*layers, selection, 2, 3, true).ok);
    setCellLocked((*layers)[0], 0, false);
    CHECK((*layers)[0].lockedCells == 0);

    plan = planCellMove(*layers, selection, kLayerCount - 1, kColumnCount - 1, false);
    CHECK(!plan.ok);
    CHECK(!plan.error.empty());
    plan = planCellMove(*layers, selection, 0, 0, false);
    CHECK(!plan.ok);
    CellSelection none;
    CHECK(!planCellMove(*layers, none, 1, 1, false).ok);
    CellSelection emptyCells;
    emptyCells.set(3, 3);
    CHECK(!planCellMove(*layers, emptyCells, 0, 0, false).ok);

    const auto before = *layers;
    CHECK(applyCellMove(*layers, selection, kLayerCount - 1, kColumnCount - 1, false, nullptr) == 0);
    CHECK(*layers == before);

    CellSelection duplicated;
    CHECK(applyCellMove(*layers, selection, 2, 3, true, &duplicated) == 3);
    CHECK((*layers)[0].cells[0] == 5);
    CHECK((*layers)[0].cells[1] == 6);
    CHECK((*layers)[1].cells[0] == 7);
    CHECK((*layers)[2].cells[3] == 5);
    CHECK((*layers)[2].cells[4] == 6);
    CHECK((*layers)[3].cells[3] == 7);
    CHECK((*layers)[2].playback[3].in == 1.0);
    CHECK((*layers)[2].playback[3].speed == 2.0f);
    CHECK((*layers)[2].playback[4].speed == 0.5f);
    CHECK((*layers)[3].playback[3].speed == -1.0f);
    CHECK((*layers)[2].transport[3].mode == TriggerMode::Toggle);
    CHECK((*layers)[2].clipTransform[4].x == 1.5f);
    CHECK((*layers)[0].activeColumn == 1);
    CHECK(duplicated.size() == 3);
    CHECK(duplicated.contains(2, 3));
    CHECK(duplicated.contains(3, 3));

    CellSelection moved;
    CHECK(applyCellMove(*layers, selection, 1, 4, false, &moved) == 3);
    CHECK((*layers)[0].cells[0] == -1);
    CHECK((*layers)[0].cells[1] == -1);
    CHECK((*layers)[1].cells[0] == -1);
    CHECK((*layers)[0].playback[0].isDefault());
    CHECK((*layers)[0].transport[1].isDefault());
    CHECK((*layers)[0].activeColumn == -1);
    CHECK((*layers)[1].cells[4] == 5);
    CHECK((*layers)[1].cells[5] == 6);
    CHECK((*layers)[2].cells[4] == 7);
    CHECK((*layers)[1].playback[4].speed == 2.0f);
    CHECK((*layers)[2].playback[4].speed == -1.0f);
    CHECK(moved.contains(1, 4));
    CHECK(moved.contains(2, 4));
    CHECK(moved.size() == 3);
}

void testMoveOverlap() {
    auto layers = makeLayers();
    fill((*layers)[0], 0, 1, 0.0, 1.0f);
    fill((*layers)[0], 1, 2, 0.0, 1.5f);
    fill((*layers)[0], 2, 3, 0.0, 2.5f);
    CellSelection selection;
    selection.set(0, 0);
    selection.extend(0, 2);
    MovePlan plan = planCellMove(*layers, selection, 0, 1, false);
    CHECK(plan.ok);
    CHECK(plan.overwrites == 0);
    CHECK(applyCellMove(*layers, selection, 0, 1, false, nullptr) == 3);
    CHECK((*layers)[0].cells[0] == -1);
    CHECK((*layers)[0].cells[1] == 1);
    CHECK((*layers)[0].cells[2] == 2);
    CHECK((*layers)[0].cells[3] == 3);
    CHECK((*layers)[0].playback[2].speed == 1.5f);
    CHECK((*layers)[0].playback[3].speed == 2.5f);

    auto copy = makeLayers();
    fill((*copy)[0], 0, 1, 0.0, 1.0f);
    fill((*copy)[0], 1, 2, 0.0, 1.5f);
    CellSelection pair;
    pair.set(0, 0);
    pair.extend(0, 1);
    plan = planCellMove(*copy, pair, 0, 1, true);
    CHECK(plan.ok);
    CHECK(plan.overwrites == 1);
    CHECK(applyCellMove(*copy, pair, 0, 1, true, nullptr) == 2);
    CHECK((*copy)[0].cells[0] == 1);
    CHECK((*copy)[0].cells[1] == 1);
    CHECK((*copy)[0].cells[2] == 2);
    CHECK((*copy)[0].playback[2].speed == 1.5f);
}

void testMoveTakesEverythingAlong() {
    auto layers = makeLayers();
    fill((*layers)[0], 0, 5, 1.0, 2.0f);
    fill((*layers)[0], 1, 6, 1.0, 2.0f);
    (*layers)[0].notes[0] = "Intro";
    (*layers)[0].labels.set(0, "Own name", "Clip");
    (*layers)[0].cellColors[0] = 4;
    (*layers)[0].cellAudio[0] = 9;
    (*layers)[0].clipOpacity[0] = 0.5f;
    (*layers)[0].transport[1].follow.kind = FollowKind::Target;
    (*layers)[0].transport[1].follow.target = 0;
    (*layers)[0].activeColumn = 0;
    CellSelection first;
    first.set(0, 0);
    CHECK(planCellMove(*layers, first, 0, 4, false).stopsPlaying == 0);
    CHECK(applyCellMove(*layers, first, 0, 4, false, nullptr) == 1);
    const Layer& layer = (*layers)[0];
    CHECK(layer.cells[4] == 5 && layer.notes[4] == "Intro" && layer.labelFor(4, "Clip") == "Own name");
    CHECK(layer.cellColors[4] == 4 && layer.cellAudio[4] == 9 && layer.clipOpacity[4] == 0.5f);
    CHECK(layer.notes[0].empty() && layer.cellColors[0] == 0 && layer.cellAudio[0] == -1 && layer.labelFor(0, "Clip").empty());
    CHECK(layer.transport[1].follow.target == 4);
    CHECK(layer.activeColumn == 4);
}

void testSwapAndClear() {
    auto layers = makeLayers();
    fill((*layers)[0], 0, 5, 1.0, 2.0f);
    fill((*layers)[2], 3, 6, 2.0, 0.5f);
    (*layers)[0].notes[0] = "A";
    (*layers)[2].notes[3] = "B";
    CHECK((*layers)[2].clipFx[3].grow());
    (*layers)[2].clipFx[3][0].effect = 7;
    CHECK(swapCells(*layers, 0, 0, 2, 3));
    CHECK((*layers)[0].cells[0] == 6 && (*layers)[2].cells[3] == 5);
    CHECK((*layers)[0].notes[0] == "B" && (*layers)[2].notes[3] == "A");
    CHECK((*layers)[0].playback[0].speed == 0.5f && (*layers)[2].playback[3].speed == 2.0f);
    CHECK((*layers)[0].clipFx[0].size() == 1 && (*layers)[0].clipFx[0][0].effect == 7 && (*layers)[2].clipFx[3].empty());
    setCellLocked((*layers)[0], 0, true);
    CHECK(!swapCells(*layers, 0, 0, 2, 3) && !swapCells(*layers, 2, 3, 0, 0));
    CHECK((*layers)[0].cells[0] == 6);

    fill((*layers)[1], 1, 8, 0.0, 1.0f);
    (*layers)[2].activeColumn = 3;
    CellSelection cells;
    cells.set(0, 0);
    cells.extend(2, 3);
    CHECK(clearCells(*layers, cells) == 2);
    CHECK((*layers)[0].cells[0] == 6 && (*layers)[1].cells[1] < 0 && (*layers)[2].cells[3] < 0);
    CHECK((*layers)[2].notes[3].empty() && (*layers)[2].playback[3].isDefault());
    CHECK(clearCells(*layers, cells) == 0);
}

void testPushingCellsAside() {
    auto layers = makeLayers();
    fill((*layers)[0], 0, 5, 1.0, 2.0f);
    fill((*layers)[0], 1, 6, 2.0, 0.5f);
    fill((*layers)[0], 3, 7, 3.0, 1.0f);
    (*layers)[0].notes[1] = "B";
    (*layers)[0].activeColumn = 1;
    CHECK(pushCells(*layers, 0, 0));
    const Layer& layer = (*layers)[0];
    CHECK(layer.cells[0] < 0 && layer.cells[1] == 5 && layer.cells[2] == 6 && layer.cells[3] < 0 && layer.cells[4] == 7);
    CHECK(layer.notes[2] == "B" && layer.playback[2].speed == 0.5f && layer.activeColumn == 2);
    CHECK(pushCells(*layers, 0, 0) && layer.cells[1] == 5);
    CHECK(pushCells(*layers, 0, 2) && layer.cells[1] == 5 && layer.cells[2] < 0 && layer.cells[3] == 6 && layer.cells[5] == 7);
    setCellLocked((*layers)[0], 5, true);
    CHECK(!pushCells(*layers, 0, 1) && layer.cells[1] == 5 && layer.cells[3] == 6 && layer.cells[5] == 7);
    setCellLocked((*layers)[0], 5, false);
    fill((*layers)[0], kColumnCount - 1, 8, 0.0, 1.0f);
    CHECK(!pushCells(*layers, 0, 1) && layer.cells[1] == 5 && layer.cells.back() == 8);
    CHECK(!pushCells(*layers, 0, kColumnCount) && !pushCells(*layers, -1, 0));
}

void testLockedLayers() {
    auto layers = makeLayers();
    fill((*layers)[0], 0, 5, 1.0, 2.0f);
    fill((*layers)[0], 1, 6, 1.0, 2.0f);
    fill((*layers)[1], 0, 7, 1.0, 2.0f);
    (*layers)[0].locked = true;
    (*layers)[0].activeColumn = 0;
    CellSelection playing;
    playing.set(0, 0);
    CHECK(clearCells(*layers, playing) == 0 && (*layers)[0].cells[0] == 5);
    CHECK(!swapCells(*layers, 0, 0, 1, 0) && swapCells(*layers, 0, 1, 1, 0));
    CHECK(!planCellMove(*layers, playing, 2, 0, false).ok && planCellMove(*layers, playing, 2, 0, true).ok);
    CHECK(planCellMove(*layers, playing, 0, 5, false).ok);
    CellSelection other;
    other.set(1, 0);
    CHECK(!planCellMove(*layers, other, 0, 0, false).ok && planCellMove(*layers, other, 0, 3, false).ok);
    CHECK(swapCells(*layers, 0, 0, 0, 1) && (*layers)[0].activeColumn == 1);
}

void testSequences() {
    const fs::path root = scratch("nvj_mm_sequence");
    const fs::path media = root / "media";
    fs::create_directories(media);
    for (int i = 0; i < 4; ++i) {
        writeBytes(root / "Render" / "Flug" / ("bild_000" + std::to_string(i) + ".png"), picture(100, static_cast<unsigned>(i)));
    }
    const FolderScan scan = scanFolder(root / "Render", kScanDepth, kScanEntries, kScanFiles, nullptr);
    size_t sequences = 0;
    for (const FoundFile& file : scan.files) {
        sequences += file.sequence ? 1 : 0;
    }
    CHECK(sequences == 1);
    std::vector<MissingItem> missing(1);
    missing[0].clip = 3;
    missing[0].name = "Video: Flug";
    missing[0].kind = Kind::Video;
    const std::vector<Candidate> found = matchMissing(missing, scan);
    CHECK(found.size() == 1 && found[0].clip == 3);
    if (found.empty()) {
        return;
    }
    RelinkResult result = relinkClip("Video: Flug", found[0].path, media, nullptr, nullptr);
    CHECK(result.ok && !result.alreadyThere);
    CHECK(fs::exists(media / "Flug" / "bild_0003.png"));
    CHECK(fileCount(media) == 4 && !hasPartFiles(media));
    result = relinkClip("Video: Flug", nvj::media::textFromPath(root / "Render" / "Flug"), media, nullptr, nullptr);
    CHECK(result.ok && result.alreadyThere);

    const fs::path target = root / "projekt" / "media";
    ImageSequence sequence;
    CHECK(findImageSequence(root / "Render" / "Flug", sequence) && isSequencePattern(sequence.pattern));
    const std::vector<CollectInput> inputs{{0, "Video: Flug", sequence.pattern, 1}};
    const CollectPlan plan = planCollect(inputs, target, nullptr);
    CHECK(plan.items.size() == 1 && plan.items[0].sequence && plan.count(CollectState::Copy) == 1);
    CHECK(plan.copyBytes == 4 * picture(100, 0).size());
    CHECK(runCollect(plan, nullptr, nullptr).copied == 1);
    CHECK(fileCount(target) == 4);
    CHECK(planCollect(inputs, target, nullptr).count(CollectState::AlreadyThere) == 1);

    const MediaFileState state = readMediaFileState(sequence.pattern);
    CHECK(state.present && state.complete && state.bytes == plan.copyBytes);
}

void testFilesBeingWritten() {
    const fs::path root = scratch("nvj_mm_writing");
    const auto complete = [](const fs::path& file) {
        const std::string text = nvj::media::textFromPath(file);
        return mediaFileComplete(text, readMediaFileState(text));
    };
    const auto box = [](const char* name, const std::string& body) {
        const size_t size = body.size() + 8;
        std::string head;
        for (int shift = 24; shift >= 0; shift -= 8) {
            head += static_cast<char>((size >> shift) & 255u);
        }
        return head + name + body;
    };
    const std::string movie = box("ftyp", "isomiso2") + box("mdat", pattern(3000, 1)) + box("moov", pattern(200, 2));
    writeBytes(root / "clip.mp4", movie);
    CHECK(complete(root / "clip.mp4"));
    writeBytes(root / "clip.mp4", movie.substr(0, movie.size() - 50));
    CHECK(!complete(root / "clip.mp4"));
    writeBytes(root / "clip.mp4", box("ftyp", "isomiso2") + box("mdat", pattern(3000, 1)));
    CHECK(!complete(root / "clip.mp4"));
    writeBytes(root / "still.png", picture(500, 3));
    CHECK(complete(root / "still.png"));
    writeBytes(root / "still.png", pattern(500, 3));
    CHECK(!complete(root / "still.png"));
    writeBytes(root / "leer.wav", "");
    CHECK(!complete(root / "leer.wav"));
    CHECK(!readMediaFileState(nvj::media::textFromPath(root / "fehlt.mp4")).present);
}

void testShared() {
    auto layers = makeLayers();
    fill((*layers)[0], 0, 5, 0.0, 1.0f);
    fill((*layers)[0], 1, 6, 0.0, 1.0f);
    fill((*layers)[1], 2, 7, 0.0, 2.0f);
    (*layers)[1].playback[2].loop = LoopMode::PingPong;
    CellSelection selection;
    selection.set(0, 0);
    selection.extend(1, 2);
    SharedSettings shared = sharedSettings(*layers, selection);
    CHECK(shared.cells == 3);
    CHECK(shared.speedMixed);
    CHECK(shared.loopMixed);
    CHECK(!shared.triggerMixed);
    CHECK(!shared.startMixed);
    CHECK(shared.trigger == TriggerMode::Toggle);

    CellPatch patch;
    CHECK(patch.empty());
    CHECK(applyPatch(*layers, selection, patch) == 0);
    patch.setSpeed = true;
    patch.speed = 100.0f;
    patch.setLoop = true;
    patch.loop = LoopMode::OnceHold;
    patch.setQuantize = true;
    patch.quantize = 2;
    patch.setIgnoreColumn = true;
    patch.ignoreColumn = true;
    CHECK(applyPatch(*layers, selection, patch) == 3);
    CHECK((*layers)[0].playback[0].speed == kMaxPlaySpeed);
    CHECK((*layers)[1].playback[2].speed == kMaxPlaySpeed);
    CHECK((*layers)[1].playback[2].loop == LoopMode::OnceHold);
    CHECK((*layers)[0].transport[1].quantize == 2);
    CHECK((*layers)[0].transport[1].ignoreColumn);
    CHECK((*layers)[3].transport[0].isDefault());
    CHECK((*layers)[0].cells[2] == -1);
    CHECK((*layers)[0].playback[2].isDefault());
    CHECK(applyPatch(*layers, selection, patch) == 0);

    shared = sharedSettings(*layers, selection);
    CHECK(!shared.speedMixed);
    CHECK(!shared.loopMixed);
    CHECK(shared.speed == kMaxPlaySpeed);
    CHECK(shared.loop == LoopMode::OnceHold);
    CHECK(shared.quantize == 2);
    CHECK(shared.ignoreColumn);

    CellPatch invalid;
    invalid.setTrigger = true;
    invalid.trigger = static_cast<TriggerMode>(99);
    invalid.setSync = true;
    invalid.syncBeats = -5.0f;
    CHECK(applyPatch(*layers, selection, invalid) == 3);
    CHECK((*layers)[0].transport[0].mode == static_cast<TriggerMode>(kTriggerModeCount - 1));
    CHECK((*layers)[0].playback[0].syncBeats == 0.0f);

    CellSelection onlyEmpty;
    onlyEmpty.set(3, 3);
    CHECK(sharedSettings(*layers, onlyEmpty).cells == 0);
    CHECK(applyPatch(*layers, onlyEmpty, patch) == 0);
}

void testUsage() {
    auto comp = std::make_unique<Composition>();
    comp->activeDeck = 1;
    comp->layers[0].cells[0] = 2;
    comp->layers[1].cells[3] = 2;
    comp->layers[1].cells[4] = 999;
    comp->decks[0].layers[2].cells[1] = 2;
    comp->decks[0].layers[2].cells[2] = 1;
    comp->decks[3].layers[0].cells[7] = 2;
    comp->decks[1].layers[0].cells[0] = 1;
    const std::vector<Usage> usage = usageByClip(*comp, 4);
    CHECK(usage.size() == 4);
    CHECK(usage[2].count == 4);
    CHECK(usage[2].places.size() == 4);
    CHECK(usage[1].count == 1);
    CHECK(usage[0].count == 0);
    CHECK(usage[3].count == 0);
    bool sawDeck3 = false;
    bool sawActive = false;
    for (const Place& place : usage[2].places) {
        sawDeck3 = sawDeck3 || (place.deck == 3 && place.layer == 0 && place.column == 7);
        sawActive = sawActive || (place.deck == 1 && place.layer == 0 && place.column == 0);
    }
    CHECK(sawDeck3);
    CHECK(sawActive);

    auto many = std::make_unique<Composition>();
    for (int d = 0; d < kDeckCount; ++d) {
        for (int c = 0; c < kColumnCount; ++c) {
            many->decks[static_cast<size_t>(d)].layers[0].cells[static_cast<size_t>(c)] = 0;
        }
    }
    many->activeDeck = 0;
    for (int c = 0; c < kColumnCount; ++c) {
        many->layers[0].cells[static_cast<size_t>(c)] = 0;
    }
    const std::vector<Usage> crowded = usageByClip(*many, 1);
    CHECK(crowded[0].count == static_cast<size_t>(kDeckCount * kColumnCount));
    CHECK(crowded[0].places.size() == kMaxPlaces);

    std::vector<ClipDef> library(3);
    library[0].name = "Image: here";
    library[1].name = "Video: gone";
    library[1].missing = true;
    library[1].kind = ClipKind::VideoFile;
    library[2].name = "Audio: far";
    library[2].missing = true;
    library[2].kind = ClipKind::AudioFile;
    library[2].path = "/nowhere/far.wav";
    auto used = std::make_unique<Composition>();
    used->layers[2].cells[5] = 1;
    used->decks[4].layers[1].cells[0] = 1;
    const std::vector<MissingItem> missing = missingItems(*used, library);
    CHECK(missing.size() == 2);
    CHECK(missing[0].clip == 1);
    CHECK(missing[0].placeholder);
    CHECK(missing[0].kind == Kind::Video);
    CHECK(missing[0].references == 2);
    CHECK(missing[1].kind == Kind::Audio);
    CHECK(!missing[1].placeholder);
    CHECK(missing[1].references == 0);
}

void testScanAndMatch() {
    const fs::path root = scratch("nvj_mm_scan");
    writeBytes(root / "top" / "Sonnenuntergang.PNG", pattern(100, 1));
    writeBytes(root / "top" / "deep" / "sonnenuntergang.png", pattern(101, 2));
    writeBytes(root / "top" / "deep" / asPath("Café Ünïcode.mp4"), pattern(2000, 3));
    writeBytes(root / "top" / asPath("日本語のファイル.wav"), pattern(300, 4));
    writeBytes(root / "top" / "notes.txt", "x");
    writeBytes(root / "top" / "a" / "b" / "c" / "d" / "e" / "f" / "g" / "toodeep.png", pattern(10, 5));

    FolderScan scan = scanFolder(root, kScanDepth, kScanEntries, kScanFiles, nullptr);
    CHECK(scan.error.empty());
    CHECK(!scan.truncated);
    CHECK(scan.files.size() == 4);

    FolderScan shallow = scanFolder(root, 1, kScanEntries, kScanFiles, nullptr);
    CHECK(shallow.files.size() == 2);

    FolderScan limited = scanFolder(root, kScanDepth, kScanEntries, 2, nullptr);
    CHECK(limited.truncated);
    CHECK(limited.files.size() == 2);

    FolderScan entryLimit = scanFolder(root, kScanDepth, 3, kScanFiles, nullptr);
    CHECK(entryLimit.truncated);

    std::atomic<bool> stop{true};
    FolderScan stopped = scanFolder(root, kScanDepth, kScanEntries, kScanFiles, &stop);
    CHECK(stopped.cancelled);
    CHECK(stopped.files.empty());

    FolderScan missingFolder = scanFolder(root / "nope", kScanDepth, kScanEntries, kScanFiles, nullptr);
    CHECK(!missingFolder.error.empty());
    CHECK(missingFolder.files.empty());

    std::vector<MissingItem> missing(5);
    missing[0].clip = 10;
    missing[0].name = "Image: SONNENUNTERGANG";
    missing[0].kind = Kind::Image;
    missing[1].clip = 11;
    missing[1].name = "Video: café ünïcode";
    missing[1].kind = Kind::Video;
    missing[2].clip = 12;
    missing[2].name = "Audio: 日本語のファイル";
    missing[2].kind = Kind::Audio;
    missing[3].clip = 13;
    missing[3].name = "Video: Sonnenuntergang";
    missing[3].kind = Kind::Video;
    missing[4].clip = 14;
    missing[4].name = "Image: nichts";
    missing[4].kind = Kind::Image;
    const std::vector<Candidate> found = matchMissing(missing, scan);
    CHECK(found.size() == 3);
    bool image = false;
    bool video = false;
    bool audio = false;
    for (const Candidate& candidate : found) {
        if (candidate.clip == 10) {
            image = true;
            CHECK(candidate.alternatives == 1);
            CHECK(candidate.bytes == 100);
        }
        if (candidate.clip == 11) {
            video = true;
            CHECK(candidate.path.find("Ünïcode") != std::string::npos);
        }
        if (candidate.clip == 12) {
            audio = true;
            CHECK(candidate.bytes == 300);
        }
        CHECK(candidate.clip != 13);
        CHECK(candidate.clip != 14);
    }
    CHECK(image);
    CHECK(video);
    CHECK(audio);
}

void testDuplicates() {
    const fs::path root = scratch("nvj_mm_dup");
    const std::string same = pattern(300000, 11);
    std::string almost = same;
    almost[150000] = static_cast<char>(almost[150000] ^ 0x55);
    std::string tail = same;
    tail[tail.size() - 1] = static_cast<char>(tail[tail.size() - 1] ^ 0x01);
    std::string middle = same;
    middle[100000] = static_cast<char>(middle[100000] ^ 0x01);
    writeBytes(root / "a.png", same);
    writeBytes(root / "b.png", same);
    writeBytes(root / "c.png", almost);
    writeBytes(root / "d.png", tail);
    writeBytes(root / "e.png", middle);
    writeBytes(root / asPath("f Ünï.mp4"), same);
    writeBytes(root / "g.png", pattern(10, 12));
    writeBytes(root / "h.png", pattern(10, 13));
    writeBytes(root / "i.png", pattern(10, 12));
    writeBytes(root / "empty1.png", "");
    writeBytes(root / "empty2.png", "");

    std::vector<HashInput> inputs;
    size_t index = 0;
    for (const char* name : {"a.png", "b.png", "c.png", "d.png", "e.png", "f Ünï.mp4", "g.png", "h.png", "i.png", "empty1.png", "empty2.png", "gone.png"}) {
        inputs.push_back({index++, std::string("Image: ") + name, nvj::media::textFromPath(root / asPath(name))});
    }
    unsigned long long lastDone = 0;
    const DuplicateScan scan = findDuplicates(inputs, kMaxHashFiles, nullptr, [&](unsigned long long done, unsigned long long total) {
        CHECK(done <= total);
        lastDone = done;
    });
    CHECK(!scan.cancelled);
    CHECK(scan.unreadable == 1);
    CHECK(scan.groups.size() == 2);
    CHECK(scan.groups[0].bytes == 300000);
    CHECK(scan.groups[0].members.size() == 3);
    CHECK(scan.groups[1].bytes == 10);
    CHECK(scan.groups[1].members.size() == 2);
    CHECK(lastDone > 0);
    bool hasThree = false;
    for (const DuplicateMember& member : scan.groups[0].members) {
        hasThree = hasThree || member.name.find("f Ünï") != std::string::npos;
        CHECK(member.name.find("c.png") == std::string::npos);
        CHECK(member.name.find("d.png") == std::string::npos);
        CHECK(member.name.find("e.png") == std::string::npos);
    }
    CHECK(hasThree);
    CHECK(scan.hashed == 7);

    const DuplicateScan capped = findDuplicates(inputs, 4, nullptr, nullptr);
    CHECK(capped.truncated);
    CHECK(capped.files == 4);

    std::atomic<bool> stop{true};
    const DuplicateScan stopped = findDuplicates(inputs, kMaxHashFiles, &stop, nullptr);
    CHECK(stopped.cancelled);
    CHECK(stopped.groups.empty());

    CHECK(findDuplicates({}, kMaxHashFiles, nullptr, nullptr).groups.empty());
    CHECK(fileCount(root) == 11);
}

void testCopy() {
    const fs::path root = scratch("nvj_mm_copy");
    const std::string data = pattern(3 * 1024 * 1024 + 17, 21);
    writeBytes(root / "source.bin", data);
    std::string error;
    unsigned long long lastDone = 0;
    CHECK(copyFileSafely(root / "source.bin", root / "out" / "copy.bin", nullptr, [&](unsigned long long done, unsigned long long total) {
        lastDone = done;
        CHECK(total == data.size());
    }, error) == CopyOutcome::Failed);
    fs::create_directories(root / "out");
    CHECK(copyFileSafely(root / "source.bin", root / "out" / "copy.bin", nullptr, [&](unsigned long long done, unsigned long long) { lastDone = done; }, error) == CopyOutcome::Done);
    CHECK(readBytes(root / "out" / "copy.bin") == data);
    CHECK(lastDone == data.size());
    CHECK(!hasPartFiles(root));

    CHECK(copyFileSafely(root / "source.bin", root / "out" / "copy.bin", nullptr, nullptr, error) == CopyOutcome::Failed);
    CHECK(!error.empty());
    CHECK(readBytes(root / "out" / "copy.bin") == data);

    std::atomic<bool> stop{true};
    CHECK(copyFileSafely(root / "source.bin", root / "out" / "stopped.bin", &stop, nullptr, error) == CopyOutcome::Cancelled);
    CHECK(!fs::exists(root / "out" / "stopped.bin"));
    CHECK(!hasPartFiles(root));

    std::atomic<bool> later{false};
    CHECK(copyFileSafely(root / "source.bin", root / "out" / "midway.bin", &later, [&](unsigned long long done, unsigned long long) {
        if (done > 0) {
            later = true;
        }
    }, error) == CopyOutcome::Cancelled);
    CHECK(!fs::exists(root / "out" / "midway.bin"));
    CHECK(!hasPartFiles(root));

    CHECK(copyFileSafely(root / "nothing.bin", root / "out" / "x.bin", nullptr, nullptr, error) == CopyOutcome::Failed);
    CHECK(!fs::exists(root / "out" / "x.bin"));
    CHECK(!hasPartFiles(root));
}

void testRelink() {
    const fs::path root = scratch("nvj_mm_relink");
    const fs::path media = root / "media";
    fs::create_directories(media);
    const std::string data = pattern(5000, 31);
    const fs::path elsewhere = root / "Neuer Ordner" / asPath("Café.PNG");
    writeBytes(elsewhere, data);

    RelinkResult result = relinkClip("Image: Strand", nvj::media::textFromPath(elsewhere), media, nullptr, nullptr);
    CHECK(result.ok);
    CHECK(!result.alreadyThere);
    CHECK(result.target == nvj::media::textFromPath(media / "Strand.PNG"));
    CHECK(fs::exists(media / "Strand.PNG"));
    CHECK(readBytes(media / "Strand.PNG") == data);
    CHECK(fs::exists(elsewhere));

    result = relinkClip("Image: Strand", nvj::media::textFromPath(elsewhere), media, nullptr, nullptr);
    CHECK(result.ok);
    CHECK(result.alreadyThere);

    writeBytes(media / "Anders.png", pattern(5000, 32));
    result = relinkClip("Image: Anders", nvj::media::textFromPath(elsewhere), media, nullptr, nullptr);
    CHECK(!result.ok);
    CHECK(!result.error.empty());
    CHECK(readBytes(media / "Anders.png") == pattern(5000, 32));

    result = relinkClip("Video: Strand", nvj::media::textFromPath(elsewhere), media, nullptr, nullptr);
    CHECK(!result.ok);
    CHECK(!fs::exists(media / "Strand.mp4"));
    CHECK(!fs::exists(media / "Strand.MP4"));

    result = relinkClip("Image: a/b", nvj::media::textFromPath(elsewhere), media, nullptr, nullptr);
    CHECK(!result.ok);
    result = relinkClip("Image: con", nvj::media::textFromPath(elsewhere), media, nullptr, nullptr);
    CHECK(!result.ok);
    result = relinkClip("Image: Neu", nvj::media::textFromPath(root / "gibt es nicht.png"), media, nullptr, nullptr);
    CHECK(!result.ok);
    result = relinkClip("Shader: Neu", nvj::media::textFromPath(elsewhere), media, nullptr, nullptr);
    CHECK(!result.ok);
    result = relinkClip("Image: Neu", "relativ.png", media, nullptr, nullptr);
    CHECK(!result.ok);
    writeBytes(root / "leer.png", "");
    result = relinkClip("Image: Leer", nvj::media::textFromPath(root / "leer.png"), media, nullptr, nullptr);
    CHECK(!result.ok);

    std::atomic<bool> stop{true};
    result = relinkClip("Image: Abbruch", nvj::media::textFromPath(elsewhere), media, &stop, nullptr);
    CHECK(!result.ok);
    CHECK(result.cancelled);
    CHECK(!fs::exists(media / "Abbruch.png"));
    CHECK(!hasPartFiles(root));
}

void testCollect() {
    const fs::path root = scratch("nvj_mm_collect");
    const fs::path target = root / "projekt" / "media";
    writeBytes(root / "a" / "eins.png", pattern(1000, 41));
    writeBytes(root / "b" / "zwei.mp4", pattern(2000, 42));
    writeBytes(root / "c" / asPath("Café.wav"), pattern(3000, 43));
    writeBytes(root / "d" / "drei.png", pattern(4000, 44));
    writeBytes(target / "drei.png", pattern(4000, 44));
    writeBytes(root / "e" / "vier.png", pattern(4000, 45));
    writeBytes(target / "vier.png", pattern(4000, 46));
    writeBytes(root / "f" / "sechs.png", pattern(10, 47));

    std::vector<CollectInput> inputs;
    inputs.push_back({0, "Image: eins", nvj::media::textFromPath(root / "a" / "eins.png"), 2});
    inputs.push_back({1, "Video: zwei", nvj::media::textFromPath(root / "b" / "zwei.mp4"), 1});
    inputs.push_back({2, "Audio: Café", nvj::media::textFromPath(root / "c" / asPath("Café.wav")), 0});
    inputs.push_back({3, "Image: drei", nvj::media::textFromPath(root / "d" / "drei.png"), 1});
    inputs.push_back({4, "Image: vier", nvj::media::textFromPath(root / "e" / "vier.png"), 1});
    inputs.push_back({5, "Image: fünf", nvj::media::textFromPath(root / "x" / "fehlt.png"), 3});
    inputs.push_back({6, "Image: ", nvj::media::textFromPath(root / "f" / "sechs.png"), 1});
    inputs.push_back({7, "Image: a/b", nvj::media::textFromPath(root / "f" / "sechs.png"), 1});

    const CollectPlan plan = planCollect(inputs, target, nullptr);
    CHECK(plan.items.size() == 8);
    CHECK(plan.count(CollectState::Copy) == 3);
    CHECK(plan.count(CollectState::AlreadyThere) == 1);
    CHECK(plan.count(CollectState::Missing) == 1);
    CHECK(plan.count(CollectState::Blocked) == 3);
    CHECK(plan.copyBytes == 6000);
    CHECK(plan.enoughSpace);
    CHECK(plan.freeBytes > 0);
    CHECK(!fs::exists(target / "eins.png"));

    CollectResult result = runCollect(plan, nullptr, nullptr);
    CHECK(result.copied == 3);
    CHECK(result.failed == 0);
    CHECK(!result.cancelled);
    CHECK(result.bytes == 6000);
    CHECK(result.placed.size() == 4);
    CHECK(readBytes(target / "eins.png") == pattern(1000, 41));
    CHECK(readBytes(target / "zwei.mp4") == pattern(2000, 42));
    CHECK(readBytes(target / asPath("Café.wav")) == pattern(3000, 43));
    CHECK(readBytes(target / "vier.png") == pattern(4000, 46));
    CHECK(fs::exists(root / "a" / "eins.png"));
    CHECK(fs::exists(root / "b" / "zwei.mp4"));
    CHECK(!hasPartFiles(root));

    const CollectPlan again = planCollect(inputs, target, nullptr);
    CHECK(again.count(CollectState::Copy) == 0);
    CHECK(again.count(CollectState::AlreadyThere) == 4);

    const fs::path other = root / "zweites ziel";
    std::atomic<bool> stop{true};
    const CollectPlan second = planCollect(inputs, other, nullptr);
    const CollectResult stopped = runCollect(second, &stop, nullptr);
    CHECK(stopped.cancelled);
    CHECK(stopped.copied == 0);
    CHECK(!fs::exists(other / "eins.png"));
    CHECK(!hasPartFiles(root));

    const CollectPlan cancelledPlan = planCollect(inputs, other, &stop);
    CHECK(cancelledPlan.cancelled);
    CHECK(cancelledPlan.items.empty());

    CollectPlan tight = second;
    tight.copyBytes = tight.freeBytes;
    tight.enoughSpace = tight.copyBytes + kReserveBytes <= tight.freeBytes;
    CHECK(!tight.enoughSpace);
}

void testLibrary() {
    const fs::path data = scratch("nvj_mm_data");
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", data.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", data.string().c_str(), 1);
#endif
    const fs::path media = asPath(mediaDirectory());
    fs::create_directories(media);
    CHECK(!clipLibrary().empty());
    const size_t baseline = clipLibrary().size();
    const size_t baselineMissing = missingClipCount();

    const int ghost = clipIndexOrMissing("Image: Geist");
    CHECK(ghost >= 0);
    CHECK(clipLibrary()[static_cast<size_t>(ghost)].missing);
    CHECK(clipLibrary()[static_cast<size_t>(ghost)].isFilePlaceholder());
    CHECK(clipLibrary()[static_cast<size_t>(ghost)].kind == ClipKind::ImageFile);
    CHECK(clipLibrary().size() == baseline + 1);
    CHECK(clipIndexOrMissing("Image: Geist") == ghost);
    CHECK(clipIndexByName("Image: Geist") == ghost);
    const int video = clipIndexOrMissing("Video: Phantom");
    const int audio = clipIndexOrMissing("Audio: Echo");
    CHECK(video >= 0);
    CHECK(audio >= 0);
    CHECK(clipLibrary()[static_cast<size_t>(video)].kind == ClipKind::VideoFile);
    CHECK(clipLibrary()[static_cast<size_t>(audio)].kind == ClipKind::AudioFile);
    CHECK(clipIndexByName("IMAGE: geist") == ghost && clipIndexByName("video: PHANTOM") == video);
    CHECK(clipIndexByName("Image: Gei") == -1 && clipIndexByName("") == -1);
    for (size_t i = 0; i < clipLibrary().size(); ++i) {
        const int found = clipIndexByName(clipLibrary()[i].name);
        CHECK(found == static_cast<int>(i) || (found >= 0 && found < static_cast<int>(i)));
    }
    for (size_t i = 0; i < effectLibrary().size(); ++i) {
        const int found = effectIndexByName(effectLibrary()[i].name);
        CHECK(found == static_cast<int>(i) || (found >= 0 && found < static_cast<int>(i)));
    }
    const int added = registerEffect("Own effect of this test", std::string(), false, {});
    CHECK(added >= 0 && effectIndexByName("own EFFECT of this test") == added && effectIndexByName("no such effect") == -1);
    CHECK(clipIndexOrMissing("Shader: gibt es nicht") == -1);
    CHECK(clipIndexOrMissing("Image: kaputt\x01") == -1);
    CHECK(clipIndexOrMissing("Image: " + std::string(300, 'x')) == -1);
    CHECK(clipIndexOrMissing("") == -1);
    CHECK(missingClipCount() == baselineMissing + 3);

    auto comp = std::make_unique<Composition>();
    comp->layers[0].cells[0] = ghost;
    comp->layers[1].cells[2] = video;
    comp->layers[1].playback[2].speed = 0.5f;
    const std::string json = compositionToJson(*comp);
    CHECK(json.find("Image: Geist") != std::string::npos);
    CHECK(json.find("Video: Phantom") != std::string::npos);

    auto loaded = std::make_unique<Composition>();
    std::string error;
    std::vector<std::string> warnings;
    CHECK(compositionFromJson(json, *loaded, error, &warnings));
    CHECK(loaded->layers[0].cells[0] == ghost);
    CHECK(loaded->layers[1].cells[2] == video);
    CHECK(loaded->layers[1].playback[2].speed == 0.5f);
    CHECK(!warnings.empty());
    const std::string again = compositionToJson(*loaded);
    CHECK(again == json);

    std::string unknown = json;
    const size_t at = unknown.find("Video: Phantom");
    CHECK(at != std::string::npos);
    unknown.replace(at, std::string("Video: Phantom").size(), "Video: Neu aus alter Sitzung");
    auto fresh = std::make_unique<Composition>();
    CHECK(compositionFromJson(unknown, *fresh, error, nullptr));
    const int fromOld = fresh->layers[1].cells[2];
    CHECK(fromOld >= 0);
    CHECK(clipLibrary()[static_cast<size_t>(fromOld)].name == "Video: Neu aus alter Sitzung");
    CHECK(compositionToJson(*fresh).find("Video: Neu aus alter Sitzung") != std::string::npos);

    std::string shaderJson = json;
    const size_t shaderAt = shaderJson.find("Image: Geist");
    shaderJson.replace(shaderAt, std::string("Image: Geist").size(), "Shader: Unbekannt");
    auto lost = std::make_unique<Composition>();
    warnings.clear();
    CHECK(compositionFromJson(shaderJson, *lost, error, &warnings));
    CHECK(lost->layers[0].cells[0] == -1);
    CHECK(!warnings.empty());

    const std::vector<MissingItem> missing = missingItems(*comp, clipLibrary());
    bool listedGhost = false;
    for (const MissingItem& item : missing) {
        if (item.clip == ghost) {
            listedGhost = true;
            CHECK(item.references == 1);
            CHECK(item.placeholder);
        }
    }
    CHECK(listedGhost);

    writeBytes(media / "Geist.png", pattern(64, 51));
    rescanLibrary();
    const std::vector<size_t> resolved = takeResolvedClips();
    CHECK(std::find(resolved.begin(), resolved.end(), static_cast<size_t>(ghost)) != resolved.end());
    CHECK(!clipLibrary()[static_cast<size_t>(ghost)].missing);
    CHECK(!clipLibrary()[static_cast<size_t>(ghost)].path.empty());
    CHECK(clipLibrary()[static_cast<size_t>(ghost)].bytes == 64);
    CHECK(clipIndexByName("Image: Geist") == ghost);
    CHECK(takeResolvedClips().empty());
    CHECK(missingClipCount() == baselineMissing + 3);
    size_t named = 0;
    for (const ClipDef& clip : clipLibrary()) {
        named += clip.name == "Image: Geist" ? 1 : 0;
    }
    CHECK(named == 1);

    std::error_code ec;
    fs::remove(media / "Geist.png", ec);
    std::vector<MediaFileRef> refs = mediaFileRefs();
    bool listed = false;
    for (const MediaFileRef& ref : refs) {
        listed = listed || ref.index == static_cast<size_t>(ghost);
    }
    CHECK(listed);
    const auto look = [] {
        std::vector<MediaPresence> found;
        for (const MediaFileRef& ref : mediaFileRefs()) {
            found.push_back(readMediaPresence(ref));
        }
        return applyMediaPresence(found);
    };
    CHECK(look().changed >= 1);
    CHECK(clipLibrary()[static_cast<size_t>(ghost)].missing);
    CHECK(!clipLibrary()[static_cast<size_t>(ghost)].isFilePlaceholder());
    CHECK(look().changed == 0);
    CHECK(takeResolvedClips().empty());

    writeBytes(media / "Geist.png", picture(64, 51));
    MediaPresenceResult result = look();
    CHECK(result.changed == 0 && result.waiting);
    CHECK(clipLibrary()[static_cast<size_t>(ghost)].missing);
    writeBytes(media / "Geist.png", picture(90, 51));
    result = look();
    CHECK(result.changed == 0 && result.waiting);
    result = look();
    CHECK(result.changed == 1 && !result.waiting);
    CHECK(!clipLibrary()[static_cast<size_t>(ghost)].missing);
    CHECK(look().changed == 0);
    CHECK(takeResolvedClips() == std::vector<size_t>{static_cast<size_t>(ghost)});

    writeBytes(media / "Geist.png", picture(4000, 77));
    CHECK(look().waiting);
    CHECK(!clipLibrary()[static_cast<size_t>(ghost)].missing);
    CHECK(look().changed == 1);
    CHECK(clipLibrary()[static_cast<size_t>(ghost)].bytes == picture(4000, 77).size());
    CHECK(takeResolvedClips().size() == 1);

    writeBytes(media / "Geist.png", pattern(5000, 78));
    for (int i = 0; i < kUnfinishedFileChecks; ++i) {
        CHECK(look().waiting);
    }
    CHECK(takeResolvedClips().empty());
    CHECK(look().changed == 1);
    const std::vector<size_t> back = takeResolvedClips();
    CHECK(std::find(back.begin(), back.end(), static_cast<size_t>(ghost)) != back.end());

    for (int i = 0; i < 3; ++i) {
        writeBytes(media / "Folge" / ("f_000" + std::to_string(i) + ".png"), picture(50, static_cast<unsigned>(i)));
    }
    rescanLibrary();
    const int flight = clipIndexByName("Video: Folge");
    CHECK(flight >= 0);
    if (flight >= 0) {
        const auto lost = [flight] { return clipLibrary()[static_cast<size_t>(flight)].missing; };
        look();
        takeResolvedClips();
        for (int i = 0; i < 4; ++i) {
            CHECK(look().changed == 0 && !lost());
        }
        CHECK(takeResolvedClips().empty());
        writeBytes(media / "Folge" / "f_0003.png", picture(50, 9));
        CHECK(look().waiting && look().changed == 1 && !lost());
        fs::remove_all(media / "Folge", ec);
        CHECK(look().changed == 1 && lost());
        takeResolvedClips();
    }

    {
        std::promise<void> release;
        std::promise<void> held;
        std::thread autosave([&]() {
            const LibraryHold hold(libraryGate());
            held.set_value();
            release.get_future().wait();
        });
        held.get_future().wait();
        std::future<MediaPresenceResult> picture = std::async(std::launch::async, look);
        CHECK(picture.wait_for(std::chrono::seconds(20)) == std::future_status::ready);
        release.set_value();
        autosave.join();
    }

    const fs::path outside = scratch("nvj_mm_outside");
    writeBytes(outside / "Echo.wav", pattern(128, 52));
    setExternalMediaFiles({nvj::media::textFromPath(outside / "Echo.wav")});
    CHECK(externalMediaFiles().size() == 1);
    rescanLibrary();
    CHECK(!clipLibrary()[static_cast<size_t>(audio)].missing);
    CHECK(clipLibrary()[static_cast<size_t>(audio)].external);
    CHECK(clipLibrary()[static_cast<size_t>(audio)].path.find("Echo.wav") != std::string::npos);
    setExternalMediaFiles({});
    CHECK(externalMediaFiles().empty());
    CHECK(fs::exists(media / "Geist.png"));
    CHECK(fs::exists(outside / "Echo.wav"));
}

}

int main() {
    testNames();
    testSelection();
    testMove();
    testMoveOverlap();
    testMoveTakesEverythingAlong();
    testSwapAndClear();
    testPushingCellsAside();
    testLockedLayers();
    testSequences();
    testFilesBeingWritten();
    testShared();
    testUsage();
    testScanAndMatch();
    testDuplicates();
    testCopy();
    testRelink();
    testCollect();
    testLibrary();
    return testing::finish();
}
