#include "check.hpp"

#include "core/composition.hpp"
#include "core/edit_history.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/preset_json.hpp"
#include "core/resoport.hpp"
#include "core/resoport_apply.hpp"
#include "core/sha256.hpp"
#include "render/asset_import.hpp"
#include "render/clip_library.hpp"
#include "render/resoport_import.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace rp = nvj::resoport;

void setDataDir(const fs::path& path) {
    const std::string text = path.string();
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", text.c_str());
#else
    setenv("NYREXVJ_DATA_DIR", text.c_str(), 1);
#endif
}

fs::path scratch(const std::string& name) {
    const fs::path path = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
    return path;
}

void writeBytes(const fs::path& file, const std::string& bytes) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary);
    out << bytes;
}

std::string utf8(const fs::path& path) {
    return nvj::pathToUtf8(path);
}

std::string listing(const fs::path& folder) {
    std::error_code ec;
    std::vector<std::string> names;
    for (const auto& entry : fs::directory_iterator(folder, ec)) {
        names.push_back(entry.path().filename().string());
    }
    std::sort(names.begin(), names.end());
    std::string out;
    for (const std::string& name : names) {
        out += name + ";";
    }
    return out;
}

void settleHistory(nvj::EditHistory& history, const nvj::Composition& comp) {
    history.observe(comp, 0.5, false);
    history.observe(comp, 0.5, false);
}

std::vector<std::string> backupsNow() {
    std::vector<std::string> out;
    for (const std::string& name : nvj::listUserPresets()) {
        if (rp::isBackupPresetName(name)) {
            out.push_back(name);
        }
    }
    return out;
}

std::unique_ptr<nvj::Composition> openShow() {
    auto comp = std::make_unique<nvj::Composition>();
    comp->name = "Open show";
    comp->bpm = 99.0f;
    comp->resolution = 1;
    comp->layers[0].opacity = 0.6f;
    comp->layers[2].setCell(1, 4);
    return comp;
}

std::unique_ptr<nvj::Composition> importedShow() {
    auto comp = std::make_unique<nvj::Composition>();
    comp->name = "Club";
    comp->bpm = 132.5f;
    comp->resolution = 4;
    comp->deckNames[0] = "Opener";
    comp->layers[0].setCell(0, 5);
    comp->layers[0].blend = nvj::BlendAdd;
    comp->layers[0].opacity = 0.5f;
    return comp;
}

void applyLikeTheApp(nvj::EditHistory& history, nvj::Composition& open, const nvj::Composition& imported) {
    history.checkpoint(open);
    const nvj::EditHistory::Project before = nvj::EditHistory::projectOf(open);
    open = imported;
    history.checkpointProject(open, before);
}

void undoLikeTheApp(nvj::EditHistory& history, nvj::Composition& open, bool undo) {
    const bool done = undo ? history.undo(open, 100000) : history.redo(open, 100000);
    CHECK(done);
    if (history.lastResult().size >= 0) {
        open.resolution = history.lastResult().size;
    }
}

void testProjectIsNotWatched() {
    const auto open = openShow();
    nvj::EditHistory history;
    history.reset(*open);
    for (int i = 0; i < 40; ++i) {
        open->bpm = 99.0f + static_cast<float>(i) * 0.25f;
        history.observe(*open, 0.5, false);
    }
    open->name = "Renamed";
    open->resolution = 3;
    history.observe(*open, 0.5, false);
    history.observe(*open, 0.5, false);
    history.observe(*open, 0.5, false);
    CHECK(history.undoCount() == 0 && !history.canUndo());

    open->layers[0].opacity = 0.2f;
    history.observe(*open, 0.5, false);
    history.observe(*open, 0.5, false);
    CHECK(history.undoCount() == 1);
    open->bpm = 150.0f;
    CHECK(history.undo(*open, 100000));
    CHECK(open->layers[0].opacity == 0.6f);
    CHECK(open->bpm == 150.0f && open->name == "Renamed" && open->resolution == 3);
    CHECK(history.lastResult().size == -1);
}

void testImportStepBringsBackNameTempoAndSize() {
    const auto open = openShow();
    const auto imported = importedShow();
    const auto before = std::make_unique<nvj::Composition>(*open);

    nvj::EditHistory history;
    history.reset(*open);
    applyLikeTheApp(history, *open, *imported);
    CHECK(history.undoCount() == 1);
    CHECK(open->name == "Club" && open->bpm == 132.5f && open->resolution == 4);

    undoLikeTheApp(history, *open, true);
    CHECK(history.lastResult().size == 1 && history.lastResult().skipped == 0);
    CHECK(open->name == "Open show" && open->bpm == 99.0f && open->resolution == 1);
    CHECK(open->layers[0].opacity == 0.6f && open->layers[2].cells[1] == 4 && open->layers[0].cells[0] == -1);
    CHECK(open->layers[0].blend == before->layers[0].blend && open->deckNames[0] == before->deckNames[0]);

    undoLikeTheApp(history, *open, false);
    CHECK(history.lastResult().size == 4 && history.lastResult().skipped == 0);
    CHECK(open->name == "Club" && open->bpm == 132.5f && open->resolution == 4);
    CHECK(open->layers[0].cells[0] == 5 && open->deckNames[0] == "Opener" && open->layers[0].blend == nvj::BlendAdd);

    undoLikeTheApp(history, *open, true);
    undoLikeTheApp(history, *open, false);
    CHECK(open->name == "Club" && open->bpm == 132.5f && open->resolution == 4);
}

void testLaterEditsOfTheProjectAreKept() {
    const auto open = openShow();
    const auto imported = importedShow();
    nvj::EditHistory history;
    history.reset(*open);
    applyLikeTheApp(history, *open, *imported);

    open->bpm = 140.0f;
    CHECK(history.undo(*open, 100000));
    CHECK(history.lastResult().skipped == 1 && history.lastResult().changed >= 1);
    CHECK(open->bpm == 140.0f && open->name == "Open show");
    CHECK(history.lastResult().size == 1);

    open->resolution = 1;
    CHECK(history.redo(*open, 100000));
    CHECK(history.lastResult().skipped == 0 && history.lastResult().size == 4);
    CHECK(open->name == "Club" && open->bpm == 140.0f);
}

void testImportThatChangesNothingOfTheProjectAddsNoPart() {
    const auto open = openShow();
    auto imported = importedShow();
    imported->name = open->name;
    imported->bpm = open->bpm;
    imported->resolution = open->resolution;
    nvj::EditHistory history;
    history.reset(*open);
    applyLikeTheApp(history, *open, *imported);
    CHECK(history.undoCount() == 1);
    undoLikeTheApp(history, *open, true);
    CHECK(history.lastResult().size == -1 && history.lastResult().skipped == 0);
    CHECK(open->name == "Open show" && open->bpm == 99.0f && open->resolution == 1);
    CHECK(open->layers[0].cells[0] == -1);

    const auto unchanged = openShow();
    nvj::EditHistory idle;
    idle.reset(*unchanged);
    idle.checkpointProject(*unchanged, nvj::EditHistory::projectOf(*unchanged));
    CHECK(idle.undoCount() == 0 && !idle.canUndo());
}

void testPendingEditsStayTheirOwnStep() {
    const auto open = openShow();
    const auto imported = importedShow();
    nvj::EditHistory history;
    history.reset(*open);
    open->layers[1].opacity = 0.3f;
    history.observe(*open, 0.1, true);
    applyLikeTheApp(history, *open, *imported);
    CHECK(history.undoCount() == 2);
    undoLikeTheApp(history, *open, true);
    CHECK(open->layers[1].opacity == 0.3f && open->name == "Open show");
    CHECK(history.undo(*open, 100000));
    CHECK(open->layers[1].opacity == 1.0f);
}

void testHistoryWithoutAReset() {
    const auto open = openShow();
    const auto imported = importedShow();
    nvj::EditHistory fresh;
    const nvj::EditHistory::Project before = nvj::EditHistory::projectOf(*open);
    *open = *imported;
    fresh.checkpointProject(*open, before);
    CHECK(fresh.undoCount() == 0);
}

void testBackupFailureRollsTheCopyBack() {
    const fs::path data = scratch("resoport_rollback_blocked");
    setDataDir(data);
    writeBytes(data / "presets", "this is a file where the preset folder should be");
    const fs::path source = scratch("resoport_rollback_blocked_source");
    writeBytes(source / "One.mp4", "content one");
    writeBytes(source / "Two.png", "content two");
    const fs::path media = fs::path(nvj::mediaDirectory());
    std::error_code ec;
    fs::create_directories(media, ec);
    writeBytes(media / "Already there.mp4", "already in the library");
    const std::string before = listing(media);

    rp::StageRequest request;
    request.files = {utf8(source / "One.mp4"), utf8(source / "Two.png"), utf8(media / "Already there.mp4")};
    request.backupOf = std::make_shared<nvj::Composition>(*openShow());
    rp::Progress progress;
    const rp::StageResult result = rp::stageMedia(request, progress);
    CHECK(!result.ok && !result.cancelled);
    CHECK(result.failures.size() == 1 && result.failures[0].kind == rp::FailureKind::Backup);
    CHECK(rp::isBackupPresetName(result.failures[0].subject) && !result.failures[0].reason.empty());
    CHECK(result.backupName.empty());
    CHECK(result.rolledBack == 2 && result.rollbackFailed == 0 && result.created.empty() && result.libraryNames.empty() && result.copied == 0);
    CHECK(listing(media) == before);
    CHECK(fs::exists(media / "Already there.mp4", ec));
    CHECK(fs::is_regular_file(data / "presets", ec));
    CHECK(progress.stage.load() == static_cast<int>(rp::Stage::Done));
    CHECK(std::string(rp::failureKindName(result.failures[0].kind)) == "backup");
    CHECK(!rp::summarizeFailures(result.failures, 3).empty());

    rp::StageRequest nothingToCopy;
    nothingToCopy.backupOf = std::make_shared<nvj::Composition>(*openShow());
    rp::Progress idle;
    const rp::StageResult none = rp::stageMedia(nothingToCopy, idle);
    CHECK(!none.ok && none.failures.size() == 1 && none.failures[0].kind == rp::FailureKind::Backup && none.rolledBack == 0);

    rp::StageRequest withoutBackup;
    withoutBackup.files = {utf8(source / "One.mp4")};
    rp::Progress plain;
    const rp::StageResult unblocked = rp::stageMedia(withoutBackup, plain);
    CHECK(unblocked.ok && unblocked.copied == 1 && unblocked.backupName.empty());
    fs::remove(media / "One.mp4", ec);
}

void testBackupComesAfterTheCopyAndHoldsTheClickState() {
    const fs::path data = scratch("resoport_rollback_order");
    setDataDir(data);
    const fs::path source = scratch("resoport_rollback_order_source");
    writeBytes(source / "One.mp4", "content one");
    writeBytes(source / "Two.mp4", "content two");

    auto live = openShow();
    live->name = "Before the click";
    rp::StageRequest request;
    request.files = {utf8(source / "One.mp4"), utf8(source / "Two.mp4")};
    request.backupOf = std::make_shared<nvj::Composition>(*live);
    std::vector<size_t> backupsDuringTheCopy;
    request.importer = [&](const std::string& path, const nvj::ImportControl* control) {
        backupsDuringTheCopy.push_back(backupsNow().size());
        live->name = "Changed while copying";
        live->bpm = 77.0f;
        return nvj::importAsset(path, control);
    };
    rp::Progress progress;
    const rp::StageResult result = rp::stageMedia(request, progress);
    CHECK(result.ok && result.copied == 2 && !result.backupName.empty());
    CHECK(backupsDuringTheCopy.size() == 2 && backupsDuringTheCopy[0] == 0 && backupsDuringTheCopy[1] == 0);
    CHECK(backupsNow().size() == 1 && backupsNow()[0] == result.backupName);

    nvj::Composition loaded;
    std::string error;
    CHECK(nvj::loadUserPreset(result.backupName, loaded, error));
    CHECK(loaded.bpm == 99.0f && loaded.resolution == 1 && loaded.layers[2].cells[1] == 4 && loaded.layers[0].opacity == 0.6f);
    CHECK(loaded.name == result.backupName);
    CHECK(live->name == "Changed while copying" && live->bpm == 77.0f);
}

void testAFailedOrCancelledImportLeavesNoBackupAndKeepsTheOldOnes() {
    const fs::path data = scratch("resoport_rollback_keep");
    setDataDir(data);
    const fs::path source = scratch("resoport_rollback_keep_source");
    writeBytes(source / "One.mp4", "content one");
    writeBytes(source / "Two.mp4", "content two");
    const auto open = openShow();
    std::string error;
    for (int i = 1; i <= 5; ++i) {
        CHECK(nvj::saveUserPreset(*open, rp::backupPresetName("2026-12-0" + std::to_string(i) + " 10-00-00"), error));
    }
    const std::vector<std::string> kept = backupsNow();
    CHECK(kept.size() == 5);

    rp::StageRequest cancelled;
    cancelled.files = {utf8(source / "One.mp4"), utf8(source / "Two.mp4")};
    cancelled.backupOf = std::make_shared<nvj::Composition>(*open);
    rp::Progress stop;
    int seen = 0;
    cancelled.importer = [&](const std::string& path, const nvj::ImportControl* control) {
        const nvj::ImportResult done = nvj::importAsset(path, control);
        if (++seen == 1) {
            stop.cancel.store(true);
        }
        return done;
    };
    const rp::StageResult stopped = rp::stageMedia(cancelled, stop);
    CHECK(!stopped.ok && stopped.cancelled && stopped.backupName.empty() && stopped.rolledBack == 1);
    CHECK(backupsNow() == kept);

    rp::StageRequest failing;
    failing.files = {utf8(source / "One.mp4"), utf8(source / "Two.mp4")};
    failing.backupOf = std::make_shared<nvj::Composition>(*open);
    failing.importer = [](const std::string& path, const nvj::ImportControl* control) {
        if (path.find("Two") != std::string::npos) {
            nvj::ImportResult broken;
            broken.kind = nvj::ImportKind::Failed;
            broken.name = "Two.mp4";
            broken.reason = "disk error";
            return broken;
        }
        return nvj::importAsset(path, control);
    };
    rp::Progress failed;
    const rp::StageResult broken = rp::stageMedia(failing, failed);
    CHECK(!broken.ok && broken.backupName.empty() && backupsNow() == kept);

    rp::StageRequest good;
    good.files = {utf8(source / "One.mp4")};
    good.backupOf = std::make_shared<nvj::Composition>(*open);
    rp::Progress fine;
    const rp::StageResult done = rp::stageMedia(good, fine);
    CHECK(done.ok && !done.backupName.empty());
    const std::vector<std::string> after = backupsNow();
    CHECK(after.size() == 5 && std::find(after.begin(), after.end(), done.backupName) != after.end());
    CHECK(std::find(after.begin(), after.end(), kept[0]) == after.end());
}

fs::path realFile(const char* name) {
    return fs::path(NYREXVJ_TEST_DATA) / "resoport" / name;
}

std::string stateHash(const nvj::Composition& comp) {
    return nvj::sha256Hex(nvj::compositionToJsonValue(comp).dump());
}

std::unique_ptr<nvj::Composition> snapshot(const nvj::Composition& comp) {
    auto copy = std::make_unique<nvj::Composition>(comp);
    const size_t active = static_cast<size_t>(std::clamp(copy->activeDeck, 0, nvj::kDeckCount - 1));
    copy->decks[active] = nvj::captureDeck(*copy);
    return copy;
}

bool sameState(const nvj::Composition& a, const nvj::Composition& b) {
    const auto left = snapshot(a);
    const auto right = snapshot(b);
    return left->name == right->name && left->bpm == right->bpm && left->beatsPerBar == right->beatsPerBar && left->modulators == right->modulators &&
           left->resolution == right->resolution && left->master == right->master && left->layers == right->layers && left->groups == right->groups &&
           left->crossfader == right->crossfader && left->audioMix == right->audioMix && left->autopilotSeed == right->autopilotSeed &&
           left->activeDeck == right->activeDeck && left->deckUsed == right->deckUsed && left->deckNames == right->deckNames && left->decks == right->decks &&
           left->deckSettings == right->deckSettings;
}

std::string inventory(const fs::path& folder) {
    std::error_code ec;
    std::vector<std::string> lines;
    for (const auto& entry : fs::recursive_directory_iterator(folder, ec)) {
        std::string line = fs::relative(entry.path(), folder, ec).generic_string();
        if (entry.is_directory(ec)) {
            line += "/";
        } else {
            std::ifstream in(entry.path(), std::ios::binary);
            const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            line += ":" + nvj::sha256Hex(bytes);
        }
        lines.push_back(line);
    }
    std::sort(lines.begin(), lines.end());
    std::string out;
    for (const std::string& line : lines) {
        out += line + "\n";
    }
    return out;
}

std::unique_ptr<nvj::Composition> richOpenShow() {
    auto comp = openShow();
    comp->deckUsed[1] = true;
    comp->deckNames[1] = "Second";
    comp->decks[1].layers[1].opacity = 0.3f;
    comp->decks[1].layers[0].setCell(2, 6);
    comp->deckUsed[3] = true;
    comp->deckNames[3] = "Fourth";
    comp->decks[3].master.level = 0.7f;
    comp->layers[1].blend = nvj::BlendAdd;
    comp->groups[0].opacity = 0.8f;
    comp->modulators.lfos[2].shape = nvj::LfoSquare;
    comp->deckSettings.seconds = 2.5f;
    return comp;
}

struct RealShow {
    rp::Document doc;
    std::vector<rp::ResolvedClip> resolved;
    rp::Report preview;
    fs::path folder;
    int mediaClips = 0;
};

bool prepareRealShow(RealShow& show, const char* fixture, const std::string& tag) {
    show.folder = scratch("resoport_real_show_" + tag);
    std::error_code ec;
    fs::copy_file(realFile(fixture), show.folder / "show.avc", fs::copy_options::overwrite_existing, ec);
    if (ec) {
        return false;
    }
    std::string error;
    if (!rp::loadDocument(utf8(show.folder / "show.avc"), show.doc, error)) {
        return false;
    }
    for (const rp::ClipInfo& clip : show.doc.clips) {
        if (clip.source != rp::SourceKind::Media || clip.path.empty()) {
            continue;
        }
        ++show.mediaClips;
        const std::string name = rp::parseRecordedPath(clip.path).name;
        writeBytes(show.folder / "Media" / nvj::pathFromUtf8(name), "stub media " + name);
    }
    rp::MediaFinder finder(utf8(show.folder / "show.avc"), {});
    show.resolved = rp::resolveClips(show.doc, finder);
    rp::BuildOptions options;
    options.placeholderFor = [](const std::string&) { return 0; };
    options.clipNameAt = [](int) { return std::string("x"); };
    rp::buildComposition(show.doc, show.resolved, [](const std::string&) { return 0; }, show.preview, options);
    return true;
}

struct Applied {
    rp::StageResult staged;
    bool applied = false;
};

Applied importLikeTheApp(nvj::Composition& open, nvj::EditHistory& history, const RealShow& show, const rp::StageRequest& request, rp::Progress& progress, bool merge = false, const rp::FreeSpace& space = rp::FreeSpace()) {
    Applied run;
    run.staged = rp::stageMedia(request, progress, space);
    if (!run.staged.ok) {
        return run;
    }
    std::map<std::string, int> indexes;
    std::map<std::string, std::string> sorted(run.staged.libraryNames.begin(), run.staged.libraryNames.end());
    int next = 10;
    for (const auto& item : sorted) {
        indexes[item.first] = next++;
    }
    rp::BuildOptions options;
    options.placeholderFor = [](const std::string&) { return -1; };
    options.clipNameAt = [](int index) { return "clip " + std::to_string(index); };
    rp::Report report;
    const auto built = std::make_unique<nvj::Composition>(rp::buildComposition(show.doc, show.resolved, [&indexes](const std::string& file) {
        const auto found = indexes.find(file);
        return found == indexes.end() ? -1 : found->second;
    }, report, options));
    if (merge) {
        history.checkpoint(open);
        rp::mergeDecks(open, *built, rp::usedDecks(*built));
        history.checkpoint(open);
    } else {
        const nvj::EditHistory::Project before = nvj::EditHistory::projectOf(open);
        history.checkpoint(open);
        open = *built;
        nvj::normalizeDecks(open);
        history.checkpointProject(open, before);
    }
    run.applied = true;
    return run;
}

struct Before {
    std::string hash;
    std::unique_ptr<nvj::Composition> copy;
    std::string media;
    std::string presets;
    std::vector<std::string> presetNames;
    size_t undo = 0;
    size_t redo = 0;
    bool canUndo = false;
    bool canRedo = false;
};

Before capture(const nvj::Composition& open, const nvj::EditHistory& history, const fs::path& data) {
    Before before;
    before.hash = stateHash(open);
    before.copy = std::make_unique<nvj::Composition>(open);
    before.media = inventory(fs::path(nvj::mediaDirectory()));
    before.presets = inventory(data / "presets");
    before.presetNames = nvj::listUserPresets();
    before.undo = history.undoCount();
    before.redo = history.redoCount();
    before.canUndo = history.canUndo();
    before.canRedo = history.canRedo();
    return before;
}

bool unchanged(const Before& before, const nvj::Composition& open, const nvj::EditHistory& history, const fs::path& data, const std::string& label) {
    bool good = true;
    const auto report = [&good, &label](bool ok, const char* what) {
        if (!ok) {
            std::printf("not as before (%s): %s\n", label.c_str(), what);
            good = false;
        }
    };
    report(stateHash(open) == before.hash, "composition hash");
    report(sameState(open, *before.copy), "composition fields");
    report(inventory(fs::path(nvj::mediaDirectory())) == before.media, "media folder");
    report(inventory(data / "presets") == before.presets, "preset folder");
    report(nvj::listUserPresets() == before.presetNames, "preset list");
    report(history.undoCount() == before.undo && history.redoCount() == before.redo, "history steps");
    report(history.canUndo() == before.canUndo && history.canRedo() == before.canRedo, "history flags");
    return good;
}

enum class Fault { Fail, Cancel, Throw };

rp::Importer faulty(Fault fault, size_t at, rp::Progress& progress, size_t& calls) {
    return [fault, at, &progress, &calls](const std::string& path, const nvj::ImportControl* control) {
        ++calls;
        if (calls == at) {
            if (fault == Fault::Throw) {
                throw std::runtime_error("the importer crashed");
            }
            nvj::ImportResult broken;
            broken.name = "stopped";
            if (fault == Fault::Cancel) {
                progress.cancel.store(true);
                broken.kind = nvj::ImportKind::Cancelled;
            } else {
                broken.kind = nvj::ImportKind::Failed;
                broken.reason = "disk error";
            }
            return broken;
        }
        return nvj::importAsset(path, control);
    };
}

void prepareLibrary(const fs::path& data) {
    setDataDir(data);
    const fs::path media = fs::path(nvj::mediaDirectory());
    writeBytes(media / "Existing clip.mp4", "was here before the import");
    std::string error;
    const auto old = openShow();
    CHECK(nvj::saveUserPreset(*old, rp::backupPresetName("2026-11-01 10-00-00"), error));
    CHECK(nvj::saveUserPreset(*old, rp::backupPresetName("2026-11-02 10-00-00"), error));
    CHECK(nvj::saveUserPreset(*old, "My own preset", error));
}

void undoAndRedoLikeTheApp(nvj::EditHistory& history, nvj::Composition& open, bool undo) {
    const bool done = undo ? history.undo(open, 100000) : history.redo(open, 100000);
    CHECK(done);
    if (history.lastResult().size >= 0) {
        open.resolution = history.lastResult().size;
    }
}

void runFaultMatrix(const char* fixture, const std::string& tag, size_t expectedFiles) {
    RealShow show;
    CHECK(prepareRealShow(show, fixture, tag));
    const size_t count = show.preview.neededFiles.size();
    std::printf("%s: %d media clips, %zu files to copy, %zu clips in the file\n", fixture, show.mediaClips, count, show.doc.clips.size());
    CHECK(count == expectedFiles);
    std::set<size_t> positions;
    for (const size_t at : {static_cast<size_t>(1), (count + 1) / 2, count}) {
        if (at >= 1 && at <= count) {
            positions.insert(at);
        }
    }
    const char* names[] = {"fails", "is cancelled", "throws"};
    std::string firstApplied;
    int scenarios = 0;
    for (const Fault fault : {Fault::Fail, Fault::Cancel, Fault::Throw}) {
        for (const size_t at : positions) {
            const std::string label = std::string(fixture) + " importer " + names[static_cast<int>(fault)] + " at file " + std::to_string(at) + " of " + std::to_string(count);
            const fs::path data = scratch("resoport_real_data_" + tag);
            prepareLibrary(data);
            auto open = richOpenShow();
            nvj::EditHistory history;
            history.reset(*open);
            open->layers[3].opacity = 0.45f;
            settleHistory(history, *open);
            CHECK(history.undoCount() == 1);
            const Before before = capture(*open, history, data);

            rp::StageRequest request;
            request.files = show.preview.neededFiles;
            request.backupOf = std::make_shared<nvj::Composition>(*open);
            rp::Progress progress;
            size_t calls = 0;
            request.importer = faulty(fault, at, progress, calls);
            const Applied run = importLikeTheApp(*open, history, show, request, progress);
            ++scenarios;
            CHECK(!run.applied && !run.staged.ok);
            CHECK(run.staged.cancelled == (fault == Fault::Cancel));
            CHECK(calls == at);
            CHECK(!run.staged.failures.empty());
            const rp::FailureKind wanted = fault == Fault::Fail ? rp::FailureKind::Copy : fault == Fault::Cancel ? rp::FailureKind::Cancelled : rp::FailureKind::Internal;
            bool found = false;
            for (const rp::Failure& failure : run.staged.failures) {
                found = found || failure.kind == wanted;
            }
            CHECK(found);
            CHECK(run.staged.rolledBack == static_cast<int>(at) - 1 && run.staged.rollbackFailed == 0);
            CHECK(run.staged.created.empty() && run.staged.libraryNames.empty() && run.staged.copied == 0 && run.staged.backupName.empty());
            CHECK(progress.stage.load() == static_cast<int>(rp::Stage::Done));
            CHECK(unchanged(before, *open, history, data, label));

            rp::StageRequest again;
            again.files = show.preview.neededFiles;
            again.backupOf = std::make_shared<nvj::Composition>(*open);
            rp::Progress second;
            const Applied retry = importLikeTheApp(*open, history, show, again, second);
            CHECK(retry.applied && retry.staged.ok && retry.staged.failures.empty());
            CHECK(retry.staged.copied == static_cast<int>(count) && !retry.staged.backupName.empty());
            CHECK(backupsNow().size() == 3);
            const std::string applied = stateHash(*open);
            CHECK(applied != before.hash);
            if (firstApplied.empty()) {
                firstApplied = applied;
            }
            CHECK(applied == firstApplied);
            CHECK(history.undoCount() == before.undo + 1);
            const std::string mediaAfter = inventory(fs::path(nvj::mediaDirectory()));

            undoAndRedoLikeTheApp(history, *open, true);
            const bool back = stateHash(*open) == before.hash && sameState(*open, *before.copy);
            if (!back) {
                std::printf("undo of the retried import did not bring back the old composition (%s)\n", label.c_str());
            }
            CHECK(back);
            CHECK(inventory(fs::path(nvj::mediaDirectory())) == mediaAfter);
            undoAndRedoLikeTheApp(history, *open, false);
            CHECK(stateHash(*open) == applied);
        }
    }
    std::printf("%s: %d failure scenarios, every one left the composition, the media folder, the presets and the history as before\n", fixture, scenarios);
}

void testFailedImportOfTheOldRealFile() {
    runFaultMatrix("arena-7.22.4-groups-transform-text.avc", "old", 3);
}

void testFailedImportOfTheNewRealFile() {
    RealShow show;
    CHECK(prepareRealShow(show, "arena-7.29.0-four-groups-ffgl.avc", "new"));
    CHECK(show.mediaClips == 0 && show.preview.neededFiles.empty());
    const fs::path data = scratch("resoport_real_data_new");
    prepareLibrary(data);
    CHECK(fs::exists(data / "presets"));

    auto open = richOpenShow();
    nvj::EditHistory history;
    history.reset(*open);
    const Before before = capture(*open, history, data);
    fs::rename(data / "presets", data / "presets_aside");
    writeBytes(data / "presets", "a file where the preset folder should be");

    rp::StageRequest request;
    request.backupOf = std::make_shared<nvj::Composition>(*open);
    rp::Progress progress;
    const Applied run = importLikeTheApp(*open, history, show, request, progress);
    CHECK(!run.applied && !run.staged.ok && run.staged.failures.size() == 1 && run.staged.failures[0].kind == rp::FailureKind::Backup);
    CHECK(stateHash(*open) == before.hash && sameState(*open, *before.copy));
    CHECK(history.undoCount() == before.undo && !history.canUndo());

    std::error_code ec;
    fs::remove(data / "presets", ec);
    fs::rename(data / "presets_aside", data / "presets");
    CHECK(inventory(data / "presets") == before.presets);

    rp::StageRequest good;
    good.backupOf = std::make_shared<nvj::Composition>(*open);
    rp::Progress fine;
    const Applied done = importLikeTheApp(*open, history, show, good, fine);
    CHECK(done.applied && done.staged.ok && !done.staged.backupName.empty());
    CHECK(stateHash(*open) != before.hash);
    CHECK(open->resolution == nvj::resolutionIndexFor(show.doc.width, show.doc.height));
    CHECK(history.undoCount() == 1);
    undoAndRedoLikeTheApp(history, *open, true);
    CHECK(stateHash(*open) == before.hash && sameState(*open, *before.copy));
}

void testNoSpaceAndBlockedBackupOverTheRealFile() {
    RealShow show;
    CHECK(prepareRealShow(show, "arena-7.22.4-groups-transform-text.avc", "space"));
    const fs::path data = scratch("resoport_real_data_space");
    prepareLibrary(data);
    auto open = richOpenShow();
    nvj::EditHistory history;
    history.reset(*open);
    const Before before = capture(*open, history, data);

    rp::StageRequest request;
    request.files = show.preview.neededFiles;
    request.backupOf = std::make_shared<nvj::Composition>(*open);
    size_t calls = 0;
    request.importer = [&calls](const std::string& path, const nvj::ImportControl* control) {
        ++calls;
        return nvj::importAsset(path, control);
    };
    rp::Progress progress;
    const Applied tight = importLikeTheApp(*open, history, show, request, progress, false, [](const std::string&, unsigned long long& available) {
        available = 4096;
        return true;
    });
    CHECK(!tight.applied && !tight.staged.ok && !tight.staged.cancelled);
    CHECK(tight.staged.failures.size() == 1 && tight.staged.failures[0].kind == rp::FailureKind::Space);
    CHECK(calls == 0 && tight.staged.rolledBack == 0 && tight.staged.copied == 0);
    CHECK(unchanged(before, *open, history, data, "no space"));

    fs::rename(data / "presets", data / "presets_aside");
    writeBytes(data / "presets", "a file where the preset folder should be");
    rp::Progress blocked;
    const Applied noBackup = importLikeTheApp(*open, history, show, request, blocked);
    CHECK(!noBackup.applied && !noBackup.staged.ok);
    CHECK(noBackup.staged.failures.size() == 1 && noBackup.staged.failures[0].kind == rp::FailureKind::Backup);
    CHECK(calls == show.preview.neededFiles.size());
    CHECK(noBackup.staged.rolledBack == static_cast<int>(show.preview.neededFiles.size()) && noBackup.staged.rollbackFailed == 0);
    CHECK(stateHash(*open) == before.hash && sameState(*open, *before.copy));
    CHECK(inventory(fs::path(nvj::mediaDirectory())) == before.media);
    CHECK(history.undoCount() == before.undo && history.canUndo() == before.canUndo);
    std::error_code ec;
    fs::remove(data / "presets", ec);
    fs::rename(data / "presets_aside", data / "presets");
    CHECK(inventory(data / "presets") == before.presets);
}

void testARollbackThatCannotRemoveAFileStillLeavesTheCompositionAlone() {
    RealShow show;
    CHECK(prepareRealShow(show, "arena-7.22.4-groups-transform-text.avc", "sticky"));
    const fs::path data = scratch("resoport_real_data_sticky");
    prepareLibrary(data);
    auto open = richOpenShow();
    nvj::EditHistory history;
    history.reset(*open);
    const std::string hash = stateHash(*open);
    const auto copy = std::make_unique<nvj::Composition>(*open);

    const fs::path media = fs::path(nvj::mediaDirectory());
    const fs::path sticky = media / "Sticky.mov";
    rp::StageRequest request;
    request.files = show.preview.neededFiles;
    size_t calls = 0;
    request.importer = [&calls, &sticky](const std::string& path, const nvj::ImportControl* control) {
        ++calls;
        if (calls == 1) {
            writeBytes(sticky / "inside.txt", "a folder with content cannot be removed as a file");
            nvj::ImportResult made;
            made.kind = nvj::ImportKind::Media;
            made.name = "Sticky.mov";
            made.target = utf8(sticky);
            made.added = true;
            made.bytes = 1;
            return made;
        }
        if (calls == 2) {
            nvj::ImportResult broken;
            broken.kind = nvj::ImportKind::Failed;
            broken.name = "Second";
            broken.reason = "disk error";
            return broken;
        }
        return nvj::importAsset(path, control);
    };
    rp::Progress progress;
    const Applied run = importLikeTheApp(*open, history, show, request, progress);
    CHECK(!run.applied && !run.staged.ok);
    CHECK(run.staged.rolledBack == 0 && run.staged.rollbackFailed == 1);
    CHECK(stateHash(*open) == hash && sameState(*open, *copy));
    CHECK(!history.canUndo());
    std::error_code ec;
    fs::remove_all(sticky, ec);
}

void testMergeWithoutRoomLeavesTheOpenCompositionAlone() {
    RealShow show;
    CHECK(prepareRealShow(show, "arena-7.22.4-groups-transform-text.avc", "merge"));
    const fs::path data = scratch("resoport_real_data_merge");
    prepareLibrary(data);

    auto full = richOpenShow();
    full->deckUsed.fill(true);
    for (int d = 0; d < nvj::kDeckCount; ++d) {
        full->deckNames[static_cast<size_t>(d)] = "Deck of the open show " + std::to_string(d);
        full->decks[static_cast<size_t>(d)].layers[0].opacity = 0.1f + 0.05f * static_cast<float>(d);
    }
    nvj::EditHistory history;
    history.reset(*full);
    const std::string hash = stateHash(*full);
    const auto copy = std::make_unique<nvj::Composition>(*full);

    rp::StageRequest request;
    request.files = show.preview.neededFiles;
    rp::Progress progress;
    const Applied run = importLikeTheApp(*full, history, show, request, progress, true);
    CHECK(run.applied && run.staged.ok);
    rp::Report report;
    std::map<std::string, int> indexes;
    int next = 10;
    std::map<std::string, std::string> sorted(run.staged.libraryNames.begin(), run.staged.libraryNames.end());
    for (const auto& item : sorted) {
        indexes[item.first] = next++;
    }
    const auto built = std::make_unique<nvj::Composition>(rp::buildComposition(show.doc, show.resolved, [&indexes](const std::string& file) {
        const auto found = indexes.find(file);
        return found == indexes.end() ? -1 : found->second;
    }, report));
    const std::vector<int> wanted = rp::usedDecks(*built);
    CHECK(wanted.size() == 3);
    CHECK(stateHash(*full) == hash && sameState(*full, *copy));
    CHECK(!history.canUndo());
    nvj::Composition& target = *full;
    const rp::MergeResult none = rp::mergeDecks(target, *built, wanted);
    CHECK(none.decksPlaced == 0 && none.decksNoRoom == 3 && none.slots.empty());
    CHECK(stateHash(target) == hash && sameState(target, *copy));

    auto roomy = std::make_unique<nvj::Composition>(*copy);
    roomy->deckUsed[9] = false;
    roomy->deckNames[9].clear();
    roomy->decks[9] = nvj::emptyDeck();
    const auto roomyCopy = std::make_unique<nvj::Composition>(*roomy);
    nvj::EditHistory roomyHistory;
    roomyHistory.reset(*roomy);
    roomyHistory.checkpoint(*roomy);
    const rp::MergeResult one = rp::mergeDecks(*roomy, *built, wanted);
    roomyHistory.checkpoint(*roomy);
    CHECK(one.decksPlaced == 1 && one.decksNoRoom == 2 && one.slots.size() == 1 && one.slots[0] == 9);
    CHECK(roomy->deckUsed[9] && roomy->decks[9] == built->decks[static_cast<size_t>(wanted[0])]);
    const auto roomyNow = snapshot(*roomy);
    const auto roomyThen = snapshot(*roomyCopy);
    for (int d = 0; d < nvj::kDeckCount; ++d) {
        if (d != 9) {
            CHECK(roomyNow->decks[static_cast<size_t>(d)] == roomyThen->decks[static_cast<size_t>(d)]);
            CHECK(roomyNow->deckNames[static_cast<size_t>(d)] == roomyThen->deckNames[static_cast<size_t>(d)]);
        }
    }
    CHECK(roomyHistory.undoCount() == 1);
    CHECK(roomyHistory.undo(*roomy, 100000));
    CHECK(sameState(*roomy, *roomyCopy));
}

void testShortfalls() {
    nvj::Composition wanted;
    nvj::Composition applied;
    wanted.resolution = 4;
    applied.resolution = 4;
    CHECK(rp::applyShortfalls(wanted, applied).empty());
    applied.resolution = 2;
    const std::vector<std::string> lines = rp::applyShortfalls(wanted, applied);
    CHECK(lines.size() == 1);
    CHECK(lines[0].find("3840 x 2160") != std::string::npos && lines[0].find("1920 x 1080") != std::string::npos);
    wanted.resolution = 99;
    applied.resolution = nvj::kDefaultResolution;
    CHECK(rp::applyShortfalls(wanted, applied).empty());
    wanted.resolution = nvj::resolutionFor(7680, 540);
    CHECK(rp::applyShortfalls(wanted, wanted).empty());
    CHECK(rp::applyShortfalls(wanted, applied).size() == 1 && rp::applyShortfalls(wanted, applied)[0].find("7680 x 540") != std::string::npos);
}

std::string reportFor(const RealShow& show, const rp::StageResult& staged, const std::string& mode) {
    std::map<std::string, std::string> sorted(staged.libraryNames.begin(), staged.libraryNames.end());
    std::map<std::string, int> indexes;
    int next = 10;
    for (const auto& item : sorted) {
        indexes[item.first] = next++;
    }
    rp::BuildOptions options;
    options.placeholderFor = [](const std::string&) { return -1; };
    options.clipNameAt = [](int index) { return "clip " + std::to_string(index); };
    rp::Report report;
    rp::buildComposition(show.doc, show.resolved, [&indexes](const std::string& file) {
        const auto found = indexes.find(file);
        return found == indexes.end() ? -1 : found->second;
    }, report, options);
    rp::ReportContext context;
    context.stamp = "2026-12-04 10-00-00";
    context.mode = mode;
    context.sourceFile = "show.avc";
    context.libraryNames = &staged.libraryNames;
    return rp::reportJson(show.doc, report, context) + rp::reportText(show.doc, report, context);
}

void testImportingTheSameFileTwiceReplaceGivesTheSameResult() {
    for (const char* fixture : {"arena-7.22.4-groups-transform-text.avc", "arena-7.29.0-four-groups-ffgl.avc"}) {
        RealShow show;
        CHECK(prepareRealShow(show, fixture, "twice"));
        const fs::path data = scratch("resoport_twice_data");
        prepareLibrary(data);
        auto open = richOpenShow();
        nvj::EditHistory history;
        history.reset(*open);
        const Before before = capture(*open, history, data);

        rp::StageRequest first;
        first.files = show.preview.neededFiles;
        first.backupOf = std::make_shared<nvj::Composition>(*open);
        rp::Progress firstProgress;
        const Applied one = importLikeTheApp(*open, history, show, first, firstProgress);
        CHECK(one.applied && one.staged.ok && one.staged.failures.empty());
        CHECK(one.staged.copied == static_cast<int>(show.preview.neededFiles.size()));
        const std::string hashOne = stateHash(*open);
        const std::string mediaOne = inventory(fs::path(nvj::mediaDirectory()));
        const std::string reportOne = reportFor(show, one.staged, "Replace");
        CHECK(hashOne != before.hash);
        CHECK(history.undoCount() == before.undo + 1);

        rp::StageRequest second;
        second.files = show.preview.neededFiles;
        second.backupOf = std::make_shared<nvj::Composition>(*open);
        rp::Progress secondProgress;
        const Applied two = importLikeTheApp(*open, history, show, second, secondProgress);
        CHECK(two.applied && two.staged.ok && two.staged.failures.empty());
        CHECK(two.staged.copied == 0 && two.staged.existing == static_cast<int>(show.preview.neededFiles.size()) && two.staged.created.empty());
        CHECK(two.staged.libraryNames == one.staged.libraryNames);
        CHECK(stateHash(*open) == hashOne);
        CHECK(inventory(fs::path(nvj::mediaDirectory())) == mediaOne);
        CHECK(reportFor(show, two.staged, "Replace") == reportOne);
        const size_t backups = backupsNow().size();
        CHECK(backups >= 3 && backups <= 5);
        CHECK(history.undoCount() == before.undo + 1);

        undoLikeTheApp(history, *open, true);
        const bool back = stateHash(*open) == before.hash && sameState(*open, *before.copy);
        CHECK(back);
        CHECK(inventory(fs::path(nvj::mediaDirectory())) == mediaOne);
        undoLikeTheApp(history, *open, false);
        CHECK(stateHash(*open) == hashOne);
        std::printf("%s: two imports in a row give the same composition, the same report and no new media file, the second adds no history step, one undo leads back to the open show\n", fixture);
    }
}

void testImportingTheSameFileTwiceAddGivesTwoEqualSets() {
    RealShow show;
    CHECK(prepareRealShow(show, "arena-7.22.4-groups-transform-text.avc", "twiceadd"));
    const fs::path data = scratch("resoport_twiceadd_data");
    prepareLibrary(data);
    auto open = richOpenShow();
    nvj::EditHistory history;
    history.reset(*open);
    const Before before = capture(*open, history, data);
    const auto usedNow = [&open]() {
        std::vector<int> out;
        for (int i = 0; i < nvj::kDeckCount; ++i) {
            if (open->deckUsed[static_cast<size_t>(i)]) {
                out.push_back(i);
            }
        }
        return out;
    };
    const std::vector<int> start = usedNow();
    const auto addOnce = [&](rp::Progress& progress) {
        rp::StageRequest request;
        request.files = show.preview.neededFiles;
        request.backupOf = std::make_shared<nvj::Composition>(*open);
        return importLikeTheApp(*open, history, show, request, progress, true);
    };
    rp::Progress p1;
    const Applied one = addOnce(p1);
    CHECK(one.applied && one.staged.ok);
    const std::vector<int> afterOne = usedNow();
    rp::Progress p2;
    const Applied two = addOnce(p2);
    CHECK(two.applied && two.staged.ok && two.staged.copied == 0);
    const std::vector<int> afterTwo = usedNow();
    std::vector<int> addedOne;
    std::vector<int> addedTwo;
    std::set_difference(afterOne.begin(), afterOne.end(), start.begin(), start.end(), std::back_inserter(addedOne));
    std::set_difference(afterTwo.begin(), afterTwo.end(), afterOne.begin(), afterOne.end(), std::back_inserter(addedTwo));
    CHECK(addedOne.size() == show.doc.decks.size() && addedTwo.size() == addedOne.size());
    for (size_t i = 0; i < addedOne.size() && i < addedTwo.size(); ++i) {
        const size_t a = static_cast<size_t>(addedOne[i]);
        const size_t b = static_cast<size_t>(addedTwo[i]);
        CHECK(a != b);
        CHECK(open->deckNames[a] == open->deckNames[b]);
        CHECK(open->decks[a] == open->decks[b]);
    }
    for (const int slot : start) {
        CHECK(slot == 0 || before.copy->decks[static_cast<size_t>(slot)] == open->decks[static_cast<size_t>(slot)]);
    }
    undoLikeTheApp(history, *open, true);
    CHECK(usedNow() == afterOne);
    undoLikeTheApp(history, *open, true);
    CHECK(usedNow() == start);
    CHECK(sameState(*open, *before.copy));
    std::printf("two merges of the same file put two equal sets of %zu decks into free slots, each is one undo step\n", addedOne.size());
}

}

int main() {
    const fs::path keep = scratch("resoport_rollback_main");
    setDataDir(keep);
    testProjectIsNotWatched();
    testImportStepBringsBackNameTempoAndSize();
    testLaterEditsOfTheProjectAreKept();
    testImportThatChangesNothingOfTheProjectAddsNoPart();
    testPendingEditsStayTheirOwnStep();
    testHistoryWithoutAReset();
    testBackupFailureRollsTheCopyBack();
    testBackupComesAfterTheCopyAndHoldsTheClickState();
    testAFailedOrCancelledImportLeavesNoBackupAndKeepsTheOldOnes();
    testShortfalls();
    testFailedImportOfTheOldRealFile();
    testFailedImportOfTheNewRealFile();
    testNoSpaceAndBlockedBackupOverTheRealFile();
    testARollbackThatCannotRemoveAFileStillLeavesTheCompositionAlone();
    testMergeWithoutRoomLeavesTheOpenCompositionAlone();
    testImportingTheSameFileTwiceReplaceGivesTheSameResult();
    testImportingTheSameFileTwiceAddGivesTwoEqualSets();
    return testing::finish();
}
