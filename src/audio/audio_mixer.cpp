#include "audio/audio_mixer.hpp"

#include "audio/sample_math.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kSilentAfter = 1.0;

}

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

void AudioMixer::feed(int input, const float* stereo, size_t frames, int sampleRate) {
    if (input < 0 || input >= kAudioInputMax || stereo == nullptr || frames == 0) {
        return;
    }
    Slot& slot = slots_[static_cast<size_t>(input)];
    if (!slot.inMix) {
        return;
    }
    if (needed()) {
        slot.matcher.configure(sampleRate, kRate, 2);
        slot.matcher.push(stereo, frames);
    }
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

void AudioMixer::setAnalysed(bool analysed) {
    if (analysed == analysed_) {
        return;
    }
    analysed_ = analysed;
    analyzer_.reset();
    analyzer_.setActive(false);
    wasActive_ = false;
}

void AudioMixer::rest(double dt) {
    contributing_ = 0;
    for (Slot& slot : slots_) {
        if (!resting_) {
            slot.matcher.reset();
        }
        slot.idle += dt;
        slot.fed = slot.fed && slot.idle <= kSilentAfter;
        contributing_ += slot.inMix && slot.fed ? 1 : 0;
    }
    resting_ = true;
    carry_ = 0.0;
}

void AudioMixer::update(double dt) {
    if (!needed()) {
        rest(dt);
        return;
    }
    resting_ = false;
    carry_ += dt * static_cast<double>(kRate);
    size_t frames = static_cast<size_t>(carry_);
    carry_ -= static_cast<double>(frames);
    frames = std::min<size_t>(frames, 8192);
    contributing_ = 0;
    mix_.assign(frames * 2, 0.0f);
    for (Slot& slot : slots_) {
        if (!slot.inMix || !slot.fed) {
            continue;
        }
        slot.idle += dt;
        if (slot.idle > kSilentAfter) {
            slot.matcher.reset();
            slot.fed = false;
            continue;
        }
        slot.matcher.pull(frames, piece_);
        if (!slot.matcher.primed()) {
            continue;
        }
        ++contributing_;
        addSamples(piece_.data(), mix_.data(), frames * 2, slot.gain);
    }
    if (contributing_ == 0 && !wasActive_) {
        return;
    }
    wasActive_ = contributing_ > 0;
    if (analysed_) {
        analyzer_.setActive(wasActive_);
        if (frames > 0) {
            stereoToMono(mix_.data(), frames, channel_, mono_);
            analyzer_.push(mono_.data(), mono_.size());
        }
        analyzer_.advance(dt);
    }
    if (sink_ != nullptr && contributing_ > 0 && frames > 0) {
        for (float& sample : mix_) {
            sample = std::clamp(sample, -1.0f, 1.0f);
        }
        sink_->pushStereo(mix_.data(), frames, kRate);
    }
}

}
