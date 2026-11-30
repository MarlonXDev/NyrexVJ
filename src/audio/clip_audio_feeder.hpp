#pragma once

#include "audio/clip_audio_mixer.hpp"
#include "audio/clip_audio_source.hpp"

#include <array>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace nvj {

struct FeedCommand {
    unsigned serial = 0;
    std::string path;
    double startSeconds = 0.0;
    bool loop = false;
    double loopIn = 0.0;
    double loopOut = 0.0;
    double endAt = 0.0;
};

struct FeedStatus {
    bool open = false;
    bool failed = false;
    bool ended = false;
    std::string error;
    double duration = 0.0;
    int sampleRate = 0;
    int channels = 0;
    std::string codec;
    unsigned long long chunks = 0;
    unsigned long long seeks = 0;
    unsigned long long loops = 0;
};

using SourceFactory = std::function<std::unique_ptr<AudioFileSource>(const std::string& path, std::string& error)>;

class ClipAudioFeeder {
public:
    static constexpr size_t kTargetChunks = 18;

    explicit ClipAudioFeeder(ClipAudioMixer& mixer);
    ~ClipAudioFeeder();

    void setSourceFactory(SourceFactory factory);
    void start();
    void stop();
    bool threaded() const { return threaded_; }

    void command(int layer, const FeedCommand& command);
    FeedStatus status(int layer) const;
    bool pump();
    double busySeconds() const { return busy_.load(std::memory_order_relaxed); }

private:
    struct Lane {
        FeedCommand wanted;
        FeedCommand applied;
        bool hasApplied = false;
        std::unique_ptr<AudioFileSource> source;
        std::string openedPath;
        FeedStatus status;
        bool ended = false;
        uint32_t generation = 0;
    };

    bool serve(int layer);
    bool apply(int layer, Lane& lane, const FeedCommand& command);
    bool fill(int layer, Lane& lane);
    void run();

    ClipAudioMixer& mixer_;
    SourceFactory factory_;
    mutable std::mutex mutex_;
    std::array<Lane, kClipAudioLayers> lanes_;
    std::condition_variable wake_;
    std::thread thread_;
    std::atomic<bool> stopFlag_{false};
    bool threaded_ = false;
    std::atomic<double> busy_{0.0};
    uint32_t generationCounter_ = 0;
};

}
