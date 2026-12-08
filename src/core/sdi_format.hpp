#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace nvj::sdi {

struct Mode {
    const char* id;
    const char* label;
    int width;
    int height;
    int rateNum;
    int rateDen;
    bool interlaced;
};

constexpr int kModeCount = 14;

const Mode& modeAt(int index);
int modeIndex(const std::string& id);
double modeFps(const Mode& mode);

void rgbaToUyvy(const std::uint8_t* rgba, int width, int height, std::ptrdiff_t rgbaStride, bool bottomUp, std::uint8_t* uyvy, std::ptrdiff_t uyvyStride);

}
