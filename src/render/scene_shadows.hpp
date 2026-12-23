#pragma once

#include "scene3d/scene_look.hpp"

#include <glad/gl.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace nvj {

struct ShadowSetup {
    int count = 0;
    int size = 0;
    int reach = 2;
    float spread = 1.0f;
    std::array<Mat4, kShadowMaps> views{};
    std::array<float, kShadowMaps> texels{};
};

struct ShadowUniforms {
    GLint map = -1;
    GLint matrix = -1;
    GLint texel = -1;
    GLint shape = -1;
    GLint reach = -1;
};

class SceneShadowMaps {
public:
    SceneShadowMaps() = default;
    ~SceneShadowMaps() { destroy(); }
    SceneShadowMaps(const SceneShadowMaps&) = delete;
    SceneShadowMaps& operator=(const SceneShadowMaps&) = delete;

    bool prepare(int layers, int size, std::uint64_t frame);
    void begin(int layer, int size) const;
    void apply(const ShadowUniforms& uniforms, const ShadowSetup& setup, int unit) const;
    void trim(std::uint64_t frame);
    void destroy();
    size_t bytes() const { return static_cast<size_t>(size_) * static_cast<size_t>(size_) * static_cast<size_t>(layers_) * 4; }

private:
    GLuint fbo_ = 0;
    GLuint texture_ = 0;
    int layers_ = 0;
    int size_ = 0;
    int peakLayers_ = 0;
    int peakSize_ = 0;
    std::uint64_t used_ = 0;
    std::uint64_t checked_ = 0;
    std::uint64_t retryFrame_ = 0;
    bool told_ = false;
};

}
