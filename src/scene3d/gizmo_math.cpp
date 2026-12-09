#include "scene3d/gizmo_math.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace nvj::gizmo {

namespace {

constexpr float kDeg = 0.017453292519943295f;
constexpr float kRad = 57.29577951308232f;

int parentIndex(const SceneDoc& doc, int index) {
    if (index < 0 || index >= static_cast<int>(doc.objects.size())) {
        return -1;
    }
    const std::string& parent = doc.objects[static_cast<size_t>(index)].parent;
    if (parent.empty()) {
        return -1;
    }
    const int found = docObjectById(doc, parent);
    return found == index ? -1 : found;
}

std::vector<int> parentChain(const SceneDoc& doc, int index) {
    std::vector<int> chain;
    int at = parentIndex(doc, index);
    while (at >= 0 && chain.size() < doc.objects.size()) {
        if (std::find(chain.begin(), chain.end(), at) != chain.end()) {
            break;
        }
        chain.push_back(at);
        at = parentIndex(doc, at);
    }
    return chain;
}

Quat conjugate(Quat q) {
    return {-q.x, -q.y, -q.z, q.w};
}

bool invert3(const Mat4& a, std::array<float, 9>& out) {
    const float m00 = a.m[0], m01 = a.m[4], m02 = a.m[8];
    const float m10 = a.m[1], m11 = a.m[5], m12 = a.m[9];
    const float m20 = a.m[2], m21 = a.m[6], m22 = a.m[10];
    const float c00 = m11 * m22 - m12 * m21;
    const float c01 = m12 * m20 - m10 * m22;
    const float c02 = m10 * m21 - m11 * m20;
    const float det = m00 * c00 + m01 * c01 + m02 * c02;
    if (std::fabs(det) < 1e-12f) {
        return false;
    }
    const float inv = 1.0f / det;
    out = {c00 * inv, (m02 * m21 - m01 * m22) * inv, (m01 * m12 - m02 * m11) * inv,
           c01 * inv, (m00 * m22 - m02 * m20) * inv, (m02 * m10 - m00 * m12) * inv,
           c02 * inv, (m01 * m20 - m00 * m21) * inv, (m00 * m11 - m01 * m10) * inv};
    return true;
}

float wrapDegrees(float value) {
    float wrapped = std::fmod(value + 180.0f, 360.0f);
    if (wrapped < 0.0f) {
        wrapped += 360.0f;
    }
    return wrapped - 180.0f;
}

}

Quat eulerDegreesToQuat(Vec3 degrees) {
    const Quat x = axisAngle({1.0f, 0.0f, 0.0f}, degrees.x * kDeg);
    const Quat y = axisAngle({0.0f, 1.0f, 0.0f}, degrees.y * kDeg);
    const Quat z = axisAngle({0.0f, 0.0f, 1.0f}, degrees.z * kDeg);
    return y * x * z;
}

Vec3 quatToEulerDegrees(Quat q) {
    const Mat4 r = rotation(normalize(q));
    const float r12 = r.m[9];
    const float sx = std::clamp(-r12, -1.0f, 1.0f);
    Vec3 out;
    out.x = std::asin(sx) * kRad;
    if (std::fabs(sx) < 0.99999f) {
        out.y = std::atan2(r.m[8], r.m[10]) * kRad;
        out.z = std::atan2(r.m[1], r.m[5]) * kRad;
    } else {
        out.y = std::atan2(-r.m[2], r.m[0]) * kRad;
        out.z = 0.0f;
    }
    return out;
}

Vec3 tidyDegrees(Vec3 degrees) {
    const auto tidy = [](float v) {
        const float w = wrapDegrees(v);
        const float rounded = std::round(w * 1000.0f) / 1000.0f;
        return rounded == 0.0f ? 0.0f : rounded;
    };
    return {tidy(degrees.x), tidy(degrees.y), tidy(degrees.z)};
}

Mat4 objectLocalMatrix(const DocObject& object) {
    return composeTrs(object.position, eulerDegreesToQuat(object.rotation), object.scale);
}

Mat4 parentWorldMatrix(const SceneDoc& doc, int index) {
    Mat4 world;
    const std::vector<int> chain = parentChain(doc, index);
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        world = world * objectLocalMatrix(doc.objects[static_cast<size_t>(*it)]);
    }
    return world;
}

Mat4 objectWorldMatrix(const SceneDoc& doc, int index) {
    if (index < 0 || index >= static_cast<int>(doc.objects.size())) {
        return Mat4{};
    }
    return parentWorldMatrix(doc, index) * objectLocalMatrix(doc.objects[static_cast<size_t>(index)]);
}

Quat parentWorldRotation(const SceneDoc& doc, int index) {
    Quat q;
    const std::vector<int> chain = parentChain(doc, index);
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        q = q * eulerDegreesToQuat(doc.objects[static_cast<size_t>(*it)].rotation);
    }
    return normalize(q);
}

Vec3 objectWorldPosition(const SceneDoc& doc, int index) {
    return transformPoint(objectWorldMatrix(doc, index), Vec3{});
}

Vec3 objectWorldAxis(const SceneDoc& doc, int index, Axis axis) {
    if (index < 0 || index >= static_cast<int>(doc.objects.size()) || axis == Axis::None || axis == Axis::Free) {
        return axisVector(axis);
    }
    const Quat world = parentWorldRotation(doc, index) * eulerDegreesToQuat(doc.objects[static_cast<size_t>(index)].rotation);
    const Mat4 r = rotation(world);
    return normalize(transformPoint(r, axisVector(axis)));
}

Screen project(const Mat4& viewProj, const Viewport& view, Vec3 world) {
    const float* m = viewProj.m.data();
    const float cx = m[0] * world.x + m[4] * world.y + m[8] * world.z + m[12];
    const float cy = m[1] * world.x + m[5] * world.y + m[9] * world.z + m[13];
    const float cz = m[2] * world.x + m[6] * world.y + m[10] * world.z + m[14];
    const float cw = m[3] * world.x + m[7] * world.y + m[11] * world.z + m[15];
    Screen out;
    if (cw <= 1e-6f) {
        return out;
    }
    const float nx = cx / cw;
    const float ny = cy / cw;
    out.x = view.left + (nx * 0.5f + 0.5f) * view.width;
    out.y = view.top + (1.0f - (ny * 0.5f + 0.5f)) * view.height;
    out.depth = cz / cw;
    out.visible = out.depth > -1.0f && out.depth < 1.0f;
    return out;
}

Vec3 worldToParentDelta(const SceneDoc& doc, int index, Vec3 worldDelta) {
    std::array<float, 9> inv{};
    if (!invert3(parentWorldMatrix(doc, index), inv)) {
        return worldDelta;
    }
    return {inv[0] * worldDelta.x + inv[1] * worldDelta.y + inv[2] * worldDelta.z,
            inv[3] * worldDelta.x + inv[4] * worldDelta.y + inv[5] * worldDelta.z,
            inv[6] * worldDelta.x + inv[7] * worldDelta.y + inv[8] * worldDelta.z};
}

Vec3 axisVector(Axis axis) {
    switch (axis) {
    case Axis::X:
        return {1.0f, 0.0f, 0.0f};
    case Axis::Y:
        return {0.0f, 1.0f, 0.0f};
    case Axis::Z:
        return {0.0f, 0.0f, 1.0f};
    default:
        return {0.0f, 0.0f, 0.0f};
    }
}

float snapped(float value, float step) {
    if (step <= 0.0f) {
        return value;
    }
    const float result = std::round(value / step) * step;
    return result == 0.0f ? 0.0f : result;
}

float distanceToSegment(float px, float py, float ax, float ay, float bx, float by) {
    const float dx = bx - ax;
    const float dy = by - ay;
    const float lengthSq = dx * dx + dy * dy;
    float t = 0.0f;
    if (lengthSq > 1e-9f) {
        t = std::clamp(((px - ax) * dx + (py - ay) * dy) / lengthSq, 0.0f, 1.0f);
    }
    const float qx = ax + dx * t - px;
    const float qy = ay + dy * t - py;
    return std::sqrt(qx * qx + qy * qy);
}

float moveAmount(float mouseDx, float mouseDy, Screen origin, Screen tip, float unitsAlongAxis) {
    const float ax = tip.x - origin.x;
    const float ay = tip.y - origin.y;
    const float pixels = std::sqrt(ax * ax + ay * ay);
    if (pixels < 1.0f || unitsAlongAxis <= 0.0f) {
        return 0.0f;
    }
    const float along = (mouseDx * ax + mouseDy * ay) / pixels;
    return along / pixels * unitsAlongAxis;
}

Vec3 moveAlongWorldAxis(const SceneDoc& doc, int index, Vec3 startPosition, Axis axis, float amount) {
    const Vec3 worldDelta = axisVector(axis) * amount;
    return startPosition + worldToParentDelta(doc, index, worldDelta);
}

Vec3 rotateAroundWorldAxis(const SceneDoc& doc, int index, Vec3 startDegrees, Axis axis, float radians) {
    if (axis != Axis::X && axis != Axis::Y && axis != Axis::Z) {
        return startDegrees;
    }
    const Quat parent = parentWorldRotation(doc, index);
    const Quat turn = axisAngle(axisVector(axis), radians);
    const Quat local = eulerDegreesToQuat(startDegrees);
    const Quat result = normalize(conjugate(parent) * turn * parent * local);
    return tidyDegrees(quatToEulerDegrees(result));
}

Vec3 scaleAlongAxis(Vec3 startScale, Axis axis, float factor) {
    const float f = std::clamp(factor, 0.01f, 100.0f);
    Vec3 out = startScale;
    const auto limit = [](float v) {
        const float magnitude = std::clamp(std::fabs(v), 0.001f, 1000.0f);
        return v < 0.0f ? -magnitude : magnitude;
    };
    switch (axis) {
    case Axis::X:
        out.x = limit(startScale.x * f);
        break;
    case Axis::Y:
        out.y = limit(startScale.y * f);
        break;
    case Axis::Z:
        out.z = limit(startScale.z * f);
        break;
    case Axis::Free:
        out = {limit(startScale.x * f), limit(startScale.y * f), limit(startScale.z * f)};
        break;
    default:
        break;
    }
    return out;
}

float screenAngle(float cx, float cy, float px, float py) {
    return std::atan2(py - cy, px - cx);
}

float wrappedAngleDelta(float from, float to) {
    constexpr float kPi = 3.14159265358979f;
    float d = to - from;
    while (d > kPi) {
        d -= 2.0f * kPi;
    }
    while (d < -kPi) {
        d += 2.0f * kPi;
    }
    return d;
}

int pickObject(const SceneDoc& doc, const Mat4& viewProj, const Viewport& view, float px, float py, float radiusPixels) {
    int best = -1;
    float bestDistance = radiusPixels;
    float bestDepth = 2.0f;
    for (int i = 0; i < static_cast<int>(doc.objects.size()); ++i) {
        if (!doc.objects[static_cast<size_t>(i)].visible) {
            continue;
        }
        const Screen s = project(viewProj, view, objectWorldPosition(doc, i));
        if (!s.visible) {
            continue;
        }
        const float dx = s.x - px;
        const float dy = s.y - py;
        const float distance = std::sqrt(dx * dx + dy * dy);
        if (distance < bestDistance - 0.5f || (std::fabs(distance - bestDistance) <= 0.5f && s.depth < bestDepth)) {
            best = i;
            bestDistance = distance;
            bestDepth = s.depth;
        }
    }
    return best;
}

}
