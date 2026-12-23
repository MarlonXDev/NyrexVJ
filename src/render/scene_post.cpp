#include "render/scene_post.hpp"

#include "core/log.hpp"
#include "render/scene_shaders.hpp"

#include <algorithm>
#include <string>

namespace nvj {

namespace {

GLuint build(const std::string& fragment, const char* what) {
    std::string error;
    const GLuint id = buildProgram(sceneFullscreenVertexSource(), fragment, &error);
    if (!id) {
        logLine(std::string("3D ") + what + " shader failed: " + error);
    }
    return id;
}

FogUniforms fogUniforms(GLuint id) {
    return {glGetUniformLocation(id, "uFogColor"), glGetUniformLocation(id, "uFogShape"), glGetUniformLocation(id, "uDither")};
}

void bindTexture(int unit, GLenum target, GLuint texture) {
    glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
    glBindTexture(target, texture);
}

GLenum sampleTarget(const SceneSurface& surface) {
    return surface.samples() > 0 ? GL_TEXTURE_2D_MULTISAMPLE : GL_TEXTURE_2D;
}

}

void applyFog(const FogUniforms& uniforms, const SceneFogState& fog, bool dither) {
    glUniform4f(uniforms.color, fog.light[0], fog.light[1], fog.light[2], 1.0f);
    glUniform4f(uniforms.shape, fog.shape.start, fog.shape.density, fog.shape.floor, fog.shape.height);
    glUniform1i(uniforms.dither, dither ? 1 : 0);
}

bool ScenePost::init(GLuint emptyVao) {
    vao_ = emptyVao;
    for (size_t k = 0; k < 2; ++k) {
        Compose& c = compose_[k];
        c.id = build(sceneComposeSource(k == 1), "picture");
        const auto at = [&](const char* name) { return glGetUniformLocation(c.id, name); };
        c.scene = at("uScene");
        c.samples = at("uSamples");
        c.pixelSize = at("uPixelSize");
        c.alphaOut = at("uAlphaOut");
        c.coveredOnly = at("uCoveredOnly");
        c.glow = at("uGlow");
        c.glowStrength = at("uGlowStrength");
        c.beams = at("uBeams");
        c.depth = at("uDepth");
        c.beamGrid = at("uBeamGrid");
        c.lens = at("uLens");
        c.fog = fogUniforms(c.id);
        First& f = first_[k];
        f.id = build(sceneGlowFirstSource(k == 1), "glow");
        f.scene = glGetUniformLocation(f.id, "uScene");
        f.weights = glGetUniformLocation(f.id, "uWeights");
        f.samples = glGetUniformLocation(f.id, "uSamples");
        f.weighted = glGetUniformLocation(f.id, "uWeighted");
        f.threshold = glGetUniformLocation(f.id, "uThreshold");
    }
    const auto filter = [](GLuint id) {
        Filter f;
        f.id = id;
        f.source = glGetUniformLocation(id, "uSource");
        f.smaller = glGetUniformLocation(id, "uSmaller");
        f.texel = glGetUniformLocation(id, "uTexel");
        f.pixelSize = glGetUniformLocation(id, "uPixelSize");
        f.spread = glGetUniformLocation(id, "uSpread");
        f.along = glGetUniformLocation(id, "uAlong");
        return f;
    };
    down_ = filter(build(sceneGlowDownSource(), "glow"));
    up_ = filter(build(sceneGlowUpSource(), "glow"));
    blur_ = filter(build(sceneBeamBlurSource(), "light beam"));
    beams_.id = build(sceneBeamsSource(), "light beam");
    const auto at = [&](const char* name) { return glGetUniformLocation(beams_.id, name); };
    beams_.depth = at("uDepth");
    beams_.lens = at("uLens");
    beams_.camera = at("uCamera");
    beams_.forward = at("uRayForward");
    beams_.right = at("uRayRight");
    beams_.up = at("uRayUp");
    beams_.pixelSize = at("uPixelSize");
    beams_.count = at("uBeamCount");
    beams_.place = at("uBeamPlace");
    beams_.aim = at("uBeamAim");
    beams_.color = at("uBeamColor");
    beams_.cone = at("uBeamCone");
    beams_.steps = at("uSteps");
    beams_.shadow.map = at("uShadowMap");
    beams_.shadow.matrix = at("uShadowMatrix");
    beams_.shadow.shape = at("uShadowShape");
    beams_.fog = fogUniforms(beams_.id);
    nearness_ = build(sceneNearnessSource(), "depth picture");
    nearDepth_ = glGetUniformLocation(nearness_, "uDepth");
    nearLens_ = glGetUniformLocation(nearness_, "uLens");
    nearSpan_ = glGetUniformLocation(nearness_, "uSpan");
    nearPixel_ = glGetUniformLocation(nearness_, "uPixelSize");
    return ready();
}

void ScenePost::releaseNearness() {
    if (nearFbo_) {
        glDeleteFramebuffers(1, &nearFbo_);
        nearFbo_ = 0;
    }
    if (nearTexture_) {
        glDeleteTextures(1, &nearTexture_);
        nearTexture_ = 0;
    }
    nearWidth_ = 0;
    nearHeight_ = 0;
}

void ScenePost::trim(std::uint64_t frame) {
    if (nearFbo_ && frame > nearUsed_ + kSceneIdleFrames) {
        releaseNearness();
    }
}

GLuint ScenePost::drawNearness(GLuint depth, int width, int height, const SceneRays& rays, float first, float last, std::uint64_t frame) {
    if (!nearness_ || !depth) {
        return 0;
    }
    const int w = std::clamp(width / 2, 1, 960);
    const int h = std::clamp(height / 2, 1, 960);
    if (nearWidth_ != w || nearHeight_ != h) {
        releaseNearness();
        glGenTextures(1, &nearTexture_);
        glBindTexture(GL_TEXTURE_2D, nearTexture_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, w, h, 0, GL_RED, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &nearFbo_);
        glBindFramebuffer(GL_FRAMEBUFFER, nearFbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, nearTexture_, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            releaseNearness();
            return 0;
        }
        nearWidth_ = w;
        nearHeight_ = h;
    }
    nearUsed_ = frame;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, nearFbo_);
    glViewport(0, 0, w, h);
    glUseProgram(nearness_);
    bindTexture(0, GL_TEXTURE_2D, depth);
    glUniform1i(nearDepth_, 0);
    glUniform2f(nearLens_, rays.nearPlane, rays.farPlane);
    glUniform2f(nearSpan_, first, last);
    glUniform2f(nearPixel_, 1.0f / static_cast<float>(w), 1.0f / static_cast<float>(h));
    triangle();
    glBindTexture(GL_TEXTURE_2D, nearTexture_);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    return nearTexture_;
}

void ScenePost::shutdown() {
    const auto drop = [](GLuint& id) {
        if (id) {
            glDeleteProgram(id);
            id = 0;
        }
    };
    for (size_t k = 0; k < 2; ++k) {
        drop(compose_[k].id);
        drop(first_[k].id);
    }
    drop(down_.id);
    drop(up_.id);
    drop(blur_.id);
    drop(beams_.id);
    drop(nearness_);
    releaseNearness();
    vao_ = 0;
}

void ScenePost::triangle() const {
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

GLuint ScenePost::drawGlow(SceneSurface& surface, float threshold, float radius, std::uint64_t frame) {
    if (!glowReady() || !surface.own() || !surface.prepareGlow(frame)) {
        return 0;
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    const GLenum target = sampleTarget(surface);
    const First& first = first_[surface.samples() > 0 ? 1 : 0];
    const SceneSurface::Level& top = surface.glowDown(0);
    glBindFramebuffer(GL_FRAMEBUFFER, top.fbo);
    glViewport(0, 0, top.width, top.height);
    glUseProgram(first.id);
    glUniform1i(first.scene, 0);
    glUniform1i(first.weights, 1);
    glUniform1i(first.samples, std::max(surface.samples(), 1));
    glUniform1i(first.weighted, surface.weights() != 0 ? 1 : 0);
    glUniform1f(first.threshold, threshold);
    bindTexture(1, target, surface.weights());
    bindTexture(0, target, surface.color());
    triangle();
    bindTexture(1, target, 0);
    bindTexture(0, target, 0);
    glUseProgram(down_.id);
    glUniform1i(down_.source, 0);
    for (int i = 1; i < surface.glowLevels(); ++i) {
        const SceneSurface::Level& from = surface.glowDown(i - 1);
        const SceneSurface::Level& to = surface.glowDown(i);
        glBindFramebuffer(GL_FRAMEBUFFER, to.fbo);
        glViewport(0, 0, to.width, to.height);
        glUniform2f(down_.texel, 1.0f / static_cast<float>(from.width), 1.0f / static_cast<float>(from.height));
        glUniform2f(down_.pixelSize, 1.0f / static_cast<float>(to.width), 1.0f / static_cast<float>(to.height));
        glBindTexture(GL_TEXTURE_2D, from.texture);
        triangle();
    }
    GLuint smaller = surface.glowDown(surface.glowLevels() - 1).texture;
    glUseProgram(up_.id);
    glUniform1i(up_.source, 0);
    glUniform1i(up_.smaller, 1);
    glUniform1f(up_.spread, 0.35f + 0.6f * std::clamp(radius, 0.0f, 1.0f));
    for (int i = surface.glowLevels() - 2; i >= 0; --i) {
        const SceneSurface::Level& below = surface.glowDown(i + 1);
        const SceneSurface::Level& to = surface.glowUp(i);
        glBindFramebuffer(GL_FRAMEBUFFER, to.fbo);
        glViewport(0, 0, to.width, to.height);
        glUniform2f(up_.texel, 1.0f / static_cast<float>(below.width), 1.0f / static_cast<float>(below.height));
        glUniform2f(up_.pixelSize, 1.0f / static_cast<float>(to.width), 1.0f / static_cast<float>(to.height));
        bindTexture(1, GL_TEXTURE_2D, smaller);
        bindTexture(0, GL_TEXTURE_2D, surface.glowDown(i).texture);
        triangle();
        smaller = to.texture;
    }
    bindTexture(1, GL_TEXTURE_2D, 0);
    bindTexture(0, GL_TEXTURE_2D, 0);
    return smaller;
}

bool ScenePost::drawBeams(SceneSurface& surface, GLuint depth, const SceneRays& rays, const std::vector<SceneBeam>& beams, const SceneShadowMaps& maps, const ShadowSetup& shadows, const SceneFogState& fog, int steps, std::uint64_t frame) {
    if (!beamsReady() || depth == 0 || beams.empty() || !surface.prepareBeams(frame)) {
        return false;
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    const SceneSurface::Level& first = surface.beam(0);
    glBindFramebuffer(GL_FRAMEBUFFER, first.fbo);
    glViewport(0, 0, first.width, first.height);
    glUseProgram(beams_.id);
    glUniform1i(beams_.depth, 0);
    glUniform1i(beams_.shadow.map, 1);
    glUniform2f(beams_.lens, rays.nearPlane, rays.farPlane);
    glUniform3f(beams_.camera, rays.eye.x, rays.eye.y, rays.eye.z);
    glUniform3f(beams_.forward, rays.forward.x, rays.forward.y, rays.forward.z);
    glUniform3f(beams_.right, rays.right.x, rays.right.y, rays.right.z);
    glUniform3f(beams_.up, rays.up.x, rays.up.y, rays.up.z);
    glUniform2f(beams_.pixelSize, 1.0f / static_cast<float>(first.width), 1.0f / static_cast<float>(first.height));
    std::array<float, kSceneMaxBeams * 4> place{};
    std::array<float, kSceneMaxBeams * 4> aim{};
    std::array<float, kSceneMaxBeams * 4> color{};
    std::array<float, kSceneMaxBeams * 2> cone{};
    const size_t count = std::min(beams.size(), static_cast<size_t>(kSceneMaxBeams));
    for (size_t i = 0; i < count; ++i) {
        const SceneBeam& b = beams[i];
        const float placeValues[4] = {b.position.x, b.position.y, b.position.z, b.range};
        const float aimValues[4] = {b.direction.x, b.direction.y, b.direction.z, b.cone.outerCosine};
        for (size_t c = 0; c < 4; ++c) {
            place[i * 4 + c] = placeValues[c];
            aim[i * 4 + c] = aimValues[c];
            color[i * 4 + c] = c < 3 ? b.color[c] : 1.0f;
        }
        cone[i * 2] = b.cone.slope;
        cone[i * 2 + 1] = b.map >= 0 && b.map < shadows.count ? static_cast<float>(b.map) : -1.0f;
    }
    glUniform1i(beams_.count, static_cast<GLint>(count));
    glUniform4fv(beams_.place, kSceneMaxBeams, place.data());
    glUniform4fv(beams_.aim, kSceneMaxBeams, aim.data());
    glUniform4fv(beams_.color, kSceneMaxBeams, color.data());
    glUniform2fv(beams_.cone, kSceneMaxBeams, cone.data());
    glUniform1i(beams_.steps, std::clamp(steps, 4, 48));
    applyFog(beams_.fog, fog, false);
    maps.apply(beams_.shadow, shadows, 1);
    bindTexture(0, GL_TEXTURE_2D, depth);
    triangle();
    bindTexture(1, GL_TEXTURE_2D_ARRAY, 0);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(blur_.id);
    glUniform1i(blur_.source, 0);
    for (int pass = 0; pass < 2; ++pass) {
        const SceneSurface::Level& from = surface.beam(pass);
        const SceneSurface::Level& to = surface.beam(1 - pass);
        glBindFramebuffer(GL_FRAMEBUFFER, to.fbo);
        glUniform2i(blur_.along, pass == 0 ? 1 : 0, pass == 0 ? 0 : 1);
        glBindTexture(GL_TEXTURE_2D, from.texture);
        triangle();
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void ScenePost::compose(const SceneSurface& surface, const ComposeSetup& setup) {
    const Compose& c = compose_[surface.samples() > 0 ? 1 : 0];
    const GLenum target = sampleTarget(surface);
    glBindFramebuffer(GL_FRAMEBUFFER, setup.fbo);
    glViewport(0, 0, setup.width, setup.height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glUseProgram(c.id);
    glUniform1i(c.scene, 0);
    glUniform1i(c.glow, 1);
    glUniform1i(c.beams, 2);
    glUniform1i(c.depth, 3);
    glUniform1i(c.samples, std::max(surface.samples(), 1));
    glUniform2f(c.pixelSize, 1.0f / static_cast<float>(std::max(setup.width, 1)), 1.0f / static_cast<float>(std::max(setup.height, 1)));
    glUniform1i(c.alphaOut, setup.alpha ? 1 : 0);
    glUniform1i(c.coveredOnly, setup.coveredOnly ? 1 : 0);
    glUniform1f(c.glowStrength, setup.glow != 0 ? setup.glowStrength : 0.0f);
    glUniform4f(c.beamGrid, setup.beams != 0 ? static_cast<float>(setup.beamWidth) : 0.0f, static_cast<float>(setup.beamHeight), 0.0f, 0.0f);
    glUniform2f(c.lens, setup.nearPlane, setup.farPlane);
    applyFog(c.fog, SceneFogState{}, setup.dither);
    bindTexture(3, GL_TEXTURE_2D, setup.depth);
    bindTexture(2, GL_TEXTURE_2D, setup.beams);
    bindTexture(1, GL_TEXTURE_2D, setup.glow);
    bindTexture(0, target, surface.color());
    triangle();
    bindTexture(0, target, 0);
    bindTexture(3, GL_TEXTURE_2D, 0);
    bindTexture(2, GL_TEXTURE_2D, 0);
    bindTexture(1, GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
}

}
