#pragma once

#include "audio/clip_audio_feeder.hpp"
#include "audio/clip_audio_follow.hpp"
#include "audio/clip_audio_mixer.hpp"
#include "audio/clip_audio_output.hpp"

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>

namespace nvj {

struct OutputWish {
    std::string device;
    int channels = 2;
    int first = 0;

    bool operator==(const OutputWish&) const = default;
};

struct LayerAudioRequest {
    bool wanted = false;
    std::string path;
    int group = 0;
    double position = 0.0;
    double rangeIn = 0.0;
    double rangeOut = 0.0;
    double nominalSpeed = 1.0;
    bool reverse = false;
    bool paused = false;
    bool finished = false;
    bool loops = false;
    long long passes = 0;
};

struct LayerAudioStatus {
    bool wanted = false;
    bool audible = false;
    bool primed = false;
    std::string path;
    FeedStatus feed;
    double drift = 0.0;
    double rate = 1.0;
    double timeline = 0.0;
    unsigned long long restarts = 0;
    unsigned long long corrections = 0;
    unsigned long long underruns = 0;
    unsigned long long underrunFrames = 0;
    int lastReason = 0;
    float peak = 0.0f;
};

class ClipAudioDriver {
public:
    using OutputFactory = std::function<std::unique_ptr<AudioOutput>()>;
    static constexpr double kReopenSeconds = 1.0;
    static constexpr double kRetrySeconds = 5.0;
    static constexpr double kFailedFileSeconds = 10.0;

    explicit ClipAudioDriver(OutputFactory factory = &createAudioOutput);
    ~ClipAudioDriver();
    ClipAudioDriver(const ClipAudioDriver&) = delete;
    ClipAudioDriver& operator=(const ClipAudioDriver&) = delete;

    void setMix(const ClipAudioMix& mix) { mix_ = sanitisedMix(mix); }
    const ClipAudioMix& mix() const { return mix_; }
    void setTransition(const LayerAudioRequest& request, float gainDb);
    void setOffsetSeconds(double seconds) { offset_ = seconds; }
    void setLatencySeconds(double seconds) { fixedLatency_ = seconds; useFixedLatency_ = true; }
    void configureFollow(const FollowSettings& settings);

    bool startOutput(const std::string& deviceId, std::string& error, int channels = 2, int first = 0);
    void startOutputSimulated(double skew = 0.0);
    void startOutputManual(double latencySeconds = 0.04);
    void renderManual(double seconds);
    void stopOutput();
    void keepOutput(const OutputWish& wish, double now);
    void closeOutput();
    bool outputBusy();
    bool waitForOutput(double seconds);
    const std::string& outputMessage() const { return outputMessage_; }
    bool outputRunning() const { return manual_ || (output_ && output_->running()); }
    std::string outputDescription() const { return manual_ ? std::string("Simulated output (clock of the program)") : output_ ? output_->description() : std::string(); }
    double outputLatency() const { return manual_ ? manualLatency_ : output_ ? output_->latencySeconds() : 0.0; }
    unsigned long long outputFaults() const { return output_ ? output_->deviceFaults() : 0ull; }
    int outputChannels() const { return output_ ? output_->outputChannels() : 2; }
    int outputFirstChannel() const { return output_ ? output_->firstChannel() : 0; }

    void startThread();
    void stopThread();

    void update(double wall, const std::array<LayerAudioRequest, kClipAudioLayers>& layers);
    LayerAudioStatus status(int layer) const;
    MixerStats mixerStats() const { return mixer_.stats(); }
    std::uint64_t audioClockFrames() const { return mixer_.audioClockFrames(); }
    double heardDelaySeconds() const;
    bool scheduleFx(int bus, AudioFxParam param, float unit, std::uint64_t frame);
    bool scheduleFxAfter(int bus, AudioFxParam param, float unit, double seconds);
    ClipAudioMixer& mixer() { return mixer_; }
    ClipAudioFeeder& feeder() { return feeder_; }

private:
    struct OutputJob {
        std::atomic<bool> done{false};
        std::unique_ptr<AudioOutput> old;
        std::unique_ptr<AudioOutput> output;
        std::string error;
    };

    void startJob(bool open);
    void takeJob();

    struct Lane {
        AudioFollower follower;
        std::string path;
        unsigned serial = 0;
        bool commanded = false;
        double commandedAt = 0.0;
        FollowOutput last;
        bool wanted = false;
        double rate = 1.0;
    };

    void send(int layer, Lane& lane, const FeedCommand& command, double wall);
    bool failedShortlyBefore(int layer, const Lane& lane, double wall) const;

    ClipAudioMixer mixer_;
    ClipAudioFeeder feeder_;
    std::array<Lane, kSoundLanes> lanes_;
    LayerAudioRequest transition_;
    AudioStrip transitionStrip_;
    OutputFactory factory_;
    std::unique_ptr<AudioOutput> output_;
    std::shared_ptr<OutputJob> job_;
    std::thread worker_;
    OutputWish wish_;
    std::string outputError_;
    std::string outputMessage_;
    double retryAt_ = 0.0;
    bool tried_ = false;
    bool discard_ = false;
    ClipAudioMix mix_;
    double offset_ = 0.0;
    double fixedLatency_ = 0.0;
    bool useFixedLatency_ = false;
    unsigned serialCounter_ = 0;
    bool manual_ = false;
    double manualLatency_ = 0.04;
    double manualCarry_ = 0.0;
    std::vector<float> manualBuffer_;
};

}
