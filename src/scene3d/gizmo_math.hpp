#pragma once

#include "scene3d/scene_doc.hpp"
#include "scene3d/scene_math.hpp"

#include <array>

namespace nvj::gizmo {

enum class Tool { Select = 0, Move, Rotate, Scale };
enum class Axis { None = -1, X = 0, Y = 1, Z = 2, Free = 3 };

constexpr int kToolCount = 4;

struct Screen {
    float x = 0.0f;
    float y = 0.0f;
    float depth = 0.0f;
    bool visible = false;
};

struct Viewport {
    float left = 0.0f;
    float top = 0.0f;
    float width = 1.0f;
    float height = 1.0f;
};

Quat eulerDegreesToQuat(Vec3 degrees);
Vec3 quatToEulerDegrees(Quat q);
Vec3 tidyDegrees(Vec3 degrees);

Mat4 objectLocalMatrix(const DocObject& object);
Mat4 parentWorldMatrix(const SceneDoc& doc, int index);
Mat4 objectWorldMatrix(const SceneDoc& doc, int index);
Quat parentWorldRotation(const SceneDoc& doc, int index);
Vec3 objectWorldPosition(const SceneDoc& doc, int index);
Vec3 objectWorldAxis(const SceneDoc& doc, int index, Axis axis);

Screen project(const Mat4& viewProj, const Viewport& view, Vec3 world);

Vec3 worldToParentDelta(const SceneDoc& doc, int index, Vec3 worldDelta);
Vec3 axisVector(Axis axis);
float snapped(float value, float step);

float distanceToSegment(float px, float py, float ax, float ay, float bx, float by);

float moveAmount(float mouseDx, float mouseDy, Screen origin, Screen tip, float unitsAlongAxis);
Vec3 moveAlongWorldAxis(const SceneDoc& doc, int index, Vec3 startPosition, Axis axis, float amount);
Vec3 rotateAroundWorldAxis(const SceneDoc& doc, int index, Vec3 startDegrees, Axis axis, float radians);
Vec3 scaleAlongAxis(Vec3 startScale, Axis axis, float factor);

float screenAngle(float cx, float cy, float px, float py);
float wrappedAngleDelta(float from, float to);

int pickObject(const SceneDoc& doc, const Mat4& viewProj, const Viewport& view, float px, float py, float radiusPixels);

}
