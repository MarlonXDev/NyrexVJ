#include "audio/audio_hub.hpp"

namespace nvj {

AudioHub::AudioHub(AudioSystem::InputFactory factory) {
    for (int i = 0; i < kAudioInputMax; ++i) {
        const size_t slot = static_cast<size_t>(i);
        inputs_[slot] = std::make_unique<AudioSystem>(factory);
        taps_[slot] = AudioMixerTap(&mixer_, i);
        inputs_[slot]->setTap(&taps_[slot]);
        inMix_[slot] = true;
        gain_[slot] = 1.0f;
        mixer_.setInput(i, true, 1.0f);
    }
}

int audioRouteFromName(const std::string& name) {
    if (name == "mix") {
        return kAudioRouteMix;
    }
    if (name.size() == 1 && name[0] >= '1' && name[0] <= '0' + kAudioInputMax) {
        return name[0] - '1';
    }
    return 0;
}

const char* audioRouteName(int route) {
    static const char* const names[kAudioInputMax + 1] = {"1", "2", "3", "4", "5", "6", "7", "8", "mix"};
    return names[AudioHub::clampRoute(route)];
}

void AudioHub::refreshDevices() {
    inputs_[0]->refreshDevices();
    for (int i = 1; i < kAudioInputMax; ++i) {
        inputs_[static_cast<size_t>(i)]->setDevices(inputs_[0]->devices());
    }
}

void AudioHub::setMainRoute(int route) {
    mainRoute_ = clampRoute(route);
}

void AudioHub::setRecorderRoute(int route) {
    route = clampRoute(route);
    if (recorderLocked_ || route == recorderRoute_) {
        return;
    }
    recorderRoute_ = route;
    applyRoutes();
}

void AudioHub::setRecorder(AudioSink* sink) {
    recorder_ = sink;
    applyRoutes();
}

void AudioHub::applyRoutes() {
    AudioSink* sink = recorderDetached_ ? nullptr : recorder_;
    for (int i = 0; i < kAudioInputMax; ++i) {
        inputs_[static_cast<size_t>(i)]->setSink(recorderRoute_ == i ? sink : nullptr);
    }
    mixer_.setSink(recorderRoute_ == kAudioRouteMix ? sink : nullptr);
}

void AudioHub::detachRecorder(bool detached) {
    if (recorderLocked_ || detached == recorderDetached_) {
        return;
    }
    recorderDetached_ = detached;
    applyRoutes();
}

void AudioHub::setInputGain(int index, float gain) {
    index = clampInput(index);
    const size_t slot = static_cast<size_t>(index);
    inputs_[slot]->setGain(gain);
    if (gain_[slot] != gain) {
        gain_[slot] = gain;
        mixer_.setInput(index, inMix_[slot], gain);
    }
}

void AudioHub::setInMix(int index, bool inMix) {
    index = clampInput(index);
    const size_t slot = static_cast<size_t>(index);
    if (inMix_[slot] != inMix) {
        inMix_[slot] = inMix;
        mixer_.setInput(index, inMix, gain_[slot]);
    }
}

void AudioHub::setReconnect(bool enabled) {
    for (auto& input : inputs_) {
        input->setReconnect(enabled);
    }
}

void AudioHub::setSmoothing(float smoothing) {
    for (auto& input : inputs_) {
        input->setSmoothing(smoothing);
    }
    mixer_.analyzer().setSmoothing(smoothing);
}

void AudioHub::setBeatSensitivity(float sensitivity) {
    for (auto& input : inputs_) {
        input->setBeatSensitivity(sensitivity);
    }
    mixer_.analyzer().setBeatSensitivity(sensitivity);
}

void AudioHub::setImprovedTracking(bool improved) {
    for (auto& input : inputs_) {
        input->setImprovedTracking(improved);
    }
    mixer_.analyzer().setImproved(improved);
}

void AudioHub::setSpectrumScale(int scale) {
    for (auto& input : inputs_) {
        input->setSpectrumScale(scale);
    }
    mixer_.analyzer().setScale(scale);
}

void AudioHub::setCrossovers(float low, float high) {
    for (auto& input : inputs_) {
        input->setCrossovers(low, high);
    }
    mixer_.analyzer().setCrossovers(low, high);
}

void AudioHub::setLatency(double seconds) {
    for (auto& input : inputs_) {
        input->setLatency(seconds);
    }
    mixer_.analyzer().setLatency(seconds);
}

void AudioHub::setChannel(AudioChannel channel) {
    for (auto& input : inputs_) {
        input->setChannel(channel);
    }
}

void AudioHub::update(double dt, float demoBpm) {
    inputs_[0]->update(dt, demoBpm);
    for (int i = 1; i < kAudioInputMax; ++i) {
        if (inputs_[static_cast<size_t>(i)]->active()) {
            inputs_[static_cast<size_t>(i)]->update(dt, demoBpm);
        }
    }
    mixer_.update(dt);
}

const AudioFeatures& AudioHub::mainFeatures() const {
    if (mainRoute_ == kAudioRouteMix) {
        return mixer_.features();
    }
    return inputs_[static_cast<size_t>(mainRoute_)]->features();
}

AudioInputBands AudioHub::bands() const {
    AudioInputBands result;
    for (int i = 0; i < kAudioInputMax; ++i) {
        const AudioFeatures& features = inputs_[static_cast<size_t>(i)]->features();
        const size_t slot = static_cast<size_t>(i);
        result.active[slot] = features.active;
        result.value[slot] = {features.bass, features.mid, features.high, features.level, features.kick};
    }
    return result;
}

int AudioHub::recorderRate() const {
    if (recorderRoute_ == kAudioRouteMix) {
        return mixer_.active() ? AudioMixer::kRate : 0;
    }
    const AudioSystem& source = *inputs_[static_cast<size_t>(recorderRoute_)];
    return source.deviceActive() ? source.sampleRate() : 0;
}

bool AudioHub::anyLiveDevice() const {
    for (const auto& input : inputs_) {
        if (input->active() && input->selected() != AudioSystem::demoId() && !input->selected().empty()) {
            return true;
        }
    }
    return false;
}

int AudioHub::activeInputs() const {
    int count = 0;
    for (const auto& input : inputs_) {
        if (input->active()) {
            ++count;
        }
    }
    return count;
}

}
