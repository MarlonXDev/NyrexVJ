#include "render/engine.hpp"

#include "render/clip_library.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

double Engine::layerRate(int layer) const {
    return layer >= 0 && layer < kLayerCount ? static_cast<double>(std::max(effective_[static_cast<size_t>(layer)].speed, 0.0f)) * std::fabs(static_cast<double>(globalClipRate(comp))) : 1.0;
}

bool Engine::layerDriven(int layer) const {
    return layer >= 0 && layer < kLayerCount && drives_[static_cast<size_t>(layer)].on;
}

bool Engine::layerHeld(int layer) const {
    return layer >= 0 && layer < kLayerCount && heldLayers_[static_cast<size_t>(layer)];
}

void Engine::startMedia(int layer) {
    const size_t li = static_cast<size_t>(layer);
    const Layer& source = comp.layers[li];
    if (source.activeColumn < 0 || source.activeColumn >= kColumnCount) {
        return;
    }
    const int clip = source.cells[static_cast<size_t>(source.activeColumn)];
    MediaPlayer* player = mediaPlayer(clip);
    const double clock = layerClock_[li];
    if (player != nullptr && (!drawnInLayer(clip) || player->state() != MediaState::Ready || player->lastClock() <= clock)) {
        player->jumpTo(clock, clock * beatClock_.bpm() / 60.0, beat_);
    }
}

void Engine::driveLayer(int layer, const LayerDrive& drive) {
    if (layer < 0 || layer >= kLayerCount || !std::isfinite(drive.seconds) || !std::isfinite(drive.step) || !std::isfinite(drive.from)) {
        return;
    }
    DriveState& state = drives_[static_cast<size_t>(layer)];
    const bool jump = drive.jump || (state.on && state.drive.jump);
    state.drive = drive;
    state.drive.jump = jump;
    state.on = true;
    state.once = false;
}

void Engine::startLayerAt(int layer, double seconds) {
    if (layer < 0 || layer >= kLayerCount || !std::isfinite(seconds)) {
        return;
    }
    DriveState& state = drives_[static_cast<size_t>(layer)];
    state.drive = LayerDrive{std::max(seconds, 0.0), 0.0, true, false, layerClock_[static_cast<size_t>(layer)], true};
    state.on = true;
    state.once = true;
}

bool Engine::takeDrive(int layer, double step) {
    const size_t li = static_cast<size_t>(layer);
    DriveState& state = drives_[li];
    const Layer& source = comp.layers[li];
    MediaPlayer* player = source.activeColumn >= 0 && source.activeColumn < kColumnCount ? mediaPlayer(source.cells[static_cast<size_t>(source.activeColumn)]) : nullptr;
    const double beatsPerSecond = beatClock_.bpm() / 60.0;
    const double before = drivenBeats_[li];
    drivenBeats_[li] = -1.0;
    heldLayers_[li] = false;
    if (!state.on) {
        if (before >= 0.0 && player != nullptr) {
            player->rebase(beat_ - step * beatsPerSecond);
        }
        return false;
    }
    state.on = false;
    const LayerDrive& drive = state.drive;
    if (drive.pilot && !state.once && source.faderStop && source.opacity <= 0.001f) {
        drivenBeats_[li] = before;
        heldLayers_[li] = true;
        return true;
    }
    const double rate = layerRate(layer);
    const bool places = state.once || drive.jump || before < 0.0;
    double beats = drive.seconds * beatsPerSecond;
    if (places) {
        layerClock_[li] = drive.from + drive.seconds * rate;
    } else {
        beats = before + drive.step * beatsPerSecond;
        layerClock_[li] += drive.step * rate;
    }
    layerStartBeat_[li] = beat_ - beats;
    if (!state.once) {
        drivenBeats_[li] = beats;
        heldLayers_[li] = drive.held;
    }
    if (places && player != nullptr) {
        const double base = state.once ? beat_ : beats;
        if (drive.jump && drive.from <= 0.0) {
            player->jumpTo(layerClock_[li], beats, base);
        } else {
            player->rebase(base);
        }
    }
    return true;
}

void Engine::warmClip(int clip, double seconds) {
    if (clip < 0 || clip >= static_cast<int>(clips_.size())) {
        return;
    }
    for (const Layer& layer : comp.layers) {
        if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount && layer.cells[static_cast<size_t>(layer.activeColumn)] == clip) {
            return;
        }
    }
    const auto shared = sharedMedia_.find(clip);
    if (shared != sharedMedia_.end() && shared->second + 2 >= frameId_) {
        return;
    }
    const size_t index = static_cast<size_t>(clip);
    if (!isMediaClip(clip)) {
        const ClipDef& def = clipLibrary()[index];
        if (!def.isLive() && !def.isAudio() && !def.isRoute()) {
            ensureClip(index);
        }
        return;
    }
    MediaPlayer& player = *media_[index];
    player.touch();
    if (player.poll(false) == MediaState::Ready && player.isVideo()) {
        const double beats = seconds * beatClock_.bpm() / 60.0;
        player.jumpTo(seconds, beats, beats);
        player.prepare(ClipPlayback{});
    }
}

}
