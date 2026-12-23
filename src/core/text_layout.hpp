#pragma once

#include "core/text_font.hpp"

#include <string>
#include <vector>

namespace nvj::text {

constexpr size_t kMaxTextBytes = 2000;
constexpr size_t kMaxTextCodepoints = 1000;
constexpr int kMaxLines = 40;

enum class HAlign { Left, Center, Right };
enum class VAlign { Top, Middle, Bottom };

struct DecodeResult {
    std::u32string text;
    bool hadInvalid = false;
    bool truncated = false;
};

DecodeResult decodeUtf8(const std::string& utf8);
std::string encodeUtf8(const std::u32string& text);

struct LayoutParams {
    float wrapWidth = 0.0f;
    float lineSpacing = 1.0f;
    float tracking = 0.0f;
    HAlign hAlign = HAlign::Center;
    VAlign vAlign = VAlign::Middle;
    bool kerning = true;
};

struct PlacedGlyph {
    char32_t codepoint = 0;
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    float u0 = 0.0f;
    float v0 = 0.0f;
    float u1 = 0.0f;
    float v1 = 0.0f;
    float cx = 0.0f;
    float cy = 0.0f;
    int line = 0;
    int index = 0;
    int indexInLine = 0;
    int word = 0;
    int lineLength = 0;
    float originX = 0.0f;
    float originY = 0.0f;
    float wordShiftX = 0.0f;
    float lineShiftY = 0.0f;
};

struct Layout {
    std::vector<PlacedGlyph> glyphs;
    float width = 0.0f;
    float height = 0.0f;
    int lines = 0;
    int words = 0;
    int visibleCount = 0;
    float left = 0.0f;
    float right = 0.0f;
    float top = 0.0f;
    float bottom = 0.0f;
    bool truncatedLines = false;
};

Layout layoutText(const Atlas& atlas, const std::u32string& text, const LayoutParams& params);

enum class Animation { None, Typewriter, Fade, SlideUp, Wave, Pulse, Audio, Bounce, Spin, Zoom, Drop, Ticker, Neon, FlyThrough, WordByWord, LineByLine };
enum class AnimUnit { Character = 0, Word, Line, All };
enum class AnimOrder { Forward = 0, Backward, Random, Centre };

constexpr int kAnimationCount = 16;
constexpr int kAnimUnitCount = 4;
constexpr int kAnimOrderCount = 4;
const char* animationName(Animation animation);
Animation animationFromName(const std::string& name);

struct AnimationInput {
    Animation animation = Animation::None;
    double time = 0.0;
    double beat = 0.0;
    bool onBeat = false;
    double startBeat = 0.0;
    float level = 0.0f;
    float speed = 1.0f;
    float amount = 0.5f;
    AnimUnit unit = AnimUnit::Character;
    AnimOrder order = AnimOrder::Forward;
    float delay = 0.0f;
    int words = 1;
    int lines = 1;
    float tickerSpan = 0.0f;
    float tickerLeft = 0.0f;
    float tickerOrigin = 0.0f;
    float tickerScale = 1.0f;
};

struct GlyphPose {
    float alpha = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float scale = 1.0f;
    float rotation = 0.0f;
};

GlyphPose poseGlyph(const PlacedGlyph& glyph, int glyphCount, const AnimationInput& input);

}
