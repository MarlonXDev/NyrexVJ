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

struct Forward {
    std::array<double, 9> m{};
};

Forward forwardMatrix(const Transform& transform, float rectWidth, float rectHeight) {
    const double z = static_cast<double>(transform.rotation) * static_cast<double>(kPi) / 180.0;
    const double x = static_cast<double>(transform.rotationX) * static_cast<double>(kPi) / 180.0;
    const double y = static_cast<double>(transform.rotationY) * static_cast<double>(kPi) / 180.0;
    const double cz = std::cos(z);
    const double sz = std::sin(z);
    const double cx = std::cos(x);
    const double sx = std::sin(x);
    const double cy = std::cos(y);
    const double sy = std::sin(y);
    const double r00 = cz * cy - sz * sx * sy;
    const double r01 = -sz * cx;
    const double r10 = sz * cy + cz * sx * sy;
    const double r11 = cz * cx;
    const double r20 = -cx * sy;
    const double r21 = sx;
    const double focal = 1.5 * std::max(static_cast<double>(std::max(rectWidth, rectHeight)), 1.0);
    Forward forward;
    forward.m = {focal * r00, focal * r01, 0.0, focal * r10, focal * r11, 0.0, r20, r21, focal};
    for (double& value : forward.m) {
        value /= focal;
    }
    return forward;
}

bool invert3(const std::array<double, 9>& m, std::array<double, 9>& out) {
    const double a = m[4] * m[8] - m[5] * m[7];
    const double b = m[5] * m[6] - m[3] * m[8];
    const double c = m[3] * m[7] - m[4] * m[6];
    const double det = m[0] * a + m[1] * b + m[2] * c;
    if (!std::isfinite(det) || std::fabs(det) < 1e-12) {
        return false;
    }
    const double k = 1.0 / det;
    out = {a * k, (m[2] * m[7] - m[1] * m[8]) * k, (m[1] * m[5] - m[2] * m[4]) * k,
           b * k, (m[0] * m[8] - m[2] * m[6]) * k, (m[2] * m[3] - m[0] * m[5]) * k,
           c * k, (m[1] * m[6] - m[0] * m[7]) * k, (m[0] * m[4] - m[1] * m[3]) * k};
    return true;
}

}

bool transformIsIdentity(const Transform& transform) {
    return transform.x == 0.0f && transform.y == 0.0f && transform.scaleX == 1.0f && transform.scaleY == 1.0f && transform.rotation == 0.0f && transform.rotationX == 0.0f && transform.rotationY == 0.0f;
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
    transform.rotationX = std::clamp(finiteOr(transform.rotationX, 0.0f), -kTransformMaxRotation, kTransformMaxRotation);
    transform.rotationY = std::clamp(finiteOr(transform.rotationY, 0.0f), -kTransformMaxRotation, kTransformMaxRotation);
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
    const Forward forward = forwardMatrix(transform, rectWidth, rectHeight);
    std::array<double, 9> inv{};
    if (invert3(forward.m, inv)) {
        const double ex = static_cast<double>(map.extent[0]);
        const double ey = static_cast<double>(map.extent[1]);
        for (int i = 0; i < 3; ++i) {
            map.homography[static_cast<size_t>(i)] = static_cast<float>(inv[static_cast<size_t>(i)] / ex);
            map.homography[static_cast<size_t>(3 + i)] = static_cast<float>(inv[static_cast<size_t>(3 + i)] / ey);
            map.homography[static_cast<size_t>(6 + i)] = static_cast<float>(inv[static_cast<size_t>(6 + i)]);
        }
    } else {
        map.homography = {map.inverse[0], map.inverse[1], 0.0f, map.inverse[2], map.inverse[3], 0.0f, 0.0f, 0.0f, 1.0f};
    }
    return map;
}

std::array<float, 2> transformForward(const Transform& transform, const TransformFrame& frame, float u, float v) {
    const TransformMap map = buildTransformMap(transform, frame);
    const Forward forward = forwardMatrix(clampedTransform(transform), map.rect[2], map.rect[3]);
    const double dx = static_cast<double>((u - map.anchor[0]) * map.extent[0]);
    const double dy = static_cast<double>((v - map.anchor[1]) * map.extent[1]);
    const std::array<double, 9>& m = forward.m;
    const double w = m[6] * dx + m[7] * dy + m[8];
    const double safe = std::fabs(w) > 1e-9 ? w : 1e-9;
    return {map.origin[0] + static_cast<float>((m[0] * dx + m[1] * dy + m[2]) / safe), map.origin[1] + static_cast<float>((m[3] * dx + m[4] * dy + m[5]) / safe)};
}

std::array<float, 2> transformBackward(const Transform& transform, const TransformFrame& frame, float x, float y) {
    const TransformMap map = buildTransformMap(transform, frame);
    const float dx = x - map.origin[0];
    const float dy = y - map.origin[1];
    const std::array<float, 9>& h = map.homography;
    const float w = h[6] * dx + h[7] * dy + h[8];
    const float safe = std::fabs(w) > 1e-9f ? w : 1e-9f;
    return {map.anchor[0] + (h[0] * dx + h[1] * dy + h[2]) / safe, map.anchor[1] + (h[3] * dx + h[4] * dy + h[5]) / safe};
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
    if (transform.rotationX != defaults.rotationX) {
        node["rotationX"] = transform.rotationX;
    }
    if (transform.rotationY != defaults.rotationY) {
        node["rotationY"] = transform.rotationY;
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
    transform.rotationX = readNumber(node, "rotationX", 0.0f, -kTransformMaxRotation, kTransformMaxRotation);
    transform.rotationY = readNumber(node, "rotationY", 0.0f, -kTransformMaxRotation, kTransformMaxRotation);
    transform.anchorX = readNumber(node, "anchorX", 0.5f, 0.0f, 1.0f);
    transform.anchorY = readNumber(node, "anchorY", 0.5f, 0.0f, 1.0f);
    const auto fit = node.find("fit");
    if (fit != node.end() && fit->is_string()) {
        transform.fit = fitModeFromName(fit->get<std::string>());
    }
    return transform;
}

}
