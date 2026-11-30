#pragma once

#include "audio/clip_audio_dsp.hpp"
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
    std::array<VoiceControl, kClipAudioLayers> voices;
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
    MixerStats stats() const;
    void clearStats();

private:
    void renderBlock(float* stereo, size_t frames);
    void accumulate(float* destination, const float* source, size_t frames);

    int rate_ = kClipAudioRate;
    std::array<AudioVoice, kClipAudioLayers> voices_;
    TripleBuffer<MixerControl> box_;
    MixerControl control_;
    std::array<StripDsp, kClipAudioLayers> layerDsp_;
    std::array<StripDsp, kClipAudioGroups> groupDsp_;
    StripDsp masterDsp_;
    Limiter limiter_;
    std::vector<float> layerBuffer_;
    std::array<std::vector<float>, kClipAudioGroups> groupBuffer_;
    std::vector<float> masterBuffer_;
    std::array<bool, kClipAudioGroups> groupUsed_{};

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
    unsigned long long clippedLocal_ = 0;
};

}
