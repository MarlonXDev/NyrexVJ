#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace nvj {

constexpr int kScopeBins = 64;
constexpr int kWaveRows = 48;
constexpr int kVectorSize = 48;

struct ScopeData {
    int width = 0;
    std::array<float, kScopeBins> luma{};
    std::array<float, kScopeBins> red{};
    std::array<float, kScopeBins> green{};
    std::array<float, kScopeBins> blue{};
    std::vector<float> wave;
    std::array<float, kVectorSize * kVectorSize> vector{};
    float averageLuma = 0.0f;
    float clipped = 0.0f;
};

void computeScopes(const std::uint8_t* rgba, int width, int height, ScopeData& out);

}
