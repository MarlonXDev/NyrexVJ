#pragma once

#include "audio/clip_audio_mixer.hpp"
#include "audio/clip_audio_source.hpp"

#include <array>
#include <functional>
#include <memory>
#include <string>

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
    std::string path;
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
    static constexpr double kLeaveSeconds = 0.1;

    explicit ClipAudioFeeder(ClipAudioMixer& mixer);
    ~ClipAudioFeeder();
    ClipAudioFeeder(const ClipAudioFeeder&) = delete;
    ClipAudioFeeder& operator=(const ClipAudioFeeder&) = delete;

    void setSourceFactory(SourceFactory factory);
    void start();
    void stop();
    bool threaded() const { return threaded_; }

    void command(int layer, const FeedCommand& command);
    FeedStatus status(int layer) const;
    bool failed(int layer) const;
    bool pump();

private:
    struct Lane;

    void launch(const std::shared_ptr<Lane>& lane);

    ClipAudioMixer& mixer_;
    SourceFactory factory_;
    std::array<std::shared_ptr<Lane>, kSoundLanes> lanes_;
    bool threaded_ = false;
};

}
