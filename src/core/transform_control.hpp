#pragma once

#include "core/composition.hpp"
#include "core/transform.hpp"

#include <array>

namespace nvj {

enum class TransformPart { X, Y, Scale, ScaleX, ScaleY, Rotation, RotationX, RotationY };

constexpr int kTransformPartCount = 8;
constexpr float kTransformControlShift = 1.0f;
constexpr float kTransformControlScale = 8.0f;
constexpr float kTransformControlTurn = 180.0f;

const char* transformPartId(TransformPart part);
const char* transformPartLabel(TransformPart part);

float transformPartFromUnit(TransformPart part, float unit);
float transformPartToUnit(TransformPart part, float value);

float transformPartValue(const Transform& transform, TransformPart part);
void setTransformPart(Transform& transform, TransformPart part, float value);

float transformUnit(const Transform& transform, TransformPart part);
void setTransformUnit(Transform& transform, TransformPart part, float unit);

using EffectValues = std::array<float, kParamCount>;

int transformEffectKind(const EffectSlot& slot);
int transformEffectPart(int kind, int param);
float effectControl(const EffectSlot& slot, int param);
void setEffectControl(EffectSlot& slot, int param, float unit);
EffectValues transformEffectValues(const EffectSlot& slot, int kind);
Transform movedTransform(const Transform& transform, int kind, const EffectValues& before, const EffectValues& now);

}
