#include "audio/clip_audio_mixer.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace nvj {

ClipAudioMixer::ClipAudioMixer() {
    layerBuffer_.assign(kMaxBlock * 2, 0.0f);
    for (std::vector<float>& buffer : groupBuffer_) {
        buffer.assign(kMaxBlock * 2, 0.0f);
    }
    masterBuffer_.assign(kMaxBlock * 2, 0.0f);
    prepare(kClipAudioRate);
}

void ClipAudioMixer::prepare(int rate) {
    rate_ = rate > 0 ? rate : kClipAudioRate;
    for (StripDsp& dsp : layerDsp_) {
        dsp.prepare(rate_);
    }
    for (StripDsp& dsp : groupDsp_) {
        dsp.prepare(rate_);
    }
    masterDsp_.prepare(rate_);
    transitionDsp_.prepare(rate_);
    limiter_.prepare(rate_);
    limiter_.reset();
    for (AudioFxChain& chain : fx_) {
        chain.prepare(rate_);
    }
    fxConfigured_ = false;
    fxPendingCount_ = 0;
    fxBlockCount_ = 0;
    AudioFxEvent discarded;
    while (fxEvents_.pop(discarded)) {
    }
    fxClock_.store(0, std::memory_order_release);
}

bool ClipAudioMixer::scheduleFx(const AudioFxEvent& event) {
    if (!isValidAudioFxEvent(event)) {
        fxRejected_.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    return fxEvents_.push(event);
}

size_t ClipAudioMixer::fxMemoryBytes() const {
    size_t bytes = 0;
    for (const AudioFxChain& chain : fx_) {
        bytes += chain.memoryBytes();
    }
    return bytes;
}

void ClipAudioMixer::applyFxSnapshot(const AudioFxSettings& fx) {
    for (int bus = 0; bus < kAudioFxBuses; ++bus) {
        const size_t index = static_cast<size_t>(bus);
        const AudioFxChainSettings& wanted = fx.bus(bus);
        if (!fxConfigured_) {
            fx_[index].setSettings(wanted, true);
        } else if (wanted != appliedFx_[index]) {
            for (int p = 0; p < kAudioFxParamCount; ++p) {
                const AudioFxParam param = static_cast<AudioFxParam>(p);
                const float value = audioFxParamValue(wanted, param);
                if (value != audioFxParamValue(appliedFx_[index], param)) {
                    fx_[index].setParam(param, value);
                }
            }
        }
        appliedFx_[index] = wanted;
    }
    fxConfigured_ = true;
}

void ClipAudioMixer::collectFxEvents(std::uint64_t blockStart, size_t frames) {
    AudioFxEvent event;
    while (fxPendingCount_ < fxPending_.size() && fxEvents_.pop(event)) {
        size_t at = fxPendingCount_;
        while (at > 0 && fxPending_[at - 1].frame > event.frame) {
            fxPending_[at] = fxPending_[at - 1];
            --at;
        }
        fxPending_[at] = event;
        ++fxPendingCount_;
    }
    const std::uint64_t blockEnd = blockStart + frames;
    fxBlockCount_ = 0;
    unsigned long long late = 0;
    while (fxBlockCount_ < fxPendingCount_ && fxPending_[fxBlockCount_].frame < blockEnd) {
        if (fxPending_[fxBlockCount_].frame < blockStart) {
            ++late;
        }
        ++fxBlockCount_;
    }
    if (fxBlockCount_ > 0) {
        fxApplied_.fetch_add(fxBlockCount_, std::memory_order_relaxed);
    }
    if (late > 0) {
        fxLate_.fetch_add(late, std::memory_order_relaxed);
    }
}

void ClipAudioMixer::applyFxEventsOnly(int bus) {
    for (size_t i = 0; i < fxBlockCount_; ++i) {
        if (fxPending_[i].bus == bus) {
            fx_[static_cast<size_t>(bus)].setParam(fxPending_[i].param, fxPending_[i].value);
        }
    }
}

void ClipAudioMixer::processFx(int bus, float* buffer, size_t frames, std::uint64_t blockStart) {
    AudioFxChain& chain = fx_[static_cast<size_t>(bus)];
    size_t position = 0;
    for (size_t i = 0; i < fxBlockCount_; ++i) {
        const AudioFxEvent& event = fxPending_[i];
        if (event.bus != bus) {
            continue;
        }
        const size_t at = event.frame <= blockStart ? 0 : static_cast<size_t>(std::min<std::uint64_t>(event.frame - blockStart, frames));
        if (at > position) {
            chain.process(buffer + position * 2, at - position);
            position = at;
        }
        chain.setParam(event.param, event.value);
    }
    chain.process(buffer + position * 2, frames - position);
    fxReduction_[static_cast<size_t>(bus)].store(chain.reductionDb(), std::memory_order_relaxed);
}

void ClipAudioMixer::setPlugin(int bus, std::shared_ptr<audioplug::Instance> instance) {
    if (bus < 0 || bus >= kAudioFxBuses) {
        return;
    }
    const size_t index = static_cast<size_t>(bus);
    pluginSlots_[index].store(instance.get(), std::memory_order_release);
    if (pluginOwned_[index]) {
        retiredPlugins_.push_back(RetiredPlugin{pluginOwned_[index], blocksDone_.load(std::memory_order_acquire) + 2});
    }
    pluginOwned_[index] = std::move(instance);
}

std::shared_ptr<audioplug::Instance> ClipAudioMixer::plugin(int bus) const {
    if (bus < 0 || bus >= kAudioFxBuses) {
        return nullptr;
    }
    return pluginOwned_[static_cast<size_t>(bus)];
}

void ClipAudioMixer::collectRetiredPlugins(bool audioStopped) {
    const std::uint64_t done = blocksDone_.load(std::memory_order_acquire);
    for (size_t i = 0; i < retiredPlugins_.size();) {
        if (audioStopped || done >= retiredPlugins_[i].after) {
            retiredPlugins_.erase(retiredPlugins_.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

void ClipAudioMixer::runPlugin(int bus, float* buffer, size_t frames) {
    audioplug::Instance* instance = pluginSlots_[static_cast<size_t>(bus)].load(std::memory_order_acquire);
    if (instance != nullptr) {
        instance->process(buffer, frames);
    }
}

void ClipAudioMixer::publish(const MixerControl& control) {
    MixerControl clean = control;
    clean.mix = sanitisedMix(control.mix);
    for (VoiceControl& voice : clean.voices) {
        voice.group = std::clamp(voice.group, 0, kClipAudioGroups);
        if (!std::isfinite(voice.rate) || voice.rate <= 0.0) {
            voice.rate = 1.0;
            voice.active = false;
        }
        voice.rate = std::min(voice.rate, 8.0);
    }
    box_.write(clean);
}

void ClipAudioMixer::accumulate(float* destination, const float* source, size_t frames) {
    for (size_t i = 0; i < frames * 2; ++i) {
        destination[i] += source[i];
    }
}

void ClipAudioMixer::setClick(std::uint64_t frame, bool accent, float volume) {
    clickAccent_.store(accent, std::memory_order_relaxed);
    clickVolume_.store(std::isfinite(volume) ? std::clamp(volume, 0.0f, 1.0f) : 0.0f, std::memory_order_relaxed);
    clickFrame_.store(frame, std::memory_order_release);
}

void ClipAudioMixer::renderClick(float* buffer, size_t frames, std::uint64_t blockStart) {
    const std::uint64_t at = clickFrame_.load(std::memory_order_acquire);
    size_t startOffset = frames;
    if (at != ~0ull && at != clickStarted_ && at < blockStart + frames && blockStart - std::min(at, blockStart) < static_cast<std::uint64_t>(rate_ / 50)) {
        startOffset = at > blockStart ? static_cast<size_t>(at - blockStart) : 0;
        clickStarted_ = at;
    }
    const size_t length = static_cast<size_t>(rate_) / 25;
    for (size_t n = 0; n < frames; ++n) {
        if (n == startOffset) {
            clickPos_ = 0;
            clickHz_ = clickAccent_.load(std::memory_order_relaxed) ? 1600.0f : 1000.0f;
            clickGain_ = 0.6f * clickVolume_.load(std::memory_order_relaxed);
            clicksPlayed_.fetch_add(1, std::memory_order_relaxed);
        }
        if (clickPos_ >= length) {
            continue;
        }
        const float t = static_cast<float>(clickPos_) / static_cast<float>(rate_);
        const float v = std::sin(6.2831853f * clickHz_ * t) * std::exp(-t * 90.0f) * clickGain_;
        buffer[2 * n] = std::clamp(buffer[2 * n] + v, -1.0f, 1.0f);
        buffer[2 * n + 1] = std::clamp(buffer[2 * n + 1] + v, -1.0f, 1.0f);
        ++clickPos_;
    }
}

void ClipAudioMixer::render(float* stereo, size_t frames) {
    const bool tap = tapOn_.load(std::memory_order_relaxed);
    while (frames > 0) {
        const size_t block = std::min(frames, kMaxBlock);
        renderBlock(stereo, block);
        if (tap) {
            size_t write = tapWrite_.load(std::memory_order_relaxed);
            for (size_t i = 0; i < block; ++i) {
                const size_t at = (write & (kTapFrames - 1)) * 2;
                tap_[at] = stereo[i * 2];
                tap_[at + 1] = stereo[i * 2 + 1];
                ++write;
            }
            tapWrite_.store(write, std::memory_order_release);
        }
        stereo += block * 2;
        frames -= block;
    }
}

size_t ClipAudioMixer::readTap(float* stereo, size_t frames) {
    const size_t write = tapWrite_.load(std::memory_order_acquire);
    if (write - tapRead_ > kTapFrames - kMaxBlock) {
        tapRead_ = write - kTapFrames / 2;
    }
    size_t count = 0;
    while (tapRead_ < write && count < frames) {
        const size_t at = (tapRead_ & (kTapFrames - 1)) * 2;
        stereo[count * 2] = tap_[at];
        stereo[count * 2 + 1] = tap_[at + 1];
        ++count;
        ++tapRead_;
    }
    return count;
}

void ClipAudioMixer::renderTransition(size_t frames) {
    const VoiceControl& vc = control_.voices[kTransitionLane];
    if (!vc.active) {
        transitionDsp_.reset();
        return;
    }
    voices_[kTransitionLane].read(layerBuffer_.data(), frames, vc.rate);
    transitionDsp_.process(control_.transition, true, layerBuffer_.data(), frames);
    accumulate(masterBuffer_.data(), layerBuffer_.data(), frames);
}

void ClipAudioMixer::renderBlock(float* stereo, size_t frames) {
    const auto begin = std::chrono::steady_clock::now();
    box_.read(control_);
    const ClipAudioMix& mix = control_.mix;
    const std::uint64_t blockStart = fxClock_.load(std::memory_order_relaxed);
    applyFxSnapshot(mix.fx);
    collectFxEvents(blockStart, frames);

    bool anyLayerSolo = false;
    for (const AudioStrip& strip : mix.layers) {
        anyLayerSolo = anyLayerSolo || strip.solo;
    }
    bool anyGroupSolo = false;
    for (const AudioStrip& strip : mix.groups) {
        anyGroupSolo = anyGroupSolo || strip.solo;
    }

    std::memset(masterBuffer_.data(), 0, frames * 2 * sizeof(float));
    for (size_t g = 0; g < groupBuffer_.size(); ++g) {
        groupUsed_[g] = false;
    }

    for (int layer = 0; layer < kClipAudioLayers; ++layer) {
        const VoiceControl& vc = control_.voices[static_cast<size_t>(layer)];
        AudioVoice& voice = voices_[static_cast<size_t>(layer)];
        float peak = 0.0f;
        if (vc.active) {
            voice.read(layerBuffer_.data(), frames, vc.rate);
            const AudioStrip& strip = mix.layers[static_cast<size_t>(layer)];
            bool audible = !strip.mute;
            if (anyLayerSolo && !strip.solo) {
                audible = false;
            }
            if (anyGroupSolo && !(vc.group > 0 && mix.groups[static_cast<size_t>(vc.group - 1)].solo)) {
                audible = false;
            }
            layerDsp_[static_cast<size_t>(layer)].process(strip, audible, layerBuffer_.data(), frames);
            processFx(kAudioFxLayerBusBase + layer, layerBuffer_.data(), frames, blockStart);
            runPlugin(kAudioFxLayerBusBase + layer, layerBuffer_.data(), frames);
            for (size_t i = 0; i < frames * 2; ++i) {
                peak = std::max(peak, std::fabs(layerBuffer_[i]));
            }
            if (vc.group > 0) {
                const size_t g = static_cast<size_t>(vc.group - 1);
                if (!groupUsed_[g]) {
                    std::memset(groupBuffer_[g].data(), 0, frames * 2 * sizeof(float));
                    groupUsed_[g] = true;
                }
                accumulate(groupBuffer_[g].data(), layerBuffer_.data(), frames);
            } else {
                accumulate(masterBuffer_.data(), layerBuffer_.data(), frames);
            }
        } else {
            layerDsp_[static_cast<size_t>(layer)].reset();
            const int fxBus = kAudioFxLayerBusBase + layer;
            if (fx_[static_cast<size_t>(fxBus)].running()) {
                std::memset(layerBuffer_.data(), 0, frames * 2 * sizeof(float));
                processFx(fxBus, layerBuffer_.data(), frames, blockStart);
                if (vc.group > 0 && vc.group <= kClipAudioGroups) {
                    const size_t g = static_cast<size_t>(vc.group - 1);
                    if (!groupUsed_[g]) {
                        std::memset(groupBuffer_[g].data(), 0, frames * 2 * sizeof(float));
                        groupUsed_[g] = true;
                    }
                    accumulate(groupBuffer_[g].data(), layerBuffer_.data(), frames);
                } else {
                    accumulate(masterBuffer_.data(), layerBuffer_.data(), frames);
                }
            } else {
                applyFxEventsOnly(fxBus);
            }
        }
        layerPeak_[static_cast<size_t>(layer)].store(peak, std::memory_order_relaxed);
    }

    for (size_t g = 0; g < groupBuffer_.size(); ++g) {
        const bool tail = fx_[g].running();
        if (!groupUsed_[g] && !tail) {
            groupDsp_[g].reset();
            applyFxEventsOnly(static_cast<int>(g));
            groupPeak_[g].store(0.0f, std::memory_order_relaxed);
            continue;
        }
        if (groupUsed_[g]) {
            const AudioStrip& strip = mix.groups[g];
            const bool audible = !strip.mute && (!anyGroupSolo || strip.solo);
            groupDsp_[g].process(strip, audible, groupBuffer_[g].data(), frames);
        } else {
            std::memset(groupBuffer_[g].data(), 0, frames * 2 * sizeof(float));
            groupDsp_[g].reset();
        }
        processFx(static_cast<int>(g), groupBuffer_[g].data(), frames, blockStart);
        if (groupUsed_[g]) {
            runPlugin(static_cast<int>(g), groupBuffer_[g].data(), frames);
        }
        float groupPeak = 0.0f;
        for (size_t k = 0; k < frames * 2; ++k) {
            groupPeak = std::max(groupPeak, std::fabs(groupBuffer_[g][k]));
        }
        groupPeak_[g].store(std::isfinite(groupPeak) ? groupPeak : 0.0f, std::memory_order_relaxed);
        accumulate(masterBuffer_.data(), groupBuffer_[g].data(), frames);
    }

    renderTransition(frames);
    masterDsp_.process(mix.master, !mix.master.mute, masterBuffer_.data(), frames);
    processFx(kAudioFxMasterBus, masterBuffer_.data(), frames, blockStart);
    runPlugin(kAudioFxMasterBus, masterBuffer_.data(), frames);

    if (mix.limiter) {
        limiter_.setCeilingDb(mix.ceilingDb);
        limiter_.process(masterBuffer_.data(), frames);
    } else {
        for (size_t i = 0; i < frames * 2; ++i) {
            float v = masterBuffer_[i];
            if (!std::isfinite(v)) {
                v = 0.0f;
            }
            if (std::fabs(v) > 1.0f) {
                ++clippedLocal_;
                v = std::copysign(1.0f, v);
            }
            masterBuffer_[i] = v;
        }
    }

    renderClick(masterBuffer_.data(), frames, blockStart);

    float peakL = 0.0f;
    float peakR = 0.0f;
    for (size_t n = 0; n < frames; ++n) {
        peakL = std::max(peakL, std::fabs(masterBuffer_[2 * n]));
        peakR = std::max(peakR, std::fabs(masterBuffer_[2 * n + 1]));
    }
    std::memcpy(stereo, masterBuffer_.data(), frames * 2 * sizeof(float));

    const LimiterStats& limiter = limiter_.stats();
    peakLeft_.store(peakL, std::memory_order_relaxed);
    peakRight_.store(peakR, std::memory_order_relaxed);
    reduction_.store(limiter.maxReductionDb, std::memory_order_relaxed);
    over_.store(limiter.overSamples, std::memory_order_relaxed);
    limited_.store(limiter.limitedSamples, std::memory_order_relaxed);
    clipped_.store(limiter.clampedSamples + clippedLocal_, std::memory_order_relaxed);
    unsigned long long nonFinite = 0;
    for (const AudioFxChain& chain : fx_) {
        nonFinite += chain.nonFiniteBlocks();
    }
    fxNonFinite_.store(nonFinite, std::memory_order_relaxed);
    latencyFrames_.store(latencyFramesFor(mix), std::memory_order_relaxed);
    if (fxBlockCount_ > 0) {
        for (size_t i = fxBlockCount_; i < fxPendingCount_; ++i) {
            fxPending_[i - fxBlockCount_] = fxPending_[i];
        }
        fxPendingCount_ -= fxBlockCount_;
        fxBlockCount_ = 0;
    }
    fxClock_.store(blockStart + frames, std::memory_order_release);
    blocks_.fetch_add(1, std::memory_order_relaxed);
    frames_.fetch_add(frames, std::memory_order_relaxed);
    blocksDone_.fetch_add(1, std::memory_order_release);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    const double load = seconds / (static_cast<double>(frames) / static_cast<double>(rate_)) * 100.0;
    load_.store(load, std::memory_order_relaxed);
    if (load > maxLoad_.load(std::memory_order_relaxed)) {
        maxLoad_.store(load, std::memory_order_relaxed);
    }
}

MixerStats ClipAudioMixer::stats() const {
    MixerStats s;
    s.peakLeft = peakLeft_.load(std::memory_order_relaxed);
    s.peakRight = peakRight_.load(std::memory_order_relaxed);
    s.limiterReductionDb = reduction_.load(std::memory_order_relaxed);
    s.blocks = blocks_.load(std::memory_order_relaxed);
    s.frames = frames_.load(std::memory_order_relaxed);
    s.overSamples = over_.load(std::memory_order_relaxed);
    s.limitedSamples = limited_.load(std::memory_order_relaxed);
    s.clippedSamples = clipped_.load(std::memory_order_relaxed);
    s.loadPercent = load_.load(std::memory_order_relaxed);
    s.maxLoadPercent = maxLoad_.load(std::memory_order_relaxed);
    for (size_t i = 0; i < s.underruns.size(); ++i) {
        s.underruns[i] = voices_[i].underruns();
        s.layerPeak[i] = layerPeak_[i].load(std::memory_order_relaxed);
    }
    for (size_t i = 0; i < groupPeak_.size(); ++i) {
        s.groupPeak[i] = groupPeak_[i].load(std::memory_order_relaxed);
    }
    for (size_t i = 0; i < fxReduction_.size(); ++i) {
        s.fxReductionDb[i] = fxReduction_[i].load(std::memory_order_relaxed);
    }
    s.fxEventsApplied = fxApplied_.load(std::memory_order_relaxed);
    s.fxEventsLate = fxLate_.load(std::memory_order_relaxed);
    s.fxEventsDropped = fxRejected_.load(std::memory_order_relaxed) + fxEvents_.dropped();
    s.fxNonFiniteBlocks = fxNonFinite_.load(std::memory_order_relaxed);
    s.latencyFrames = latencyFrames_.load(std::memory_order_relaxed);
    return s;
}

void ClipAudioMixer::clearStats() {
    maxLoad_.store(0.0, std::memory_order_relaxed);
}

}
