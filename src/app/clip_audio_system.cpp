#include "app/clip_audio_system.hpp"
#include "app/audio_plugin_sync.hpp"

#include "audio/clip_audio_source.hpp"
#include "core/log.hpp"
#include "render/clip_library.hpp"
#include "render/engine.hpp"
#include "render/media_player.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

namespace nvj {

void ClipAudioSystem::start(const ClipAudioConfig& config, double now) {
    device_ = config.device;
    channel_ = normalizedOutputChannel(config.channel);
    message_.clear();
    if (config.device == simulatedId()) {
        driver_.startOutputManual();
        lastClock_ = -1.0;
        driver_.startThread();
        running_ = true;
        return;
    }
    channel_ = normalizedOutputChannel(config.channel);
    std::string error;
    if (!driver_.startOutput(config.device, error, channelsForOutput(channel_), channel_ - 1)) {
        message_ = error;
        retryAt_ = now + 5.0;
        logLine("Clip sound output: " + error);
        return;
    }
    driver_.startThread();
    running_ = true;
}

void ClipAudioSystem::stopCue() {
    if (cue_) {
        std::array<LayerAudioRequest, kClipAudioLayers> none;
        cue_->update(0.0, none);
        cue_->stopThread();
        cue_->feeder().pump();
        cue_->stopOutput();
        cue_.reset();
    }
    cueDevice_.clear();
}

void ClipAudioSystem::updateCue(const ClipAudioConfig& config, const Composition& comp, const std::array<LayerAudioRequest, kClipAudioLayers>& requests, double clock, double now) {
    bool any = false;
    for (int l = 0; l < kClipAudioLayers; ++l) {
        any = any || comp.layers[static_cast<size_t>(l)].cue;
    }
    if (config.cueDevice.empty() || config.device == simulatedId() || config.cueDevice == config.device) {
        if (cue_) {
            stopCue();
        }
        cueMessage_ = !config.cueDevice.empty() && config.cueDevice == config.device ? "The cue output is the same device as the clip sound output" : std::string();
        return;
    }
    if (cue_ && cueDevice_ != config.cueDevice) {
        stopCue();
    }
    if (!cue_) {
        if (now < cueRetryAt_) {
            return;
        }
        cue_ = std::make_unique<ClipAudioDriver>();
        std::string error;
        if (!cue_->startOutput(config.cueDevice, error)) {
            cue_.reset();
            cueMessage_ = error;
            cueRetryAt_ = now + 5.0;
            logLine("Cue sound output: " + error);
            return;
        }
        cue_->startThread();
        cueDevice_ = config.cueDevice;
        cueMessage_.clear();
    }
    std::array<LayerAudioRequest, kClipAudioLayers> cued = requests;
    for (int l = 0; l < kClipAudioLayers; ++l) {
        LayerAudioRequest& request = cued[static_cast<size_t>(l)];
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        request.wanted = layer.cue && request.wanted && !request.path.empty();
        request.group = 0;
    }
    if (!any) {
        cued = {};
    }
    cue_->setMix(ClipAudioMix{});
    cue_->setOffsetSeconds(static_cast<double>(config.offsetMs) * 0.001);
    cue_->update(clock, cued);
}

void ClipAudioSystem::stopExtra(int output) {
    ExtraOutput& extra = extras_[static_cast<size_t>(output)];
    if (extra.driver) {
        std::array<LayerAudioRequest, kClipAudioLayers> none;
        extra.driver->update(0.0, none);
        extra.driver->stopThread();
        extra.driver->feeder().pump();
        extra.driver->stopOutput();
        extra.driver.reset();
    }
    extra.device.clear();
    extra.lastClock = -1.0;
}

bool ClipAudioSystem::extraRunning(int output) const {
    if (output < 0 || output >= kExtraAudioOutputs) {
        return false;
    }
    const ExtraOutput& extra = extras_[static_cast<size_t>(output)];
    return extra.driver != nullptr && extra.driver->outputRunning();
}

const std::string& ClipAudioSystem::extraMessage(int output) const {
    static const std::string none;
    return output >= 0 && output < kExtraAudioOutputs ? extras_[static_cast<size_t>(output)].message : none;
}

std::string ClipAudioSystem::extraDescription(int output) const {
    const ClipAudioDriver* driver = extraDriver(output);
    return driver != nullptr ? driver->outputDescription() : std::string();
}

const ClipAudioDriver* ClipAudioSystem::extraDriver(int output) const {
    return output >= 0 && output < kExtraAudioOutputs ? extras_[static_cast<size_t>(output)].driver.get() : nullptr;
}

void ClipAudioSystem::updateExtras(const ClipAudioConfig& config, const Composition& comp, const ClipAudioMix& mix, const std::array<LayerAudioRequest, kClipAudioLayers>& requests, const AudioRouteTable& routes, double clock, double now) {
    for (int k = 0; k < kExtraAudioOutputs; ++k) {
        const size_t index = static_cast<size_t>(k);
        const int output = k + 1;
        const ExtraAudioOutputConfig wanted = sanitisedExtraOutput(config.outputs[index]);
        ExtraOutput& extra = extras_[index];
        if (wanted.device.empty()) {
            stopExtra(k);
            extra.message.clear();
            continue;
        }
        if (extra.driver && (extra.device != wanted.device || extra.channel != wanted.channel)) {
            stopExtra(k);
        }
        if (!extra.driver) {
            if (now < extra.retryAt) {
                continue;
            }
            std::unique_ptr<ClipAudioDriver> driver = std::make_unique<ClipAudioDriver>();
            if (wanted.device == simulatedId()) {
                driver->startOutputManual();
            } else {
                std::string error;
                if (!driver->startOutput(wanted.device, error, channelsForOutput(wanted.channel), wanted.channel - 1)) {
                    extra.message = error;
                    extra.retryAt = now + 5.0;
                    logLine("Sound output " + std::to_string(output + 1) + ": " + error);
                    continue;
                }
            }
            driver->startThread();
            extra.driver = std::move(driver);
            extra.device = wanted.device;
            extra.channel = wanted.channel;
            extra.message.clear();
            extra.lastClock = -1.0;
        }
        bool any = false;
        for (size_t l = 0; l < routes.size(); ++l) {
            any = any || effectiveAudioRoute(routes[l], routeUse_) == output;
        }
        extra.driver->setMix(routedAudioMix(mix, routes, routeUse_, output, &wanted));
        extra.driver->setOffsetSeconds(static_cast<double>(config.offsetMs) * 0.001);
        if (extra.device == simulatedId()) {
            if (extra.lastClock >= 0.0) {
                extra.driver->renderManual(clock - extra.lastClock);
            }
            extra.lastClock = clock;
        }
        std::array<LayerAudioRequest, kClipAudioLayers> routed;
        if (any) {
            routed = routedAudioRequests(requests, routes, routeUse_, output);
        }
        extra.driver->update(clock, routed);
    }
    (void)comp;
}

void ClipAudioSystem::stop() {
    for (int k = 0; k < kExtraAudioOutputs; ++k) {
        stopExtra(k);
    }
    stopCue();
    std::array<LayerAudioRequest, kClipAudioLayers> none;
    driver_.update(0.0, none);
    driver_.stopThread();
    driver_.feeder().pump();
    driver_.stopOutput();
    for (ClipAudioLayerInfo& info : info_) {
        info = ClipAudioLayerInfo{};
    }
    for (AudioHead& head : heads_) {
        head = AudioHead{};
    }
    running_ = false;
}

void ClipAudioSystem::shutdown() {
    if (running_) {
        stop();
    }
}

namespace {

std::array<std::string, kAudioFxBuses>& appliedPluginKeys() {
    static std::array<std::string, kAudioFxBuses> keys;
    return keys;
}

std::array<std::string, kAudioFxBuses>& pluginErrors() {
    static std::array<std::string, kAudioFxBuses> errors;
    return errors;
}

}

const std::string& audioPluginError(int bus) {
    static const std::string none;
    return bus >= 0 && bus < kAudioFxBuses ? pluginErrors()[static_cast<size_t>(bus)] : none;
}

std::string& audioPluginMessage() {
    static std::string message;
    return message;
}

void syncAudioPlugins(const Composition& comp, ClipAudioMixer& mixer, bool running) {
    audioplug::Host& host = audioplug::Host::instance();
    for (int bus = 0; bus < kAudioFxBuses; ++bus) {
        const size_t index = static_cast<size_t>(bus);
        const AudioPluginSlot& slot = comp.audioPlugins[index];
        const std::string wanted = host.enabled() ? slot.plugin : std::string();
        std::string& applied = appliedPluginKeys()[index];
        if (wanted != applied) {
            applied = wanted;
            pluginErrors()[index].clear();
            std::shared_ptr<audioplug::Instance> instance;
            if (!wanted.empty()) {
                std::string error;
                instance = host.create(wanted, mixer.rate(), error);
                if (!instance) {
                    pluginErrors()[index] = error;
                } else if (!slot.state.empty() && !instance->loadState(slot.state)) {
                    pluginErrors()[index] = "The saved settings of the audio plugin could not be loaded";
                }
            }
            mixer.setPlugin(bus, instance);
        }
        if (std::shared_ptr<audioplug::Instance> instance = mixer.plugin(bus)) {
            instance->setBypass(slot.bypass);
            if (instance->failed() && pluginErrors()[index].empty()) {
                pluginErrors()[index] = "The audio plugin stopped with an error and is skipped";
            }
        }
    }
    mixer.collectRetiredPlugins(!running);
}

void ClipAudioSystem::update(Engine& engine, const Composition& comp, const ClipAudioConfig& config, double now) {
    syncAudioPlugins(comp, driver_.mixer(), running_);
    if (!config.enabled || engine.offline()) {
        if (running_) {
            stop();
        }
        message_.clear();
        return;
    }
    if (running_ && (config.device != device_ || normalizedOutputChannel(config.channel) != channel_)) {
        stop();
    }
    if (!running_) {
        if (now < retryAt_ && config.device == device_) {
            return;
        }
        start(config, now);
        if (!running_) {
            return;
        }
    }

    const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
    std::array<float, kClipAudioLayers> layerMix{};
    for (size_t i = 0; i < layerMix.size(); ++i) {
        layerMix[i] = comp.layers[i].mix;
    }
    AudioRouteTable routes{};
    routeUse_ = AudioRouteUse{};
    routeUse_[0] = true;
    for (int k = 0; k < kExtraAudioOutputs; ++k) {
        routeUse_[static_cast<size_t>(k + 1)] = !sanitisedExtraOutput(config.outputs[static_cast<size_t>(k)]).device.empty();
    }
    for (size_t l = 0; l < routes.size(); ++l) {
        routes[l] = clampedAudioRoute(comp.layers[l].audioOutput);
    }
    const ClipAudioMix fullMix = withMixFaders(comp.audioMix, layerMix, comp.master.mix);
    driver_.setMix(routedAudioMix(fullMix, routes, routeUse_, 0, nullptr));
    driver_.setOffsetSeconds(static_cast<double>(config.offsetMs) * 0.001);
    if (config.metronome && driver_.outputRunning()) {
        const double bpm = std::clamp(static_cast<double>(comp.bpm), 20.0, 400.0);
        const double secondsPerBeat = 60.0 / bpm;
        const double nowBeat = engine.beat();
        const double lead = driver_.outputLatency() + driver_.mixer().latencySeconds() - static_cast<double>(config.offsetMs) * 0.001;
        double target = std::floor(nowBeat) + 1.0;
        while ((target - nowBeat) * secondsPerBeat < lead) {
            target += 1.0;
        }
        const double rate = static_cast<double>(driver_.mixer().rate());
        const double ahead = ((target - nowBeat) * secondsPerBeat - lead) * rate;
        const std::uint64_t frame = driver_.mixer().audioClockFrames() + static_cast<std::uint64_t>(std::max(ahead, 0.0));
        const int bar = std::max(comp.beatsPerBar, 1);
        const bool accent = static_cast<long long>(target) % bar == 0;
        const long long key = static_cast<long long>(target);
        if (key != metronomeBeat_) {
            metronomeBeat_ = key;
            driver_.mixer().setClick(frame, accent, config.metronomeVolume);
        }
    } else {
        metronomeBeat_ = -1;
    }
    const auto feederFor = [&](int layer) -> ClipAudioFeeder& {
        const int route = effectiveAudioRoute(routes[static_cast<size_t>(layer)], routeUse_);
        if (route > 0 && extras_[static_cast<size_t>(route - 1)].driver) {
            return extras_[static_cast<size_t>(route - 1)].driver->feeder();
        }
        return driver_.feeder();
    };
    const std::vector<ClipDef>& clips = clipLibrary();
    const double clock = engine.time();
    const double beat = engine.beat();
    std::array<LayerAudioRequest, kClipAudioLayers> requests;
    for (int l = 0; l < kClipAudioLayers; ++l) {
        const size_t li = static_cast<size_t>(l);
        const Layer& layer = comp.layers[li];
        LayerAudioRequest& request = requests[li];
        ClipAudioLayerInfo& info = info_[li];
        AudioHead& audio = heads_[li];
        const int column = layer.activeColumn;
        const int clip = column >= 0 && column < kColumnCount ? layer.cells[static_cast<size_t>(column)] : -1;
        info.clip = clip;
        info.audio = false;
        info.video = false;
        info.note.clear();
        if (clip < 0 || static_cast<size_t>(clip) >= clips.size()) {
            audio = AudioHead{};
            continue;
        }
        const ClipDef& def = clips[static_cast<size_t>(clip)];
        info.name = def.name;
        float stretch = 1.0f;
        request.group = std::clamp(layer.group, 0, kClipAudioGroups);
        const ClipPlayback& playback = layer.playback[static_cast<size_t>(column)];
        const bool visible = !layer.bypass && !layer.transport[static_cast<size_t>(column)].muteAudio;
        const int attached = layer.cellAudio[static_cast<size_t>(column)];
        const ClipDef* companion = attached >= 0 && static_cast<size_t>(attached) < clips.size() && clips[static_cast<size_t>(attached)].kind == ClipKind::AudioFile && !clips[static_cast<size_t>(attached)].path.empty() ? &clips[static_cast<size_t>(attached)] : nullptr;
        if (def.kind == ClipKind::VideoFile && !def.path.empty() && companion == nullptr) {
            info.video = true;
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
                request.paused = head.paused();
                request.finished = head.finished();
                request.loops = head.playback().loop == LoopMode::Loop;
                request.passes = head.passes();
                request.nominalSpeed = std::fabs(static_cast<double>(head.playback().speed) * static_cast<double>(std::max(layer.speed, 0.01f)));
            }
        } else if (companion != nullptr || (def.kind == ClipKind::AudioFile && !def.path.empty())) {
            info.audio = true;
            info.video = companion != nullptr;
            request.path = companion != nullptr ? companion->path : def.path;
            const int soundKey = companion != nullptr ? attached : clip;
            const FeedStatus feed = feederFor(l).status(l);
            if (audio.clip != soundKey || audio.column != column) {
                audio = AudioHead{};
                audio.clip = soundKey;
                audio.column = column;
            }
            if (companion != nullptr && feed.open && feed.duration > 0.0) {
                const MediaPlayer* picture = engine.mediaPlayer(clip);
                const double pictureSeconds = picture != nullptr && picture->state() == MediaState::Ready ? picture->videoInfo().duration : 0.0;
                if (pictureSeconds > 0.0) {
                    stretch = static_cast<float>(std::clamp(pictureSeconds / feed.duration, 0.1, 10.0));
                }
            }
            if (feed.open && feed.duration > 0.0) {
                const double layerClock = engine.layerClock(l);
                audio.head.configure(playback, feed.duration, 1.0 / 30.0);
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
                request.paused = head.paused();
                request.finished = head.finished();
                request.loops = head.playback().loop == LoopMode::Loop;
                request.passes = head.passes();
                request.nominalSpeed = std::fabs(static_cast<double>(head.playback().speed) * static_cast<double>(std::max(layer.speed, 0.01f)));
            } else {
                audio.lastBeat = beat;
            }
        } else {
            audio = AudioHead{};
        }
        engine.setMediaStretch(l, stretch);
        const FeedStatus feed = feederFor(l).status(l);
        if (feed.failed) {
            info.note = feed.error;
        }
    }
    double mixMicros = 0.0;
    if (config.device == simulatedId()) {
        if (lastClock_ >= 0.0) {
            const std::chrono::steady_clock::time_point mixBegin = std::chrono::steady_clock::now();
            driver_.renderManual(clock - lastClock_);
            mixMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - mixBegin).count();
        }
        lastClock_ = clock;
    }
    driver_.update(clock, routedAudioRequests(requests, routes, routeUse_, 0));
    updateExtras(config, comp, fullMix, requests, routes, clock, now);
    updateCue(config, comp, requests, clock, now);
    const double micros = std::max(0.0, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count() - mixMicros);
    micros_[microsCount_ % micros_.size()] = static_cast<float>(micros);
    ++microsCount_;
}

ClipAudioCost ClipAudioSystem::cost() const {
    ClipAudioCost result;
    const size_t count = std::min(microsCount_, micros_.size());
    if (count == 0) {
        return result;
    }
    std::vector<float> sorted(micros_.begin(), micros_.begin() + static_cast<std::ptrdiff_t>(count));
    std::sort(sorted.begin(), sorted.end());
    double sum = 0.0;
    for (const float value : sorted) {
        sum += static_cast<double>(value);
    }
    result.samples = count;
    result.averageMicros = sum / static_cast<double>(count);
    result.p95Micros = static_cast<double>(sorted[std::min(count - 1, static_cast<size_t>(static_cast<double>(count) * 0.95))]);
    result.p99Micros = static_cast<double>(sorted[std::min(count - 1, static_cast<size_t>(static_cast<double>(count) * 0.99))]);
    result.maxMicros = static_cast<double>(sorted.back());
    return result;
}

void ClipAudioSystem::clearCost() {
    microsCount_ = 0;
}

}
