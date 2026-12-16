#pragma once

#include "audio/audio_routing.hpp"
#include "audio/clip_audio_driver.hpp"
#include "core/composition.hpp"
#include "core/playhead.hpp"

#include <array>
#include <memory>
#include <string>

namespace nvj {

class Engine;

struct ClipAudioConfig {
    bool enabled = false;
    std::string device;
    int channel = 1;
    std::array<ExtraAudioOutputConfig, kExtraAudioOutputs> outputs{};
    std::string cueDevice;
    float offsetMs = 0.0f;
    bool metronome = false;
    float metronomeVolume = 0.5f;
};

struct ClipAudioCost {
    size_t samples = 0;
    double averageMicros = 0.0;
    double p95Micros = 0.0;
    double p99Micros = 0.0;
    double maxMicros = 0.0;
};

struct ClipAudioLayerInfo {
    int clip = -1;
    bool audio = false;
    bool video = false;
    std::string name;
    std::string note;
};

class ClipAudioSystem {
public:
    static const char* simulatedId() { return "simulated"; }

    void update(Engine& engine, const Composition& comp, const ClipAudioConfig& config, double now);
    void shutdown();
    bool running() const { return running_; }
    const std::string& message() const { return message_; }
    const ClipAudioLayerInfo& layerInfo(int layer) const { return info_[static_cast<size_t>(layer)]; }
    ClipAudioDriver& driver() { return driver_; }
    const ClipAudioDriver& driver() const { return driver_; }
    bool outputOpen() const { return driver_.outputRunning(); }
    bool cueRunning() const { return cue_ != nullptr && cue_->outputRunning(); }
    const std::string& cueMessage() const { return cueMessage_; }
    std::string cueDescription() const { return cue_ ? cue_->outputDescription() : std::string(); }
    ClipAudioCost cost() const;
    void clearCost();
    bool extraRunning(int output) const;
    const std::string& extraMessage(int output) const;
    std::string extraDescription(int output) const;
    AudioRouteUse routeUse() const { return routeUse_; }
    const ClipAudioDriver* extraDriver(int output) const;

private:
    long long metronomeBeat_ = -1;
    struct AudioHead {
        int clip = -1;
        int column = -1;
        Playhead head;
        bool started = false;
        double lastClock = 0.0;
        double lastBeat = 0.0;
    };

    void start(const ClipAudioConfig& config, double now);
    void stop();

    void updateCue(const ClipAudioConfig& config, const Composition& comp, const std::array<LayerAudioRequest, kClipAudioLayers>& requests, double clock, double now);
    void stopCue();
    void updateExtras(const ClipAudioConfig& config, const Composition& comp, const ClipAudioMix& mix, const std::array<LayerAudioRequest, kClipAudioLayers>& requests, const AudioRouteTable& routes, double clock, double now);
    void stopExtra(int output);

    struct ExtraOutput {
        std::unique_ptr<ClipAudioDriver> driver;
        std::string device;
        int channel = 1;
        std::string message;
        double retryAt = 0.0;
        double lastClock = -1.0;
    };
    std::array<ExtraOutput, kExtraAudioOutputs> extras_;
    AudioRouteUse routeUse_{};
    int channel_ = 1;

    ClipAudioDriver driver_;
    std::unique_ptr<ClipAudioDriver> cue_;
    std::string cueDevice_;
    std::string cueMessage_;
    double cueRetryAt_ = 0.0;
    std::array<AudioHead, kLayerCount> heads_;
    std::array<ClipAudioLayerInfo, kLayerCount> info_;
    bool running_ = false;
    std::string device_;
    std::string message_;
    double retryAt_ = 0.0;
    double lastClock_ = -1.0;
    std::array<float, 2048> micros_{};
    size_t microsCount_ = 0;
};

}
