#pragma once

#include "render/gl_dx_interop.hpp"
#include "core/color_model.hpp"
#include "core/frame_stats.hpp"
#include "media/copy_ledger.hpp"
#include "media/video_types.hpp"
#include "render/color_gpu.hpp"
#include "render/gl_util.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace nvj {

struct VideoGpuCaps {
    bool detected = false;
    bool conversion = false;
    bool compressedTextures = false;
    bool pixelBuffers = false;
    std::string renderer;
    std::string note;
};

struct VideoMemory {
    unsigned long long output = 0;
    unsigned long long planes = 0;
    unsigned long long compressed = 0;
    unsigned long long staging = 0;

    unsigned long long total() const { return output + planes + compressed + staging; }
};

enum class UploadRoute { None, CpuRgba, GpuConvert, CompressedDirect, GpuFrame };

unsigned long long streamedUploadBytes();

const char* uploadRouteName(UploadRoute route);

class VideoGpu {
public:
    bool create();
    void destroy();
    const VideoGpuCaps& caps() const { return caps_; }

    struct Saved {
        GLint framebuffer = 0;
        GLint viewport[4] = {0, 0, 0, 0};
        GLint program = 0;
        GLint vertexArray = 0;
        GLint activeTexture = 0;
        GLboolean blend = GL_FALSE;
        GLboolean scissor = GL_FALSE;
        GLboolean depth = GL_FALSE;
        GLboolean cull = GL_FALSE;
    };

    Saved save() const;
    void restore(const Saved& saved) const;
    void beginConversion(const VideoFrame& frame, int outWidth, int outHeight) const;
    void setHdr(const std::optional<HdrToSdr>& params) { hdr_ = params; }
    const std::optional<HdrToSdr>& hdr() const { return hdr_; }
    static bool isHdrTransfer(int transferCode) { return transferCode == 16 || transferCode == 18; }

private:
    VideoGpuCaps caps_;
    GLuint program_ = 0;
    GLuint vao_ = 0;
    GLint locY_ = -1;
    GLint locU_ = -1;
    GLint locV_ = -1;
    GLint locA_ = -1;
    GLint locMode_ = -1;
    GLint locTexScale_ = -1;
    GLint locAlphaScale_ = -1;
    GLint locYRange_ = -1;
    GLint locCRange_ = -1;
    GLint locCoeff_ = -1;
    GLint locCross_ = -1;
    GLint locStep_ = -1;
    GLint locTaps_ = -1;
    GLint locSrcSize_ = -1;
    HdrUniforms hdrUniforms_;
    std::optional<HdrToSdr> hdr_;

    friend class VideoUploader;
};

class VideoUploader {
public:
    explicit VideoUploader(VideoGpu& gpu);
    ~VideoUploader();
    VideoUploader(const VideoUploader&) = delete;
    VideoUploader& operator=(const VideoUploader&) = delete;

    bool present(const VideoFrame& frame);
    void release();

    GLuint texture() const { return output_.id; }
    int width() const { return width_; }
    int height() const { return height_; }
    float scaleX() const { return scaleX_; }
    float scaleY() const { return scaleY_; }
    bool ycocg() const { return ycocg_; }
    bool hasPicture() const { return output_.id != 0 && width_ > 0; }
    VideoMemory memory() const;
    const UploadStats& stats() const { return ledger_.stats(); }
    void resetStats() { ledger_.reset(); }
    UploadRoute route() const { return route_; }

private:
    struct Texture {
        GLuint id = 0;
        int width = 0;
        int height = 0;
        GLenum internalFormat = 0;
        unsigned long long bytes = 0;
    };

    static constexpr int kRing = 1;

    bool presentRgba(const VideoFrame& frame);
    bool presentCompressed(const VideoFrame& frame);
    bool presentYuv(const VideoFrame& frame);
    bool presentSurface(const VideoFrame& frame);
    void ensureTexture(Texture& texture, GLenum internalFormat, int width, int height, GLenum format, GLenum type, unsigned long long bytesPerTexel);
    void destroyTexture(Texture& texture);
    void ensureFramebuffer();
    unsigned char* stage(size_t size);
    const void* source(size_t offset) const;
    void convert(const VideoFrame& frame);

    VideoGpu& gpu_;
    Texture output_;
    std::array<Texture, 4> planes_{};
    GLuint framebuffer_ = 0;
    std::array<GLuint, kRing> buffers_{};
    std::array<size_t, kRing> bufferSizes_{};
    int slot_ = 0;
    bool staged_ = false;
    bool compressedAllocated_ = false;
    GLenum compressedFormat_ = 0;
    int width_ = 0;
    int height_ = 0;
    float scaleX_ = 1.0f;
    float scaleY_ = 1.0f;
    bool ycocg_ = false;
    UploadLedger ledger_;
    UploadWork work_;
    UploadRoute route_ = UploadRoute::None;
    std::vector<unsigned char> scratch_;
    DxInterop interop_;
    std::string surfaceError_;

public:
    const std::string& surfaceError() const { return surfaceError_; }
};

}
