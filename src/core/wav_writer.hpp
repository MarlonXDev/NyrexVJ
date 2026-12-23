#pragma once

#include "audio/audio_sink.hpp"
#include "audio/rate_matcher.hpp"

#include <atomic>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace nvj {

constexpr std::uint64_t kMaxSoundFileBytes = 0xFFFFFF00ull;

class AudioSplit : public AudioSink {
public:
    AudioSplit(AudioSink* first, AudioSink* second) : first_(first), second_(second) {}
    void pushStereo(const float* stereo, size_t frames, int sampleRate) override {
        if (first_ != nullptr) {
            first_->pushStereo(stereo, frames, sampleRate);
        }
        if (second_ != nullptr) {
            second_->pushStereo(stereo, frames, sampleRate);
        }
    }

private:
    AudioSink* first_;
    AudioSink* second_;
};

class WavWriter : public AudioSink {
public:
    ~WavWriter() override;
    bool start(const std::string& pathUtf8, std::string& error);
    void stop();
    bool recording() const { return recording_.load(); }
    double seconds() const;
    const std::string& path() const { return path_; }
    void pushStereo(const float* stereo, size_t frames, int sampleRate) override;

private:
    void writeHeader();

    mutable std::mutex mutex_;
    std::fstream file_;
    std::atomic<bool> recording_{false};
    std::uint64_t dataBytes_ = 0;
    StreamResampler resampler_;
    std::vector<float> converted_;
    std::vector<std::int16_t> pcm_;
    int rate_ = 0;
    std::string path_;
};

}
