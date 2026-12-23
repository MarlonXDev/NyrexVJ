#include "core/text_bitmap.hpp"

#include "core/text_layout.hpp"

#include <algorithm>
#include <cmath>

namespace nvj::text {

std::string effectTextLines(const std::string& resource) {
    std::string out;
    out.reserve(std::min(resource.size(), kMaxEffectTextBytes));
    for (size_t i = 0; i < resource.size() && out.size() < kMaxEffectTextBytes; ++i) {
        const char c = resource[i];
        if (c == '|' ) {
            out.push_back('\n');
        } else if (c == '\r' || c == '\t') {
            out.push_back(' ');
        } else if (static_cast<unsigned char>(c) >= 32 || c == '\n') {
            out.push_back(c);
        }
    }
    return out;
}

bool renderTextBitmap(const std::string& utf8, const FontFace& face, float pixelHeight, TextBitmap& out, std::string& error) {
    out = TextBitmap{};
    if (!face.loaded()) {
        error = "No font could be loaded";
        return false;
    }
    const DecodeResult decoded = decodeUtf8(effectTextLines(utf8));
    if (decoded.text.empty()) {
        return true;
    }
    BakeRequest request;
    request.text = decoded.text;
    request.pixelHeight = std::clamp(pixelHeight, static_cast<float>(kMinPixelHeight), static_cast<float>(kMaxPixelHeight));
    request.faces = {&face};
    Atlas atlas;
    if (!bakeAtlas(request, atlas, error)) {
        return false;
    }
    LayoutParams params;
    params.hAlign = HAlign::Center;
    params.vAlign = VAlign::Middle;
    const Layout layout = layoutText(atlas, decoded.text, params);
    if (layout.glyphs.empty()) {
        return true;
    }
    float minX = 1e9f;
    float minY = 1e9f;
    float maxX = -1e9f;
    float maxY = -1e9f;
    for (const PlacedGlyph& glyph : layout.glyphs) {
        minX = std::min(minX, std::min(glyph.x0, glyph.x1));
        maxX = std::max(maxX, std::max(glyph.x0, glyph.x1));
        minY = std::min(minY, std::min(glyph.y0, glyph.y1));
        maxY = std::max(maxY, std::max(glyph.y0, glyph.y1));
    }
    const int pad = 4;
    const int width = static_cast<int>(std::ceil(maxX - minX)) + pad * 2;
    const int height = static_cast<int>(std::ceil(maxY - minY)) + pad * 2;
    if (width <= pad * 2 || height <= pad * 2 || width > kMaxBitmapSide || height > kMaxBitmapSide) {
        error = width > kMaxBitmapSide || height > kMaxBitmapSide ? "The text is too long for one picture" : "";
        return error.empty();
    }
    out.width = width;
    out.height = height;
    out.alpha.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0);
    for (const PlacedGlyph& glyph : layout.glyphs) {
        const float gx0 = std::min(glyph.x0, glyph.x1) - minX + pad;
        const float gy0 = std::min(glyph.y0, glyph.y1) - minY + pad;
        const float gw = std::fabs(glyph.x1 - glyph.x0);
        const float gh = std::fabs(glyph.y1 - glyph.y0);
        if (gw < 0.5f || gh < 0.5f) {
            continue;
        }
        const bool flipU = glyph.x1 < glyph.x0;
        const bool flipV = glyph.y1 < glyph.y0;
        const int x0 = static_cast<int>(std::floor(gx0));
        const int y0 = static_cast<int>(std::floor(gy0));
        const int x1 = std::min(width, static_cast<int>(std::ceil(gx0 + gw)));
        const int y1 = std::min(height, static_cast<int>(std::ceil(gy0 + gh)));
        for (int y = std::max(0, y0); y < y1; ++y) {
            float ty = (static_cast<float>(y) + 0.5f - gy0) / gh;
            ty = flipV ? 1.0f - ty : ty;
            const float v = glyph.v0 + (glyph.v1 - glyph.v0) * std::clamp(ty, 0.0f, 1.0f);
            const int ay = std::clamp(static_cast<int>(v * static_cast<float>(atlas.height)), 0, atlas.height - 1);
            for (int x = std::max(0, x0); x < x1; ++x) {
                float tx = (static_cast<float>(x) + 0.5f - gx0) / gw;
                tx = flipU ? 1.0f - tx : tx;
                const float u = glyph.u0 + (glyph.u1 - glyph.u0) * std::clamp(tx, 0.0f, 1.0f);
                const int ax = std::clamp(static_cast<int>(u * static_cast<float>(atlas.width)), 0, atlas.width - 1);
                const std::uint8_t a = atlas.pixels[static_cast<size_t>(ay) * static_cast<size_t>(atlas.width) + static_cast<size_t>(ax)];
                std::uint8_t& dst = out.alpha[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
                dst = std::max(dst, a);
            }
        }
    }
    return true;
}

bool renderEffectText(const std::string& utf8, const FontFace& face, TextBitmap& out, std::string& error) {
    for (int pixels = kEffectTextPixels; pixels >= kMinPixelHeight; pixels /= 2) {
        if (renderTextBitmap(utf8, face, static_cast<float>(pixels), out, error)) {
            return true;
        }
    }
    return false;
}

}
