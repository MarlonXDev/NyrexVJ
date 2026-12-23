#pragma once

#include <cstddef>
#include <string>

namespace nvj {

enum class TextAlign { Left = 0, Center = 1, Right = 2 };
constexpr int kTextAlignCount = 3;

constexpr size_t kText3dMaxBytes = 1000;
constexpr size_t kText3dMaxLetters = 256;
constexpr size_t kText3dMaxTriangles = 200000;
constexpr size_t kText3dLiveTriangles = 80000;
constexpr int kText3dMaxLines = 20;
constexpr float kText3dMaxDepth = 4.0f;
constexpr float kText3dMaxBevel = 0.1f;

struct Text3dStyle {
    std::string font = "Sans";
    float depth = 0.3f;
    float bevel = 0.02f;
    TextAlign align = TextAlign::Center;
    float lineSpacing = 1.0f;
    float spacing = 0.0f;
    bool operator==(const Text3dStyle&) const = default;
};

const char* textAlignKey(TextAlign align);
bool textAlignFromKey(const std::string& key, TextAlign& align);
void clampTextStyle(Text3dStyle& style);

}
