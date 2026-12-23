#pragma once

#include "core/record_plan.hpp"
#include "core/stream_output.hpp"
#include "media/stream_status.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

enum class RecordState { Idle, Starting, Recording, Finishing, Finished, Failed, Cancelled };

enum class RecordStop { None, User, DiskFull, Error };

struct RecordStats {
    RecordState state = RecordState::Idle;
    RecordStop stop = RecordStop::None;
    std::string path;
    std::string error;
    std::string detail;
    std::string encoder;
    std::string audioNote;
    uint64_t framesSubmitted = 0;
    uint64_t framesEncoded = 0;
    uint64_t framesRejected = 0;
    uint64_t bytes = 0;
    double videoSeconds = 0.0;
    double audioSeconds = 0.0;
    double audioInsertedSeconds = 0.0;
    double audioDroppedSeconds = 0.0;
    uint64_t audioOverruns = 0;
    double encodeMsAverage = 0.0;
    double encodeMsMax = 0.0;
    int queueDepth = 0;
    int queueDepthMax = 0;
    int poolSize = 0;
    bool audioActive = false;
    bool network = false;
    bool connected = false;
    LinkState link = LinkState::Off;
    std::string lastError;
    uint64_t reconnects = 0;
    uint64_t connectAttempts = 0;
    uint64_t framesAway = 0;
    uint64_t framesStale = 0;
    uint64_t sendTimeouts = 0;
    double connectedSeconds = 0.0;
    double retryInSeconds = 0.0;
    double sendMsAverage = 0.0;
    double sendMsMax = 0.0;
    std::vector<StreamTargetStatus> targets;
};

struct RecorderTestHooks {
    int encodeDelayMs = 0;
    int sendDelayMs = 0;
    int connectDelayMs = 0;
    int failWritesAfter = -1;
    uint64_t minFreeBytes = 0;
    void (*frameTap)(void* user, const uint8_t* rgba, int width, int height, int64_t index) = nullptr;
    void* tapUser = nullptr;
};

struct RecordProbe {
    bool works = false;
    std::string encoder;
    std::string detail;
};

struct RecordCapabilities {
    bool ffmpegLoaded = false;
    std::string problem;
    std::array<RecordProbe, kRecordProfileCount> profiles;

    bool available(RecordProfile profile) const { return profiles[static_cast<size_t>(profile)].works; }
};

RecordCapabilities probeRecordCapabilities();

class VideoRecorder {
public:
    VideoRecorder();
    ~VideoRecorder();
    VideoRecorder(const VideoRecorder&) = delete;
    VideoRecorder& operator=(const VideoRecorder&) = delete;

    void setTestHooks(const RecorderTestHooks& hooks);
    void setNetworkTargets(const std::vector<streamout::Target>& targets);
    bool startTarget(const streamout::Target& target);
    void stopTarget(int slot);
    void setSoundOffset(double seconds);
    bool suspended() const;
    bool hasSound() const;
    int soundChannels() const;
    bool open(const RecordSettings& checked, const std::string& pathUtf8, int audioRate, std::string& error, std::string& detail);
    bool openInBackground(const RecordSettings& checked, const std::string& pathUtf8, int audioRate);
    uint8_t* acquireFrame();
    void submitFrame(uint8_t* frame, int64_t index);
    void discardFrame(uint8_t* frame);
    void submitAudio(const float* samples, size_t frames, double wallSeconds);
    bool submitAudioWaiting(const float* samples, size_t frames, double wallSeconds, double timeoutSeconds);
    void finish(double wallSeconds);
    void cancel();
    void skipQueued();
    bool waitUntilDone(double timeoutSeconds);
    RecordStats stats() const;
    RecordState state() const;
    bool settled() const;
    size_t frameBytes() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
