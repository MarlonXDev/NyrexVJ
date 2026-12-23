#include "app/clip_audio_system.hpp"
#include "app/audio_plugin_sync.hpp"

#include "audio/clip_audio_source.hpp"
#include "core/log.hpp"
#include "render/clip_library.hpp"
#include "render/engine.hpp"
#include "render/media_player.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace nvj {

namespace {

constexpr double kClosingSeconds = 2.0;

}

void ClipAudioSystem::keepOutput(ClipAudioDriver& driver, const std::string& device, int channel, const char* label, double now) {
    const std::string before = driver.outputMessage();
    driver.keepOutput({device, channelsForOutput(channel), channel - 1}, now);
    if (!driver.outputMessage().empty() && driver.outputMessage() != before) {
        logLine(std::string(label) + ": " + driver.outputMessage());
    }
}

void ClipAudioSystem::start(const ClipAudioConfig& config, double now) {
    device_ = config.device;
    channel_ = normalizedOutputChannel(config.channel);
    if (config.device == simulatedId()) {
        if (driver_.outputBusy()) {
            return;
        }
        driver_.startOutputManual();
        lastClock_ = -1.0;
    } else {
        keepOutput(driver_, device_, channel_, "Clip sound output", now);
        if (!driver_.outputRunning()) {
            return;
        }
    }
    driver_.startThread();
    running_ = true;
}

void ClipAudioSystem::leave(std::unique_ptr<ClipAudioDriver> driver) {
    const std::array<LayerAudioRequest, kClipAudioLayers> none;
    driver->update(0.0, none);
    driver->stopThread();
    driver->feeder().pump();
    driver->closeOutput();
    leaving_.push_back(std::move(driver));
}

void ClipAudioSystem::dropClosedDrivers() {
    std::erase_if(leaving_, [](const std::unique_ptr<ClipAudioDriver>& driver) { return !driver->outputBusy(); });
}

void ClipAudioSystem::stopCue() {
    if (cue_) {
        leave(std::move(cue_));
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
        cue_ = std::make_unique<ClipAudioDriver>();
        cue_->startThread();
        cueDevice_ = config.cueDevice;
        cueMessage_.clear();
    }
    keepOutput(*cue_, cueDevice_, 1, "Cue sound output", now);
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
        leave(std::move(extra.driver));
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
    const ClipAudioDriver* driver = extraDriver(output);
    return driver != nullptr ? driver->outputMessage() : none;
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
            continue;
        }
        if (extra.driver && (extra.device != wanted.device || extra.channel != wanted.channel)) {
            stopExtra(k);
        }
        const bool simulated = wanted.device == simulatedId();
        if (!extra.driver) {
            extra.driver = std::make_unique<ClipAudioDriver>();
            extra.device = wanted.device;
            extra.channel = wanted.channel;
            extra.lastClock = -1.0;
            if (simulated) {
                extra.driver->startOutputManual();
            }
            extra.driver->startThread();
        }
        if (!simulated) {
            keepOutput(*extra.driver, extra.device, extra.channel, "Extra sound output", now);
        }
        bool any = false;
        for (size_t l = 0; l < routes.size(); ++l) {
            any = any || effectiveAudioRoute(routes[l], routeUse_) == output;
        }
        extra.driver->setMix(routedAudioMix(mix, routes, routeUse_, output, &wanted));
        extra.driver->setOffsetSeconds(static_cast<double>(config.offsetMs) * 0.001);
        if (simulated) {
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

void ClipAudioSystem::updateTransition(const TransitionSound& sound) {
    driver_.setTransition(transitionRequest(sound), sound.gainDb);
}

void ClipAudioSystem::stop() {
    for (int k = 0; k < kExtraAudioOutputs; ++k) {
        stopExtra(k);
    }
    stopCue();
    std::array<LayerAudioRequest, kClipAudioLayers> none;
    updateTransition({});
    driver_.update(0.0, none);
    driver_.stopThread();
    driver_.feeder().pump();
    driver_.closeOutput();
    for (ClipAudioLayerInfo& info : info_) {
        info = ClipAudioLayerInfo{};
    }
    heads_.reset();
    running_ = false;
}

void ClipAudioSystem::shutdown() {
    if (running_) {
        stop();
    } else {
        driver_.closeOutput();
    }
    double patience = driver_.waitForOutput(kClosingSeconds) ? kClosingSeconds : 0.0;
    std::erase_if(leaving_, [&](const std::unique_ptr<ClipAudioDriver>& driver) {
        const bool closed = driver->waitForOutput(patience);
        patience = closed ? patience : 0.0;
        return closed;
    });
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
    static std::uint32_t showLoaded = 0;
    const bool otherShow = std::exchange(showLoaded, comp.order.epoch) != comp.order.epoch;
    audioplug::Host& host = audioplug::Host::instance();
    for (int bus = 0; bus < kAudioFxBuses; ++bus) {
        const size_t index = static_cast<size_t>(bus);
        const AudioPluginSlot& slot = comp.audioPlugins[index];
        const std::string wanted = host.enabled() ? slot.plugin : std::string();
        std::string& applied = appliedPluginKeys()[index];
        if (wanted != applied || (otherShow && !wanted.empty())) {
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

void followAudioPlugins(const std::vector<int>& layers, ClipAudioMixer& mixer) {
    struct Strip {
        int to = -1;
        std::shared_ptr<audioplug::Instance> instance;
        std::string key;
        std::string error;
    };
    std::vector<Strip> moved;
    for (int l = 0; l < kAudioFxLayerBuses && l < static_cast<int>(layers.size()); ++l) {
        const int bus = kAudioFxLayerBusBase + l;
        const size_t index = static_cast<size_t>(bus);
        if (layers[static_cast<size_t>(l)] == l || appliedPluginKeys()[index].empty()) {
            continue;
        }
        moved.push_back({layers[static_cast<size_t>(l)], mixer.plugin(bus), std::exchange(appliedPluginKeys()[index], std::string()), std::exchange(pluginErrors()[index], std::string())});
        mixer.setPlugin(bus, nullptr);
    }
    for (Strip& strip : moved) {
        if (strip.to < 0 || strip.to >= kAudioFxLayerBuses) {
            continue;
        }
        const int bus = kAudioFxLayerBusBase + strip.to;
        const size_t index = static_cast<size_t>(bus);
        mixer.setPlugin(bus, std::move(strip.instance));
        appliedPluginKeys()[index] = std::move(strip.key);
        pluginErrors()[index] = std::move(strip.error);
    }
}

void ClipAudioSystem::update(Engine& engine, const Composition& comp, const ClipAudioConfig& config, double now) {
    dropClosedDrivers();
    syncAudioPlugins(comp, driver_.mixer(), running_ || driver_.outputBusy() || driver_.outputRunning());
    const bool wanted = config.enabled && !engine.offline();
    if (!wanted || config.device != device_ || normalizedOutputChannel(config.channel) != channel_) {
        if (running_) {
            stop();
        } else {
            driver_.closeOutput();
        }
    }
    if (!wanted) {
        return;
    }
    if (!running_) {
        start(config, now);
        if (!running_) {
            return;
        }
    } else if (device_ != simulatedId()) {
        keepOutput(driver_, device_, channel_, "Clip sound output", now);
    }

    const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
    AudioRouteTable routes{};
    routeUse_ = AudioRouteUse{};
    routeUse_[0] = true;
    for (int k = 0; k < kExtraAudioOutputs; ++k) {
        routeUse_[static_cast<size_t>(k + 1)] = !sanitisedExtraOutput(config.outputs[static_cast<size_t>(k)]).device.empty();
    }
    for (size_t l = 0; l < routes.size(); ++l) {
        routes[l] = clampedAudioRoute(comp.layers[l].audioOutput);
    }
    const ClipAudioMix fullMix = withMixFaders(comp.audioMix, clipSoundFaders(comp), comp.master.mix);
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
    const double clock = engine.time();
    ClipSoundRequests requests;
    heads_.build(engine, comp, [&](int layer) { return feederFor(layer).status(layer); }, requests, info_);
    double mixMicros = 0.0;
    if (config.device == simulatedId()) {
        if (lastClock_ >= 0.0) {
            const std::chrono::steady_clock::time_point mixBegin = std::chrono::steady_clock::now();
            driver_.renderManual(clock - lastClock_);
            mixMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - mixBegin).count();
        }
        lastClock_ = clock;
    }
    updateTransition(engine.transitionSound());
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
