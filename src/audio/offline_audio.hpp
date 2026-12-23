#pragma once

#include "audio/audio_analyzer.hpp"
#include "audio/audio_features.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr size_t kMaxWavBytes = 400u * 1024u * 1024u;
constexpr int kMinWavRate = 8000;
constexpr int kMaxWavRate = 192000;

struct WavData {
    int sampleRate = 0;
    int channels = 0;
    int bits = 0;
    std::vector<float> mono;
    std::vector<float> side;

    double seconds() const { return sampleRate > 0 ? static_cast<double>(mono.size()) / static_cast<double>(sampleRate) : 0.0; }
};

bool parseWav(const uint8_t* data, size_t size, WavData& out, std::string& error);
bool loadWav(const std::string& pathUtf8, WavData& out, std::string& error);

class OfflineAudio {
public:
    void begin(const WavData* source, int fps, double startSeconds);
    void step(int64_t frame);
    const AudioFeatures& features() const { return analyzer_.features(); }
    const float* samples() const { return chunk_.data(); }
    const float* stereo() const { return stereo_.data(); }
    size_t sampleCount() const { return chunk_.size(); }
    int sampleRate() const { return rate_; }
    bool exhausted() const { return exhausted_; }

private:
    AudioAnalyzer analyzer_;
    const WavData* source_ = nullptr;
    std::vector<float> chunk_;
    std::vector<float> stereo_;
    int fps_ = 30;
    int rate_ = 48000;
    int64_t origin_ = 0;
    bool exhausted_ = false;
};

}
