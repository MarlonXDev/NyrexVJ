#pragma once

#include "core/live_source.hpp"
#include "core/settings.hpp"
#include "core/stream_url.hpp"
#include "media/camera_capture.hpp"
#include "render/video_gpu.hpp"

#include <algorithm>
#include <future>
#include <memory>
#include <string>

namespace nvj {

constexpr double kLiveIdleSeconds = 3.0;

class PluginHost;

enum class LiveKind { Ndi, Camera, Plugin, Stream };

struct LivePictureOptions {
    bool deinterlace = false;
    int matrix = 0;
    int range = 0;
};

inline LivePictureOptions livePictureFromBits(int bits) {
    LivePictureOptions options;
    options.deinterlace = (bits & 1) != 0;
    options.matrix = std::min((bits >> 1) & 3, 2);
    options.range = std::min((bits >> 3) & 3, 2);
    return options;
}

inline int livePictureBits(const LivePictureOptions& options) {
    return (options.deinterlace ? 1 : 0) | (std::clamp(options.matrix, 0, 2) << 1) | (std::clamp(options.range, 0, 2) << 3);
}


struct LiveInputConfig {
    LivePictureOptions picture;
    std::string source;
    std::string excluded;
    CameraMode camera;
    stream::Profile streamProfile = stream::Profile::Balanced;
    bool streamAnyAddress = false;
    ReconnectPolicy policy;
    int maxDimension = 1920;
    PluginHost* plugins = nullptr;
};

struct LiveInputInfo {
    LiveStatus status;
    std::string startError;
    double latencyMs = 0.0;
    double latencyMaxMs = 0.0;
    double uploadMs = 0.0;
    unsigned long long uploaded = 0;
    UploadRoute route = UploadRoute::None;
    VideoMemory memory;
    bool active = false;
};

class LiveInput {
public:
    LiveInput(VideoGpu& gpu, LiveKind kind);
    ~LiveInput();
    LiveInput(const LiveInput&) = delete;
    LiveInput& operator=(const LiveInput&) = delete;

    void update(const LiveInputConfig& config, double now);
    void release();
    void releaseAsync();
    bool active() const { return source_ != nullptr; }
    bool hasPicture() const { return uploader_.hasPicture(); }
    GLuint texture() const { return uploader_.texture(); }
    int width() const { return uploader_.width(); }
    int height() const { return uploader_.height(); }
    float scaleX() const { return uploader_.scaleX(); }
    float scaleY() const { return uploader_.scaleY(); }
    bool premultiplied() const { return false; }
    LiveKind kind() const { return kind_; }
    LiveInputInfo info() const;
    void resetLatencyWindow();
    void setObserver(LiveFrameObserver* observer) { observer_ = observer; }
    int ptzSupport() const { return source_ ? source_->ptzSupport() : 0; }
    bool ptz(const PtzCommand& command) { return source_ ? source_->ptz(command) : false; }

private:
    static bool sameConfig(const LiveInputConfig& a, const LiveInputConfig& b, LiveKind kind);
    bool present(const LiveFrame& frame, int maxDimension, const LivePictureOptions& picture);
    void retire();

    VideoGpu& gpu_;
    LiveKind kind_;
    VideoUploader uploader_;
    std::unique_ptr<LiveSource> source_;
    std::future<void> reaper_;
    LiveInputConfig running_;
    LiveFrame scratch_;
    LiveFrameObserver* observer_ = nullptr;
    std::string startError_;
    double retryAt_ = -1.0e9;
    double latencyMs_ = 0.0;
    double latencyMaxMs_ = 0.0;
    double uploadMs_ = 0.0;
    unsigned long long uploaded_ = 0;
    LiveStatus lastStatus_;
};

}
