#include "app/clip_sound_heads.hpp"

#include "render/clip_library.hpp"
#include "render/engine.hpp"
#include "render/media_player.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace nvj {

std::array<float, kClipAudioLayers> clipSoundFaders(const Composition& comp) {
    std::array<float, kClipAudioLayers> faders{};
    for (size_t l = 0; l < faders.size(); ++l) {
        const Layer& layer = comp.layers[l];
        faders[l] = layer.mix;
        if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount && layer.guestOf[static_cast<size_t>(layer.activeColumn)] == Engine::kLooseGuest) {
            faders[l] *= std::clamp(layer.clipOpacity[static_cast<size_t>(layer.activeColumn)], 0.0f, 1.0f);
        }
    }
    return faders;
}

LayerAudioRequest transitionRequest(const TransitionSound& sound) {
    LayerAudioRequest request;
    request.path = sound.path;
    request.wanted = sound.running;
    request.position = sound.position;
    request.rangeOut = sound.length;
    request.nominalSpeed = sound.speed;
    request.finished = sound.position >= sound.length;
    return request;
}

void ClipSoundHeads::reset() {
    heads_.fill(AudioHead{});
}

void ClipSoundHeads::build(Engine& engine, const Composition& comp, const FeedFn& feed, ClipSoundRequests& requests, ClipSoundInfo& info) {
    const std::vector<ClipDef>& clips = clipLibrary();
    const double beat = engine.beat();
    for (int l = 0; l < kClipAudioLayers; ++l) {
        const size_t li = static_cast<size_t>(l);
        const Layer& layer = comp.layers[li];
        LayerAudioRequest& request = requests[li];
        ClipAudioLayerInfo& about = info[li];
        AudioHead& audio = heads_[li];
        const int column = layer.activeColumn;
        const int clip = column >= 0 && column < kColumnCount ? layer.cells[static_cast<size_t>(column)] : -1;
        about.clip = clip;
        about.audio = false;
        about.video = false;
        about.note.clear();
        if (clip < 0 || static_cast<size_t>(clip) >= clips.size()) {
            audio = AudioHead{};
            continue;
        }
        const ClipDef& def = clips[static_cast<size_t>(clip)];
        about.name = def.name;
        float stretch = 1.0f;
        request.group = std::clamp(layer.group, 0, kClipAudioGroups);
        const ClipPlayback& playback = layer.playback[static_cast<size_t>(column)];
        const bool visible = !layer.bypass && !layer.transport[static_cast<size_t>(column)].muteAudio;
        const int attached = layer.cellAudio[static_cast<size_t>(column)];
        const ClipDef* companion = attached >= 0 && static_cast<size_t>(attached) < clips.size() && clips[static_cast<size_t>(attached)].kind == ClipKind::AudioFile && !clips[static_cast<size_t>(attached)].path.empty() ? &clips[static_cast<size_t>(attached)] : nullptr;
        if (def.kind == ClipKind::VideoFile && !def.path.empty() && companion == nullptr) {
            about.video = true;
            request.path = def.path;
            audio = AudioHead{};
            const MediaPlayer* player = engine.mediaPlayer(clip);
            if (player != nullptr && player->state() == MediaState::Ready && player->controllable()) {
                const Playhead& head = player->playhead();
                request.wanted = visible;
                request.position = head.position();
                request.rangeIn = head.in();
                request.rangeOut = head.out();
                request.reverse = head.reverse();
                request.paused = head.paused() || engine.layerHeld(l);
                request.finished = head.finished();
                request.loops = head.playback().loop == LoopMode::Loop;
                request.passes = head.passes();
                request.nominalSpeed = std::max(std::fabs(static_cast<double>(head.playback().speed)) * engine.layerRate(l), 0.001);
            }
        } else if (companion != nullptr || (def.kind == ClipKind::AudioFile && !def.path.empty())) {
            about.audio = true;
            about.video = companion != nullptr;
            request.path = companion != nullptr ? companion->path : def.path;
            const int soundKey = companion != nullptr ? attached : clip;
            const FeedStatus fed = feed(l);
            const bool opened = fed.open && fed.duration > 0.0 && fed.path == request.path;
            if (audio.clip != soundKey || audio.column != column) {
                audio = AudioHead{};
                audio.clip = soundKey;
                audio.column = column;
            }
            if (companion != nullptr && opened) {
                const MediaPlayer* picture = engine.mediaPlayer(clip);
                const double pictureSeconds = picture != nullptr && picture->state() == MediaState::Ready ? picture->videoInfo().duration : 0.0;
                if (pictureSeconds > 0.0) {
                    stretch = static_cast<float>(std::clamp(pictureSeconds / fed.duration, 0.1, 10.0));
                }
            }
            if (opened) {
                const double layerClock = engine.layerClock(l);
                audio.head.configure(playback, fed.duration, 1.0 / 30.0);
                if (!audio.started) {
                    audio.head.restart();
                    audio.head.advance(layerClock, 0.0);
                    audio.started = true;
                } else if (layerClock < audio.lastClock - 1.0e-6) {
                    audio.head.restart();
                    audio.head.advance(layerClock, 0.0);
                } else {
                    audio.head.advance(layerClock - audio.lastClock, beat - audio.lastBeat);
                }
                audio.lastClock = layerClock;
                audio.lastBeat = beat;
                const Playhead& head = audio.head;
                request.wanted = visible;
                request.position = head.position();
                request.rangeIn = head.in();
                request.rangeOut = head.out();
                request.reverse = head.reverse();
                request.paused = head.paused() || engine.layerHeld(l);
                request.finished = head.finished();
                request.loops = head.playback().loop == LoopMode::Loop;
                request.passes = head.passes();
                request.nominalSpeed = std::max(std::fabs(static_cast<double>(head.playback().speed)) * engine.layerRate(l), 0.001);
            } else {
                audio.lastBeat = beat;
            }
        } else {
            audio = AudioHead{};
        }
        engine.setMediaStretch(l, stretch);
        const FeedStatus fed = feed(l);
        if (fed.failed && fed.path == request.path) {
            about.note = fed.error;
        }
    }
}

}
