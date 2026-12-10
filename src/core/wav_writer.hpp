#pragma once

#include "audio/audio_sink.hpp"

#include <atomic>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <string>

namespace nvj {

constexpr std::uint64_t kMaxSoundFileBytes = 0xFFFFFF00ull;

class AudioSplit : public AudioSink {
public:
    AudioSplit(AudioSink* first, AudioSink* second) : first_(first), second_(second) {}
    void pushSamples(const float* samples, size_t count, int sampleRate) override {
        if (first_ != nullptr) {
            first_->pushSamples(samples, count, sampleRate);
        }
        if (second_ != nullptr) {
            second_->pushSamples(samples, count, sampleRate);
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
    void pushSamples(const float* samples, size_t count, int sampleRate) override;

private:
    void writeHeader();

    mutable std::mutex mutex_;
    std::fstream file_;
    std::atomic<bool> recording_{false};
    std::uint64_t dataBytes_ = 0;
    int rate_ = 0;
    std::string path_;
};

}
