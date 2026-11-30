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
    limiter_.prepare(rate_);
    limiter_.reset();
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

void ClipAudioMixer::render(float* stereo, size_t frames) {
    while (frames > 0) {
        const size_t block = std::min(frames, kMaxBlock);
        renderBlock(stereo, block);
        stereo += block * 2;
        frames -= block;
    }
}

void ClipAudioMixer::renderBlock(float* stereo, size_t frames) {
    const auto begin = std::chrono::steady_clock::now();
    box_.read(control_);
    const ClipAudioMix& mix = control_.mix;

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
        }
        layerPeak_[static_cast<size_t>(layer)].store(peak, std::memory_order_relaxed);
    }

    for (size_t g = 0; g < groupBuffer_.size(); ++g) {
        if (!groupUsed_[g]) {
            groupDsp_[g].reset();
            continue;
        }
        const AudioStrip& strip = mix.groups[g];
        const bool audible = !strip.mute && (!anyGroupSolo || strip.solo);
        groupDsp_[g].process(strip, audible, groupBuffer_[g].data(), frames);
        accumulate(masterBuffer_.data(), groupBuffer_[g].data(), frames);
    }

    masterDsp_.process(mix.master, !mix.master.mute, masterBuffer_.data(), frames);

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
    blocks_.fetch_add(1, std::memory_order_relaxed);
    frames_.fetch_add(frames, std::memory_order_relaxed);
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
    for (size_t i = 0; i < voices_.size(); ++i) {
        s.underruns[i] = voices_[i].underruns();
        s.layerPeak[i] = layerPeak_[i].load(std::memory_order_relaxed);
    }
    return s;
}

void ClipAudioMixer::clearStats() {
    maxLoad_.store(0.0, std::memory_order_relaxed);
}

}
