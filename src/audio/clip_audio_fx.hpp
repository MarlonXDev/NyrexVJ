#pragma once

#include <array>
#include <string>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nvj {

constexpr int kAudioFxVersion = 1;
constexpr int kAudioFxGroupBuses = 8;
constexpr int kAudioFxMasterBus = kAudioFxGroupBuses;
constexpr int kAudioFxLayerBuses = 16;
constexpr int kAudioFxLayerBusBase = kAudioFxMasterBus + 1;
constexpr int kAudioFxBuses = kAudioFxLayerBusBase + kAudioFxLayerBuses;

constexpr float kFxThresholdMinDb = -60.0f;
constexpr float kFxThresholdMaxDb = 0.0f;
constexpr float kFxRatioMin = 1.0f;
constexpr float kFxRatioMax = 20.0f;
constexpr float kFxAttackMinMs = 0.1f;
constexpr float kFxAttackMaxMs = 200.0f;
constexpr float kFxReleaseMinMs = 5.0f;
constexpr float kFxReleaseMaxMs = 2000.0f;
constexpr float kFxKneeMaxDb = 24.0f;
constexpr float kFxMakeupMaxDb = 24.0f;
constexpr float kFxDelayMinMs = 1.0f;
constexpr float kFxDelayMaxMs = 2000.0f;
constexpr float kFxFeedbackMax = 0.95f;
constexpr float kFxToneMinHz = 500.0f;
constexpr float kFxToneMaxHz = 20000.0f;
constexpr float kFxPreDelayMaxMs = 100.0f;
constexpr float kFxBypassRampSeconds = 0.015f;
constexpr int kAudioFxLatencyFrames = 0;
constexpr int kFxMinRate = 8000;
constexpr int kFxMaxRate = 384000;
constexpr size_t kFxEventRingSize = 1024;
constexpr size_t kFxPendingEvents = 256;

struct CompressorSettings {
    bool enabled = false;
    float thresholdDb = -18.0f;
    float ratio = 4.0f;
    float attackMs = 10.0f;
    float releaseMs = 120.0f;
    float kneeDb = 6.0f;
    float makeupDb = 0.0f;
    float mix = 1.0f;

    bool operator==(const CompressorSettings&) const = default;
};

struct DelaySettings {
    bool enabled = false;
    float timeMs = 375.0f;
    float feedback = 0.35f;
    float toneHz = 8000.0f;
    bool pingPong = false;
    float mix = 0.3f;

    bool operator==(const DelaySettings&) const = default;
};

struct ReverbSettings {
    bool enabled = false;
    float size = 0.5f;
    float damping = 0.5f;
    float preDelayMs = 0.0f;
    float mix = 0.25f;

    bool operator==(const ReverbSettings&) const = default;
};

constexpr int kAudioFxOrderCount = 6;

const char* audioFxOrderName(int order);
const char* audioFxOrderLabel(int order);
int audioFxOrderFromName(const std::string& name);
std::array<int, 3> audioFxOrderSteps(int order);

struct AudioFxChainSettings {
    bool bypass = false;
    std::uint8_t order = 0;
    CompressorSettings compressor;
    DelaySettings delay;
    ReverbSettings reverb;

    bool operator==(const AudioFxChainSettings&) const = default;
    bool isDefault() const { return *this == AudioFxChainSettings{}; }
};

struct AudioFxSettings {
    std::array<AudioFxChainSettings, kAudioFxGroupBuses> groups;
    AudioFxChainSettings master;
    std::array<AudioFxChainSettings, kAudioFxLayerBuses> layers;

    bool operator==(const AudioFxSettings&) const = default;
    bool isDefault() const { return *this == AudioFxSettings{}; }
    AudioFxChainSettings& bus(int index) {
        if (index >= kAudioFxLayerBusBase) {
            return layers[static_cast<size_t>(index - kAudioFxLayerBusBase < kAudioFxLayerBuses ? index - kAudioFxLayerBusBase : kAudioFxLayerBuses - 1)];
        }
        return index >= kAudioFxMasterBus ? master : groups[static_cast<size_t>(index < 0 ? 0 : index)];
    }
    const AudioFxChainSettings& bus(int index) const {
        if (index >= kAudioFxLayerBusBase) {
            return layers[static_cast<size_t>(index - kAudioFxLayerBusBase < kAudioFxLayerBuses ? index - kAudioFxLayerBusBase : kAudioFxLayerBuses - 1)];
        }
        return index >= kAudioFxMasterBus ? master : groups[static_cast<size_t>(index < 0 ? 0 : index)];
    }
};

enum class AudioFxParam : std::uint8_t {
    Bypass = 0,
    CompressorEnabled,
    CompressorThreshold,
    CompressorRatio,
    CompressorAttack,
    CompressorRelease,
    CompressorKnee,
    CompressorMakeup,
    CompressorMix,
    DelayEnabled,
    DelayTime,
    DelayFeedback,
    DelayTone,
    DelayPingPong,
    DelayMix,
    ReverbEnabled,
    ReverbSize,
    ReverbDamping,
    ReverbPreDelay,
    ReverbMix,
    Count
};

constexpr int kAudioFxParamCount = static_cast<int>(AudioFxParam::Count);

struct AudioFxParamInfo {
    AudioFxParam param;
    const char* group;
    const char* key;
    float low;
    float high;
    float fallback;
    bool toggle;
    const char* control;
    bool logarithmic;
};

const AudioFxParamInfo& audioFxParamInfo(AudioFxParam param);
float audioFxParamFromUnit(AudioFxParam param, float unit);
float audioFxParamToUnit(AudioFxParam param, float value);
float audioFxParamValue(const AudioFxChainSettings& chain, AudioFxParam param);
bool setAudioFxParam(AudioFxChainSettings& chain, AudioFxParam param, float value);

AudioFxChainSettings sanitisedFxChain(const AudioFxChainSettings& chain);
AudioFxSettings sanitisedFx(const AudioFxSettings& fx);

float reverbDecaySeconds(float size);

struct AudioFxEvent {
    std::uint64_t frame = 0;
    std::uint8_t bus = 0;
    AudioFxParam param = AudioFxParam::Bypass;
    float value = 0.0f;
};

bool isValidAudioFxEvent(const AudioFxEvent& event);
bool audioFxEventFromUnit(int bus, AudioFxParam param, float unit, std::uint64_t frame, AudioFxEvent& out);

class AudioFxEventRing {
public:
    bool push(const AudioFxEvent& event);
    bool pop(AudioFxEvent& event);
    size_t size() const;
    unsigned long long dropped() const { return dropped_.load(std::memory_order_relaxed); }

private:
    std::array<AudioFxEvent, kFxEventRingSize> slots_{};
    std::atomic<std::uint64_t> head_{0};
    std::atomic<std::uint64_t> tail_{0};
    std::atomic<unsigned long long> dropped_{0};
};

class AudioFxChain {
public:
    AudioFxChain();
    ~AudioFxChain();
    AudioFxChain(const AudioFxChain&) = delete;
    AudioFxChain& operator=(const AudioFxChain&) = delete;

    void prepare(int rate);
    void reset();
    void setSettings(const AudioFxChainSettings& settings, bool snap);
    bool setParam(AudioFxParam param, float value);
    const AudioFxChainSettings& settings() const;
    void process(float* stereo, size_t frames);
    bool running() const;
    int latencyFrames() const { return kAudioFxLatencyFrames; }
    float reductionDb() const;
    unsigned long long nonFiniteBlocks() const;
    size_t memoryBytes() const;
    int rate() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
