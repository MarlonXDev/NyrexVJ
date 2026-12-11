#pragma once

#include "audio/audio_mixer.hpp"
#include "audio/audio_system.hpp"

#include <array>
#include <memory>
#include <string>

namespace nvj {

constexpr int kAudioRouteMix = kAudioInputMax;

int audioRouteFromName(const std::string& name);
const char* audioRouteName(int route);

class AudioHub {
public:
    explicit AudioHub(AudioSystem::InputFactory factory = &createAudioInput);

    AudioHub(const AudioHub&) = delete;
    AudioHub& operator=(const AudioHub&) = delete;

    AudioSystem& input(int index) { return *inputs_[static_cast<size_t>(clampInput(index))]; }
    const AudioSystem& input(int index) const { return *inputs_[static_cast<size_t>(clampInput(index))]; }

    void refreshDevices();
    void setMainRoute(int route);
    void setRecorderRoute(int route);
    void setRecorder(AudioSink* sink);
    void detachRecorder(bool detached);
    bool recorderDetached() const { return recorderDetached_; }
    void lockRecorderRoute(bool locked) { recorderLocked_ = locked; }
    void setInputGain(int index, float gain);
    void setInMix(int index, bool inMix);
    void setReconnect(bool enabled);
    void setSmoothing(float smoothing);
    void setBeatSensitivity(float sensitivity);
    void setImprovedTracking(bool improved);
    void setCrossovers(float low, float high);
    void setSpectrumScale(int scale);
    void setLatency(double seconds);
    void setChannel(AudioChannel channel);
    void update(double dt, float demoBpm);

    int mainRoute() const { return mainRoute_; }
    int recorderRoute() const { return recorderRoute_; }
    const AudioFeatures& mainFeatures() const;
    const AudioFeatures& mixFeatures() const { return mixer_.features(); }
    bool mixActive() const { return mixer_.active(); }
    AudioInputBands bands() const;
    int recorderRate() const;
    bool anyLiveDevice() const;
    int activeInputs() const;
    AudioMixer& mixer() { return mixer_; }
    const AudioMixer& mixer() const { return mixer_; }

    static int clampInput(int index) { return index < 0 ? 0 : (index >= kAudioInputMax ? kAudioInputMax - 1 : index); }
    static int clampRoute(int route) { return route < 0 ? 0 : (route > kAudioRouteMix ? kAudioRouteMix : route); }

private:
    void applyRoutes();

    std::array<std::unique_ptr<AudioSystem>, kAudioInputMax> inputs_;
    std::array<AudioMixerTap, kAudioInputMax> taps_;
    std::array<bool, kAudioInputMax> inMix_{};
    std::array<float, kAudioInputMax> gain_{};
    AudioMixer mixer_;
    AudioSink* recorder_ = nullptr;
    int mainRoute_ = 0;
    bool recorderDetached_ = false;
    int recorderRoute_ = 0;
    bool recorderLocked_ = false;
};

}
