#include "core/transform.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr float kPi = 3.14159265358979f;

float finiteOr(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

float readNumber(const nlohmann::json& node, const char* key, float fallback, float low, float high) {
    if (!node.is_object()) {
        return fallback;
    }
    const auto it = node.find(key);
    if (it == node.end() || !it->is_number()) {
        return fallback;
    }
    const float value = it->get<float>();
    if (!std::isfinite(value)) {
        return fallback;
    }
    return std::clamp(value, low, high);
}

}

bool transformIsIdentity(const Transform& transform) {
    return transform.x == 0.0f && transform.y == 0.0f && transform.scaleX == 1.0f && transform.scaleY == 1.0f && transform.rotation == 0.0f;
}

bool transformIsDefault(const Transform& transform) {
    return transform == Transform{};
}

void normalizeTransform(Transform& transform) {
    transform.x = std::clamp(finiteOr(transform.x, 0.0f), -kTransformMaxShift, kTransformMaxShift);
    transform.y = std::clamp(finiteOr(transform.y, 0.0f), -kTransformMaxShift, kTransformMaxShift);
    transform.scaleX = std::clamp(finiteOr(transform.scaleX, 1.0f), kTransformMinScale, kTransformMaxScale);
    transform.scaleY = std::clamp(finiteOr(transform.scaleY, 1.0f), kTransformMinScale, kTransformMaxScale);
    transform.rotation = std::clamp(finiteOr(transform.rotation, 0.0f), -kTransformMaxRotation, kTransformMaxRotation);
    transform.anchorX = std::clamp(finiteOr(transform.anchorX, 0.5f), 0.0f, 1.0f);
    transform.anchorY = std::clamp(finiteOr(transform.anchorY, 0.5f), 0.0f, 1.0f);
    if (static_cast<int>(transform.fit) < 0 || static_cast<int>(transform.fit) >= kFitModeCount) {
        transform.fit = FitMode::Fit;
    }
}

Transform clampedTransform(Transform transform) {
    normalizeTransform(transform);
    return transform;
}

std::array<float, 2> fitFactors(FitMode fit, float sourceWidth, float sourceHeight, float rectWidth, float rectHeight) {
    if (sourceWidth <= 0.0f || sourceHeight <= 0.0f || rectWidth <= 0.0f || rectHeight <= 0.0f) {
        return {1.0f, 1.0f};
    }
    const float across = rectWidth / sourceWidth;
    const float down = rectHeight / sourceHeight;
    switch (fit) {
        case FitMode::None:
            return {1.0f, 1.0f};
        case FitMode::Fit: {
            const float f = std::min(across, down);
            return {f, f};
        }
        case FitMode::Fill: {
            const float f = std::max(across, down);
            return {f, f};
        }
        case FitMode::Stretch:
            return {across, down};
    }
    return {1.0f, 1.0f};
}

std::array<float, 2> fitVector(FitMode fit, float sourceWidth, float sourceHeight, float rectWidth, float rectHeight) {
    if (sourceWidth <= 0.0f || sourceHeight <= 0.0f || rectWidth <= 0.0f || rectHeight <= 0.0f) {
        return {1.0f, 1.0f};
    }
    const float source = sourceWidth / sourceHeight;
    const float target = rectWidth / rectHeight;
    switch (fit) {
        case FitMode::None:
            return {rectWidth / sourceWidth, rectHeight / sourceHeight};
        case FitMode::Fit:
            return {std::max(target / source, 1.0f), std::max(source / target, 1.0f)};
        case FitMode::Fill:
            return {std::min(target / source, 1.0f), std::min(source / target, 1.0f)};
        case FitMode::Stretch:
            return {1.0f, 1.0f};
    }
    return {1.0f, 1.0f};
}

TransformFrame canvasFrame(float width, float height) {
    TransformFrame frame;
    frame.sourceWidth = width;
    frame.sourceHeight = height;
    frame.targetWidth = width;
    frame.targetHeight = height;
    frame.rectX = 0.0f;
    frame.rectY = 0.0f;
    frame.rectWidth = width;
    frame.rectHeight = height;
    return frame;
}

TransformMap buildTransformMap(const Transform& input, const TransformFrame& frame) {
    const Transform transform = clampedTransform(input);
    TransformMap map;
    float rectX = frame.rectX;
    float rectY = frame.rectY;
    float rectWidth = frame.rectWidth;
    float rectHeight = frame.rectHeight;
    if (rectWidth <= 0.0f || rectHeight <= 0.0f) {
        rectX = 0.0f;
        rectY = 0.0f;
        rectWidth = std::max(frame.targetWidth, 1.0f);
        rectHeight = std::max(frame.targetHeight, 1.0f);
    }
    const float sourceWidth = std::max(frame.sourceWidth, 1.0f);
    const float sourceHeight = std::max(frame.sourceHeight, 1.0f);
    const std::array<float, 2> factor = fitFactors(transform.fit, sourceWidth, sourceHeight, rectWidth, rectHeight);
    const float fittedWidth = sourceWidth * factor[0];
    const float fittedHeight = sourceHeight * factor[1];
    const float centerX = rectX + rectWidth * 0.5f;
    const float centerY = rectY + rectHeight * 0.5f;
    map.origin = {centerX + (transform.anchorX - 0.5f) * fittedWidth + transform.x * rectWidth, centerY + (transform.anchorY - 0.5f) * fittedHeight + transform.y * rectHeight};
    map.extent = {std::max(fittedWidth * transform.scaleX, 1e-3f), std::max(fittedHeight * transform.scaleY, 1e-3f)};
    const float radians = transform.rotation * kPi / 180.0f;
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    map.inverse = {c / map.extent[0], s / map.extent[0], -s / map.extent[1], c / map.extent[1]};
    map.anchor = {transform.anchorX, transform.anchorY};
    map.rect = {rectX, rectY, rectWidth, rectHeight};
    return map;
}

std::array<float, 2> transformForward(const Transform& transform, const TransformFrame& frame, float u, float v) {
    const TransformMap map = buildTransformMap(transform, frame);
    const float radians = clampedTransform(transform).rotation * kPi / 180.0f;
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    const float dx = (u - map.anchor[0]) * map.extent[0];
    const float dy = (v - map.anchor[1]) * map.extent[1];
    return {map.origin[0] + c * dx - s * dy, map.origin[1] + s * dx + c * dy};
}

std::array<float, 2> transformBackward(const Transform& transform, const TransformFrame& frame, float x, float y) {
    const TransformMap map = buildTransformMap(transform, frame);
    const float dx = x - map.origin[0];
    const float dy = y - map.origin[1];
    return {map.anchor[0] + map.inverse[0] * dx + map.inverse[1] * dy, map.anchor[1] + map.inverse[2] * dx + map.inverse[3] * dy};
}

std::array<std::array<float, 2>, 4> transformCorners(const Transform& transform, const TransformFrame& frame) {
    return {transformForward(transform, frame, 0.0f, 0.0f), transformForward(transform, frame, 1.0f, 0.0f), transformForward(transform, frame, 1.0f, 1.0f), transformForward(transform, frame, 0.0f, 1.0f)};
}

const char* fitModeName(FitMode fit) {
    switch (fit) {
        case FitMode::None:
            return "none";
        case FitMode::Fit:
            return "fit";
        case FitMode::Fill:
            return "fill";
        case FitMode::Stretch:
            return "stretch";
    }
    return "fit";
}

FitMode fitModeFromName(const std::string& name) {
    if (name == "none") {
        return FitMode::None;
    }
    if (name == "fill") {
        return FitMode::Fill;
    }
    if (name == "stretch") {
        return FitMode::Stretch;
    }
    return FitMode::Fit;
}

const char* fitModeLabel(int index) {
    switch (index) {
        case 0:
            return "Original size";
        case 1:
            return "Fit";
        case 2:
            return "Fill";
        default:
            return "Stretch";
    }
}

nlohmann::json transformToJson(const Transform& input) {
    const Transform transform = clampedTransform(input);
    const Transform defaults;
    nlohmann::json node = nlohmann::json::object();
    if (transform.x != defaults.x) {
        node["x"] = transform.x;
    }
    if (transform.y != defaults.y) {
        node["y"] = transform.y;
    }
    if (transform.scaleX != defaults.scaleX) {
        node["scaleX"] = transform.scaleX;
    }
    if (transform.scaleY != defaults.scaleY) {
        node["scaleY"] = transform.scaleY;
    }
    if (transform.rotation != defaults.rotation) {
        node["rotation"] = transform.rotation;
    }
    if (transform.anchorX != defaults.anchorX) {
        node["anchorX"] = transform.anchorX;
    }
    if (transform.anchorY != defaults.anchorY) {
        node["anchorY"] = transform.anchorY;
    }
    if (transform.fit != defaults.fit) {
        node["fit"] = fitModeName(transform.fit);
    }
    return node;
}

Transform transformFromJson(const nlohmann::json& node) {
    Transform transform;
    if (!node.is_object()) {
        return transform;
    }
    transform.x = readNumber(node, "x", 0.0f, -kTransformMaxShift, kTransformMaxShift);
    transform.y = readNumber(node, "y", 0.0f, -kTransformMaxShift, kTransformMaxShift);
    transform.scaleX = readNumber(node, "scaleX", 1.0f, kTransformMinScale, kTransformMaxScale);
    transform.scaleY = readNumber(node, "scaleY", 1.0f, kTransformMinScale, kTransformMaxScale);
    transform.rotation = readNumber(node, "rotation", 0.0f, -kTransformMaxRotation, kTransformMaxRotation);
    transform.anchorX = readNumber(node, "anchorX", 0.5f, 0.0f, 1.0f);
    transform.anchorY = readNumber(node, "anchorY", 0.5f, 0.0f, 1.0f);
    const auto fit = node.find("fit");
    if (fit != node.end() && fit->is_string()) {
        transform.fit = fitModeFromName(fit->get<std::string>());
    }
    return transform;
}

}
