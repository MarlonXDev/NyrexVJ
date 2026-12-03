#include "check.hpp"

#include "core/composition.hpp"
#include "core/edit_history.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/resoport.hpp"
#include "core/resoport_apply.hpp"
#include "render/asset_import.hpp"
#include "render/clip_library.hpp"
#include "render/resoport_import.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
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
    applied.resolution = nvj::kResolutionCount - 1;
    CHECK(rp::applyShortfalls(wanted, applied).empty());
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
    return testing::finish();
}
