#pragma once

#include "audio/audio_sink.hpp"
#include "audio/rate_matcher.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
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
    bool start(const std::string& pathUtf8, std::string& error, std::uint64_t maxBytes = kMaxSoundFileBytes);
    void stop();
    bool recording() const { return recording_.load(); }
    bool takeFailure() { return failed_.exchange(false); }
    double seconds() const;
    const std::string& path() const { return path_; }
    void pushStereo(const float* stereo, size_t frames, int sampleRate) override;

private:
    std::filesystem::path partPath() const;
    bool openPart();
    void closePart();
    void giveUp();
    void writeHeader();
    double partSeconds() const;

    mutable std::mutex mutex_;
    std::fstream file_;
    std::atomic<bool> recording_{false};
    std::atomic<bool> failed_{false};
    std::uint64_t maxBytes_ = kMaxSoundFileBytes;
    std::uint64_t dataBytes_ = 0;
    std::uint64_t headerBytes_ = 0;
    double finishedSeconds_ = 0.0;
    int part_ = 1;
    StreamResampler resampler_;
    std::vector<float> converted_;
    std::vector<std::int16_t> pcm_;
    int rate_ = 0;
    std::string path_;
};

}
