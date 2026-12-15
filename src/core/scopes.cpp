#include "core/scopes.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

void normalise(float* values, size_t count) {
    float peak = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        peak = std::max(peak, values[i]);
    }
    if (peak <= 0.0f) {
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        values[i] /= peak;
    }
}

int bin(float value, int bins) {
    return std::clamp(static_cast<int>(value * static_cast<float>(bins)), 0, bins - 1);
}

}

void computeScopes(const std::uint8_t* rgba, int width, int height, ScopeData& out) {
    out = ScopeData{};
    if (rgba == nullptr || width <= 0 || height <= 0) {
        return;
    }
    out.width = width;
    out.wave.assign(static_cast<size_t>(width) * kWaveRows, 0.0f);
    double lumaSum = 0.0;
    int clipped = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::uint8_t* p = rgba + (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;
            const float r = p[0] / 255.0f;
            const float g = p[1] / 255.0f;
            const float b = p[2] / 255.0f;
            const float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            lumaSum += l;
            if (p[0] >= 254 || p[1] >= 254 || p[2] >= 254) {
                ++clipped;
            }
            out.luma[static_cast<size_t>(bin(l, kScopeBins))] += 1.0f;
            out.red[static_cast<size_t>(bin(r, kScopeBins))] += 1.0f;
            out.green[static_cast<size_t>(bin(g, kScopeBins))] += 1.0f;
            out.blue[static_cast<size_t>(bin(b, kScopeBins))] += 1.0f;
            out.wave[static_cast<size_t>(bin(l, kWaveRows)) * static_cast<size_t>(width) + static_cast<size_t>(x)] += 1.0f;
            const float cb = -0.1146f * r - 0.3854f * g + 0.5f * b;
            const float cr = 0.5f * r - 0.4542f * g - 0.0458f * b;
            const int vx = bin(cb + 0.5f, kVectorSize);
            const int vy = bin(0.5f - cr, kVectorSize);
            out.vector[static_cast<size_t>(vy * kVectorSize + vx)] += 1.0f;
        }
    }
    const float count = static_cast<float>(width) * static_cast<float>(height);
    out.averageLuma = static_cast<float>(lumaSum / count);
    out.clipped = static_cast<float>(clipped) / count;
    normalise(out.luma.data(), out.luma.size());
    normalise(out.red.data(), out.red.size());
    normalise(out.green.data(), out.green.size());
    normalise(out.blue.data(), out.blue.size());
    for (float& v : out.wave) {
        v = std::sqrt(v);
    }
    normalise(out.wave.data(), out.wave.size());
    for (float& v : out.vector) {
        v = std::sqrt(v);
    }
    normalise(out.vector.data(), out.vector.size());
}

}
