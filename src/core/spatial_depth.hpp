#pragma once

#include "core/spatial_map.hpp"
#include "core/stage_sim.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nvj {

constexpr float kStageWallBodyOffset = 0.004f;
constexpr int kStageDepthBits = 24;
constexpr float kStageMinNear = 0.05f;
constexpr float kStageMaxFar = 5000.0f;
constexpr int kReferenceElementFloor = 0;
constexpr int kReferenceElementWallBase = 1000;
constexpr int kReferenceElementSurfaceBase = 100000;
constexpr int kReferenceMaxPixels = 640 * 360;

const std::array<float, 3>& stageBackgroundColour();
const std::array<float, 3>& stageFloorColour();
const std::array<float, 3>& stageWallBodyColour();
const std::array<float, 3>& stageSurfaceBaseColour();
const std::array<float, 4>& stagePlatformFillColour();

std::vector<std::string> validateSpatialDevice(const SpatialDevice& device);
float eyeDepthOf(const SpatialDevice& device, const Vec3f& world);
float eyeDepthFromNdc(const SpatialLens& lens, float ndcDepth);
float ndcDepthFromEye(const SpatialLens& lens, float eyeDepth);
float depthResolution(const SpatialLens& lens, float eyeDepth, int bits);
bool unprojectPixel(const SpatialDevice& device, float x, float y, float ndcDepth, Vec3f& world);

struct DepthFit {
    bool valid = false;
    float nearPlane = kStageMinNear;
    float farPlane = 600.0f;
};

DepthFit fitDepthRange(const SpatialDevice& camera, const std::vector<Vec3f>& points);
std::vector<Vec3f> stageDepthPoints(const StageSimConfig& config, const StageScene& scene);
std::vector<int> paintOrder(const std::vector<float>& distances);

constexpr int referenceElementWall(int wall) { return kReferenceElementWallBase + wall; }
constexpr int referenceElementSurface(int projector, int part) { return kReferenceElementSurfaceBase + projector * 1000 + part; }

struct ReferenceColour {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

using ReferencePicture = std::function<ReferenceColour(float u, float v)>;

struct ReferenceOptions {
    int width = 160;
    int height = 90;
    StageDepthMode mode = StageDepthMode::Buffer;
    ReferencePicture picture;
};

struct ReferenceImage {
    int width = 0;
    int height = 0;
    std::vector<float> rgb;
    std::vector<float> eyeDepth;
    std::vector<std::int32_t> element;
    std::vector<std::uint8_t> ambiguous;
    std::vector<std::uint8_t> edge;
    long long rays = 0;
    long long triangleTests = 0;
    size_t index(int x, int y) const { return static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x); }
};

ReferenceImage renderStageReference(const StageSimConfig& config, const StageScene& scene, const SpatialDevice& camera, const ReferenceOptions& options);

}
