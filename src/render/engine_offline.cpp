#include "render/engine.hpp"

#include "core/log.hpp"
#include "core/strobe_budget.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

namespace nvj {

namespace {

constexpr int kOfflineWaitMs = 20000;

}

bool Engine::offlineAwait(const std::function<bool()>& attempt, const std::function<bool()>& hopeless) {
    if (attempt()) {
        return true;
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kOfflineWaitMs);
    while (!hopeless()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            ++offlineTimeouts_;
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        if (attempt()) {
            ++offlineWaits_;
            return true;
        }
    }
    return false;
}

unsigned long long Engine::offlineVideoMisses() const {
    unsigned long long total = 0;
    for (const std::unique_ptr<MediaPlayer>& player : media_) {
        if (player) {
            total += player->exactMisses();
        }
    }
    return total;
}

void Engine::forgetPlayState() {
    autopilot_.reset();
    beatLoop_.fill(BeatLoop{});
    awayKnown_ = {};
    guestPlaced_ = {};
    guestStarted_ = {};
    crossfadeActive_ = false;
    faderOpacity_.fill(-1.0f);
    columnIndex_ = -1;
    columnTime_ = -1.0;
    columnBeat_ = 0.0;
    pilotBag_ = 0;
    pilotSteps_ = 0;
    groupColumn_.fill(-1);
    groupTime_.fill(0.0);
    groupBag_.fill(0);
    randomJumpSeed_ = 0x9E3779B97F4A7C15ull;
    chainMusic_.clear();
    targetMusic_.clear();
    groupSound_.fill(0.0f);
    smoothStates_.clear();
    strobes_.clear();
    strobe::sharedFlashBudget() = {};
    loopTwins_.clear();
    mediaStretch_.fill(1.0f);
    clipTimecodeRunning_.fill(false);
    drives_.fill(DriveState{});
    drivenBeats_.fill(-1.0);
    heldLayers_.fill(false);
    leadActive_ = false;
    launchAutomatic_ = false;
    layerFade_.fill(LayerFade{});
}

void Engine::offlineCold(double startSeconds) {
    clock_ = startSeconds;
    time_ = startSeconds;
    frameDelta_ = 0.0f;
    beatClock_ = BeatClock();
    beatClock_.setMode(SyncMode::Manual);
    beatClock_.setTempo(static_cast<double>(comp.bpm));
    beatClock_.shift(startSeconds * static_cast<double>(comp.bpm) / 60.0);
    beat_ = beatClock_.beat();
    clockStarted_ = true;
    lastCompBpm_ = static_cast<double>(comp.bpm);
    lastClockBpm_ = beatClock_.bpm();
    layerClock_.fill(startSeconds);
    outClocks_.fill(startSeconds);
    loadTime_ = startSeconds;
    loadBeat_ = beat_;
    layerStartBeat_.fill(beat_);
    transition_ = Transition{};
    cycleSlot_ = -1;
    quantizer_.cancelAll();
    forgetPlayState();
    timecodeValid_ = false;
    timecodeSeconds_ = 0.0;
    audioInput_ = AudioFeatures{};
    audioInputs_ = AudioInputBands{};
    mixxx_ = MixxxSignals{};
    destroyFeedback();
    resetFeedback();
    restartShaders(false);
    if (offline_) {
        for (std::unique_ptr<MediaPlayer>& player : media_) {
            if (player) {
                player->jumpTo(startSeconds, beat_, beat_);
            }
        }
    }
    for (std::unique_ptr<GeneratorPlayer>& generator : generators_) {
        if (ParticlePlayer* particles = dynamic_cast<ParticlePlayer*>(generator.get())) {
            particles->release();
        }
    }
}

bool Engine::beginOffline(const Composition& show, const OfflineOptions& options, std::string& error) {
    if (offline_) {
        error = "An offline render is already running";
        return false;
    }
    if (!out_.fbo) {
        error = "The renderer is not ready";
        return false;
    }
    if (options.width < 16 || options.height < 16 || options.width > 7680 || options.height > 7680) {
        error = "The picture size is not usable";
        return false;
    }
    offlineSaved_ = OfflineSaved{};
    offlineSaved_.comp = comp;
    offlineSaved_.resolution = currentResolution_;
    offlineSaved_.paused = paused;
    offlineSaved_.blackout = blackout;
    offlineSaved_.holdOutput = holdOutput;
    offlineSaved_.quality = qualityMode_;
    offlineSaved_.memory = memoryPolicy_;
    offlineSaved_.beatClock = beatClock_;
    offlineSaved_.graphOptimizer = graphOptimizer_;
    offlineSaved_.plugins = plugins_;
    offlineSaved_.flow = flowSettings_;
    offlineSaved_.person = personSettings_;
    destroyFeedback();
    if (out_.width != options.width || out_.height != options.height) {
        if (!createTargets(options.width, options.height)) {
            const PictureSize size = pictureSizeOf(offlineSaved_.resolution);
            createTargets(size.width, size.height);
            error = "The graphics card could not make pictures of this size";
            return false;
        }
    }
    comp = show;
    normalizeDecks(comp);
    comp.bpm = std::clamp(comp.bpm, 40.0f, 240.0f);
    comp.resolution = offlineSaved_.comp.resolution;
    for (int l = 0; l < kLayerCount; ++l) {
        Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (layer.activeColumn < 0 || layer.activeColumn >= kColumnCount || layer.cells[static_cast<size_t>(layer.activeColumn)] < 0) {
            layer.activeColumn = -1;
        }
    }
    paused = false;
    blackout = false;
    holdOutput = false;
    qualityMode_ = QualityFull;
    memoryPolicy_ = MemoryPolicy{};
    effectiveBudget_ = 0;
    plugins_ = nullptr;
    setFlowSettings(flow::Settings{});
    setPersonSettings(person::Settings{});
    setDmxStrip(false, StripShape{}, nullptr);
    offline_ = true;
    offlineWallStart_ = std::chrono::system_clock::now();
    offlineAlpha_ = options.alpha;
    offlineWaits_ = 0;
    offlineTimeouts_ = 0;
    offlineSkippedLive_ = 0;
    for (std::unique_ptr<MediaPlayer>& player : media_) {
        if (player) {
            player->setExactFrames(true);
        }
    }
    for (std::unique_ptr<GeneratorPlayer>& generator : generators_) {
        if (generator) {
            generator->setExact(true);
        }
    }
    offlineStart_ = std::max(options.startSeconds, 0.0);
    offlineCold(offlineStart_);
    return true;
}

void Engine::restartOffline() {
    if (offline_) {
        offlineCold(offlineStart_);
    }
}

void Engine::settleOffline(int frames) {
    if (!offline_) {
        return;
    }
    for (int i = 0; i < std::max(frames, 0); ++i) {
        update(0.0);
        render();
    }
    offlineCold(offlineStart_);
}

void Engine::endOffline() {
    if (!offline_) {
        return;
    }
    offline_ = false;
    offlineAlpha_ = false;
    for (std::unique_ptr<MediaPlayer>& player : media_) {
        if (player) {
            player->setExactFrames(false);
        }
    }
    for (std::unique_ptr<GeneratorPlayer>& generator : generators_) {
        if (generator) {
            generator->setExact(false);
        }
    }
    qualityMode_ = offlineSaved_.quality;
    memoryPolicy_ = offlineSaved_.memory;
    graphOptimizer_ = offlineSaved_.graphOptimizer;
    plugins_ = offlineSaved_.plugins;
    setFlowSettings(offlineSaved_.flow);
    setPersonSettings(offlineSaved_.person);
    destroyFeedback();
    const PictureSize size = pictureSizeOf(offlineSaved_.resolution);
    if (out_.width != size.width || out_.height != size.height) {
        createTargets(size.width, size.height);
    }
    comp = offlineSaved_.comp;
    paused = offlineSaved_.paused;
    blackout = offlineSaved_.blackout;
    holdOutput = offlineSaved_.holdOutput;
    offlineCold(0.0);
    beatClock_ = offlineSaved_.beatClock;
    beat_ = beatClock_.beat();
    lastCompBpm_ = static_cast<double>(comp.bpm);
    lastClockBpm_ = beatClock_.bpm();
    clockStarted_ = true;
    offlineSaved_ = OfflineSaved{};
}

}
