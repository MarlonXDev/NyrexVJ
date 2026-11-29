#include "audio/audio_mixer.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

AudioMixer::AudioMixer() {
    analyzer_.configure(kRate);
    analyzer_.setActive(false);
}

void AudioMixer::setInput(int input, bool inMix, float gain) {
    if (input < 0 || input >= kAudioInputMax) {
        return;
    }
    Slot& slot = slots_[static_cast<size_t>(input)];
    slot.inMix = inMix;
    slot.gain = std::clamp(gain, 0.0f, 16.0f);
    if (!inMix) {
        slot.matcher.reset();
        slot.fed = false;
    }
}

void AudioMixer::feed(int input, const float* mono, size_t count, int sampleRate) {
    if (input < 0 || input >= kAudioInputMax || mono == nullptr || count == 0) {
        return;
    }
    Slot& slot = slots_[static_cast<size_t>(input)];
    if (!slot.inMix) {
        return;
    }
    slot.matcher.configure(sampleRate, kRate);
    slot.matcher.push(mono, count);
    slot.fed = true;
    slot.idle = 0.0;
}

void AudioMixer::reset() {
    for (Slot& slot : slots_) {
        slot.matcher.reset();
        slot.fed = false;
        slot.idle = 0.0;
    }
    analyzer_.reset();
    analyzer_.setActive(false);
    carry_ = 0.0;
    contributing_ = 0;
    wasActive_ = false;
}

void AudioMixer::update(double dt) {
    carry_ += dt * static_cast<double>(kRate);
    size_t frames = static_cast<size_t>(carry_);
    carry_ -= static_cast<double>(frames);
    frames = std::min<size_t>(frames, 8192);
    contributing_ = 0;
    mix_.assign(frames, 0.0f);
    for (Slot& slot : slots_) {
        if (!slot.inMix || !slot.fed) {
            continue;
        }
        slot.idle += dt;
        if (slot.idle > 1.0) {
            slot.matcher.reset();
            slot.fed = false;
            continue;
        }
        slot.matcher.pull(frames, piece_);
        if (!slot.matcher.primed()) {
            continue;
        }
        ++contributing_;
        for (size_t i = 0; i < frames; ++i) {
            mix_[i] += piece_[i] * slot.gain;
        }
    }
    if (contributing_ == 0 && !wasActive_) {
        return;
    }
    wasActive_ = contributing_ > 0;
    analyzer_.setActive(wasActive_);
    if (frames > 0) {
        analyzer_.push(mix_.data(), frames);
    }
    analyzer_.advance(dt);
    if (sink_ != nullptr && contributing_ > 0 && frames > 0) {
        for (float& sample : mix_) {
            sample = std::clamp(sample, -1.0f, 1.0f);
        }
        sink_->pushSamples(mix_.data(), frames, kRate);
    }
}

}
