#pragma once

#include "audio/audio_analyzer.hpp"
#include "audio/audio_input.hpp"
#include "audio/audio_sink.hpp"
#include "audio/gap_filler.hpp"
#include "audio/sound_delay.hpp"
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
    void choose(const std::string& id);
    const std::string& selected() const { return selected_; }
    const std::string& error() const { return error_; }
    bool active() const { return mode_ != Mode::Off; }
    bool lost() const;
    bool opening() const { return mode_ == Mode::Device && opening_; }
    bool awaited() const { return opening() || (lost() && reconnect_); }
    bool waiting() const { return deviceActive() && input_->waiting(); }
    bool deviceActive() const { return mode_ == Mode::Device && input_ != nullptr && input_->running(); }
    int sampleRate() const { return mode_ == Mode::Device && input_ != nullptr ? input_->sampleRate() : 0; }
    void setSink(AudioSink* sink) { sink_ = sink; }
    void setTap(AudioSink* tap) { tap_ = tap; }
    bool noSignal() const { return mode_ == Mode::Device && !waiting() && silentFor_ > 3.0; }
    void update(double dt, float demoBpm);
    AudioAnalyzer& analyzer() { return analyzer_; }
    const AudioAnalyzer& analyzer() const { return analyzer_; }
    void setGain(float gain);
    void setSmoothing(float smoothing);
    void setBeatSensitivity(float sensitivity);
    void setImprovedTracking(bool improved);
    void setCrossovers(float low, float high);
    void setSpectrumScale(int scale);
    void setLatency(double seconds);
    void setDelay(double seconds);
    void setChannel(AudioChannel channel) { channel_ = channel; }
    void setReconnect(bool enabled);
    AudioChannel channel() const { return channel_; }
    double delaySeconds() const { return delay_.seconds(); }
    bool improvedTracking() const { return analyzer_.improved(); }
    const AudioFeatures& features() const { return analyzer_.features(); }

    bool reconnectEnabled() const { return reconnect_; }
    bool reconnecting() const { return job_ != nullptr && job_->opens && !job_->cancelled.load(); }
    int attempts() const { return attempts_; }
    int reconnects() const { return reconnects_; }
    double lostSeconds() const { return lostFor_; }
    size_t stuckDevices() const { return stuck_.size(); }

private:
    enum class Mode { Off, Demo, Device };

    struct Attempt {
        std::atomic<bool> done{false};
        std::atomic<bool> cancelled{false};
        std::atomic<bool> closing{false};
        std::vector<std::unique_ptr<AudioInput>> retired;
        std::unique_ptr<AudioInput> input;
        std::vector<AudioDevice> devices;
        std::string error;
        bool opens = false;
        bool chosen = false;
    };

    struct StuckWorker {
        std::shared_ptr<Attempt> job;
        std::thread thread;
    };

    void forget();
    void beginDevice(const std::string& id);
    void retireInput();
    void handleLost(double dt);
    void startAttempt(bool open);
    void startNeededAttempt();
    void setAsideStuck(double dt);
    void finishAttempt();
    void adopt(std::unique_ptr<AudioInput> input);
    void cancelAttempt();
    void applyDelay(double dt, int rate);
    void deliver(int rate);

    InputFactory factory_;
    std::unique_ptr<AudioInput> input_;
    std::vector<std::unique_ptr<AudioInput>> retired_;
    AudioAnalyzer analyzer_;
    SyntheticSource demo_;
    std::vector<AudioDevice> devices_;
    std::vector<float> stereo_;
    std::vector<float> mono_;
    GapFiller gaps_;
    SoundDelay delay_;
    double delayWanted_ = 0.0;
    double delaySettled_ = 0.0;
    std::string selected_;
    std::string error_;
    Mode mode_ = Mode::Off;
    AudioChannel channel_ = AudioChannel::Mix;
    double demoCarry_ = 0.0;
    double silentFor_ = 0.0;
    AudioSink* sink_ = nullptr;
    AudioSink* tap_ = nullptr;
    bool reconnect_ = true;
    bool opening_ = false;
    double lostFor_ = 0.0;
    double retryIn_ = 0.0;
    double retryDelay_ = 1.0;
    int attempts_ = 0;
    int reconnects_ = 0;
    double jobFor_ = 0.0;
    std::shared_ptr<Attempt> job_;
    std::thread worker_;
    std::vector<StuckWorker> stuck_;
};

}
