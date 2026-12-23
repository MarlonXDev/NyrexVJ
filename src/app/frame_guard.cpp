#include "app/frame_guard.hpp"

#include "render/clip_library.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr float kHidden = 0.01f;

bool clipMoves(const Layer& layer, int clip) {
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
        return false;
    }
    if (std::abs(layer.speed) <= 0.001f) {
        return false;
    }
    switch (library[static_cast<size_t>(clip)].kind) {
    case ClipKind::Shader:
    case ClipKind::ShaderFile:
    case ClipKind::NdiSource:
    case ClipKind::CameraSource:
    case ClipKind::StreamSource:
    case ClipKind::SpoutSource:
    case ClipKind::PluginSource:
    case ClipKind::ParticleClip:
    case ClipKind::RouteSource:
        return true;
    case ClipKind::VideoFile: {
        const size_t column = static_cast<size_t>(std::clamp(layer.activeColumn, 0, kColumnCount - 1));
        const LoopMode loop = layer.playback[column].loop;
        return loop == LoopMode::Loop || loop == LoopMode::PingPong;
    }
    default:
        return false;
    }
}

}

WatchContext frameWatchContext(const Engine& engine) {
    WatchContext context;
    context.blackout = engine.blackout || engine.holdOutput;
    context.paused = engine.paused;
    context.clockSeconds = std::max(engine.time(), 0.0);
    context.masterDark = engine.comp.master.level <= kHidden || engine.comp.master.mix <= kHidden;
    bool anySolo = false;
    for (const Layer& layer : engine.comp.layers) {
        anySolo = anySolo || layer.solo;
    }
    bool shows = false;
    bool moves = false;
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = engine.comp.layers[static_cast<size_t>(l)];
        if (!engine.layerLive(l) || layer.bypass || layer.opacity <= kHidden || layer.mix <= kHidden || (anySolo && !layer.solo)) {
            continue;
        }
        shows = true;
        if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount && clipMoves(layer, layer.cells[static_cast<size_t>(layer.activeColumn)])) {
            moves = true;
        }
    }
    context.nothingShows = !shows;
    context.motionExpected = moves;
    return context;
}

double FrameGuard::now() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - epoch_).count();
}

bool FrameGuard::start(const FrameWatchParams& params, bool useWatchdog, StallWatchdog::Notice onStall) {
    stop();
    params_ = params;
    watch_ = FrameWatch(params);
    contexts_.clear();
    lastCapture_ = -1.0;
    epoch_ = std::chrono::steady_clock::now();
    if (!probe_.init()) {
        return false;
    }
    active_ = true;
    useWatchdog_ = useWatchdog;
    if (useWatchdog_) {
        watchdog_.start(std::max(params.freezeSeconds * 0.5, params.stallSeconds), 0.1, std::move(onStall));
    }
    return true;
}

void FrameGuard::stop() {
    watchdog_.stop();
    if (probe_.ready()) {
        probe_.release();
    }
    active_ = false;
}

void FrameGuard::afterRender(const Engine& engine) {
    if (!active_) {
        return;
    }
    const double stamp = now();
    if (useWatchdog_) {
        watchdog_.beat();
    }
    if (engine.restingUnderCover() || engine.holdingForNewShow()) {
        rebase();
        return;
    }
    if (lastCapture_ < 0.0 || stamp - lastCapture_ >= params_.intervalSeconds) {
        if (probe_.capture(engine.livePicture(), stamp)) {
            contexts_.emplace_back(stamp, frameWatchContext(engine));
        }
        lastCapture_ = stamp;
    }
    ProbeFrame frame;
    double captured = 0.0;
    while (probe_.collect(frame, captured)) {
        while (!contexts_.empty() && contexts_.front().first < captured) {
            contexts_.pop_front();
        }
        WatchContext context;
        if (!contexts_.empty() && contexts_.front().first == captured) {
            context = contexts_.front().second;
            contexts_.pop_front();
        }
        watch_.feed(captured, frame, context);
    }
}

void FrameGuard::rebase() {
    if (active_) {
        watch_.rebase(now());
        contexts_.clear();
    }
}

void FrameGuard::finish() {
    if (active_) {
        watch_.finish(now());
    }
}

nlohmann::json FrameGuard::json() const {
    nlohmann::json item = frameWatchJson(watch_.report(), params_);
    const FrameSummary cost = probe_.cost().summary();
    item["probe"] = {{"columns", kProbeColumns}, {"rows", kProbeRows}, {"captures", probe_.captures()}, {"collected", probe_.collected()}, {"skipped", probe_.skipped()}, {"costMs", {{"count", cost.count}, {"avg", cost.avg}, {"min", cost.min}, {"p50", cost.p50}, {"p95", cost.p95}, {"p99", cost.p99}, {"max", cost.max}}}};
    item["watchdogAlarms"] = watchdog_.alarms();
    return item;
}

}
