#include "render/scene_shadows.hpp"

#include "core/log.hpp"
#include "render/scene_targets.hpp"

#include <algorithm>

namespace nvj {

bool SceneShadowMaps::prepare(int layers, int size, std::uint64_t frame) {
    const int wantedLayers = std::clamp(layers, 1, kShadowMaps);
    const int wantedSize = clampShadowSize(size);
    peakLayers_ = std::max(peakLayers_, wantedLayers);
    peakSize_ = std::max(peakSize_, wantedSize);
    used_ = frame;
    if (texture_ && layers_ >= wantedLayers && size_ >= wantedSize) {
        return true;
    }
    if (frame < retryFrame_) {
        return false;
    }
    const int keepLayers = std::max(layers_, wantedLayers);
    const int keepSize = std::max(size_, wantedSize);
    destroy();
    peakLayers_ = wantedLayers;
    peakSize_ = wantedSize;
    for (int i = 0; i < 16 && glGetError() != GL_NO_ERROR; ++i) {
    }
    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D_ARRAY, texture_);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, keepSize, keepSize, keepLayers, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, texture_, 0, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE || glGetError() != GL_NO_ERROR) {
        if (!told_) {
            told_ = true;
            logLine("3D scenes are drawn without shadows: the graphics card refused the shadow maps");
        }
        retryFrame_ = frame + kSceneRetryFrames;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        destroy();
        return false;
    }
    layers_ = keepLayers;
    size_ = keepSize;
    checked_ = frame;
    return true;
}

void SceneShadowMaps::begin(int layer, int size) const {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, texture_, 0, std::clamp(layer, 0, std::max(layers_ - 1, 0)));
    glViewport(0, 0, std::min(size, size_), std::min(size, size_));
    glDepthMask(GL_TRUE);
    glClearDepth(1.0);
    glClear(GL_DEPTH_BUFFER_BIT);
}

void SceneShadowMaps::apply(const ShadowUniforms& uniforms, const ShadowSetup& setup, int unit) const {
    if (size_ <= 0 || setup.count <= 0) {
        return;
    }
    glUniformMatrix4fv(uniforms.matrix, kShadowMaps, GL_FALSE, setup.views[0].m.data());
    glUniform3f(uniforms.texel, setup.texels[0], setup.texels[1], setup.texels[2]);
    const float share = static_cast<float>(setup.size) / static_cast<float>(size_);
    glUniform4f(uniforms.shape, share, setup.spread / static_cast<float>(size_), setup.spread, 1.0f);
    glUniform1i(uniforms.reach, setup.reach);
    glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
    glBindTexture(GL_TEXTURE_2D_ARRAY, texture_);
    glActiveTexture(GL_TEXTURE0);
}

void SceneShadowMaps::trim(std::uint64_t frame) {
    if (!texture_ || frame < checked_ + kSceneIdleFrames) {
        return;
    }
    checked_ = frame;
    if (frame > used_ + kSceneIdleFrames || peakLayers_ < layers_ || peakSize_ < size_) {
        destroy();
    }
    peakLayers_ = 0;
    peakSize_ = 0;
}

void SceneShadowMaps::destroy() {
    if (fbo_) {
        glDeleteFramebuffers(1, &fbo_);
        fbo_ = 0;
    }
    if (texture_) {
        glDeleteTextures(1, &texture_);
        texture_ = 0;
    }
    layers_ = 0;
    size_ = 0;
}

}
