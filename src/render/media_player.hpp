#pragma once

#include "core/async_load.hpp"
#include "core/gpu_diag.hpp"
#include "core/optical_flow.hpp"
#include "core/playhead.hpp"
#include "media/playback_driver.hpp"
#include "media/video_redirect.hpp"
#include "media/video_decoder.hpp"
#include "render/flow_session.hpp"
#include "render/gl_util.hpp"
#include "render/texture_upload.hpp"
#include "render/video_gpu.hpp"
#include "scene3d/scene_model.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace nvj {

enum class MediaState { Idle, Loading, Ready, Failed };

class MediaPlayer {
public:
    MediaPlayer(std::string label, std::string path, bool video, VideoGpu* gpu = nullptr, const VideoOptions& options = VideoOptions());
    ~MediaPlayer();
    MediaPlayer(const MediaPlayer&) = delete;
    MediaPlayer& operator=(const MediaPlayer&) = delete;

    MediaState poll(bool urgent = true);
    bool update(double clock);
    bool update(double clock, double beat);
    bool prepare(const ClipPlayback& playback);
    void setPlayback(const ClipPlayback& playback);
    void scrubTo(double position);
    void jumpTo(double clock, double beats, double beat);
    void rebase(double beat);
    void stepFrames(int frames);
    void resumeFromPause() { driver_.resume(); }
    bool heldAtPause() const { return driver_.head().held(); }
    void setExactFrames(bool exact) { exactFrames_ = exact; }
    unsigned long long exactMisses() const { return decoder_ ? decoder_->exactMisses() : 0ull; }
    double position() const;
    double framePeriod() const;
    bool controllable() const { return video_ && state_ == MediaState::Ready && info_.duration > 0.0; }
    const Playhead& playhead() const { return driver_.head(); }
    void touch();
    double idleSeconds() const;
    void release();
    void retry();

    MediaState state() const { return state_; }
    bool ready() const { return state_ == MediaState::Ready && hasPicture(); }
    bool isVideo() const { return video_; }
    const std::string& label() const { return label_; }
    const std::string& path() const { return path_; }
    const std::string& error() const { return error_; }
    GLuint texture() const { return flowTexture_ != 0 ? flowTexture_ : (uploader_ ? uploader_->texture() : texture_); }
    int width() const;
    int height() const;
    float scaleX() const { return flowTexture_ != 0 ? 1.0f : (uploader_ ? uploader_->scaleX() : 1.0f); }
    float scaleY() const { return flowTexture_ != 0 ? 1.0f : (uploader_ ? uploader_->scaleY() : 1.0f); }
    bool ycocg() const { return flowTexture_ == 0 && uploader_ && uploader_->ycocg(); }
    bool premultiplied() const { return !video_; }
    const VideoInfo& videoInfo() const { return info_; }
    unsigned long long gpuBytes() const;
    unsigned long long knownGpuBytes() const { return state_ == MediaState::Ready ? gpuBytes() : lastGpuBytes_; }
    VideoMemory videoMemory() const;
    VideoStatus status() const;
    UploadStats uploadStats() const;
    UploadRoute uploadRoute() const;
    bool safeUpload() const { return safeUpload_; }
    void setVideoOptions(const VideoOptions& options);
    void setMemoryProbe(std::function<gpudiag::DriverMemory()> probe) { memoryProbe_ = std::move(probe); }
    const VideoOptions& videoOptions() const { return options_; }
    void setFlowSettings(const flow::Settings& settings);
    flow::Settings flowSettings() const { return flowSettings_; }
    FlowStatus flowStatus() const;
    bool flowEngaged() const { return flowTexture_ != 0; }
    double lastClock() const { return clock_; }
    bool convertedActive() const { return convertedActive_; }
    bool convertedRetired() const { return convertedRetired_; }
    const std::string& openedPath() const { return openPath_; }

    bool thumbnailDone = false;
    bool usedByDeck = false;

private:
    struct ImageLoad {
        SceneImage image;
        std::vector<SceneImage> frames;
        std::vector<int> delays;
        bool ok = false;
        std::string error;
    };
    struct VideoLoad {
        std::unique_ptr<VideoDecoder> decoder;
        bool ok = false;
        std::string error;
    };

    bool hasPicture() const;
    bool present(double seconds);
    bool noteShown(bool shown);
    void installDecoder(std::unique_ptr<VideoDecoder> decoder);
    void start(bool urgent);
    void pollVideo();
    void pollImage();
    void fail(const std::string& reason, const char* what);
    void dropLoads();
    void dropDecoder();
    VideoOptions effectiveOptions() const;
    void serviceUpgrade();
    void retireConverted(const std::string& reason);
    void destroyTexture();
    void forgetFrames();
    bool presentFlow(const std::shared_ptr<const VideoFrame>& frame, double seconds);

    std::string label_;
    std::string path_;
    bool video_ = false;
    MediaState state_ = MediaState::Idle;
    std::string error_;
    GLuint texture_ = 0;
    int width_ = 0;
    int height_ = 0;
    bool mipmaps_ = false;
    bool hasPicture_ = false;
    std::vector<SceneImage> gifFrames_;
    std::vector<int> gifDelays_;
    int gifTotalMs_ = 0;
    int gifShown_ = -1;
    bool safeUpload_ = false;
    bool exactFrames_ = false;
    bool hardwareRetired_ = false;
    std::string hardwareFailure_;
    VideoGpu* gpu_ = nullptr;
    std::function<gpudiag::DriverMemory()> memoryProbe_;
    gpudiag::DriverMemory openBefore_;
    bool openPending_ = false;
    OpenMemory openMemory_;
    VideoOptions options_;
    std::unique_ptr<VideoUploader> uploader_;
    std::unique_ptr<FlowSession> flow_;
    flow::Settings flowSettings_;
    GLuint flowTexture_ = 0;
    double clock_ = 0.0;
    double lastBeat_ = 0.0;
    PlaybackDriver driver_;
    unsigned long long lastFrame_ = 0;
    AsyncLoad<ImageLoad> imageLoad_;
    TextureUpload upload_;
    bool uploadMipmaps_ = false;
    unsigned long long lastGpuBytes_ = 0;
    AsyncLoad<VideoLoad> videoLoad_;
    std::unique_ptr<VideoDecoder> decoder_;
    VideoInfo info_;
    std::string openPath_;
    bool convertedActive_ = false;
    bool convertedRetired_ = false;
    std::uint64_t redirectGeneration_ = 0;
    std::string upgradePath_;
    AsyncLoad<VideoLoad> upgradeLoad_;
    std::chrono::steady_clock::time_point lastUse_ = std::chrono::steady_clock::now();
};

}
