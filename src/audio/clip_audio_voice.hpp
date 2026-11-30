#pragma once

#include "audio/clip_audio_types.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nvj {

constexpr size_t kVoiceChunkFrames = 1024;
constexpr size_t kVoiceChunkCount = 64;

struct VoiceChunk {
    uint32_t generation = 0;
    uint32_t frames = 0;
    bool end = false;
    double startTimeline = 0.0;
    float data[kVoiceChunkFrames * 2] = {};
};

struct VoiceStats {
    unsigned long long underruns = 0;
    unsigned long long underrunFrames = 0;
    unsigned long long discardedChunks = 0;
    unsigned long long flushes = 0;
};

class AudioVoice {
public:
    AudioVoice();

    VoiceChunk* beginWrite();
    void commitWrite();
    size_t chunksQueued() const;

    void setGeneration(uint32_t generation) { generation_.store(generation, std::memory_order_release); }
    uint32_t generation() const { return generation_.load(std::memory_order_acquire); }

    size_t read(float* stereo, size_t frames, double rate);
    void resetReader();

    double timeline() const { return timeline_.load(std::memory_order_relaxed); }
    bool active() const { return active_.load(std::memory_order_relaxed); }
    bool ended() const { return ended_.load(std::memory_order_relaxed); }
    unsigned long long underruns() const { return underruns_.load(std::memory_order_relaxed); }
    unsigned long long underrunFrames() const { return underrunFrames_.load(std::memory_order_relaxed); }
    unsigned long long discardedChunks() const { return discarded_.load(std::memory_order_relaxed); }
    unsigned long long flushes() const { return flushes_.load(std::memory_order_relaxed); }
    unsigned long long framesRead() const { return framesRead_.load(std::memory_order_relaxed); }

private:
    bool nextFrame(float* frame, double& timeline);
    bool openChunk();
    void flush();

    std::unique_ptr<VoiceChunk[]> chunks_;
    std::atomic<uint64_t> write_{0};
    std::atomic<uint64_t> read_{0};
    std::atomic<uint32_t> generation_{0};

    uint32_t readerGeneration_ = 0;
    bool haveChunk_ = false;
    size_t chunkOffset_ = 0;
    float a_[2] = {0.0f, 0.0f};
    float b_[2] = {0.0f, 0.0f};
    double aTimeline_ = 0.0;
    double bTimeline_ = 0.0;
    double fraction_ = 0.0;
    int stage_ = 0;
    bool streamEnded_ = false;
    bool hadData_ = false;

    std::atomic<double> timeline_{0.0};
    std::atomic<bool> active_{false};
    std::atomic<bool> ended_{false};
    std::atomic<unsigned long long> underruns_{0};
    std::atomic<unsigned long long> underrunFrames_{0};
    std::atomic<unsigned long long> discarded_{0};
    std::atomic<unsigned long long> flushes_{0};
    std::atomic<unsigned long long> framesRead_{0};
    bool starving_ = false;
};

}
