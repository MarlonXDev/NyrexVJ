#include "core/transform_control.hpp"

#include "render/effect_library.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr std::array<TransformPart, kTransformPartCount> kEffectParts{TransformPart::X, TransformPart::Y, TransformPart::Scale, TransformPart::Rotation, TransformPart::ScaleX, TransformPart::ScaleY, TransformPart::RotationX, TransformPart::RotationY};

constexpr float kSameUnit = 1.0e-6f;

float shownTurn(float degrees) {
    return std::fabs(degrees) <= kTransformControlTurn ? degrees : std::remainder(degrees, 360.0f);
}

}

const char* transformPartId(TransformPart part) {
    switch (part) {
    case TransformPart::X:
        return "x";
    case TransformPart::Y:
        return "y";
    case TransformPart::Scale:
        return "scale";
    case TransformPart::ScaleX:
        return "scale-x";
    case TransformPart::ScaleY:
        return "scale-y";
    case TransformPart::Rotation:
        return "rotation";
    case TransformPart::RotationX:
        return "rotation-x";
    case TransformPart::RotationY:
        return "rotation-y";
    }
    return "x";
}

const char* transformPartLabel(TransformPart part) {
    switch (part) {
    case TransformPart::X:
        return "Position X";
    case TransformPart::Y:
        return "Position Y";
    case TransformPart::Scale:
        return "Scale";
    case TransformPart::ScaleX:
        return "Scale X";
    case TransformPart::ScaleY:
        return "Scale Y";
    case TransformPart::Rotation:
        return "Rotation";
    case TransformPart::RotationX:
        return "Rotation X";
    case TransformPart::RotationY:
        return "Rotation Y";
    }
    return "Position X";
}

float transformPartFromUnit(TransformPart part, float unit) {
    const float around = (unit - 0.5f) * 2.0f;
    switch (part) {
    case TransformPart::X:
    case TransformPart::Y:
        return around * kTransformControlShift;
    case TransformPart::Scale:
    case TransformPart::ScaleX:
    case TransformPart::ScaleY:
        return std::pow(kTransformControlScale, around);
    case TransformPart::Rotation:
    case TransformPart::RotationX:
    case TransformPart::RotationY:
        return around * kTransformControlTurn;
    }
    return 0.0f;
}

float transformPartToUnit(TransformPart part, float value) {
    switch (part) {
    case TransformPart::X:
    case TransformPart::Y:
        return 0.5f + value / kTransformControlShift * 0.5f;
    case TransformPart::Scale:
    case TransformPart::ScaleX:
    case TransformPart::ScaleY:
        return 0.5f + std::log(std::max(value, kTransformMinScale)) / std::log(kTransformControlScale) * 0.5f;
    case TransformPart::Rotation:
    case TransformPart::RotationX:
    case TransformPart::RotationY:
        return 0.5f + shownTurn(value) / kTransformControlTurn * 0.5f;
    }
    return 0.5f;
}

float transformPartValue(const Transform& transform, TransformPart part) {
    switch (part) {
    case TransformPart::X:
        return transform.x;
    case TransformPart::Y:
        return transform.y;
    case TransformPart::Scale:
        return transform.scaleX == transform.scaleY ? transform.scaleX : std::sqrt(transform.scaleX * transform.scaleY);
    case TransformPart::ScaleX:
        return transform.scaleX;
    case TransformPart::ScaleY:
        return transform.scaleY;
    case TransformPart::Rotation:
        return transform.rotation;
    case TransformPart::RotationX:
        return transform.rotationX;
    case TransformPart::RotationY:
        return transform.rotationY;
    }
    return 0.0f;
}

void setTransformPart(Transform& transform, TransformPart part, float value) {
    if (!std::isfinite(value)) {
        return;
    }
    switch (part) {
    case TransformPart::X:
        transform.x = std::clamp(value, -kTransformMaxShift, kTransformMaxShift);
        break;
    case TransformPart::Y:
        transform.y = std::clamp(value, -kTransformMaxShift, kTransformMaxShift);
        break;
    case TransformPart::Scale: {
        if (transform.scaleX == transform.scaleY) {
            transform.scaleX = std::clamp(value, kTransformMinScale, kTransformMaxScale);
            transform.scaleY = transform.scaleX;
            break;
        }
        const float smaller = std::min(transform.scaleX, transform.scaleY);
        const float larger = std::max(transform.scaleX, transform.scaleY);
        const float factor = std::clamp(value / transformPartValue(transform, part), kTransformMinScale / smaller, kTransformMaxScale / larger);
        transform.scaleX = std::clamp(transform.scaleX * factor, kTransformMinScale, kTransformMaxScale);
        transform.scaleY = std::clamp(transform.scaleY * factor, kTransformMinScale, kTransformMaxScale);
        break;
    }
    case TransformPart::ScaleX:
        transform.scaleX = std::clamp(value, kTransformMinScale, kTransformMaxScale);
        break;
    case TransformPart::ScaleY:
        transform.scaleY = std::clamp(value, kTransformMinScale, kTransformMaxScale);
        break;
    case TransformPart::Rotation:
        transform.rotation = std::clamp(value, -kTransformMaxRotation, kTransformMaxRotation);
        break;
    case TransformPart::RotationX:
        transform.rotationX = std::clamp(value, -kTransformMaxRotation, kTransformMaxRotation);
        break;
    case TransformPart::RotationY:
        transform.rotationY = std::clamp(value, -kTransformMaxRotation, kTransformMaxRotation);
        break;
    }
}

float transformUnit(const Transform& transform, TransformPart part) {
    return std::clamp(transformPartToUnit(part, transformPartValue(transform, part)), 0.0f, 1.0f);
}

void setTransformUnit(Transform& transform, TransformPart part, float unit) {
    if (std::fabs(transformUnit(transform, part) - unit) > kSameUnit) {
        setTransformPart(transform, part, transformPartFromUnit(part, unit));
    }
}

int transformEffectKind(const EffectSlot& slot) {
    const std::vector<EffectDef>& library = effectLibrary();
    return slot.effect >= 0 && slot.effect < static_cast<int>(library.size()) ? library[static_cast<size_t>(slot.effect)].transformKind : 0;
}

int transformEffectPart(int kind, int param) {
    const int at = kind == kSmoothTransformEffect ? param - 1 : param;
    return kind == 0 || at < 0 || at >= kTransformPartCount ? -1 : static_cast<int>(kEffectParts[static_cast<size_t>(at)]);
}

float effectControl(const EffectSlot& slot, int param) {
    if (param < 0 || param >= kParamCount) {
        return 0.0f;
    }
    const int part = transformEffectPart(transformEffectKind(slot), param);
    return part >= 0 ? transformUnit(slot.transform, static_cast<TransformPart>(part)) : std::clamp(slot.params[static_cast<size_t>(param)], 0.0f, 1.0f);
}

void setEffectControl(EffectSlot& slot, int param, float unit) {
    if (param < 0 || param >= kParamCount) {
        return;
    }
    const int part = transformEffectPart(transformEffectKind(slot), param);
    if (part >= 0) {
        setTransformUnit(slot.transform, static_cast<TransformPart>(part), unit);
    } else {
        slot.params[static_cast<size_t>(param)] = unit;
    }
}

EffectValues transformEffectValues(const EffectSlot& slot, int kind) {
    EffectValues values = slot.params;
    for (int p = 0; p < kParamCount; ++p) {
        const int part = transformEffectPart(kind, p);
        if (part >= 0) {
            values[static_cast<size_t>(p)] = transformPartToUnit(static_cast<TransformPart>(part), transformPartValue(slot.transform, static_cast<TransformPart>(part)));
        }
    }
    return values;
}

Transform movedTransform(const Transform& transform, int kind, const EffectValues& before, const EffectValues& now) {
    Transform moved = transform;
    for (int p = 0; p < kParamCount; ++p) {
        const int part = transformEffectPart(kind, p);
        const size_t at = static_cast<size_t>(p);
        if (part >= 0 && before[at] != now[at]) {
            setTransformPart(moved, static_cast<TransformPart>(part), transformPartFromUnit(static_cast<TransformPart>(part), now[at]));
        }
    }
    return moved;
}

}
