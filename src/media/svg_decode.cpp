#include "media/svg_decode.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvg.h"
#include "nanosvgrast.h"

namespace nvj {

namespace {

constexpr size_t kMaxSvgBytes = 4u * 1024u * 1024u;

}

bool looksLikeSvg(const uint8_t* data, size_t size) {
    if (data == nullptr || size < 5) {
        return false;
    }
    const size_t probe = std::min<size_t>(size, 4096);
    const std::string head(reinterpret_cast<const char*>(data), probe);
    size_t start = 0;
    if (head.size() >= 3 && static_cast<unsigned char>(head[0]) == 0xEF && static_cast<unsigned char>(head[1]) == 0xBB && static_cast<unsigned char>(head[2]) == 0xBF) {
        start = 3;
    }
    while (start < head.size() && (head[start] == ' ' || head[start] == '\t' || head[start] == '\r' || head[start] == '\n')) {
        ++start;
    }
    if (start >= head.size() || head[start] != '<') {
        return false;
    }
    return head.find("<svg", start) != std::string::npos;
}

bool decodeSvg(const uint8_t* data, size_t size, int maxDimension, SvgImage& out, std::string& error) {
    out = SvgImage{};
    if (!looksLikeSvg(data, size)) {
        error = "image could not be decoded";
        return false;
    }
    if (size > kMaxSvgBytes) {
        error = "The file is too large";
        return false;
    }
    std::vector<char> text(data, data + size);
    text.push_back('\0');
    NSVGimage* image = nsvgParse(text.data(), "px", 96.0f);
    if (image == nullptr) {
        error = "The picture could not be read";
        return false;
    }
    float width = image->width;
    float height = image->height;
    if (!(width > 0.0f) || !(height > 0.0f) || !std::isfinite(width) || !std::isfinite(height)) {
        nsvgDelete(image);
        error = "The SVG file has no size";
        return false;
    }
    const int limit = std::clamp(maxDimension, 16, 2048);
    const float scale = static_cast<float>(limit) / std::max(width, height);
    const int pixelsWide = std::max(1, static_cast<int>(std::lround(width * scale)));
    const int pixelsHigh = std::max(1, static_cast<int>(std::lround(height * scale)));
    NSVGrasterizer* raster = nsvgCreateRasterizer();
    if (raster == nullptr) {
        nsvgDelete(image);
        error = "image could not be decoded";
        return false;
    }
    out.width = pixelsWide;
    out.height = pixelsHigh;
    out.rgba.assign(static_cast<size_t>(pixelsWide) * static_cast<size_t>(pixelsHigh) * 4u, 0);
    nsvgRasterize(raster, image, 0.0f, 0.0f, scale, out.rgba.data(), pixelsWide, pixelsHigh, pixelsWide * 4);
    nsvgDeleteRasterizer(raster);
    nsvgDelete(image);
    return true;
}

}
