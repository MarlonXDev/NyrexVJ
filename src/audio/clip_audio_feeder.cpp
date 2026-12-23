#include "audio/clip_audio_feeder.hpp"

#include "core/guarded.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace nvj {

ClipAudioFeeder::ClipAudioFeeder(ClipAudioMixer& mixer) : mixer_(mixer) {
    factory_ = [](const std::string& path, std::string& error) { return openAudioSource(path, error); };
}

ClipAudioFeeder::~ClipAudioFeeder() {
    stop();
}

void ClipAudioFeeder::setSourceFactory(SourceFactory factory) {
    std::lock_guard<std::mutex> lock(mutex_);
    factory_ = std::move(factory);
}

void ClipAudioFeeder::start() {
    if (threaded_) {
        return;
    }
    stopFlag_.store(false);
    threaded_ = true;
    thread_ = std::thread(guarded("Clip sound decoder", [this]() { run(); }));
}

void ClipAudioFeeder::stop() {
    if (!threaded_) {
        return;
    }
    stopFlag_.store(true);
    wake_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
    threaded_ = false;
}

void ClipAudioFeeder::command(int layer, const FeedCommand& command) {
    if (layer < 0 || layer >= kClipAudioLayers) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        lanes_[static_cast<size_t>(layer)].wanted = command;
    }
    wake_.notify_all();
}

FeedStatus ClipAudioFeeder::status(int layer) const {
    if (layer < 0 || layer >= kClipAudioLayers) {
        return FeedStatus{};
    }
    std::lock_guard<std::mutex> lock(mutex_);
    return lanes_[static_cast<size_t>(layer)].status;
}

bool ClipAudioFeeder::apply(int layer, Lane& lane, const FeedCommand& command) {
    AudioVoice& voice = mixer_.voice(layer);
    lane.generation = ++generationCounter_;
    voice.setGeneration(lane.generation);
    lane.ended = false;
    if (command.path.empty()) {
        lane.source.reset();
        lane.openedPath.clear();
        std::lock_guard<std::mutex> lock(mutex_);
        lane.status = FeedStatus{};
        return true;
    }
    if (!lane.source || lane.openedPath != command.path) {
        std::string error;
        SourceFactory factory;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            factory = factory_;
        }
        std::unique_ptr<AudioFileSource> source = factory(command.path, error);
        std::lock_guard<std::mutex> lock(mutex_);
        if (!source || !source->ok()) {
            lane.source.reset();
            lane.openedPath = command.path;
            lane.status = FeedStatus{};
            lane.status.failed = true;
            lane.status.error = error.empty() ? "the sound could not be opened" : error;
            lane.ended = true;
            return true;
        }
        lane.source = std::move(source);
        lane.openedPath = command.path;
        const AudioFileInfo& info = lane.source->info();
        const unsigned long long seeks = lane.status.seeks;
        lane.status = FeedStatus{};
        lane.status.seeks = seeks;
        lane.status.open = true;
        lane.status.duration = info.duration;
        lane.status.sampleRate = info.sampleRate;
        lane.status.channels = info.channels;
        lane.status.codec = info.codec;
    }
    if (!lane.source->seek(std::max(command.startSeconds, 0.0))) {
        std::lock_guard<std::mutex> lock(mutex_);
        lane.status.failed = true;
        lane.status.error = "the sound could not be positioned";
        lane.ended = true;
        return true;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    ++lane.status.seeks;
    lane.status.ended = false;
    lane.status.failed = false;
    lane.status.error.clear();
    return true;
}

bool ClipAudioFeeder::fill(int layer, Lane& lane) {
    if (!lane.source || lane.ended) {
        return false;
    }
    AudioVoice& voice = mixer_.voice(layer);
    const FeedCommand& command = lane.applied;
    const bool ranged = command.loop && command.loopOut > command.loopIn + 0.01;
    const double limit = ranged ? command.loopOut : command.endAt;
    const double tiny = 0.5 / static_cast<double>(kClipAudioRate);
    bool worked = false;
    while (voice.chunksQueued() < kTargetChunks) {
        VoiceChunk* chunk = voice.beginWrite();
        if (chunk == nullptr) {
            break;
        }
        chunk->generation = lane.generation;
        chunk->end = false;
        chunk->startTimeline = lane.source->position();
        size_t filled = 0;
        bool sourceDone = false;
        int wraps = 0;
        size_t filledAtWrap = static_cast<size_t>(-1);
        while (filled < kVoiceChunkFrames) {
            size_t want = kVoiceChunkFrames - filled;
            if (limit > 0.0) {
                const double remaining = limit - lane.source->position();
                want = remaining <= tiny ? 0 : std::min<size_t>(want, static_cast<size_t>(std::ceil(remaining * static_cast<double>(kClipAudioRate))));
            }
            size_t got = 0;
            if (want > 0) {
                got = lane.source->read(chunk->data + filled * 2, want);
                filled += got;
            }
            const bool reachedLimit = limit > 0.0 && lane.source->position() >= limit - tiny;
            const bool exhausted = (want > 0 && got < want) || lane.source->atEnd();
            if (!reachedLimit && !exhausted) {
                continue;
            }
            if (!command.loop) {
                sourceDone = true;
                break;
            }
            if (filled == filledAtWrap || ++wraps > 6) {
                sourceDone = true;
                break;
            }
            filledAtWrap = filled;
            if (!lane.source->seek(ranged ? command.loopIn : 0.0)) {
                sourceDone = true;
                break;
            }
            std::lock_guard<std::mutex> lock(mutex_);
            ++lane.status.loops;
        }
        if (filled < kVoiceChunkFrames) {
            std::memset(chunk->data + filled * 2, 0, (kVoiceChunkFrames - filled) * 2 * sizeof(float));
        }
        chunk->frames = static_cast<uint32_t>(filled);
        chunk->end = sourceDone;
        voice.commitWrite();
        worked = true;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ++lane.status.chunks;
            if (sourceDone) {
                lane.status.ended = true;
            }
        }
        if (sourceDone) {
            lane.ended = true;
            break;
        }
    }
    return worked;
}

bool ClipAudioFeeder::serve(int layer) {
    Lane& lane = lanes_[static_cast<size_t>(layer)];
    FeedCommand wanted;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        wanted = lane.wanted;
    }
    bool worked = false;
    if (!lane.hasApplied || wanted.serial != lane.applied.serial) {
        lane.applied = wanted;
        lane.hasApplied = true;
        apply(layer, lane, wanted);
        worked = true;
    }
    if (fill(layer, lane)) {
        worked = true;
    }
    return worked;
}

bool ClipAudioFeeder::pump() {
    bool worked = false;
    for (int layer = 0; layer < kClipAudioLayers; ++layer) {
        if (serve(layer)) {
            worked = true;
        }
    }
    return worked;
}

void ClipAudioFeeder::run() {
    while (!stopFlag_.load()) {
        const auto begin = std::chrono::steady_clock::now();
        const bool worked = pump();
        const double spent = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        busy_.store(busy_.load(std::memory_order_relaxed) + spent, std::memory_order_relaxed);
        if (!worked) {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait_for(lock, std::chrono::milliseconds(4));
        }
    }
}

}
