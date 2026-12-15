#include "core/live_drawing.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

float strokeAlpha(const DrawStroke& stroke, double now, double fadeSeconds) {
    if (!(fadeSeconds > 0.0)) {
        return 1.0f;
    }
    const double age = now - stroke.born;
    return static_cast<float>(std::clamp(1.0 - age / fadeSeconds, 0.0, 1.0));
}

void dropFadedStrokes(std::vector<DrawStroke>& strokes, double now, double fadeSeconds) {
    strokes.erase(std::remove_if(strokes.begin(), strokes.end(), [&](const DrawStroke& stroke) { return strokeAlpha(stroke, now, fadeSeconds) <= 0.0f; }), strokes.end());
    if (strokes.size() > kMaxDrawStrokes) {
        strokes.erase(strokes.begin(), strokes.begin() + static_cast<std::ptrdiff_t>(strokes.size() - kMaxDrawStrokes));
    }
}

bool paintStroke(const DrawStroke& stroke, float alpha, int width, int height, std::vector<std::uint8_t>& rgba) {
    if (width <= 0 || height <= 0 || rgba.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 4u || alpha <= 0.0f || stroke.points.empty()) {
        return false;
    }
    thread_local std::vector<float> cover;
    cover.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
    bool any = false;
    const float radius = std::max(0.75f, stroke.width * static_cast<float>(height) * 0.5f);
    float minX = 1.0f, minY = 1.0f, maxX = 0.0f, maxY = 0.0f;
    for (const DrawPoint& point : stroke.points) {
        minX = std::min(minX, point.x);
        minY = std::min(minY, point.y);
        maxX = std::max(maxX, point.x);
        maxY = std::max(maxY, point.y);
    }
    const int bx0 = std::clamp(static_cast<int>(std::floor(minX * static_cast<float>(width) - radius - 2.0f)), 0, width - 1);
    const int bx1 = std::clamp(static_cast<int>(std::ceil(maxX * static_cast<float>(width) + radius + 2.0f)), 0, width - 1);
    const int by0 = std::clamp(static_cast<int>(std::floor(minY * static_cast<float>(height) - radius - 2.0f)), 0, height - 1);
    const int by1 = std::clamp(static_cast<int>(std::ceil(maxY * static_cast<float>(height) + radius + 2.0f)), 0, height - 1);
    for (int y = by0; y <= by1; ++y) {
        std::fill_n(cover.begin() + static_cast<std::ptrdiff_t>(y) * width + bx0, bx1 - bx0 + 1, 0.0f);
    }
    const auto stamp = [&](float cx, float cy) {
        const int x0 = std::max(0, static_cast<int>(std::floor(cx - radius - 1.0f)));
        const int x1 = std::min(width - 1, static_cast<int>(std::ceil(cx + radius + 1.0f)));
        const int y0 = std::max(0, static_cast<int>(std::floor(cy - radius - 1.0f)));
        const int y1 = std::min(height - 1, static_cast<int>(std::ceil(cy + radius + 1.0f)));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float dx = static_cast<float>(x) + 0.5f - cx;
                const float dy = static_cast<float>(y) + 0.5f - cy;
                const float c = std::clamp(radius + 0.5f - std::sqrt(dx * dx + dy * dy), 0.0f, 1.0f);
                float& cell = cover[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
                cell = std::max(cell, c);
            }
        }
    };
    DrawPoint previous = stroke.points.front();
    stamp(previous.x * static_cast<float>(width), previous.y * static_cast<float>(height));
    for (size_t i = 1; i < stroke.points.size(); ++i) {
        const DrawPoint next = stroke.points[i];
        const float ax = previous.x * static_cast<float>(width);
        const float ay = previous.y * static_cast<float>(height);
        const float bx = next.x * static_cast<float>(width);
        const float by = next.y * static_cast<float>(height);
        const float length = std::sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
        const int steps = std::max(1, static_cast<int>(std::ceil(length / std::max(radius * 0.5f, 0.5f))));
        for (int s = 1; s <= steps; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(steps);
            stamp(ax + (bx - ax) * t, ay + (by - ay) * t);
        }
        previous = next;
    }
    for (int y = by0; y <= by1; ++y) {
        for (int x = bx0; x <= bx1; ++x) {
            const size_t i = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
            const float a = cover[i] * alpha;
            if (a <= 0.0f) {
                continue;
            }
            any = true;
            std::uint8_t* p = &rgba[i * 4u];
            const float keep = 1.0f - a;
            for (int c = 0; c < 3; ++c) {
                p[c] = static_cast<std::uint8_t>(std::lround(static_cast<float>(stroke.color[static_cast<size_t>(c)]) * a + static_cast<float>(p[c]) * keep));
            }
            p[3] = static_cast<std::uint8_t>(std::lround(255.0f * a + static_cast<float>(p[3]) * keep));
        }
    }
    return any;
}

bool rasterizeStrokes(const std::vector<DrawStroke>& strokes, double now, double fadeSeconds, int width, int height, std::vector<std::uint8_t>& rgba) {
    rgba.assign(static_cast<size_t>(std::max(width, 1)) * static_cast<size_t>(std::max(height, 1)) * 4u, 0);
    bool any = false;
    for (const DrawStroke& stroke : strokes) {
        any = paintStroke(stroke, strokeAlpha(stroke, now, fadeSeconds), width, height, rgba) || any;
    }
    return any;
}

}
