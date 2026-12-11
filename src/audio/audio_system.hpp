#pragma once

#include "audio/audio_analyzer.hpp"
#include "audio/audio_input.hpp"
#include "audio/audio_sink.hpp"
#include "audio/synthetic_source.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

class AudioSystem {
public:
    using InputFactory = std::function<std::unique_ptr<AudioInput>()>;

    explicit AudioSystem(InputFactory factory = &createAudioInput);
    ~AudioSystem();

    AudioSystem(const AudioSystem&) = delete;
    AudioSystem& operator=(const AudioSystem&) = delete;

    static const char* demoId();

    void refreshDevices();
    void setDevices(const std::vector<AudioDevice>& devices) { devices_ = devices; }
    const std::vector<AudioDevice>& devices() const { return devices_; }
    bool select(const std::string& id);
    const std::string& selected() const { return selected_; }
    const std::string& error() const { return error_; }
    bool active() const { return mode_ != Mode::Off; }
    bool lost() const;
    bool deviceActive() const { return mode_ == Mode::Device && input_ != nullptr && input_->running(); }
    int sampleRate() const { return mode_ == Mode::Device && input_ != nullptr ? input_->sampleRate() : 0; }
    void setSink(AudioSink* sink) { sink_ = sink; }
    void setTap(AudioSink* tap) { tap_ = tap; }
    bool noSignal() const { return mode_ == Mode::Device && silentFor_ > 3.0; }
    void update(double dt, float demoBpm);
    void setGain(float gain);
    void setSmoothing(float smoothing);
    void setBeatSensitivity(float sensitivity);
    void setImprovedTracking(bool improved);
    void setCrossovers(float low, float high);
    void setSpectrumScale(int scale);
    void setLatency(double seconds);
    void setChannel(AudioChannel channel);
    void setReconnect(bool enabled);
    AudioChannel channel() const { return channel_; }
    bool channelSupported() const { return input_ != nullptr && input_->supportsChannel(); }
    bool improvedTracking() const { return analyzer_.improved(); }
    const AudioFeatures& features() const { return analyzer_.features(); }

    bool reconnectEnabled() const { return reconnect_; }
    bool reconnecting() const { return job_ != nullptr && !job_->cancelled.load(); }
    int attempts() const { return attempts_; }
    int reconnects() const { return reconnects_; }
    double lostSeconds() const { return lostFor_; }

private:
    enum class Mode { Off, Demo, Device };

    struct Attempt {
        std::atomic<bool> done{false};
        std::atomic<bool> cancelled{false};
        std::unique_ptr<AudioInput> input;
        std::vector<AudioDevice> devices;
        std::string error;
        bool found = false;
    };

    void handleLost(double dt);
    void startAttempt();
    void finishAttempt();
    void cancelAttempt();
    void deliver(const float* samples, size_t count, int sampleRate);

    InputFactory factory_;
    std::unique_ptr<AudioInput> input_;
    AudioAnalyzer analyzer_;
    SyntheticSource demo_;
    std::vector<AudioDevice> devices_;
    std::vector<float> scratch_;
    std::string selected_;
    std::string error_;
    Mode mode_ = Mode::Off;
    AudioChannel channel_ = AudioChannel::Mix;
    double demoCarry_ = 0.0;
    double silentFor_ = 0.0;
    AudioSink* sink_ = nullptr;
    AudioSink* tap_ = nullptr;
    bool reconnect_ = true;
    double lostFor_ = 0.0;
    double retryIn_ = 0.0;
    double retryDelay_ = 1.0;
    int attempts_ = 0;
    int reconnects_ = 0;
    std::shared_ptr<Attempt> job_;
    std::thread worker_;
};

}
