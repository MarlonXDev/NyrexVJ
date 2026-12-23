#include "render/scene_targets.hpp"

#include "core/log.hpp"
#include "scene3d/scene_look.hpp"

#include <algorithm>

namespace nvj {

namespace {

constexpr size_t kStageBudgetBytes = 320u * 1024u * 1024u;
constexpr int kMaxQueuedErrors = 16;

void clearErrors() {
    for (int i = 0; i < kMaxQueuedErrors && glGetError() != GL_NO_ERROR; ++i) {
    }
}

void plainSampling(GLenum filter) {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(filter));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(filter));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

GLuint makeTexture(const StageKey& key, GLenum internalFormat, GLenum format, GLenum type) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    if (key.samples > 0) {
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, texture);
        glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, key.samples, internalFormat, key.width, key.height, GL_TRUE);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    } else {
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(internalFormat), key.width, key.height, 0, format, type, nullptr);
        plainSampling(GL_NEAREST);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    return texture;
}

GLenum textureTarget(int samples) {
    return samples > 0 ? GL_TEXTURE_2D_MULTISAMPLE : GL_TEXTURE_2D;
}

bool complete() {
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && glGetError() == GL_NO_ERROR;
}

void drop(GLuint& texture) {
    if (texture) {
        glDeleteTextures(1, &texture);
        texture = 0;
    }
}

void dropFbo(GLuint& fbo) {
    if (fbo) {
        glDeleteFramebuffers(1, &fbo);
        fbo = 0;
    }
}

bool makeLevel(SceneSurface::Level& level, int width, int height, GLenum internalFormat, GLenum format, GLenum filter) {
    level.width = width;
    level.height = height;
    glGenTextures(1, &level.texture);
    glBindTexture(GL_TEXTURE_2D, level.texture);
    glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(internalFormat), width, height, 0, format, GL_FLOAT, nullptr);
    plainSampling(filter);
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenFramebuffers(1, &level.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, level.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, level.texture, 0);
    return complete();
}

void dropLevel(SceneSurface::Level& level) {
    dropFbo(level.fbo);
    drop(level.texture);
    level.width = 0;
    level.height = 0;
}

size_t pixelsOf(int width, int height) {
    return static_cast<size_t>(std::max(width, 0)) * static_cast<size_t>(std::max(height, 0));
}

}

int sceneSampleLimit() {
    static const int limit = [] {
        GLint all = 0;
        GLint color = 0;
        GLint depth = 0;
        glGetIntegerv(GL_MAX_SAMPLES, &all);
        glGetIntegerv(GL_MAX_COLOR_TEXTURE_SAMPLES, &color);
        glGetIntegerv(GL_MAX_DEPTH_TEXTURE_SAMPLES, &depth);
        return clampSamples(std::min({static_cast<int>(all), static_cast<int>(color), static_cast<int>(depth), kSceneMaxSamples}));
    }();
    return limit;
}

size_t stageBytes(const StageKey& key) {
    const size_t color = key.light || key.deep ? 8 : 4;
    return pixelsOf(key.width, key.height) * static_cast<size_t>(std::max(key.samples, 1)) * (color + (key.weights ? 1 : 0));
}

int affordableSamples(int wanted, const StageKey& key) {
    StageKey probe = key;
    probe.samples = std::min(clampSamples(wanted), sceneSampleLimit());
    while (probe.samples > 0) {
        const size_t depth = pixelsOf(probe.width, probe.height) * static_cast<size_t>(probe.samples) * 4;
        if (stageBytes(probe) + depth <= kStageBudgetBytes) {
            break;
        }
        probe.samples = clampSamples(probe.samples / 2);
    }
    return probe.samples;
}

void SceneSurface::bindScene() const {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
}

void SceneSurface::attachDepth() const {
    if (own_) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, textureTarget(key_.samples), depth_, 0);
    } else {
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_);
    }
}

bool SceneSurface::attach(const RenderTarget& target) {
    if (own_) {
        destroy();
    }
    if (!fbo_) {
        glGenFramebuffers(1, &fbo_);
        glGenRenderbuffers(1, &depth_);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    bool changed = false;
    if (key_.width != target.width || key_.height != target.height) {
        glBindRenderbuffer(GL_RENDERBUFFER, depth_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, target.width, target.height);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_);
        releaseDepthCopy();
        key_.width = target.width;
        key_.height = target.height;
        changed = true;
    }
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
    if (color_ != target.texture) {
        color_ = target.texture;
        changed = true;
    }
    if (changed && glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        logLine("3D scene framebuffer is incomplete");
        color_ = 0;
        key_.width = 0;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    return true;
}

bool SceneSurface::allocate(const StageKey& key) {
    destroy();
    clearErrors();
    key_ = key;
    own_ = true;
    const bool floating = key.light || key.deep;
    color_ = makeTexture(key, floating ? GL_RGBA16F : GL_RGBA8, GL_RGBA, floating ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE);
    if (key.weights) {
        weights_ = makeTexture(key, GL_R8, GL_RED, GL_UNSIGNED_BYTE);
    }
    depth_ = makeTexture(key, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT);
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    const GLenum target = textureTarget(key.samples);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, target, color_, 0);
    if (weights_) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, target, weights_, 0);
    }
    attachDepth();
    const GLenum buffers[3] = {GL_COLOR_ATTACHMENT0, GL_NONE, weights_ ? static_cast<GLenum>(GL_COLOR_ATTACHMENT1) : static_cast<GLenum>(GL_NONE)};
    glDrawBuffers(3, buffers);
    if (!complete()) {
        destroy();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    return true;
}

bool SceneSurface::refused(std::uint64_t frame) {
    retryFrame_ = frame + kSceneRetryFrames;
    return false;
}

void SceneSurface::releaseCopy() {
    dropFbo(copyFbo_);
    drop(copyTexture_);
    copyWidth_ = 0;
    copyHeight_ = 0;
}

void SceneSurface::releaseWeighted() {
    dropFbo(weightedFbo_);
    drop(weightedAccum_);
    drop(weightedReveal_);
    weightedWidth_ = 0;
    weightedHeight_ = 0;
}

void SceneSurface::releaseGlow() {
    for (Level& level : glowDown_) {
        dropLevel(level);
    }
    for (Level& level : glowUp_) {
        dropLevel(level);
    }
    glowLevels_ = 0;
}

void SceneSurface::releaseBeams() {
    for (Level& level : beams_) {
        dropLevel(level);
    }
}

void SceneSurface::releaseDepthCopy() {
    dropFbo(depthCopyFbo_);
    drop(depthCopy_);
}

void SceneSurface::destroy() {
    releaseCopy();
    releaseWeighted();
    releaseGlow();
    releaseBeams();
    releaseDepthCopy();
    dropFbo(fbo_);
    if (own_) {
        drop(color_);
        drop(weights_);
        drop(depth_);
    } else if (depth_) {
        glDeleteRenderbuffers(1, &depth_);
    }
    color_ = 0;
    weights_ = 0;
    depth_ = 0;
    own_ = false;
    key_ = StageKey{};
}

bool SceneSurface::prepareCopy(std::uint64_t frame) {
    if (copyFbo_ && copyWidth_ == key_.width && copyHeight_ == key_.height) {
        copyUsed_ = frame;
        return true;
    }
    if (frame < retryFrame_) {
        return false;
    }
    releaseCopy();
    clearErrors();
    glGenFramebuffers(1, &copyFbo_);
    glGenTextures(1, &copyTexture_);
    glBindTexture(GL_TEXTURE_2D, copyTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, key_.deep ? GL_RGBA16F : GL_RGBA8, key_.width, key_.height, 0, GL_RGBA, key_.deep ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE, nullptr);
    plainSampling(GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, copyFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, copyTexture_, 0);
    const bool ready = complete();
    bindScene();
    if (!ready) {
        logLine("3D material snapshot target is incomplete, glass and shader materials do not see the objects of their own scene");
        releaseCopy();
        return refused(frame);
    }
    copyWidth_ = key_.width;
    copyHeight_ = key_.height;
    copyUsed_ = frame;
    return true;
}

bool SceneSurface::prepareWeighted(std::uint64_t frame) {
    if (weightedFbo_ && weightedWidth_ == key_.width && weightedHeight_ == key_.height) {
        weightedUsed_ = frame;
        return true;
    }
    releaseWeighted();
    clearErrors();
    weightedAccum_ = makeTexture(key_, GL_RGBA16F, GL_RGBA, GL_FLOAT);
    weightedReveal_ = makeTexture(key_, GL_R16F, GL_RED, GL_FLOAT);
    glGenFramebuffers(1, &weightedFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, weightedFbo_);
    const GLenum target = textureTarget(key_.samples);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, target, weightedAccum_, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, target, weightedReveal_, 0);
    attachDepth();
    const GLenum buffers[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, buffers);
    const bool ready = complete();
    bindScene();
    if (!ready) {
        releaseWeighted();
        return false;
    }
    weightedWidth_ = key_.width;
    weightedHeight_ = key_.height;
    weightedUsed_ = frame;
    return true;
}

bool SceneSurface::prepareGlow(std::uint64_t frame) {
    if (glowLevels_ > 0) {
        glowUsed_ = frame;
        return true;
    }
    if (frame < retryFrame_) {
        return false;
    }
    clearErrors();
    const int wanted = std::min(nvj::glowLevels(key_.height), kGlowMaxLevels);
    int width = key_.width;
    int height = key_.height;
    bool ready = true;
    for (int i = 0; i < wanted && ready; ++i) {
        width = std::max((width + 1) / 2, 1);
        height = std::max((height + 1) / 2, 1);
        ready = makeLevel(glowDown_[static_cast<size_t>(i)], width, height, GL_R11F_G11F_B10F, GL_RGB, GL_LINEAR);
        if (ready && i + 1 < wanted) {
            ready = makeLevel(glowUp_[static_cast<size_t>(i)], width, height, GL_R11F_G11F_B10F, GL_RGB, GL_LINEAR);
        }
    }
    bindScene();
    if (!ready) {
        releaseGlow();
        return refused(frame);
    }
    glowLevels_ = wanted;
    glowUsed_ = frame;
    return true;
}

bool SceneSurface::prepareBeams(std::uint64_t frame) {
    if (beams_[0].fbo) {
        beamsUsed_ = frame;
        return true;
    }
    if (frame < retryFrame_) {
        return false;
    }
    clearErrors();
    const int width = std::max((key_.width + 1) / 2, 1);
    const int height = std::max((key_.height + 1) / 2, 1);
    const bool ready = makeLevel(beams_[0], width, height, GL_RGBA16F, GL_RGBA, GL_NEAREST) && makeLevel(beams_[1], width, height, GL_RGBA16F, GL_RGBA, GL_NEAREST);
    bindScene();
    if (!ready) {
        releaseBeams();
        return refused(frame);
    }
    beamsUsed_ = frame;
    return true;
}

GLuint SceneSurface::readableDepth(std::uint64_t frame) {
    if (!fbo_) {
        return 0;
    }
    if (own_ && key_.samples == 0) {
        return depth_;
    }
    if (!depthCopyFbo_) {
        if (frame < retryFrame_) {
            return 0;
        }
        clearErrors();
        glGenTextures(1, &depthCopy_);
        glBindTexture(GL_TEXTURE_2D, depthCopy_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, key_.width, key_.height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        plainSampling(GL_NEAREST);
        glBindTexture(GL_TEXTURE_2D, 0);
        glGenFramebuffers(1, &depthCopyFbo_);
        glBindFramebuffer(GL_FRAMEBUFFER, depthCopyFbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthCopy_, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        const bool ready = complete();
        bindScene();
        if (!ready) {
            releaseDepthCopy();
            refused(frame);
            return 0;
        }
    }
    depthCopyUsed_ = frame;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, depthCopyFbo_);
    glBlitFramebuffer(0, 0, key_.width, key_.height, 0, 0, key_.width, key_.height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    bindScene();
    return depthCopy_;
}

void SceneSurface::trim(std::uint64_t frame) {
    if (copyFbo_ && frame > copyUsed_ + kSceneIdleFrames) {
        releaseCopy();
    }
    if (weightedFbo_ && frame > weightedUsed_ + kSceneIdleFrames) {
        releaseWeighted();
    }
    if (glowLevels_ > 0 && frame > glowUsed_ + kSceneIdleFrames) {
        releaseGlow();
    }
    if (beams_[0].fbo && frame > beamsUsed_ + kSceneIdleFrames) {
        releaseBeams();
    }
    if (depthCopyFbo_ && frame > depthCopyUsed_ + kSceneIdleFrames) {
        releaseDepthCopy();
    }
}

size_t SceneSurface::depthBytes() const {
    const size_t pixels = pixelsOf(key_.width, key_.height);
    return pixels * static_cast<size_t>(std::max(key_.samples, 1)) * 4 + (depthCopy_ ? pixels * 4 : 0);
}

size_t SceneSurface::copyBytes() const {
    return pixelsOf(copyWidth_, copyHeight_) * (key_.deep ? 8 : 4);
}

size_t SceneSurface::weightedBytes() const {
    return pixelsOf(weightedWidth_, weightedHeight_) * static_cast<size_t>(std::max(key_.samples, 1)) * 10;
}

size_t SceneSurface::extraBytes() const {
    size_t total = own_ ? stageBytes(key_) : 0;
    for (const std::array<Level, kGlowMaxLevels>* chain : {&glowDown_, &glowUp_}) {
        for (const Level& level : *chain) {
            total += pixelsOf(level.width, level.height) * 4;
        }
    }
    for (const Level& level : beams_) {
        total += pixelsOf(level.width, level.height) * 8;
    }
    return total;
}

}
