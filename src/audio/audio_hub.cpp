#include "audio/audio_hub.hpp"

#include <algorithm>

namespace nvj {

namespace {

constexpr double kClipQuietSeconds = 0.5;
constexpr double kMixReadySeconds = 30.0;
constexpr int kHighestTrackRate = 96000;

bool listInputs(const AudioSystem::InputFactory& factory, InputList& list) {
    const std::unique_ptr<AudioInput> input = factory();
    if (!input) {
        return false;
    }
    list.devices = input->listDevices();
    list.programs = input->programSupport();
    return true;
}

}

AudioHub::AudioHub(AudioSystem::InputFactory factory) : scanner_([factory](InputList& list) { return listInputs(factory, list); }) {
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
    if (name == "clips") {
        return kAudioRouteClips;
    }
    if (name.size() == 1 && name[0] >= '1' && name[0] <= '0' + kAudioInputMax) {
        return name[0] - '1';
    }
    return 0;
}

const char* audioRouteName(int route) {
    static const char* const names[kAudioRouteClips + 1] = {"1", "2", "3", "4", "5", "6", "7", "8", "mix", "clips"};
    return names[AudioHub::clampRoute(route)];
}

bool AudioHub::Splitter::used() const {
    return std::any_of(sinks_.begin(), sinks_.end(), [](const AudioSink* sink) { return sink != nullptr; });
}

void AudioHub::Splitter::pushStereo(const float* stereo, size_t frames, int sampleRate) {
    for (AudioSink* sink : sinks_) {
        if (sink != nullptr) {
            sink->pushStereo(stereo, frames, sampleRate);
        }
    }
}

template <class Change>
void AudioHub::eachAnalyzer(Change change) {
    for (auto& input : inputs_) {
        change(input->analyzer());
    }
    change(mixer_.analyzer());
    change(clips_);
}

void AudioHub::shareDevices(const std::vector<AudioDevice>& devices) {
    for (auto& input : inputs_) {
        input->setDevices(devices);
    }
}

void AudioHub::refreshDevices() {
    inputs_[0]->refreshDevices();
    const std::vector<AudioDevice> devices = inputs_[0]->devices();
    shareDevices(devices);
}

void AudioHub::requestDevices() {
    scanner_.request();
}

void AudioHub::setMainRoute(int route) {
    mainRoute_ = clampRoute(route);
}

void AudioHub::setFeed(SoundFeed feed, AudioSink* sink) {
    Feed& target = feeds_[slotOf(feed)];
    if (target.sink == sink) {
        return;
    }
    target.sink = sink;
    applyRoutes();
}

void AudioHub::setFeedRoute(SoundFeed feed, int route) {
    Feed& target = feeds_[slotOf(feed)];
    route = clampRoute(route);
    if (target.locked || route == target.route) {
        return;
    }
    target.route = route;
    applyRoutes();
}

void AudioHub::lockFeedRoute(SoundFeed feed, bool locked) {
    feeds_[slotOf(feed)].lock(locked, locked ? feedRate(feed) : 0);
}

void AudioHub::Feed::lock(bool on, int sampleRate) {
    if (on && !locked) {
        lockedRate_ = sampleRate;
        resampler_.reset();
    }
    locked = on;
}

void AudioHub::Feed::pushStereo(const float* stereo, size_t frames, int sampleRate) {
    if (sink == nullptr) {
        return;
    }
    if (locked && lockedRate_ == 0) {
        lockedRate_ = sampleRate;
    }
    if (!locked || sampleRate == lockedRate_) {
        sink->pushStereo(stereo, frames, sampleRate);
        return;
    }
    convertStereo(resampler_, stereo, frames, sampleRate, lockedRate_, converted_);
    if (!converted_.empty()) {
        sink->pushStereo(converted_.data(), converted_.size() / 2, lockedRate_);
    }
}

void AudioHub::applyRoutes() {
    for (size_t route = 0; route < splitters_.size(); ++route) {
        for (size_t slot = 0; slot < feeds_.size(); ++slot) {
            splitters_[route].set(slot, feeds_[slot].sink != nullptr && feeds_[slot].route == static_cast<int>(route) ? &feeds_[slot] : nullptr);
        }
        AudioSink* sink = splitters_[route].used() ? &splitters_[route] : nullptr;
        if (route < inputs_.size()) {
            inputs_[route]->setSink(sink);
        } else if (route == static_cast<size_t>(kAudioRouteMix)) {
            mixer_.setSink(sink);
        }
    }
}

int AudioHub::feedRate(SoundFeed feed) const {
    const int route = feeds_[slotOf(feed)].route;
    if (route == kAudioRouteClips) {
        return clipPlaying_ ? clipRate_ : 0;
    }
    if (route == kAudioRouteMix) {
        return mixer_.active() || mixAwaited() ? AudioMixer::kRate : 0;
    }
    const AudioSystem& source = *inputs_[static_cast<size_t>(route)];
    if (!source.deviceActive()) {
        return source.awaited() ? AudioMixer::kRate : 0;
    }
    return source.sampleRate() <= kHighestTrackRate ? source.sampleRate() : AudioMixer::kRate;
}

bool AudioHub::mixAwaited() const {
    for (size_t slot = 0; slot < inputs_.size(); ++slot) {
        if (inMix_[slot] && inputs_[slot]->awaited()) {
            return true;
        }
    }
    return false;
}

bool AudioHub::wantsClipSound() const {
    return mainRoute_ == kAudioRouteClips || splitters_[static_cast<size_t>(kAudioRouteClips)].used();
}

void AudioHub::setClipSound(bool playing, int sampleRate) {
    clipPlaying_ = playing && sampleRate > 0;
    clipRate_ = std::max(sampleRate, 0);
    if (clipRate_ > 0) {
        clips_.configure(clipRate_);
    }
}

void AudioHub::pushClipSound(const float* stereo, size_t frames, int sampleRate) {
    if (stereo == nullptr || frames == 0 || sampleRate <= 0) {
        return;
    }
    clipHeard_ = true;
    if (mainRoute_ == kAudioRouteClips) {
        stereoToMono(stereo, frames, channel_, clipMono_);
        clips_.push(clipMono_.data(), clipMono_.size());
    }
    splitters_[static_cast<size_t>(kAudioRouteClips)].pushStereo(stereo, frames, sampleRate);
}

void AudioHub::updateClipSound(double dt) {
    clipQuiet_ = clipHeard_ ? 0.0 : clipQuiet_ + dt;
    clipHeard_ = false;
    if (mainRoute_ != kAudioRouteClips) {
        clips_.setActive(false);
        return;
    }
    clips_.setActive(clipPlaying_ && clipQuiet_ < kClipQuietSeconds);
    clips_.advance(dt);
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
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setSmoothing(smoothing); });
}

void AudioHub::setBeatSensitivity(float sensitivity) {
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setBeatSensitivity(sensitivity); });
}

void AudioHub::setEventSensitivity(float sensitivity) {
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setEventSensitivity(sensitivity); });
}

void AudioHub::setAutoGain(bool on) {
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setAutoGain(on); });
}

void AudioHub::setTempoRange(TempoRange range) {
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setTempoRange(range); });
}

void AudioHub::setBeatFold(BeatFold fold) {
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setBeatFold(fold); });
}

void AudioHub::setImprovedTracking(bool improved) {
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setImproved(improved); });
}

void AudioHub::setSpectrumScale(int scale) {
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setScale(scale); });
}

void AudioHub::setCrossovers(float low, float high) {
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setCrossovers(low, high); });
}

void AudioHub::setLatency(double seconds) {
    eachAnalyzer([&](AudioAnalyzer& analyzer) { analyzer.setLatency(seconds); });
}

void AudioHub::setDelay(double seconds) {
    for (auto& input : inputs_) {
        input->setDelay(seconds);
    }
}

void AudioHub::setChannel(AudioChannel channel) {
    channel_ = channel;
    for (auto& input : inputs_) {
        input->setChannel(channel);
    }
    mixer_.setChannel(channel);
}

void AudioHub::keepMixReady() {
    mixReadyFor_ = kMixReadySeconds;
}

void AudioHub::chooseAnalysis(double dt) {
    mixReadyFor_ = std::max(0.0, mixReadyFor_ - dt);
    mixer_.setAnalysed(!mixOnDemand_ || mainRoute_ == kAudioRouteMix || mixReadyFor_ > 0.0);
    for (size_t i = 0; i < inputs_.size(); ++i) {
        inputs_[i]->analyzer().setPitchWanted(static_cast<int>(i) == mainRoute_);
    }
    mixer_.analyzer().setPitchWanted(mainRoute_ == kAudioRouteMix);
}

void AudioHub::update(double dt, float demoBpm) {
    InputList found;
    if (scanner_.take(found)) {
        shareDevices(found.devices);
        programs_ = found.programs;
        devicesKnown_ = true;
    }
    chooseAnalysis(dt);
    for (auto& input : inputs_) {
        input->update(dt, demoBpm);
    }
    mixer_.update(dt);
    updateClipSound(dt);
}

const AudioFeatures& AudioHub::mainFeatures() const {
    if (mainRoute_ == kAudioRouteMix) {
        return mixer_.features();
    }
    if (mainRoute_ == kAudioRouteClips) {
        return clips_.features();
    }
    return inputs_[static_cast<size_t>(mainRoute_)]->features();
}

float AudioHub::mainAutoGain() const {
    if (mainRoute_ == kAudioRouteMix) {
        return mixer_.analyzer().autoGain();
    }
    return mainRoute_ == kAudioRouteClips ? clips_.autoGain() : inputs_[static_cast<size_t>(mainRoute_)]->analyzer().autoGain();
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
