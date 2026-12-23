#pragma once

#include "audio/audio_mixer.hpp"
#include "audio/audio_system.hpp"
#include "audio/background_scan.hpp"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

constexpr int kAudioRouteMix = kAudioInputMax;
constexpr int kAudioRouteClips = kAudioInputMax + 1;

enum class SoundFeed { Recorder = 0, Stream };
constexpr int kSoundFeedCount = 2;

int audioRouteFromName(const std::string& name);
const char* audioRouteName(int route);

struct InputList {
    std::vector<AudioDevice> devices;
    ProgramSoundSupport programs = ProgramSoundSupport::NotOnThisSystem;
};

class AudioHub {
public:
    explicit AudioHub(AudioSystem::InputFactory factory = &createAudioInput);

    AudioHub(const AudioHub&) = delete;
    AudioHub& operator=(const AudioHub&) = delete;

    AudioSystem& input(int index) { return *inputs_[static_cast<size_t>(clampInput(index))]; }
    const AudioSystem& input(int index) const { return *inputs_[static_cast<size_t>(clampInput(index))]; }

    void refreshDevices();
    void requestDevices();
    bool scanningDevices() const { return scanner_.busy(); }
    ProgramSoundSupport programSupport() const { return programs_; }
    bool devicesKnown() const { return devicesKnown_; }

    void setMainRoute(int route);
    void setFeed(SoundFeed feed, AudioSink* sink);
    void setFeedRoute(SoundFeed feed, int route);
    void lockFeedRoute(SoundFeed feed, bool locked);
    int feedRoute(SoundFeed feed) const { return feeds_[slotOf(feed)].route; }
    int feedRate(SoundFeed feed) const;

    void setRecorderRoute(int route) { setFeedRoute(SoundFeed::Recorder, route); }
    void setRecorder(AudioSink* sink) { setFeed(SoundFeed::Recorder, sink); }
    void lockRecorderRoute(bool locked) { lockFeedRoute(SoundFeed::Recorder, locked); }
    int recorderRoute() const { return feedRoute(SoundFeed::Recorder); }
    int recorderRate() const { return feedRate(SoundFeed::Recorder); }

    bool wantsClipSound() const;
    void setClipSound(bool playing, int sampleRate);
    void pushClipSound(const float* stereo, size_t frames, int sampleRate);

    void setInputGain(int index, float gain);
    void setInMix(int index, bool inMix);
    void setReconnect(bool enabled);
    void setSmoothing(float smoothing);
    void setBeatSensitivity(float sensitivity);
    void setEventSensitivity(float sensitivity);
    void setAutoGain(bool on);
    void setTempoRange(TempoRange range);
    void setBeatFold(BeatFold fold);
    void setImprovedTracking(bool improved);
    void setCrossovers(float low, float high);
    void setSpectrumScale(int scale);
    void setLatency(double seconds);
    void setDelay(double seconds);
    void setChannel(AudioChannel channel);
    void analyseMixOnlyWhenUsed() { mixOnDemand_ = true; }
    void keepMixReady();
    void update(double dt, float demoBpm);

    int mainRoute() const { return mainRoute_; }
    const AudioFeatures& mainFeatures() const;
    const AudioFeatures& mixFeatures() const { return mixer_.features(); }
    float mainAutoGain() const;
    bool mixActive() const { return mixer_.active(); }
    AudioInputBands bands() const;
    bool anyLiveDevice() const;
    int activeInputs() const;
    AudioMixer& mixer() { return mixer_; }
    const AudioMixer& mixer() const { return mixer_; }

    static int clampInput(int index) { return index < 0 ? 0 : (index >= kAudioInputMax ? kAudioInputMax - 1 : index); }
    static int clampRoute(int route) { return route < 0 ? 0 : (route > kAudioRouteClips ? kAudioRouteMix : route); }

private:
    class Feed final : public AudioSink {
    public:
        AudioSink* sink = nullptr;
        int route = 0;
        bool locked = false;

        void lock(bool on, int sampleRate);
        void pushStereo(const float* stereo, size_t frames, int sampleRate) override;

    private:
        int lockedRate_ = 0;
        StreamResampler resampler_;
        std::vector<float> converted_;
    };

    class Splitter final : public AudioSink {
    public:
        void set(size_t slot, AudioSink* sink) { sinks_[slot] = sink; }
        bool used() const;
        void pushStereo(const float* stereo, size_t frames, int sampleRate) override;

    private:
        std::array<AudioSink*, kSoundFeedCount> sinks_{};
    };

    static size_t slotOf(SoundFeed feed) { return static_cast<size_t>(feed); }
    template <class Change>
    void eachAnalyzer(Change change);
    void applyRoutes();
    void updateClipSound(double dt);
    void chooseAnalysis(double dt);
    bool mixAwaited() const;
    void shareDevices(const std::vector<AudioDevice>& devices);

    BackgroundScan<InputList> scanner_;
    ProgramSoundSupport programs_ = ProgramSoundSupport::Available;
    bool devicesKnown_ = false;
    std::array<std::unique_ptr<AudioSystem>, kAudioInputMax> inputs_;
    std::array<AudioMixerTap, kAudioInputMax> taps_;
    std::array<Splitter, kAudioRouteClips + 1> splitters_;
    std::array<bool, kAudioInputMax> inMix_{};
    std::array<float, kAudioInputMax> gain_{};
    AudioMixer mixer_;
    bool mixOnDemand_ = false;
    double mixReadyFor_ = 0.0;
    AudioAnalyzer clips_;
    AudioChannel channel_ = AudioChannel::Mix;
    std::vector<float> clipMono_;
    int clipRate_ = 0;
    bool clipPlaying_ = false;
    bool clipHeard_ = false;
    double clipQuiet_ = 0.0;
    std::array<Feed, kSoundFeedCount> feeds_{};
    int mainRoute_ = 0;
};

}
