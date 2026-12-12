#pragma once

#include <cmath>
#include <vector>

namespace nvj {

constexpr int kSpoutPatternWidth = 640;
constexpr int kSpoutPatternHeight = 360;

inline void drawSpoutTestPattern(std::vector<unsigned char>& pixels, unsigned long long frame) {
    const int width = kSpoutPatternWidth;
    const int height = kSpoutPatternHeight;
    pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    const int bar = static_cast<int>((frame * 4u) % static_cast<unsigned long long>(width));
    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(frame) * 0.05f);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned char* p = &pixels[(static_cast<size_t>(y) * width + static_cast<size_t>(x)) * 4u];
            float r = static_cast<float>(x) / static_cast<float>(width);
            float g = static_cast<float>(y) / static_cast<float>(height);
            float b = 0.25f + 0.5f * pulse;
            if (x >= bar && x < bar + 6) {
                r = g = b = 1.0f;
            }
            if (x < 4 || y < 4 || x >= width - 4 || y >= height - 4) {
                r = g = b = 1.0f;
            }
            if (x >= 8 && x < 56 && y >= height - 56 && y < height - 8) {
                r = 1.0f;
                g = 0.0f;
                b = 0.0f;
            }
            if (x >= width - 56 && x < width - 8 && y >= 8 && y < 56) {
                r = 0.0f;
                g = 0.2f;
                b = 1.0f;
            }
            p[0] = static_cast<unsigned char>(r * 255.0f);
            p[1] = static_cast<unsigned char>(g * 255.0f);
            p[2] = static_cast<unsigned char>(b * 255.0f);
            p[3] = 255;
        }
    }
}

}
