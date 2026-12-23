#include "scene3d/scene_look.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

constexpr float kRadians = 0.0174532925f;
constexpr float kThinnestFog = 0.001f;

float fit(float value, float low, float high, float fallback) {
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

float shifted(float base, float shift) {
    return shift < 0.0f ? base * (1.0f + shift) : base + shift;
}

float fogDepth(float y) {
    return y < 0.0f ? y : 1.0f - std::exp(-y);
}

float fogDensity(float y) {
    return y < 0.0f ? 1.0f : std::exp(-y);
}

Vec3 sideOf(Vec3 forward) {
    return std::fabs(forward.y) > 0.98f ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{0.0f, 1.0f, 0.0f};
}

}

int clampSamples(int samples) {
    if (samples >= 8) {
        return 8;
    }
    if (samples >= 4) {
        return 4;
    }
    return samples >= 2 ? 2 : 0;
}

int clampShadowSize(int size) {
    int best = kShadowMinSize;
    for (int step = kShadowMinSize; step <= kShadowMaxSize; step *= 2) {
        if (size >= step) {
            best = step;
        }
    }
    return best;
}

void clampLook(SceneLook& look) {
    const SceneLook defaults;
    for (size_t c = 0; c < 3; ++c) {
        look.fog.color[c] = fit(look.fog.color[c], 0.0f, 1.0f, defaults.fog.color[c]);
    }
    look.fog.start = fit(look.fog.start, 0.0f, kFogMaxStart, defaults.fog.start);
    look.fog.density = fit(look.fog.density, 0.0f, kFogMaxDensity, defaults.fog.density);
    look.fog.height = fit(look.fog.height, 0.0f, kFogMaxHeight, defaults.fog.height);
    look.glow.threshold = fit(look.glow.threshold, 0.0f, kGlowMaxThreshold, defaults.glow.threshold);
    look.glow.strength = fit(look.glow.strength, 0.0f, kGlowMaxStrength, defaults.glow.strength);
    look.glow.radius = fit(look.glow.radius, 0.0f, 1.0f, defaults.glow.radius);
    look.shadow.size = clampShadowSize(look.shadow.size);
    look.shadow.softness = fit(look.shadow.softness, 0.0f, 1.0f, defaults.shadow.softness);
    look.antialias = clampSamples(look.antialias);
}

const std::array<SceneLayerControl, kSceneLayerControls>& sceneLayerControls() {
    static const std::array<SceneLayerControl, kSceneLayerControls> controls{{
        {"sceneLight", "scene-light", "Light", 0.0f, 2.0f, 1.0f, &SceneLayerLook::light},
        {"sceneSky", "scene-sky", "Sky brightness", 0.0f, 2.0f, 1.0f, &SceneLayerLook::sky},
        {"sceneSkyShown", "scene-sky-background", "Sky as background", 0.0f, 1.0f, 0.0f, &SceneLayerLook::skyShown},
        {"sceneGlow", "scene-glow", "Glow", -1.0f, 1.0f, 0.0f, &SceneLayerLook::glow},
        {"sceneBeams", "scene-beams", "Light beam", 0.0f, 2.0f, 1.0f, &SceneLayerLook::beams},
        {"sceneFog", "scene-fog", "Fog", -1.0f, 1.0f, 0.0f, &SceneLayerLook::fog},
        {"sceneFogStart", "scene-fog-start", "Fog/Start", -3.0f, 3.0f, 0.0f, &SceneLayerLook::fogStart},
        {"sceneFogHeight", "scene-fog-height", "Fog/Height", 0.0f, 2.0f, 1.0f, &SceneLayerLook::fogHeight},
        {"sceneFogColor", "scene-fog-color", "Fog/Color A", 0.0f, 1.0f, 0.0f, &SceneLayerLook::fogColor},
    }};
    return controls;
}

void clampLayerLook(SceneLayerLook& look) {
    for (const SceneLayerControl& control : sceneLayerControls()) {
        look.*control.value = fit(look.*control.value, control.low, control.high, control.neutral);
    }
}

SceneFog layeredFog(const SceneFog& fog, const SceneLayerLook& layer) {
    SceneFog result = fog;
    result.density = std::min(shifted(fog.enabled ? fog.density : 0.0f, layer.fog), kFogMaxDensity);
    result.enabled = result.density > 0.0f;
    result.start = std::clamp(fog.start + layer.fogStart, 0.0f, kFogMaxStart);
    result.height = fog.height > 0.0f ? std::max(fog.height * layer.fogHeight, kThinnestFog) : 0.0f;
    return result;
}

SceneGlow layeredGlow(const SceneGlow& glow, const SceneLayerLook& layer) {
    SceneGlow result = glow;
    result.strength = std::min(shifted(glow.enabled ? glow.strength : 0.0f, layer.glow), kGlowMaxStrength);
    result.enabled = result.strength > 0.0f;
    return result;
}

const char* sceneEffectsKey(SceneEffects effects) {
    static const char* const keys[kSceneEffectsCount] = {"auto", "full", "reduced", "off"};
    const int index = static_cast<int>(effects);
    return index >= 0 && index < kSceneEffectsCount ? keys[index] : "auto";
}

bool sceneEffectsFromKey(const char* key, SceneEffects& effects) {
    for (int i = 0; i < kSceneEffectsCount; ++i) {
        if (key != nullptr && std::strcmp(key, sceneEffectsKey(static_cast<SceneEffects>(i))) == 0) {
            effects = static_cast<SceneEffects>(i);
            return true;
        }
    }
    return false;
}

SceneQuality sceneQualityAt(int level) {
    SceneQuality quality;
    switch (std::clamp(level, 0, kSceneQualityLevels - 1)) {
    case 0:
        break;
    case 1:
        quality.samples = 4;
        quality.shadowSize = 2048;
        quality.beamSteps = 18;
        break;
    case 2:
        quality.samples = 2;
        quality.shadowSize = 1024;
        quality.shadowReach = 1;
        quality.beamSteps = 14;
        break;
    case 3:
        quality.samples = 0;
        quality.shadowSize = 1024;
        quality.shadowReach = 1;
        quality.beamSteps = 10;
        break;
    default:
        quality.samples = 0;
        quality.shadowSize = 512;
        quality.shadowReach = 1;
        quality.beamSteps = 8;
        quality.beams = false;
        break;
    }
    return quality;
}

SceneQuality sceneQualityOff() {
    SceneQuality quality;
    quality.samples = 0;
    quality.shadows = false;
    quality.beams = false;
    quality.glow = false;
    return quality;
}

float sceneToDisplay(float light) {
    const float x = std::max(light, 0.0f);
    const float curve = std::clamp((x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f), 0.0f, 1.0f);
    return std::pow(curve, 1.0f / 2.2f);
}

float sceneFromDisplay(float display) {
    const float y = std::pow(std::clamp(display, 0.0f, 1.0f), 2.2f);
    const float a = 2.51f - 2.43f * y;
    const float b = 0.03f - 0.59f * y;
    return (-b + std::sqrt(b * b + 0.56f * a * y)) / (2.0f * a);
}

FogShape fogShape(const SceneFog& fog, float radius, float floor) {
    FogShape shape;
    if (!fog.enabled) {
        return shape;
    }
    const float size = std::max(radius, 1e-4f);
    shape.start = fog.start * size;
    shape.density = fog.density / size;
    shape.floor = floor;
    shape.height = fog.height * size;
    return shape;
}

float fogAmount(const FogShape& fog, Vec3 from, Vec3 to) {
    const Vec3 ray = to - from;
    const float reach = length(ray);
    const float begin = std::min(fog.start, reach);
    const float travel = reach - begin;
    if (fog.density <= 0.0f || travel <= 0.0f) {
        return 0.0f;
    }
    float mean = 1.0f;
    if (fog.height > 0.0f) {
        const float a = (from.y + ray.y * (begin / std::max(reach, 1e-6f)) - fog.floor) / fog.height;
        const float b = (to.y - fog.floor) / fog.height;
        mean = std::fabs(b - a) > 1e-3f ? (fogDepth(b) - fogDepth(a)) / (b - a) : fogDensity(0.5f * (a + b));
    }
    return 1.0f - std::exp(-fog.density * travel * std::max(mean, 0.0f));
}

float fogBehind(const FogShape& fog, Vec3 from, Vec3 direction) {
    if (fog.density <= 0.0f) {
        return 0.0f;
    }
    if (fog.height <= 0.0f || direction.y <= 1e-4f) {
        return 1.0f;
    }
    const float a = (from.y + direction.y * fog.start - fog.floor) / fog.height;
    return 1.0f - std::exp(-fog.density * fog.height * std::max(1.0f - fogDepth(a), 0.0f) / direction.y);
}

ConeSpan coneSpan(Vec3 origin, Vec3 direction, Vec3 apex, Vec3 axis, float cosine, float range, float reach) {
    ConeSpan span;
    const Vec3 offset = origin - apex;
    const float da = dot(direction, axis);
    const float oa = dot(offset, axis);
    const float limit = cosine * cosine;
    const float a = da * da - limit;
    const float b = da * oa - dot(direction, offset) * limit;
    const float c = oa * oa - dot(offset, offset) * limit;
    float from = 0.0f;
    float to = reach;
    if (std::fabs(a) < 1e-6f) {
        if (std::fabs(b) < 1e-8f) {
            return span;
        }
        const float t = -0.5f * c / b;
        if (da > 0.0f) {
            from = std::max(from, t);
        } else {
            to = std::min(to, t);
        }
    } else {
        const float root = b * b - a * c;
        if (root < 0.0f) {
            return span;
        }
        const float s = std::sqrt(root);
        const float t0 = (-b - s) / a;
        const float t1 = (-b + s) / a;
        const float low = std::min(t0, t1);
        const float high = std::max(t0, t1);
        if (a < 0.0f) {
            if (oa + da * 0.5f * (low + high) < 0.0f) {
                return span;
            }
            from = std::max(from, low);
            to = std::min(to, high);
        } else if (da > 0.0f) {
            from = std::max(from, high);
        } else {
            to = std::min(to, low);
        }
    }
    if (std::fabs(da) > 1e-6f) {
        const float cap = (range - oa) / da;
        if (da > 0.0f) {
            to = std::min(to, cap);
        } else {
            from = std::max(from, cap);
        }
    } else if (oa > range) {
        return span;
    }
    span.hit = to > from;
    span.from = from;
    span.to = to;
    return span;
}

Mat4 orthographic(float halfWidth, float halfHeight, float zNear, float zFar) {
    Mat4 r;
    r.m[0] = 1.0f / std::max(halfWidth, 1e-6f);
    r.m[5] = 1.0f / std::max(halfHeight, 1e-6f);
    r.m[10] = -2.0f / std::max(zFar - zNear, 1e-6f);
    r.m[14] = -(zFar + zNear) / std::max(zFar - zNear, 1e-6f);
    return r;
}

Mat4 sunShadowView(Vec3 towardLight, Vec3 center, float radius) {
    const Vec3 forward = normalize(towardLight) * -1.0f;
    const float size = std::max(radius, 1e-4f);
    const Vec3 eye = center - forward * (size * 3.0f);
    return orthographic(size, size, 0.0f, size * 6.0f) * lookAt(eye, center, sideOf(forward));
}

Mat4 spotShadowView(Vec3 position, Vec3 direction, float angleDegrees, float zNear, float zFar) {
    const Vec3 forward = normalize(direction);
    const float angle = std::clamp(angleDegrees + 2.0f, kSpotMinAngle, kSpotMaxAngle + 4.0f) * kRadians;
    return perspective(angle, 1.0f, std::max(zNear, 1e-4f), std::max(zFar, zNear * 2.0f)) * lookAt(position, position + forward, sideOf(forward));
}

SpotCone spotCone(float angleDegrees, float softness) {
    const float outer = fit(angleDegrees, kSpotMinAngle, kSpotMaxAngle, 40.0f) * 0.5f * kRadians;
    const float inner = outer * (1.0f - fit(softness, 0.0f, 1.0f, 0.3f));
    SpotCone cone;
    cone.outerCosine = std::cos(outer);
    cone.slope = 1.0f / std::max(std::cos(inner) - cone.outerCosine, 1e-4f);
    return cone;
}

float spotFalloff(const SpotCone& cone, float cosine) {
    const float t = std::clamp((cosine - cone.outerCosine) * cone.slope, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

int glowLevels(int height) {
    const double half = std::max(height, 2) * 0.5;
    return std::clamp(static_cast<int>(std::floor(std::log2(half))) - 3, 1, 7);
}

}
