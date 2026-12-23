#pragma once

#include "scene3d/scene_math.hpp"

#include <array>

namespace nvj {

constexpr int kSceneMaxSamples = 8;
constexpr float kFogMaxStart = 20.0f;
constexpr float kFogMaxDensity = 4.0f;
constexpr float kFogMaxHeight = 8.0f;
constexpr float kGlowMaxThreshold = 8.0f;
constexpr float kGlowMaxStrength = 3.0f;
constexpr float kBeamMaxStrength = 4.0f;
constexpr float kSpotMinAngle = 4.0f;
constexpr float kSpotMaxAngle = 150.0f;
constexpr int kShadowMinSize = 512;
constexpr int kShadowMaxSize = 4096;
constexpr int kShadowMaps = 3;
constexpr int kShadowSpots = 2;
constexpr int kSceneMaxBeams = 4;
constexpr float kDisplayWhite = 7.24166f;

struct SceneFog {
    bool enabled = false;
    std::array<float, 3> color{0.30f, 0.34f, 0.42f};
    float start = 1.5f;
    float density = 0.35f;
    float height = 0.0f;
    bool operator==(const SceneFog&) const = default;
};

struct SceneGlow {
    bool enabled = false;
    float threshold = 1.0f;
    float strength = 0.6f;
    float radius = 0.6f;
    bool operator==(const SceneGlow&) const = default;
};

struct SceneShadowLook {
    int size = 2048;
    float softness = 0.5f;
    bool operator==(const SceneShadowLook&) const = default;
};

struct SceneLook {
    SceneFog fog;
    SceneGlow glow;
    SceneShadowLook shadow;
    bool sky = false;
    int antialias = 0;
    bool operator==(const SceneLook&) const = default;
};

struct SceneLayerLook {
    float light = 1.0f;
    float sky = 1.0f;
    float skyShown = 0.0f;
    float glow = 0.0f;
    float beams = 1.0f;
    float fog = 0.0f;
    float fogStart = 0.0f;
    float fogHeight = 1.0f;
    float fogColor = 0.0f;
    bool operator==(const SceneLayerLook&) const = default;
};

struct SceneLayerControl {
    const char* key;
    const char* target;
    const char* label;
    float low;
    float high;
    float neutral;
    float SceneLayerLook::* value;
};

constexpr int kSceneLayerControls = 9;
const std::array<SceneLayerControl, kSceneLayerControls>& sceneLayerControls();
void clampLayerLook(SceneLayerLook& look);
SceneFog layeredFog(const SceneFog& fog, const SceneLayerLook& layer);
SceneGlow layeredGlow(const SceneGlow& glow, const SceneLayerLook& layer);

void clampLook(SceneLook& look);
int clampSamples(int samples);
int clampShadowSize(int size);

enum class SceneEffects { Automatic = 0, Full = 1, Reduced = 2, Off = 3 };
constexpr int kSceneEffectsCount = 4;
constexpr int kSceneQualityLevels = 5;
constexpr int kSceneReducedLevel = 2;

const char* sceneEffectsKey(SceneEffects effects);
bool sceneEffectsFromKey(const char* key, SceneEffects& effects);

struct SceneQuality {
    int samples = kSceneMaxSamples;
    int shadowSize = kShadowMaxSize;
    int shadowReach = 2;
    int beamSteps = 24;
    bool shadows = true;
    bool beams = true;
    bool glow = true;
};

SceneQuality sceneQualityAt(int level);
SceneQuality sceneQualityOff();

float sceneToDisplay(float light);
float sceneFromDisplay(float display);

struct FogShape {
    float start = 0.0f;
    float density = 0.0f;
    float floor = 0.0f;
    float height = 0.0f;
};

FogShape fogShape(const SceneFog& fog, float radius, float floor);
float fogAmount(const FogShape& fog, Vec3 from, Vec3 to);
float fogBehind(const FogShape& fog, Vec3 from, Vec3 direction);

struct ConeSpan {
    bool hit = false;
    float from = 0.0f;
    float to = 0.0f;
};

ConeSpan coneSpan(Vec3 origin, Vec3 direction, Vec3 apex, Vec3 axis, float cosine, float range, float reach);

Mat4 orthographic(float halfWidth, float halfHeight, float zNear, float zFar);
Mat4 sunShadowView(Vec3 towardLight, Vec3 center, float radius);
Mat4 spotShadowView(Vec3 position, Vec3 direction, float angleDegrees, float zNear, float zFar);

struct SpotCone {
    float outerCosine = 0.0f;
    float slope = 1.0f;
};

SpotCone spotCone(float angleDegrees, float softness);
float spotFalloff(const SpotCone& cone, float cosine);

int glowLevels(int height);

}
