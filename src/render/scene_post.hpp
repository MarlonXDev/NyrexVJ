#pragma once

#include "render/scene_shadows.hpp"
#include "render/scene_targets.hpp"
#include "scene3d/scene_look.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nvj {

struct SceneRays {
    Vec3 eye;
    Vec3 forward{0.0f, 0.0f, -1.0f};
    Vec3 right{1.0f, 0.0f, 0.0f};
    Vec3 up{0.0f, 1.0f, 0.0f};
    float nearPlane = 0.01f;
    float farPlane = 100.0f;
};

struct SceneBeam {
    Vec3 position;
    Vec3 direction{0.0f, -1.0f, 0.0f};
    float range = 10.0f;
    SpotCone cone;
    std::array<float, 3> color{};
    int map = -1;
};

struct FogUniforms {
    GLint color = -1;
    GLint shape = -1;
    GLint dither = -1;
};

struct SceneFogState {
    FogShape shape;
    std::array<float, 3> light{};
};

void applyFog(const FogUniforms& uniforms, const SceneFogState& fog, bool dither);

struct ComposeSetup {
    GLuint fbo = 0;
    int width = 0;
    int height = 0;
    bool alpha = false;
    bool coveredOnly = false;
    GLuint glow = 0;
    float glowStrength = 0.0f;
    GLuint beams = 0;
    GLuint depth = 0;
    int beamWidth = 0;
    int beamHeight = 0;
    float nearPlane = 0.01f;
    float farPlane = 100.0f;
    bool dither = true;
};

class ScenePost {
public:
    bool init(GLuint emptyVao);
    void shutdown();
    bool ready() const { return compose_[0].id != 0 && compose_[1].id != 0; }
    bool glowReady() const { return first_[0].id != 0 && first_[1].id != 0 && down_.id != 0 && up_.id != 0; }
    bool beamsReady() const { return beams_.id != 0 && blur_.id != 0; }
    GLuint drawGlow(SceneSurface& surface, float threshold, float radius, std::uint64_t frame);
    bool drawBeams(SceneSurface& surface, GLuint depth, const SceneRays& rays, const std::vector<SceneBeam>& beams, const SceneShadowMaps& maps, const ShadowSetup& shadows, const SceneFogState& fog, int steps, std::uint64_t frame);
    void compose(const SceneSurface& surface, const ComposeSetup& setup);
    GLuint drawNearness(GLuint depth, int width, int height, const SceneRays& rays, float first, float last, std::uint64_t frame);
    void trim(std::uint64_t frame);
    size_t nearnessBytes() const { return static_cast<size_t>(nearWidth_) * static_cast<size_t>(nearHeight_) * 8 / 3; }

private:
    struct Compose {
        GLuint id = 0;
        GLint scene = -1;
        GLint samples = -1;
        GLint pixelSize = -1;
        GLint alphaOut = -1;
        GLint coveredOnly = -1;
        GLint glow = -1;
        GLint glowStrength = -1;
        GLint beams = -1;
        GLint depth = -1;
        GLint beamGrid = -1;
        GLint lens = -1;
        FogUniforms fog;
    };
    struct First {
        GLuint id = 0;
        GLint scene = -1;
        GLint weights = -1;
        GLint samples = -1;
        GLint weighted = -1;
        GLint threshold = -1;
    };
    struct Filter {
        GLuint id = 0;
        GLint source = -1;
        GLint smaller = -1;
        GLint texel = -1;
        GLint pixelSize = -1;
        GLint spread = -1;
        GLint along = -1;
    };
    struct Beams {
        GLuint id = 0;
        GLint depth = -1;
        GLint lens = -1;
        GLint camera = -1;
        GLint forward = -1;
        GLint right = -1;
        GLint up = -1;
        GLint pixelSize = -1;
        GLint count = -1;
        GLint place = -1;
        GLint aim = -1;
        GLint color = -1;
        GLint cone = -1;
        GLint steps = -1;
        ShadowUniforms shadow;
        FogUniforms fog;
    };

    void triangle() const;
    void releaseNearness();

    GLuint vao_ = 0;
    std::array<Compose, 2> compose_{};
    std::array<First, 2> first_{};
    Filter down_;
    Filter up_;
    Filter blur_;
    Beams beams_;
    GLuint nearness_ = 0;
    GLint nearDepth_ = -1;
    GLint nearLens_ = -1;
    GLint nearSpan_ = -1;
    GLint nearPixel_ = -1;
    GLuint nearFbo_ = 0;
    GLuint nearTexture_ = 0;
    int nearWidth_ = 0;
    int nearHeight_ = 0;
    std::uint64_t nearUsed_ = 0;
};

}
