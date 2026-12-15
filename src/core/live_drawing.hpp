#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace nvj {

constexpr std::size_t kMaxDrawStrokes = 256;
constexpr std::size_t kMaxStrokePoints = 2048;

struct DrawPoint {
    float x = 0.0f;
    float y = 0.0f;
};

struct DrawStroke {
    std::vector<DrawPoint> points;
    std::array<std::uint8_t, 3> color{255, 255, 255};
    float width = 0.01f;
    double born = 0.0;
};

float strokeAlpha(const DrawStroke& stroke, double now, double fadeSeconds);
void dropFadedStrokes(std::vector<DrawStroke>& strokes, double now, double fadeSeconds);
bool paintStroke(const DrawStroke& stroke, float alpha, int width, int height, std::vector<std::uint8_t>& rgba);
bool rasterizeStrokes(const std::vector<DrawStroke>& strokes, double now, double fadeSeconds, int width, int height, std::vector<std::uint8_t>& rgba);

}
