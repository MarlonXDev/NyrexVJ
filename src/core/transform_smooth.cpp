#include "core/transform_smooth.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr float kSnapShift = 0.0002f;
constexpr float kSnapScale = 0.0002f;
constexpr float kSnapRotation = 0.02f;

float chase(float value, float goal, float follow) {
    return value + (goal - value) * follow;
}

float chaseScale(float value, float goal, float follow) {
    if (!(value > 0.0f) || !(goal > 0.0f)) {
        return goal;
    }
    return value * std::pow(goal / value, follow);
}

float settle(float value, float goal, float limit) {
    return std::fabs(goal - value) <= limit ? goal : value;
}

float settleScale(float value, float goal) {
    return std::fabs(std::log(goal / value)) <= kSnapScale ? goal : value;
}

}

float smoothHalfLife(float glide) {
    const float amount = std::isfinite(glide) ? std::clamp(glide, 0.0f, 1.0f) : 0.0f;
    return kSmoothMaxHalfLife * amount * amount;
}

float smoothFollow(float halfLife, float seconds) {
    if (!(halfLife > 0.0f)) {
        return 1.0f;
    }
    if (!(seconds > 0.0f) || !std::isfinite(seconds)) {
        return 0.0f;
    }
    return 1.0f - std::exp2(-seconds / halfLife);
}

Transform smoothTransformStep(SmoothTransformState& state, const Transform& target, float glide, float frameSeconds, unsigned long long frame) {
    const Transform goal = clampedTransform(target);
    const bool restart = !state.valid || frame < state.frame || frame - state.frame > kSmoothStaleFrames;
    if (restart) {
        state.value = goal;
        state.valid = true;
        state.frame = frame;
        return state.value;
    }
    state.value.anchorX = goal.anchorX;
    state.value.anchorY = goal.anchorY;
    state.value.fit = goal.fit;
    if (frame == state.frame) {
        return state.value;
    }
    const unsigned long long frames = frame - state.frame;
    const float seconds = std::isfinite(frameSeconds) && frameSeconds > 0.0f ? frameSeconds * static_cast<float>(frames) : 0.0f;
    const float follow = smoothFollow(smoothHalfLife(glide), seconds);
    Transform& value = state.value;
    value.x = settle(chase(value.x, goal.x, follow), goal.x, kSnapShift);
    value.y = settle(chase(value.y, goal.y, follow), goal.y, kSnapShift);
    value.scaleX = chaseScale(value.scaleX, goal.scaleX, follow);
    value.scaleX = settleScale(value.scaleX, goal.scaleX);
    value.scaleY = chaseScale(value.scaleY, goal.scaleY, follow);
    value.scaleY = settleScale(value.scaleY, goal.scaleY);
    value.rotation = settle(chase(value.rotation, goal.rotation, follow), goal.rotation, kSnapRotation);
    value.rotationX = settle(chase(value.rotationX, goal.rotationX, follow), goal.rotationX, kSnapRotation);
    value.rotationY = settle(chase(value.rotationY, goal.rotationY, follow), goal.rotationY, kSnapRotation);
    state.frame = frame;
    return value;
}

bool smoothTransformSettled(const SmoothTransformState& state, const Transform& target) {
    const Transform goal = clampedTransform(target);
    return state.valid && state.value.x == goal.x && state.value.y == goal.y && state.value.scaleX == goal.scaleX && state.value.scaleY == goal.scaleY && state.value.rotation == goal.rotation && state.value.rotationX == goal.rotationX && state.value.rotationY == goal.rotationY;
}

}
