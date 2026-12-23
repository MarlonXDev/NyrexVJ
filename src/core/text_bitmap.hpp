#pragma once

#include "core/text_font.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nvj::text {

constexpr size_t kMaxEffectTextBytes = 240;
constexpr int kEffectTextPixels = 96;
constexpr int kMaxBitmapSide = 4096;

struct TextBitmap {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> alpha;
    bool empty() const { return width <= 0 || height <= 0; }
};

std::string effectTextLines(const std::string& resource);
bool renderTextBitmap(const std::string& utf8, const FontFace& face, float pixelHeight, TextBitmap& out, std::string& error);
bool renderEffectText(const std::string& utf8, const FontFace& face, TextBitmap& out, std::string& error);

}
