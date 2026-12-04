#pragma once

#include "core/transform.hpp"

namespace nvj {

constexpr float kSmoothMaxHalfLife = 4.0f;
constexpr unsigned long long kSmoothStaleFrames = 12;

struct SmoothTransformState {
    Transform value;
    bool valid = false;
    unsigned long long frame = 0;
};

float smoothHalfLife(float glide);
float smoothFollow(float halfLife, float seconds);
Transform smoothTransformStep(SmoothTransformState& state, const Transform& target, float glide, float frameSeconds, unsigned long long frame);
bool smoothTransformSettled(const SmoothTransformState& state, const Transform& target);

}
