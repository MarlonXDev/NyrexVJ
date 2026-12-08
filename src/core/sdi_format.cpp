#include "core/sdi_format.hpp"

#include <algorithm>

namespace nvj::sdi {

namespace {

const Mode kModes[kModeCount] = {
    {"1080p25", "1080p 25", 1920, 1080, 25, 1, false},
    {"1080p2997", "1080p 29.97", 1920, 1080, 30000, 1001, false},
    {"1080p30", "1080p 30", 1920, 1080, 30, 1, false},
    {"1080p50", "1080p 50", 1920, 1080, 50, 1, false},
    {"1080p5994", "1080p 59.94", 1920, 1080, 60000, 1001, false},
    {"1080p60", "1080p 60", 1920, 1080, 60, 1, false},
    {"1080p2398", "1080p 23.98", 1920, 1080, 24000, 1001, false},
    {"1080p24", "1080p 24", 1920, 1080, 24, 1, false},
    {"1080i50", "1080i 50", 1920, 1080, 25, 1, true},
    {"1080i5994", "1080i 59.94", 1920, 1080, 30000, 1001, true},
    {"720p50", "720p 50", 1280, 720, 50, 1, false},
    {"720p5994", "720p 59.94", 1280, 720, 60000, 1001, false},
    {"2160p25", "2160p 25", 3840, 2160, 25, 1, false},
    {"2160p50", "2160p 50", 3840, 2160, 50, 1, false},
};

int clampByte(int value) {
    return std::clamp(value, 0, 255);
}

}

const Mode& modeAt(int index) {
    return kModes[index >= 0 && index < kModeCount ? index : 0];
}

int modeIndex(const std::string& id) {
    for (int i = 0; i < kModeCount; ++i) {
        if (id == kModes[i].id) {
            return i;
        }
    }
    return -1;
}

double modeFps(const Mode& mode) {
    return mode.rateDen > 0 ? static_cast<double>(mode.rateNum) / static_cast<double>(mode.rateDen) * (mode.interlaced ? 2.0 : 1.0) : 0.0;
}

void rgbaToUyvy(const std::uint8_t* rgba, int width, int height, std::ptrdiff_t rgbaStride, bool bottomUp, std::uint8_t* uyvy, std::ptrdiff_t uyvyStride) {
    if (rgba == nullptr || uyvy == nullptr || width <= 0 || height <= 0) {
        return;
    }
    for (int y = 0; y < height; ++y) {
        const std::uint8_t* row = rgba + static_cast<std::ptrdiff_t>(bottomUp ? height - 1 - y : y) * rgbaStride;
        std::uint8_t* out = uyvy + static_cast<std::ptrdiff_t>(y) * uyvyStride;
        for (int x = 0; x < width; x += 2) {
            const std::uint8_t* a = row + static_cast<std::ptrdiff_t>(x) * 4;
            const std::uint8_t* b = row + static_cast<std::ptrdiff_t>(std::min(x + 1, width - 1)) * 4;
            const int ya = (16 << 16) + 11966 * a[0] + 40254 * a[1] + 4064 * a[2];
            const int yb = (16 << 16) + 11966 * b[0] + 40254 * b[1] + 4064 * b[2];
            const int r = a[0] + b[0];
            const int g = a[1] + b[1];
            const int bl = a[2] + b[2];
            const int cb = (128 << 17) - 6596 * r - 22189 * g + 28784 * bl;
            const int cr = (128 << 17) + 28784 * r - 26145 * g - 2639 * bl;
            out[0] = static_cast<std::uint8_t>(clampByte((cb + (1 << 16)) >> 17));
            out[1] = static_cast<std::uint8_t>(clampByte((ya + (1 << 15)) >> 16));
            out[2] = static_cast<std::uint8_t>(clampByte((cr + (1 << 16)) >> 17));
            out[3] = static_cast<std::uint8_t>(clampByte((yb + (1 << 15)) >> 16));
            out += 4;
        }
    }
}

}
