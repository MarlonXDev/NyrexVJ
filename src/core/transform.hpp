#pragma once

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <string>

namespace nvj {

enum class FitMode : std::uint8_t {
    None = 0,
    Fit = 1,
    Fill = 2,
    Stretch = 3
};

constexpr int kFitModeCount = 4;
constexpr float kTransformMaxShift = 2.0f;
constexpr float kTransformMinScale = 0.05f;
constexpr float kTransformMaxScale = 8.0f;
constexpr float kTransformMaxRotation = 360.0f;

struct Transform {
    float x = 0.0f;
    float y = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    float rotation = 0.0f;
    float rotationX = 0.0f;
    float rotationY = 0.0f;
    float anchorX = 0.5f;
    float anchorY = 0.5f;
    FitMode fit = FitMode::Fit;
    bool operator==(const Transform&) const = default;
};

struct TransformFrame {
    float sourceWidth = 1.0f;
    float sourceHeight = 1.0f;
    float targetWidth = 1.0f;
    float targetHeight = 1.0f;
    float rectX = 0.0f;
    float rectY = 0.0f;
    float rectWidth = 0.0f;
    float rectHeight = 0.0f;
};

struct TransformMap {
    std::array<float, 4> inverse{1.0f, 0.0f, 0.0f, 1.0f};
    std::array<float, 9> homography{1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    std::array<float, 2> anchor{0.5f, 0.5f};
    std::array<float, 2> origin{0.0f, 0.0f};
    std::array<float, 4> rect{0.0f, 0.0f, 1.0f, 1.0f};
    std::array<float, 2> extent{1.0f, 1.0f};
};

bool transformIsIdentity(const Transform& transform);
bool transformIsDefault(const Transform& transform);
void normalizeTransform(Transform& transform);
Transform clampedTransform(Transform transform);

std::array<float, 2> fitFactors(FitMode fit, float sourceWidth, float sourceHeight, float rectWidth, float rectHeight);
std::array<float, 2> fitVector(FitMode fit, float sourceWidth, float sourceHeight, float rectWidth, float rectHeight);

TransformFrame canvasFrame(float width, float height);
TransformMap buildTransformMap(const Transform& transform, const TransformFrame& frame);
std::array<float, 2> transformForward(const Transform& transform, const TransformFrame& frame, float u, float v);
std::array<float, 2> transformBackward(const Transform& transform, const TransformFrame& frame, float x, float y);
std::array<std::array<float, 2>, 4> transformCorners(const Transform& transform, const TransformFrame& frame);

const char* fitModeName(FitMode fit);
FitMode fitModeFromName(const std::string& name);
const char* fitModeLabel(int index);

nlohmann::json transformToJson(const Transform& transform);
Transform transformFromJson(const nlohmann::json& node);

}
