#include "app/app.hpp"

#include "core/clip_list.hpp"
#include "core/generator_files.hpp"
#include "core/guarded.hpp"
#include "core/job_pool.hpp"
#include "core/library_gate.hpp"
#include "core/log.hpp"
#include "core/node_files.hpp"
#include "core/particles.hpp"
#include "core/preset.hpp"
#include "core/recovery.hpp"
#include "core/text_doc.hpp"
#include "platform/power.hpp"
#include "render/clip_library.hpp"
#include "render/transition_library.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <ctime>
#include <mutex>

namespace nvj {

namespace {

constexpr double kLibraryWatchSeconds = 1.0;
constexpr double kMediaWatchSeconds = 4.0;
constexpr int kMediaWatchDepth = 3;
constexpr double kAutosaveSeconds = 30.0;
constexpr double kRotatingSeconds = 120.0;

}

void App::serviceFolderWatch() {
    if (libraryWatchId_ < 0) {
        WatchedFolders library;
        library.folders = {pathFromUtf8(shaderDirectory()), pathFromUtf8(transitionDirectory()), graphsFolder(), gen::folderPath(text::kTextFolder), gen::folderPath(particles::kFolder), gen::folderPath(cliplist::kFolder)};
        library.everySeconds = kLibraryWatchSeconds;
        libraryWatchId_ = folderWatch_.add(library);
        WatchedFolders media;
        media.folders = {pathFromUtf8(mediaDirectory()), pathFromUtf8(modelDirectory())};
        media.depth = kMediaWatchDepth;
        media.everySeconds = kMediaWatchSeconds;
        mediaWatchId_ = folderWatch_.add(media, settings_.watchMediaFolders);
    }
    folderWatch_.setEnabled(mediaWatchId_, settings_.watchMediaFolders);
    if (!settings_.watchMediaFolders) {
        mediaWatchPrimed_ = false;
    } else if (folderWatch_.takeChange(mediaWatchId_)) {
        if (mediaWatchPrimed_ && !rescanModels_) {
            rescanModels_ = true;
            rescanQuiet_ = true;
        }
        mediaWatchPrimed_ = true;
    }
    scanTransitions();
    if (folderWatch_.takeChange(libraryWatchId_)) {
        shaderPoll_ = 1.0;
    }
    if (shaderPoll_ < 1.0) {
        return;
    }
    const std::unique_lock<std::recursive_mutex> library(libraryGate(), std::try_to_lock);
    if (library.owns_lock()) {
        shaderPoll_ = 0.0;
        refreshLibraryFolders();
    }
}

void App::refreshLibraryFolders() {
    const ShaderScan scan = refreshShaderClips();
    const ShaderScan generatorScan = refreshGeneratorClips();
    if (scan.added > 0 || generatorScan.added > 0) {
        engine_.syncLibrary();
        assetsDirty_ = true;
    }
    if (!scan.changed.empty()) {
        engine_.reloadShaderClips(scan.changed);
    }
    if (!generatorScan.changed.empty()) {
        engine_.reloadGeneratorClips(generatorScan.changed);
        assetsDirty_ = true;
    }
    syncNodeEffects(std::string(), false);
}

struct App::AutosaveState {
    struct Shared {
        std::mutex mutex;
        bool running = false;
        double writtenAt = -1.0;
        std::string sessionText;
        std::string rotatingText;
    };

    struct AtEnd {
        std::shared_ptr<Shared> shared;
        ~AtEnd() {
            std::lock_guard<std::mutex> lock(shared->mutex);
            shared->running = false;
        }
    };

    std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    JobPool jobs{"Autosave", 1, 1};
};

void App::autosaveTick(double dt) {
    if (recoveryPending() || !ownsSession_ || offline_.active()) {
        return;
    }
    if (!autosave_) {
        autosave_ = std::make_shared<AutosaveState>();
    }
    const std::shared_ptr<AutosaveState::Shared> state = autosave_->shared;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        snapshotAt_ = std::max(snapshotAt_, state->writtenAt);
        autosaveTimer_ += dt;
        rotatingTimer_ += dt;
        if (autosaveTimer_ <= kAutosaveSeconds || state->running) {
            return;
        }
        state->running = true;
    }
    autosaveTimer_ = 0.0;
    const bool rotate = rotatingTimer_ > kRotatingSeconds;
    if (rotate) {
        rotatingTimer_ = 0.0;
    }
    const bool unsavedCreator = creatorUnsaved();
    const std::shared_ptr<const Composition> show = std::make_shared<const Composition>(engine_.comp);
    autosave_->jobs.post([state, show, rotate, unsavedCreator, creator = unsavedCreator ? creatorDocJson() : std::string(), folder = std::filesystem::path(userDataDir())]() {
        const AutosaveState::AtEnd atEnd{state};
        std::string text;
        runGuarded("Autosave", [&]() {
            const LibraryHold hold(libraryGate());
            text = compositionToJson(*show);
        });
        const bool same = text == state->sessionText;
        const bool written = !text.empty() && (same || saveSessionText(text));
        if (unsavedCreator) {
            writeCreatorRecovery(folder, creator);
        } else {
            clearCreatorRecovery(folder);
        }
        if (rotate && !text.empty() && text != state->rotatingText && writeRotatingAutosave(folder, text, static_cast<long long>(std::time(nullptr)))) {
            state->rotatingText = text;
        }
        if (written) {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->sessionText = std::move(text);
            state->writtenAt = steadyNowSeconds();
        }
    });
}

bool App::finishAutosave(double timeoutSeconds) {
    return !autosave_ || autosave_->jobs.waitIdle(timeoutSeconds);
}

void App::noteFrameFailure(const std::string& problem, int failedInARow) {
    noteStressFailure(problem);
    constexpr int kLoggedFailures = 5;
    constexpr int kFailuresPerReminder = 600;
    if (failedInARow > kLoggedFailures && failedInARow % kFailuresPerReminder != 0) {
        return;
    }
    logLine("A frame was not finished because of an error (" + std::to_string(failedInARow) + " in a row): " + problem);
    const auto now = std::chrono::steady_clock::now();
    if (frameFailureSaved_ && now - *frameFailureSaved_ < std::chrono::seconds(10)) {
        return;
    }
    frameFailureSaved_ = now;
    runGuarded("Saving the show after an error", [this]() {
        if (!recoveryPending() && ownsSession_ && finishAutosave(1.0)) {
            saveSession(engine_.comp);
        }
        warn(tr("An internal error was caught and the show was saved. Details are in the log."));
    });
}

void App::serviceKeepAwake() {
    const bool wanted = outputs_.anyOpen() || recorder_.active() || streamOut_.active() || offline_.active() || sdi_.active() || webcam_.active() || ndi_.connections() > 0 || omt_.connections() > 0 || failover_.standby();
    if (wanted == awake_) {
        return;
    }
    awake_ = wanted;
    const bool done = platform::keepAwake(wanted);
    logLine(wanted ? (done ? "Sleep and screen saver are held off while an output, a stream or a recording runs or this computer stands by" : "Sleep could not be held off, set the energy options by hand for an event") : "Sleep and screen saver are allowed again");
}

}
