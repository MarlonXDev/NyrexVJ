#include "core/text_layout.hpp"

#include <algorithm>
#include <cmath>

namespace nvj::text {

namespace {

constexpr double kPi = 3.14159265358979323846;

bool isSpace(char32_t cp) {
    return cp == U' ' || cp == 0x00A0 || cp == 0x3000 || (cp >= 0x2000 && cp <= 0x200A);
}

bool breaksAfter(char32_t cp) {
    return isSpace(cp) || cp == U'-' || (cp >= 0x3040 && cp <= 0x30FF) || (cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0xFF00 && cp <= 0xFFEF);
}

float smooth(float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

struct Item {
    char32_t cp = 0;
    const GlyphInfo* glyph = nullptr;
    float advance = 0.0f;
    float natural = 0.0f;
    bool space = false;
    bool drawable = false;
};

float frac(double value) {
    return static_cast<float>(value - std::floor(value));
}

}

DecodeResult decodeUtf8(const std::string& utf8) {
    DecodeResult result;
    size_t length = utf8.size();
    if (length > kMaxTextBytes) {
        length = kMaxTextBytes;
        result.truncated = true;
    }
    size_t i = 0;
    while (i < length) {
        const unsigned char c = static_cast<unsigned char>(utf8[i]);
        char32_t cp = 0;
        size_t extra = 0;
        if (c < 0x80) {
            cp = c;
        } else if ((c & 0xE0) == 0xC0) {
            cp = c & 0x1F;
            extra = 1;
        } else if ((c & 0xF0) == 0xE0) {
            cp = c & 0x0F;
            extra = 2;
        } else if ((c & 0xF8) == 0xF0) {
            cp = c & 0x07;
            extra = 3;
        } else {
            result.hadInvalid = true;
            ++i;
            continue;
        }
        if (i + extra >= length) {
            result.hadInvalid = true;
            break;
        }
        bool good = true;
        for (size_t k = 1; k <= extra; ++k) {
            const unsigned char cc = static_cast<unsigned char>(utf8[i + k]);
            if ((cc & 0xC0) != 0x80) {
                good = false;
                break;
            }
            cp = (cp << 6) | (cc & 0x3F);
        }
        static const char32_t minimum[4] = {0, 0x80, 0x800, 0x10000};
        if (!good || cp < minimum[extra] || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
            result.hadInvalid = true;
            ++i;
            continue;
        }
        i += extra + 1;
        if (cp == U'\r') {
            continue;
        }
        if (cp == U'\t') {
            cp = U' ';
        }
        if (cp != U'\n' && (cp < 0x20 || (cp >= 0x7F && cp < 0xA0))) {
            continue;
        }
        if (cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0xFEFF || (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069)) {
            continue;
        }
        result.text.push_back(cp);
        if (result.text.size() >= kMaxTextCodepoints) {
            if (i < length) {
                result.truncated = true;
            }
            break;
        }
    }
    return result;
}

std::string encodeUtf8(const std::u32string& text) {
    std::string out;
    for (char32_t cp : text) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

Layout layoutText(const Atlas& atlas, const std::u32string& text, const LayoutParams& params) {
    Layout layout;
    if (atlas.width <= 0 || atlas.glyphs.empty() || text.empty()) {
        return layout;
    }
    const float spacing = std::clamp(params.lineSpacing, 0.5f, 3.0f);
    const float lineStep = std::max(atlas.lineHeight(), atlas.pixelHeight * 0.5f) * spacing;
    const float tracking = std::clamp(params.tracking, -0.5f, 2.0f) * atlas.pixelHeight;
    const float wrap = params.wrapWidth > 0.0f ? params.wrapWidth : 0.0f;
    const GlyphInfo* fallback = atlas.find(U'?');

    std::vector<std::vector<Item>> lines;
    std::vector<Item> current;
    float width = 0.0f;
    int lastBreak = -1;
    bool wrapped = false;
    bool stop = false;

    auto flush = [&](bool byWrap) {
        lines.push_back(std::move(current));
        current.clear();
        width = 0.0f;
        lastBreak = -1;
        wrapped = byWrap;
        if (static_cast<int>(lines.size()) >= kMaxLines) {
            layout.truncatedLines = true;
            stop = true;
        }
    };

    for (char32_t cp : text) {
        if (stop) {
            break;
        }
        if (cp == U'\n') {
            flush(false);
            continue;
        }
        const GlyphInfo* glyph = atlas.find(cp);
        if (glyph == nullptr) {
            glyph = fallback;
        }
        if (glyph == nullptr) {
            continue;
        }
        Item item;
        item.cp = cp;
        item.glyph = glyph;
        item.space = isSpace(cp);
        item.natural = glyph->advance;
        item.advance = glyph->advance + tracking;
        item.drawable = !item.space && glyph->u1 > glyph->u0 && glyph->v1 > glyph->v0;
        if (params.kerning && !current.empty()) {
            const float kern = atlas.kerningFor(current.back().cp, cp);
            current.back().advance += kern;
            width += kern;
        }
        if (wrap > 0.0f && !item.space && !current.empty() && width + item.natural > wrap) {
            if (lastBreak >= 0 && static_cast<size_t>(lastBreak) + 1 < current.size()) {
                std::vector<Item> carry(current.begin() + lastBreak + 1, current.end());
                current.resize(static_cast<size_t>(lastBreak) + 1);
                flush(true);
                if (stop) {
                    break;
                }
                current = std::move(carry);
                for (size_t k = 0; k < current.size(); ++k) {
                    width += current[k].advance;
                    if (breaksAfter(current[k].cp)) {
                        lastBreak = static_cast<int>(k);
                    }
                }
            } else {
                flush(true);
                if (stop) {
                    break;
                }
            }
        }
        if (item.space && current.empty() && wrapped) {
            continue;
        }
        current.push_back(item);
        width += item.advance;
        if (breaksAfter(cp)) {
            lastBreak = static_cast<int>(current.size()) - 1;
        }
    }
    if (!stop) {
        lines.push_back(std::move(current));
    } else if (!current.empty() && static_cast<int>(lines.size()) < kMaxLines) {
        lines.push_back(std::move(current));
    }

    layout.lines = static_cast<int>(lines.size());
    const float blockHeight = static_cast<float>(std::max(layout.lines - 1, 0)) * lineStep + (atlas.ascent - atlas.descent);
    float top = 0.0f;
    if (params.vAlign == VAlign::Middle) {
        top = -blockHeight * 0.5f;
    } else if (params.vAlign == VAlign::Bottom) {
        top = -blockHeight;
    }
    const float lineAnchor = params.vAlign == VAlign::Top ? 0.0f : static_cast<float>(std::max(layout.lines - 1, 0)) * (params.vAlign == VAlign::Bottom ? 1.0f : 0.5f);
    int ordinal = 0;
    float maxWidth = 0.0f;
    for (size_t row = 0; row < lines.size(); ++row) {
        const std::vector<Item>& line = lines[row];
        float pen = 0.0f;
        float visibleEnd = 0.0f;
        std::vector<float> starts(line.size(), 0.0f);
        for (size_t k = 0; k < line.size(); ++k) {
            starts[k] = pen;
            if (!line[k].space) {
                visibleEnd = pen + line[k].natural;
            }
            pen += line[k].advance;
        }
        maxWidth = std::max(maxWidth, visibleEnd);
        float offset = 0.0f;
        if (params.hAlign == HAlign::Center) {
            offset = -visibleEnd * 0.5f;
        } else if (params.hAlign == HAlign::Right) {
            offset = -visibleEnd;
        }
        const float baseline = top + atlas.ascent + static_cast<float>(row) * lineStep;
        bool inWord = false;
        int inLine = 0;
        int drawableInLine = 0;
        for (const Item& item : line) {
            if (item.drawable) {
                ++drawableInLine;
            }
        }
        for (size_t k = 0; k < line.size(); ++k) {
            const Item& item = line[k];
            if (!item.drawable || item.space) {
                if (inWord) {
                    ++layout.words;
                    inWord = false;
                }
                continue;
            }
            inWord = true;
            PlacedGlyph placed;
            placed.codepoint = item.cp;
            placed.x0 = offset + starts[k] + item.glyph->x0;
            placed.x1 = offset + starts[k] + item.glyph->x1;
            placed.y0 = baseline + item.glyph->y0;
            placed.y1 = baseline + item.glyph->y1;
            placed.u0 = item.glyph->u0;
            placed.v0 = item.glyph->v0;
            placed.u1 = item.glyph->u1;
            placed.v1 = item.glyph->v1;
            placed.cx = offset + starts[k] + item.natural * 0.5f;
            placed.cy = baseline - (atlas.ascent + atlas.descent) * 0.5f;
            placed.line = static_cast<int>(row);
            placed.index = ordinal++;
            placed.indexInLine = inLine++;
            placed.word = layout.words;
            placed.lineLength = drawableInLine;
            placed.originX = offset + starts[k];
            placed.originY = baseline;
            placed.lineShiftY = (static_cast<float>(row) - lineAnchor) * lineStep / atlas.pixelHeight;
            layout.glyphs.push_back(placed);
        }
        if (inWord) {
            ++layout.words;
        }
    }
    for (size_t first = 0; first < layout.glyphs.size();) {
        size_t end = first;
        while (end < layout.glyphs.size() && layout.glyphs[end].word == layout.glyphs[first].word) {
            ++end;
        }
        const float left = layout.glyphs[first].x0;
        const float right = layout.glyphs[end - 1].x1;
        const float shift = params.hAlign == HAlign::Left ? -left : (params.hAlign == HAlign::Right ? -right : -(left + right) * 0.5f);
        for (size_t i = first; i < end; ++i) {
            layout.glyphs[i].wordShiftX = shift / atlas.pixelHeight;
        }
        first = end;
    }
    layout.width = maxWidth;
    layout.height = blockHeight;
    layout.top = top;
    layout.bottom = top + blockHeight;
    for (const PlacedGlyph& glyph : layout.glyphs) {
        layout.left = glyph.index == 0 ? glyph.x0 : std::min(layout.left, glyph.x0);
        layout.right = glyph.index == 0 ? glyph.x1 : std::max(layout.right, glyph.x1);
    }
    layout.visibleCount = ordinal;
    return layout;
}

const char* animationName(Animation animation) {
    switch (animation) {
        case Animation::Typewriter: return "typewriter";
        case Animation::Fade: return "fade";
        case Animation::SlideUp: return "slide";
        case Animation::Wave: return "wave";
        case Animation::Pulse: return "pulse";
        case Animation::Audio: return "audio";
        case Animation::Bounce: return "bounce";
        case Animation::Spin: return "spin";
        case Animation::Zoom: return "zoom";
        case Animation::Drop: return "drop";
        case Animation::Ticker: return "ticker";
        case Animation::Neon: return "neon";
        case Animation::FlyThrough: return "fly";
        case Animation::WordByWord: return "words";
        case Animation::LineByLine: return "lines";
        case Animation::None: break;
    }
    return "none";
}

Animation animationFromName(const std::string& name) {
    for (int i = 0; i < kAnimationCount; ++i) {
        const Animation animation = static_cast<Animation>(i);
        if (name == animationName(animation)) {
            return animation;
        }
    }
    return Animation::None;
}

namespace {

GlyphPose poseInTurn(const PlacedGlyph& glyph, const AnimationInput& input, double time, float speed, float amount) {
    const bool lines = input.animation == Animation::LineByLine;
    const double usual = lines ? (input.onBeat ? 4.0 : 2.5) : (input.onBeat ? 1.0 : 0.6);
    const double slot = (input.delay > 0.0f ? static_cast<double>(input.delay) : usual) / static_cast<double>(speed);
    const long long parts = std::max(lines ? input.lines : input.words, 1);
    const double position = time / slot;
    const long long step = static_cast<long long>(std::floor(position));
    const long long mine = lines ? glyph.line : glyph.word;
    const double soft = static_cast<double>(amount) * 0.5;
    const float share = soft > 0.0 ? smooth(static_cast<float>((position - static_cast<double>(step)) / soft)) : 1.0f;
    const float slide = lines ? 0.35f * amount : 0.0f;
    GlyphPose pose;
    pose.offsetX = lines ? 0.0f : glyph.wordShiftX;
    pose.offsetY = glyph.lineShiftY;
    if (mine == step % parts) {
        pose.alpha = parts > 1 || step == 0 ? share : 1.0f;
        pose.offsetY -= (1.0f - pose.alpha) * slide;
    } else if (step > 0 && mine == (step - 1) % parts) {
        pose.alpha = 1.0f - share;
        pose.offsetY += share * slide;
    } else {
        pose.alpha = 0.0f;
    }
    return pose;
}

}

GlyphPose poseGlyph(const PlacedGlyph& glyph, int glyphCount, const AnimationInput& input) {
    GlyphPose pose;
    int count = std::max(glyphCount, 1);
    int unitIndex = glyph.index;
    switch (input.unit) {
        case AnimUnit::Word:
            count = std::max(input.words, 1);
            unitIndex = glyph.word;
            break;
        case AnimUnit::Line:
            count = std::max(input.lines, 1);
            unitIndex = glyph.line;
            break;
        case AnimUnit::All:
            count = 1;
            unitIndex = 0;
            break;
        case AnimUnit::Character:
            break;
    }
    unitIndex = std::clamp(unitIndex, 0, count - 1);
    float ordered = static_cast<float>(unitIndex);
    switch (input.order) {
        case AnimOrder::Backward:
            ordered = static_cast<float>(count - 1 - unitIndex);
            break;
        case AnimOrder::Random: {
            const float hash = std::sin(static_cast<float>(unitIndex) * 12.9898f + 78.233f) * 43758.5453f;
            ordered = std::floor((hash - std::floor(hash)) * static_cast<float>(count));
            break;
        }
        case AnimOrder::Centre:
            ordered = std::fabs(static_cast<float>(unitIndex) - static_cast<float>(count - 1) * 0.5f);
            break;
        case AnimOrder::Forward:
            break;
    }
    const float index = ordered;
    const float speed = std::isfinite(input.speed) ? std::clamp(input.speed, 0.1f, 4.0f) : 1.0f;
    const float amount = std::isfinite(input.amount) ? std::clamp(input.amount, 0.0f, 1.0f) : 0.0f;
    const double beatPosition = std::isfinite(input.beat) ? input.beat : 0.0;
    const double beatsRun = std::max(beatPosition - (std::isfinite(input.startBeat) ? input.startBeat : 0.0), 0.0);
    const double time = input.onBeat ? beatsRun * 0.5 : (std::isfinite(input.time) ? std::max(input.time, 0.0) : 0.0);
    const float levelValue = std::isfinite(input.level) ? input.level : 0.0f;
    switch (input.animation) {
        case Animation::None:
            break;
        case Animation::WordByWord:
        case Animation::LineByLine:
            return poseInTurn(glyph, input, input.onBeat ? beatsRun : time, speed, amount);
        case Animation::Typewriter: {
            if (input.onBeat) {
                const double perBeat = (input.delay > 0.0f ? 1.0 / static_cast<double>(input.delay) : 4.0) * speed;
                const double period = std::ceil((static_cast<double>(count) / perBeat + 2.0) / 4.0) * 4.0;
                pose.alpha = index < std::fmod(beatsRun, period) * perBeat ? 1.0f : 0.0f;
                break;
            }
            const double perSecond = (input.delay > 0.0f ? 1.0 / static_cast<double>(input.delay) : 12.0) * speed;
            const double period = static_cast<double>(count) / perSecond + 1.5;
            const double t = std::fmod(time, period);
            pose.alpha = index < t * perSecond ? 1.0f : 0.0f;
            break;
        }
        case Animation::Spin:
        case Animation::Zoom:
        case Animation::Drop: {
            const double stagger = (input.delay > 0.0f ? static_cast<double>(input.delay) : 0.08) / speed;
            const double duration = 0.6 / speed;
            const double period = static_cast<double>(count) * stagger + duration + 1.5;
            const double t = std::fmod(time, period);
            const float progress = smooth(static_cast<float>((t - static_cast<double>(index) * stagger) / duration));
            pose.alpha = progress;
            if (input.animation == Animation::Spin) {
                pose.rotation = (1.0f - progress) * static_cast<float>(kPi) * (1.0f + 2.0f * amount);
            } else if (input.animation == Animation::Zoom) {
                pose.scale = 1.0f + (1.0f - progress) * (1.0f + 3.0f * amount);
            } else {
                const float fall = 1.0f - progress;
                pose.offsetY = fall * fall * (0.6f + amount);
            }
            break;
        }
        case Animation::Fade:
        case Animation::SlideUp: {
            const double stagger = (input.delay > 0.0f ? static_cast<double>(input.delay) : 0.08) / speed;
            const double duration = 0.5 / speed;
            const double period = static_cast<double>(count) * stagger + duration + 1.5;
            const double t = std::fmod(time, period);
            const float progress = smooth(static_cast<float>((t - static_cast<double>(index) * stagger) / duration));
            pose.alpha = progress;
            if (input.animation == Animation::SlideUp) {
                pose.offsetY = (1.0f - progress) * -0.5f;
            }
            break;
        }
        case Animation::Wave:
            pose.offsetY = std::sin(static_cast<float>(2.0 * kPi * (time * 0.5 * speed - static_cast<double>(index) * 0.12))) * 0.3f * amount;
            break;
        case Animation::Pulse: {
            const float phase = frac(beatPosition);
            const float envelope = std::pow(1.0f - phase, 3.0f);
            pose.scale = 1.0f + amount * 0.6f * envelope;
            break;
        }
        case Animation::Audio: {
            const float level = std::clamp(levelValue, 0.0f, 1.0f);
            const float shape = 0.7f + 0.3f * std::sin(index * 0.7f);
            pose.scale = 1.0f + amount * 0.8f * level * shape;
            break;
        }
        case Animation::Bounce: {
            const float phase = frac(beatPosition - static_cast<double>(index) * 0.07);
            pose.offsetY = amount * 0.5f * 4.0f * phase * (1.0f - phase);
            break;
        }
        case Animation::Ticker: {
            const float span = std::isfinite(input.tickerSpan) ? input.tickerSpan : 0.0f;
            if (span <= 0.0f) {
                break;
            }
            const float rate = 1.5f * speed * (amount < 0.5f ? 1.0f : -1.0f);
            const float x = input.tickerOrigin + glyph.cx * input.tickerScale;
            const float shifted = x - static_cast<float>(std::fmod(time * static_cast<double>(rate), static_cast<double>(span)));
            float wrapped = std::fmod(shifted - input.tickerLeft, span);
            if (wrapped < 0.0f) {
                wrapped += span;
            }
            pose.offsetX = input.tickerLeft + wrapped - x;
            break;
        }
        case Animation::Neon: {
            const double warm = 1.2 / speed;
            const double start = static_cast<double>(index) * 0.05 / speed;
            const double t = time - start;
            const int slot = static_cast<int>(std::floor(time * 14.0));
            const float noise = std::sin(static_cast<float>(slot) * 12.9898f + static_cast<float>(unitIndex) * 78.233f) * 43758.5453f;
            const float random = noise - std::floor(noise);
            if (t < 0.0) {
                pose.alpha = 0.0f;
            } else if (t < warm) {
                pose.alpha = random < static_cast<float>(t / warm) ? 1.0f : 0.15f;
            } else {
                pose.alpha = random < 0.04f * (0.5f + amount) ? 0.25f : 1.0f;
            }
            break;
        }
        case Animation::FlyThrough: {
            const double slot = std::max(0.25, 1.6 / static_cast<double>(speed));
            const double period = static_cast<double>(count) * slot;
            const double t = std::fmod(time, period) - static_cast<double>(index) * slot;
            if (t < 0.0 || t > slot * 1.6) {
                pose.alpha = 0.0f;
                break;
            }
            const float p = static_cast<float>(t / (slot * 1.6));
            pose.scale = 0.15f * std::pow(40.0f * (0.5f + amount), p);
            pose.alpha = smooth(p * 5.0f) * (1.0f - smooth((p - 0.7f) / 0.3f));
            break;
        }
    }
    return pose;
}

}
