#pragma once

#include "audio/clip_audio_dsp.hpp"
#include "audio/audio_plugin_host.hpp"
#include "audio/clip_audio_fx.hpp"
#include "audio/clip_audio_types.hpp"
#include "audio/clip_audio_voice.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nvj {

template <class T>
class TripleBuffer {
public:
    void write(const T& value) {
        slots_[writer_] = value;
        const int previous = middle_.exchange(writer_ | kDirty, std::memory_order_acq_rel);
        writer_ = previous & 3;
    }

    bool read(T& out) {
        if ((middle_.load(std::memory_order_acquire) & kDirty) == 0) {
            return false;
        }
        const int previous = middle_.exchange(reader_, std::memory_order_acq_rel);
        reader_ = previous & 3;
        out = slots_[reader_];
        return true;
    }

private:
    static constexpr int kDirty = 4;
    T slots_[3];
    int writer_ = 0;
    int reader_ = 1;
    std::atomic<int> middle_{2};
};

struct VoiceControl {
    bool active = false;
    int group = 0;
    double rate = 1.0;
    bool operator==(const VoiceControl&) const = default;
};

struct MixerControl {
    ClipAudioMix mix;
    std::array<VoiceControl, kSoundLanes> voices;
    AudioStrip transition;
};

struct MixerStats {
    float peakLeft = 0.0f;
    float peakRight = 0.0f;
    float limiterReductionDb = 0.0f;
    unsigned long long blocks = 0;
    unsigned long long frames = 0;
    unsigned long long overSamples = 0;
    unsigned long long limitedSamples = 0;
    unsigned long long clippedSamples = 0;
    double loadPercent = 0.0;
    double maxLoadPercent = 0.0;
    std::array<unsigned long long, kClipAudioLayers> underruns{};
    std::array<float, kClipAudioLayers> layerPeak{};
    std::array<float, kClipAudioGroups> groupPeak{};
    std::array<float, kAudioFxBuses> fxReductionDb{};
    unsigned long long fxEventsApplied = 0;
    unsigned long long fxEventsLate = 0;
    unsigned long long fxEventsDropped = 0;
    unsigned long long fxNonFiniteBlocks = 0;
    int latencyFrames = 0;
};

class ClipAudioMixer {
public:
    static constexpr size_t kMaxBlock = 2048;

    ClipAudioMixer();

    void prepare(int rate);
    void publish(const MixerControl& control);
    AudioVoice& voice(int layer) { return voices_[static_cast<size_t>(layer)]; }
    const AudioVoice& voice(int layer) const { return voices_[static_cast<size_t>(layer)]; }

    void render(float* stereo, size_t frames);
    void setTap(bool on) { tapOn_.store(on, std::memory_order_relaxed); }
    size_t readTap(float* stereo, size_t frames);
    MixerStats stats() const;
    void clearStats();

    std::uint64_t audioClockFrames() const { return fxClock_.load(std::memory_order_acquire); }
    bool scheduleFx(const AudioFxEvent& event);
    static int latencyFramesFor(const ClipAudioMix& mix) { return (mix.limiter ? Limiter::kLookahead : 0) + kAudioFxLatencyFrames; }
    int latencyFrames() const { return latencyFrames_.load(std::memory_order_relaxed); }
    double latencySeconds() const { return static_cast<double>(latencyFrames()) / static_cast<double>(rate_); }
    int rate() const { return rate_; }
    size_t fxMemoryBytes() const;
    void setPlugin(int bus, std::shared_ptr<audioplug::Instance> instance);
    std::shared_ptr<audioplug::Instance> plugin(int bus) const;
    void collectRetiredPlugins(bool audioStopped);
    void setClick(std::uint64_t frame, bool accent, float volume);
    unsigned long long clicksPlayed() const { return clicksPlayed_.load(std::memory_order_relaxed); }

private:
    struct RetiredPlugin {
        std::shared_ptr<audioplug::Instance> instance;
        std::uint64_t after = 0;
    };
    void runPlugin(int bus, float* buffer, size_t frames);
    void renderBlock(float* stereo, size_t frames);
    void renderTransition(size_t frames);
    void accumulate(float* destination, const float* source, size_t frames);
    void applyFxSnapshot(const AudioFxSettings& fx);
    void collectFxEvents(std::uint64_t blockStart, size_t frames);
    void processFx(int bus, float* buffer, size_t frames, std::uint64_t blockStart);
    void applyFxEventsOnly(int bus);

    int rate_ = kClipAudioRate;
    static constexpr size_t kTapFrames = 1u << 15;
    std::array<float, kTapFrames * 2> tap_{};
    std::atomic<size_t> tapWrite_{0};
    size_t tapRead_ = 0;
    std::atomic<bool> tapOn_{false};
    std::array<std::atomic<audioplug::Instance*>, kAudioFxBuses> pluginSlots_{};
    std::array<std::shared_ptr<audioplug::Instance>, kAudioFxBuses> pluginOwned_;
    std::vector<RetiredPlugin> retiredPlugins_;
    std::atomic<std::uint64_t> blocksDone_{0};
    std::array<AudioVoice, kSoundLanes> voices_;
    TripleBuffer<MixerControl> box_;
    MixerControl control_;
    std::array<StripDsp, kClipAudioLayers> layerDsp_;
    std::array<StripDsp, kClipAudioGroups> groupDsp_;
    StripDsp transitionDsp_;
    StripDsp masterDsp_;
    Limiter limiter_;
    std::vector<float> layerBuffer_;
    std::array<std::vector<float>, kClipAudioGroups> groupBuffer_;
    std::vector<float> masterBuffer_;
    std::array<bool, kClipAudioGroups> groupUsed_{};
    std::array<AudioFxChain, kAudioFxBuses> fx_;
    std::array<AudioFxChainSettings, kAudioFxBuses> appliedFx_;
    bool fxConfigured_ = false;
    AudioFxEventRing fxEvents_;
    std::array<AudioFxEvent, kFxPendingEvents> fxPending_{};
    size_t fxPendingCount_ = 0;
    size_t fxBlockCount_ = 0;
    std::atomic<std::uint64_t> fxClock_{0};
    std::atomic<std::uint64_t> clickFrame_{~0ull};
    std::atomic<bool> clickAccent_{false};
    std::atomic<float> clickVolume_{0.0f};
    std::atomic<unsigned long long> clicksPlayed_{0};
    std::uint64_t clickStarted_ = ~0ull;
    size_t clickPos_ = ~size_t(0);
    float clickHz_ = 1000.0f;
    float clickGain_ = 0.0f;
    void renderClick(float* buffer, size_t frames, std::uint64_t blockStart);
    std::atomic<int> latencyFrames_{Limiter::kLookahead};
    std::array<std::atomic<float>, kAudioFxBuses> fxReduction_{};
    std::atomic<unsigned long long> fxApplied_{0};
    std::atomic<unsigned long long> fxLate_{0};
    std::atomic<unsigned long long> fxRejected_{0};
    std::atomic<unsigned long long> fxNonFinite_{0};

    std::atomic<float> peakLeft_{0.0f};
    std::atomic<float> peakRight_{0.0f};
    std::atomic<float> reduction_{0.0f};
    std::atomic<unsigned long long> blocks_{0};
    std::atomic<unsigned long long> frames_{0};
    std::atomic<unsigned long long> over_{0};
    std::atomic<unsigned long long> limited_{0};
    std::atomic<unsigned long long> clipped_{0};
    std::atomic<double> load_{0.0};
    std::atomic<double> maxLoad_{0.0};
    std::array<std::atomic<float>, kClipAudioLayers> layerPeak_{};
    std::array<std::atomic<float>, kClipAudioGroups> groupPeak_{};
    unsigned long long clippedLocal_ = 0;
};

}
