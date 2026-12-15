#pragma once

#include "core/composition.hpp"

#include <algorithm>

namespace nvj {

inline const unsigned char* labelColorRgb(int index) {
    static const unsigned char kColors[kCellColorCount][3] = {
        {0, 0, 0}, {226, 64, 64}, {240, 140, 40}, {232, 208, 52}, {84, 196, 84}, {48, 196, 210}, {64, 120, 236}, {150, 90, 230}, {232, 92, 180},
        {235, 235, 235}, {128, 128, 128}, {150, 95, 55}, {170, 220, 60}, {30, 150, 140}, {40, 60, 150}, {210, 40, 210}, {212, 175, 55},
    };
    return kColors[std::clamp(index, 0, kCellColorCount - 1)];
}

inline const char* labelColorName(int index) {
    static const char* const kNames[kCellColorCount] = {"No color", "Red", "Orange", "Yellow", "Green", "Cyan", "Blue", "Purple", "Pink", "White", "Grey", "Brown", "Lime", "Teal", "Navy", "Magenta", "Gold"};
    return kNames[std::clamp(index, 0, kCellColorCount - 1)];
}

}
