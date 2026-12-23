#include "scene3d/image_decode.hpp"

#include <algorithm>
#include <cstring>

#include "media/svg_decode.hpp"
#include "media/tiff_decode.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#include "stb_image.h"

#include <utility>

namespace nvj {

namespace {

bool isPngOrJpeg(const uint8_t* data, size_t size) {
    static const uint8_t png[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    if (size >= 8) {
        bool match = true;
        for (size_t i = 0; i < 8; ++i) {
            match = match && data[i] == png[i];
        }
        if (match) {
            return true;
        }
    }
    return size >= 3 && data[0] == 0xff && data[1] == 0xd8 && data[2] == 0xff;
}

bool decode(const uint8_t* data, size_t size, int maxDimension, size_t maxBytes, bool anyFormat, SceneImage& out, std::string& error) {
    if (data == nullptr || size == 0 || size > 0x7fffffffu) {
        error = "empty image data";
        return false;
    }
    if (anyFormat && looksLikeSvg(data, size)) {
        SvgImage svg;
        if (!decodeSvg(data, size, std::min(maxDimension, 2048), svg, error)) {
            return false;
        }
        if (svg.rgba.size() > maxBytes) {
            error = "image memory budget exceeded";
            return false;
        }
        out.width = svg.width;
        out.height = svg.height;
        out.rgba = std::move(svg.rgba);
        return true;
    }
    if (anyFormat && isTiff(data, size)) {
        TiffImage tiff;
        if (!decodeTiff(data, size, maxDimension, maxBytes, tiff, error)) {
            return false;
        }
        out.width = tiff.width;
        out.height = tiff.height;
        out.rgba = std::move(tiff.rgba);
        return true;
    }
    if (!anyFormat && !isPngOrJpeg(data, size)) {
        error = "unsupported image format (only PNG and JPEG are read)";
        return false;
    }
    int width = 0;
    int height = 0;
    int channels = 0;
    if (!stbi_info_from_memory(data, static_cast<int>(size), &width, &height, &channels)) {
        error = anyFormat ? "unsupported image format (PNG, JPEG, BMP, TGA, GIF, TIFF and SVG are read)" : "unsupported image format (only PNG and JPEG are read)";
        return false;
    }
    if (width <= 0 || height <= 0 || width > maxDimension || height > maxDimension) {
        error = "image dimensions exceed the limit";
        return false;
    }
    const size_t bytes = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    if (bytes > maxBytes) {
        error = "image memory budget exceeded";
        return false;
    }
    unsigned char* pixels = stbi_load_from_memory(data, static_cast<int>(size), &width, &height, &channels, 4);
    if (pixels == nullptr) {
        error = "image could not be decoded";
        return false;
    }
    out.width = width;
    out.height = height;
    out.rgba.assign(pixels, pixels + bytes);
    stbi_image_free(pixels);
    return true;
}

}

bool decodeSceneImage(const uint8_t* data, size_t size, int maxDimension, size_t maxBytes, SceneImage& out, std::string& error) {
    return decode(data, size, maxDimension, maxBytes, false, out, error);
}

bool decodeMediaImage(const uint8_t* data, size_t size, int maxDimension, size_t maxBytes, SceneImage& out, std::string& error) {
    return decode(data, size, maxDimension, maxBytes, true, out, error);
}

void shrinkImage(SceneImage& image, int maxSide) {
    const int longest = std::max(image.width, image.height);
    if (maxSide <= 0 || longest <= maxSide || image.rgba.size() < static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4) {
        return;
    }
    const double scale = static_cast<double>(maxSide) / static_cast<double>(longest);
    const int width = std::clamp(static_cast<int>(static_cast<double>(image.width) * scale + 0.5), 1, maxSide);
    const int height = std::clamp(static_cast<int>(static_cast<double>(image.height) * scale + 0.5), 1, maxSide);
    std::vector<uint8_t> small(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    std::vector<uint64_t> sums(static_cast<size_t>(width) * 4);
    std::vector<int> firstColumn(static_cast<size_t>(width) + 1);
    for (int x = 0; x <= width; ++x) {
        firstColumn[static_cast<size_t>(x)] = static_cast<int>(static_cast<int64_t>(x) * image.width / width);
    }
    for (int y = 0; y < height; ++y) {
        const int top = static_cast<int>(static_cast<int64_t>(y) * image.height / height);
        const int bottom = std::max(top + 1, static_cast<int>(static_cast<int64_t>(y + 1) * image.height / height));
        std::fill(sums.begin(), sums.end(), 0u);
        for (int sourceY = top; sourceY < bottom; ++sourceY) {
            const uint8_t* row = image.rgba.data() + static_cast<size_t>(sourceY) * static_cast<size_t>(image.width) * 4;
            for (int x = 0; x < width; ++x) {
                const int left = firstColumn[static_cast<size_t>(x)];
                const int right = std::max(left + 1, firstColumn[static_cast<size_t>(x) + 1]);
                uint64_t* sum = &sums[static_cast<size_t>(x) * 4];
                for (int sourceX = left; sourceX < right; ++sourceX) {
                    const uint8_t* pixel = row + static_cast<size_t>(sourceX) * 4;
                    sum[0] += pixel[0];
                    sum[1] += pixel[1];
                    sum[2] += pixel[2];
                    sum[3] += pixel[3];
                }
            }
        }
        uint8_t* target = small.data() + static_cast<size_t>(y) * static_cast<size_t>(width) * 4;
        for (int x = 0; x < width; ++x) {
            const int left = firstColumn[static_cast<size_t>(x)];
            const int right = std::max(left + 1, firstColumn[static_cast<size_t>(x) + 1]);
            const uint64_t count = static_cast<uint64_t>(right - left) * static_cast<uint64_t>(bottom - top);
            for (size_t c = 0; c < 4; ++c) {
                target[static_cast<size_t>(x) * 4 + c] = static_cast<uint8_t>((sums[static_cast<size_t>(x) * 4 + c] + count / 2) / count);
            }
        }
    }
    image.width = width;
    image.height = height;
    image.rgba = std::move(small);
}

size_t gifFrameLimitEnd(const uint8_t* data, size_t size, size_t maxFrames, size_t& frames) {
    frames = 0;
    if (data == nullptr || size < 13) {
        return 0;
    }
    size_t at = 13;
    if ((data[10] & 0x80) != 0) {
        at += static_cast<size_t>(3) << ((data[10] & 7) + 1);
    }
    const auto skipBlocks = [&]() {
        while (at < size && data[at] != 0) {
            at += static_cast<size_t>(data[at]) + 1;
        }
        ++at;
    };
    while (at < size) {
        const uint8_t kind = data[at];
        if (kind == 0x21) {
            at += 2;
            skipBlocks();
        } else if (kind == 0x2C) {
            if (at + 10 > size) {
                break;
            }
            const uint8_t flags = data[at + 9];
            at += 10;
            if ((flags & 0x80) != 0) {
                at += static_cast<size_t>(3) << ((flags & 7) + 1);
            }
            ++at;
            skipBlocks();
            ++frames;
            if (frames >= maxFrames) {
                return std::min(at, size);
            }
        } else {
            break;
        }
    }
    return std::min(at, size);
}

bool decodeGifFrames(const uint8_t* data, size_t size, int maxDimension, size_t maxBytes, std::vector<SceneImage>& frames, std::vector<int>& delaysMs, std::string& error) {
    frames.clear();
    delaysMs.clear();
    if (data == nullptr || size < 6 || size > static_cast<size_t>(0x7fffffff) || std::memcmp(data, "GIF8", 4) != 0) {
        error = "image could not be decoded";
        return false;
    }
    int width = 0;
    int height = 0;
    int channels = 0;
    if (!stbi_info_from_memory(data, static_cast<int>(size), &width, &height, &channels) || width <= 0 || height <= 0 || width > maxDimension || height > maxDimension) {
        error = "image dimensions exceed the limit";
        return false;
    }
    int* delays = nullptr;
    int count = 0;
    int composition = 0;
    const size_t decodedFrame = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    const size_t frameLimit = std::max<size_t>(1, maxBytes / decodedFrame);
    size_t framesFound = 0;
    const size_t end = gifFrameLimitEnd(data, size, frameLimit, framesFound);
    std::vector<uint8_t> shortened;
    if (framesFound >= frameLimit && end > 0 && end < size) {
        shortened.assign(data, data + end);
        shortened.push_back(0x3B);
        data = shortened.data();
        size = shortened.size();
    }
    unsigned char* pixels = stbi_load_gif_from_memory(data, static_cast<int>(size), &delays, &width, &height, &count, &composition, 4);
    if (pixels == nullptr || count <= 0) {
        if (pixels != nullptr) {
            stbi_image_free(pixels);
        }
        if (delays != nullptr) {
            stbi_image_free(delays);
        }
        error = "image could not be decoded";
        return false;
    }
    const size_t frameBytes = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    const size_t usable = std::max<size_t>(1, std::min<size_t>(static_cast<size_t>(count), maxBytes / std::max<size_t>(frameBytes, 1)));
    for (size_t i = 0; i < usable; ++i) {
        SceneImage frame;
        frame.width = width;
        frame.height = height;
        frame.rgba.assign(pixels + i * frameBytes, pixels + (i + 1) * frameBytes);
        frames.push_back(std::move(frame));
        const int delay = delays != nullptr ? delays[i] : 100;
        delaysMs.push_back(delay >= 20 ? delay : 100);
    }
    stbi_image_free(pixels);
    if (delays != nullptr) {
        stbi_image_free(delays);
    }
    return true;
}

}
