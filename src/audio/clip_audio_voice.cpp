#include "audio/clip_audio_voice.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

AudioVoice::AudioVoice() : chunks_(new VoiceChunk[kVoiceChunkCount]) {}

VoiceChunk* AudioVoice::beginWrite() {
    const uint64_t w = write_.load(std::memory_order_relaxed);
    const uint64_t r = read_.load(std::memory_order_acquire);
    if (w - r >= kVoiceChunkCount) {
        return nullptr;
    }
    return &chunks_[w % kVoiceChunkCount];
}

void AudioVoice::commitWrite() {
    write_.store(write_.load(std::memory_order_relaxed) + 1, std::memory_order_release);
}

size_t AudioVoice::chunksQueued() const {
    return static_cast<size_t>(write_.load(std::memory_order_acquire) - read_.load(std::memory_order_acquire));
}

void AudioVoice::flush() {
    haveChunk_ = false;
    stage_ = 0;
    streamEnded_ = false;
    hadData_ = false;
    starving_ = false;
    fraction_ = 0.0;
    ended_.store(false, std::memory_order_relaxed);
    active_.store(false, std::memory_order_relaxed);
}

void AudioVoice::resetReader() {
    flush();
}

bool AudioVoice::openChunk() {
    for (;;) {
        const uint64_t r = read_.load(std::memory_order_relaxed);
        const uint64_t w = write_.load(std::memory_order_acquire);
        if (r == w) {
            return false;
        }
        const VoiceChunk& chunk = chunks_[r % kVoiceChunkCount];
        if (chunk.generation != generation_.load(std::memory_order_acquire)) {
            read_.store(r + 1, std::memory_order_release);
            discarded_.fetch_add(1, std::memory_order_relaxed);
            continue;
        }
        chunkOffset_ = 0;
        haveChunk_ = true;
        return true;
    }
}

bool AudioVoice::nextFrame(float* frame, double& timeline) {
    for (;;) {
        if (!haveChunk_ && !openChunk()) {
            return false;
        }
        const uint64_t r = read_.load(std::memory_order_relaxed);
        const VoiceChunk& chunk = chunks_[r % kVoiceChunkCount];
        if (chunkOffset_ >= chunk.frames) {
            const bool last = chunk.end;
            haveChunk_ = false;
            read_.store(r + 1, std::memory_order_release);
            if (last) {
                streamEnded_ = true;
                ended_.store(true, std::memory_order_relaxed);
                return false;
            }
            continue;
        }
        frame[0] = chunk.data[chunkOffset_ * 2];
        frame[1] = chunk.data[chunkOffset_ * 2 + 1];
        timeline = chunk.startTimeline + static_cast<double>(chunkOffset_) / static_cast<double>(kClipAudioRate);
        ++chunkOffset_;
        return true;
    }
}

size_t AudioVoice::read(float* stereo, size_t frames, double rate) {
    const uint32_t generation = generation_.load(std::memory_order_acquire);
    if (generation != readerGeneration_) {
        readerGeneration_ = generation;
        flush();
        flushes_.fetch_add(1, std::memory_order_relaxed);
    }
    if (!std::isfinite(rate) || rate <= 0.0) {
        std::memset(stereo, 0, frames * 2 * sizeof(float));
        return 0;
    }
    rate = std::min(rate, 8.0);
    size_t produced = 0;
    bool starved = false;
    while (produced < frames && !starved) {
        if (stage_ == 0) {
            if (!nextFrame(a_, aTimeline_)) {
                starved = true;
                break;
            }
            stage_ = 1;
        }
        if (stage_ == 1) {
            if (!nextFrame(b_, bTimeline_)) {
                starved = true;
                break;
            }
            stage_ = 2;
            fraction_ = 0.0;
            hadData_ = true;
        }
        while (fraction_ >= 1.0) {
            float next[2];
            double nextTimeline = 0.0;
            if (!nextFrame(next, nextTimeline)) {
                starved = true;
                break;
            }
            a_[0] = b_[0];
            a_[1] = b_[1];
            aTimeline_ = bTimeline_;
            b_[0] = next[0];
            b_[1] = next[1];
            bTimeline_ = nextTimeline;
            fraction_ -= 1.0;
        }
        if (starved) {
            break;
        }
        const float f = static_cast<float>(fraction_);
        stereo[2 * produced] = a_[0] + (b_[0] - a_[0]) * f;
        stereo[2 * produced + 1] = a_[1] + (b_[1] - a_[1]) * f;
        ++produced;
        fraction_ += rate;
    }
    if (produced < frames) {
        std::memset(stereo + produced * 2, 0, (frames - produced) * 2 * sizeof(float));
        if (streamEnded_) {
            stage_ = 0;
            haveChunk_ = false;
        } else if (hadData_) {
            if (!starving_) {
                underruns_.fetch_add(1, std::memory_order_relaxed);
            }
            underrunFrames_.fetch_add(frames - produced, std::memory_order_relaxed);
            starving_ = true;
        }
    } else {
        starving_ = false;
    }
    framesRead_.fetch_add(produced, std::memory_order_relaxed);
    if (stage_ == 2) {
        timeline_.store(aTimeline_ + fraction_ / static_cast<double>(kClipAudioRate), std::memory_order_relaxed);
    }
    active_.store(stage_ == 2, std::memory_order_relaxed);
    return produced;
}

}
