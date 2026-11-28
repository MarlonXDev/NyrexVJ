#include "render/pixel_sampler.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

PixelSampler::~PixelSampler() {
    release();
}

std::uint64_t PixelSampler::bytes() const {
    std::uint64_t total = 0;
    for (const Stage& stage : stages_) {
        total += static_cast<std::uint64_t>(stage.width) * static_cast<std::uint64_t>(stage.height) * 4u;
    }
    if (buffers_[0] != 0) {
        total += 2u * static_cast<std::uint64_t>(planeWidth_) * static_cast<std::uint64_t>(planeHeight_) * 4u;
    }
    return total;
}

void PixelSampler::releaseBuffers() {
    for (Stage& stage : stages_) {
        if (stage.framebuffer != 0) {
            glDeleteFramebuffers(1, &stage.framebuffer);
        }
        if (stage.texture != 0) {
            glDeleteTextures(1, &stage.texture);
        }
    }
    stages_.clear();
    if (buffers_[0] != 0) {
        glDeleteBuffers(2, buffers_);
        buffers_[0] = buffers_[1] = 0;
    }
}

void PixelSampler::release() {
    releaseBuffers();
    if (sourceFramebuffer_ != 0) {
        glDeleteFramebuffers(1, &sourceFramebuffer_);
        sourceFramebuffer_ = 0;
    }
    plane_.clear();
    ready_ = false;
    primed_ = false;
    sourceWidth_ = sourceHeight_ = planeWidth_ = planeHeight_ = 0;
}

void PixelSampler::rebuild(int width, int height, int planeWidth, int planeHeight) {
    releaseBuffers();
    GLint previousTexture = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    std::vector<std::pair<int, int>> sizes;
    int w = width;
    int h = height;
    while (w >= planeWidth * 2 && h >= planeHeight * 2) {
        w /= 2;
        h /= 2;
        sizes.emplace_back(w, h);
    }
    if (sizes.empty() || sizes.back() != std::make_pair(planeWidth, planeHeight)) {
        sizes.emplace_back(planeWidth, planeHeight);
    }
    for (const auto& size : sizes) {
        Stage stage;
        stage.width = size.first;
        stage.height = size.second;
        glGenTextures(1, &stage.texture);
        glBindTexture(GL_TEXTURE_2D, stage.texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, stage.width, stage.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &stage.framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, stage.framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, stage.texture, 0);
        stages_.push_back(stage);
    }
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    const size_t bytes = static_cast<size_t>(planeWidth) * static_cast<size_t>(planeHeight) * 4u;
    glGenBuffers(2, buffers_);
    for (GLuint buffer : buffers_) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, buffer);
        glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(bytes), nullptr, GL_STREAM_READ);
    }
    plane_.assign(bytes, 0);
    sourceWidth_ = width;
    sourceHeight_ = height;
    planeWidth_ = planeWidth;
    planeHeight_ = planeHeight;
    index_ = 0;
    primed_ = false;
    ready_ = false;
}

bool PixelSampler::capture(unsigned int texture, int width, int height, int planeWidth, double now) {
    if (texture == 0 || width <= 0 || height <= 0) {
        return false;
    }
    planeWidth = std::clamp(planeWidth, 16, 1024);
    const int planeHeight = std::clamp(static_cast<int>(std::lround(static_cast<double>(planeWidth) * height / width)), 8, 1024);

    GLint previousRead = 0;
    GLint previousDraw = 0;
    GLint previousPack = 0;
    GLint previousAlignment = 4;
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDraw);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    glGetIntegerv(GL_PACK_ALIGNMENT, &previousAlignment);

    if (stages_.empty() || width != sourceWidth_ || height != sourceHeight_ || planeWidth != planeWidth_ || planeHeight != planeHeight_) {
        rebuild(width, height, planeWidth, planeHeight);
    }
    if (sourceFramebuffer_ == 0) {
        glGenFramebuffers(1, &sourceFramebuffer_);
    }
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sourceFramebuffer_);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    int readWidth = width;
    int readHeight = height;
    for (const Stage& stage : stages_) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, stage.framebuffer);
        glBlitFramebuffer(0, 0, readWidth, readHeight, 0, 0, stage.width, stage.height, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, stage.framebuffer);
        readWidth = stage.width;
        readHeight = stage.height;
    }

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, buffers_[index_]);
    glReadPixels(0, 0, planeWidth_, planeHeight_, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    times_[index_] = now;
    if (primed_) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, buffers_[1 - index_]);
        const GLsizeiptr bytes = static_cast<GLsizeiptr>(plane_.size());
        const void* mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, bytes, GL_MAP_READ_BIT);
        if (mapped != nullptr) {
            std::copy_n(static_cast<const std::uint8_t*>(mapped), plane_.size(), plane_.begin());
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            planeTime_ = times_[1 - index_];
            ready_ = true;
        }
    }
    index_ = 1 - index_;
    primed_ = true;

    glPixelStorei(GL_PACK_ALIGNMENT, previousAlignment);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previousDraw));
    if (scissor) {
        glEnable(GL_SCISSOR_TEST);
    }
    return ready_;
}

}
