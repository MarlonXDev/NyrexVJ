#pragma once

#include "audio/audio_sink.hpp"
#include "core/record_plan.hpp"
#include "core/stream_output.hpp"
#include "media/stream_sound.hpp"
#include "media/video_recorder.hpp"
#include "render/gl_util.hpp"

#include <glad/gl.h>

#include <memory>
#include <string>
#include <vector>

namespace nvj {

enum class RecordEvent { None, Finished, Failed, Cancelled };

struct RecordStatus {
    RecordState state = RecordState::Idle;
    RecordStop stop = RecordStop::None;
    std::string path;
    std::string error;
    std::string detail;
    std::string encoder;
    std::string audioNote;
    int width = 0;
    int height = 0;
    int fps = 0;
    uint64_t frames = 0;
    uint64_t bytes = 0;
    uint64_t droppedPool = 0;
    uint64_t droppedReadback = 0;
    uint64_t missedSlots = 0;
    uint64_t surplusFrames = 0;
    uint64_t sizeChanges = 0;
    double seconds = 0.0;
    double audioSeconds = 0.0;
    double audioInsertedSeconds = 0.0;
    double audioDroppedSeconds = 0.0;
    uint64_t audioOverruns = 0;
    double encodeMs = 0.0;
    double encodeMsMax = 0.0;
    double captureMs = 0.0;
    double captureMsMax = 0.0;
    int queue = 0;
    int queueMax = 0;
    int pool = 0;
    bool audio = false;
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
    double sendMs = 0.0;
    double sendMsMax = 0.0;
    std::vector<StreamTargetStatus> targets;

    uint64_t dropped() const { return droppedPool + droppedReadback; }
    double load() const { return fps > 0 ? encodeMs * static_cast<double>(fps) / 1000.0 : 0.0; }
};

struct RecordPart {
    RecordEvent event = RecordEvent::None;
    bool neverStarted = false;
    RecordStatus status;
};

constexpr double kSplitOverlapSeconds = 1.0;

class Recorder : public AudioSink {
public:
    Recorder();
    ~Recorder() override;
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    bool start(const RecordSettings& requested, int sourceWidth, int sourceHeight, int audioRate, const std::string& pathUtf8, std::string& error, std::string& detail);
    bool startNetwork(const RecordSettings& requested, const std::vector<streamout::Target>& targets, int sourceWidth, int sourceHeight, std::string& error, std::string& detail);
    bool startTarget(const streamout::Target& target);
    void stopTarget(int slot);
    void setSoundOffset(double seconds);
    void pullSound(StereoSource* source);
    StereoPeaks takeSoundPeaks() { return pump_.takePeaks(); }
    void capture(GLuint texture, int sourceWidth, int sourceHeight, double nowSeconds);
    void stop(double nowSeconds);
    void cancel();
    bool split(const std::string& pathUtf8, std::string& error, std::string& detail);
    bool splitting() const { return following_ != nullptr; }
    int partsClosing() const { return static_cast<int>(closing_.size()); }
    bool takePart(RecordPart& part);
    RecordEvent service();
    void shutdown(double timeoutSeconds);
    void pushStereo(const float* stereo, size_t frames, int sampleRate) override;
    bool startExact(const RecordSettings& requested, int sourceWidth, int sourceHeight, int audioRate, const std::string& pathUtf8, std::string& error, std::string& detail);
    bool captureExact(GLuint texture, int sourceWidth, int sourceHeight, int64_t index, double timeoutSeconds, std::string& error);
    bool pushStereoExact(const float* stereo, size_t frames, double mediaSeconds, double timeoutSeconds);
    bool finishExact(double mediaSeconds, std::string& error);
    bool exact() const { return exact_; }
    void setNow(double (*clock)());
    void setBackgroundStart(bool on) { backgroundStart_ = on; }

    bool active() const;
    bool recording() const;
    RecordStatus status() const;
    void setTestHooks(const RecorderTestHooks& hooks);

private:
    struct Slot {
        GLuint buffer = 0;
        GLsync fence = nullptr;
        uint8_t* frame = nullptr;
        int64_t index = 0;
        bool busy = false;
    };

    static constexpr int kSlots = 3;

    bool begin(const RecordSettings& requested, const std::vector<streamout::Target>& targets, int sourceWidth, int sourceHeight, int audioRate, const std::string& pathUtf8, std::string& error, std::string& detail);
    const float* soundForFile(const float* stereo, size_t frames);
    bool ensureGl();
    void harvest(bool wait);
    void finishWhenHarvested();
    void releaseGl();
    void abandonSlots();
    void swapTake(Recorder& other);
    void passOn(double nowSeconds);
    void dropFollowing();
    void serviceParts();
    void readBack(GLuint texture, int sourceWidth, int sourceHeight, uint8_t* frame, int64_t index);

    std::unique_ptr<VideoRecorder> video_;
    RecordSettings settings_;
    FrameSchedule schedule_;
    Slot slots_[kSlots];
    GLuint readFramebuffer_ = 0;
    RenderTarget target_;
    int oldest_ = 0;
    int next_ = 0;
    int busy_ = 0;
    int lastSourceWidth_ = 0;
    int lastSourceHeight_ = 0;
    bool glReady_ = false;
    bool reported_ = true;
    bool firstFrame_ = true;
    bool exact_ = false;
    bool backgroundStart_ = false;
    bool stopping_ = false;
    double stopWall_ = 0.0;
    bool network_ = false;
    bool away_ = false;
    uint64_t awaySlots_ = 0;
    double origin_ = 0.0;
    double (*clock_)() = nullptr;
    uint64_t droppedPool_ = 0;
    uint64_t droppedReadback_ = 0;
    uint64_t sizeChanges_ = 0;
    uint64_t captured_ = 0;
    double captureMs_ = 0.0;
    double captureMsMax_ = 0.0;
    RecorderTestHooks hooks_;
    SoundPump pump_;
    std::vector<float> mixed_;
    std::string path_;
    int audioRate_ = 0;
    std::unique_ptr<Recorder> following_;
    double overlapUntil_ = -1.0;
    std::vector<std::unique_ptr<Recorder>> closing_;
    std::vector<RecordPart> parts_;
};

double steadyNowSeconds();

}
