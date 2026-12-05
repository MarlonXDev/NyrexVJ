#pragma once

#include "scene3d/scene_math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace nvj {

enum class TranslucentOrder { Sorted = 0, Stable = 1, Weighted = 2 };

const char* translucentOrderKey(TranslucentOrder order);
bool translucentOrderFromKey(const std::string& text, TranslucentOrder& order);

struct TranslucentItem {
    Vec3 centre;
    float radius = 0.0f;
    std::uint64_t key = 0;
};

struct TranslucentView {
    Vec3 eye;
    Vec3 axis{0.0f, 0.0f, -1.0f};
    float scale = 1.0f;
};

constexpr float kTranslucentTieShare = 1e-4f;

std::uint64_t translucentKey(std::initializer_list<float> values, std::uint64_t seed = 0);

float translucentTolerance(float sceneScale);
std::vector<size_t> sortTranslucent(const std::vector<TranslucentItem>& items, const TranslucentView& view, TranslucentOrder order);

struct WeightedBlend {
    float weight = 0.0f;
    float logReveal = 0.0f;
};

float weightedDepthWeight(float eyeDepth, float nearPlane, float farPlane, float alpha);
float weightedLogReveal(float alpha);

struct WeightedFragment {
    std::array<float, 3> colour{};
    float alpha = 0.0f;
    float eyeDepth = 1.0f;
};

struct WeightedResult {
    std::array<float, 3> colour{};
    float coverage = 0.0f;
};

WeightedResult resolveWeighted(const std::vector<WeightedFragment>& fragments, float nearPlane, float farPlane);
WeightedResult resolveOrdered(std::vector<WeightedFragment> fragments);

}
