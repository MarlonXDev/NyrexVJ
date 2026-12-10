#include "media/tiff_decode.hpp"

#include "stb_image.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace nvj {

namespace {

constexpr std::uint32_t kMaxValues = 1u << 20;

struct Reader {
    const std::uint8_t* data = nullptr;
    size_t size = 0;
    bool little = true;

    bool u16(size_t at, std::uint32_t& out) const {
        if (at > size || size - at < 2) {
            return false;
        }
        out = little ? static_cast<std::uint32_t>(data[at] | (data[at + 1] << 8)) : static_cast<std::uint32_t>((data[at] << 8) | data[at + 1]);
        return true;
    }
    bool u32(size_t at, std::uint32_t& out) const {
        if (at > size || size - at < 4) {
            return false;
        }
        const std::uint32_t a = data[at];
        const std::uint32_t b = data[at + 1];
        const std::uint32_t c = data[at + 2];
        const std::uint32_t d = data[at + 3];
        out = little ? (a | (b << 8) | (c << 16) | (d << 24)) : ((a << 24) | (b << 16) | (c << 8) | d);
        return true;
    }
};

struct Entry {
    std::uint32_t type = 0;
    std::uint32_t count = 0;
    size_t valueAt = 0;
    bool present = false;
};

size_t typeSize(std::uint32_t type) {
    switch (type) {
    case 1:
    case 2:
    case 6:
    case 7:
        return 1;
    case 3:
    case 8:
        return 2;
    case 4:
    case 9:
        return 4;
    default:
        return 0;
    }
}

bool values(const Reader& r, const Entry& entry, std::vector<std::uint32_t>& out) {
    out.clear();
    if (!entry.present) {
        return false;
    }
    const size_t unit = typeSize(entry.type);
    if (unit == 0 || entry.count == 0 || entry.count > kMaxValues) {
        return false;
    }
    size_t at = entry.valueAt;
    if (unit * static_cast<size_t>(entry.count) > 4) {
        std::uint32_t offset = 0;
        if (!r.u32(entry.valueAt, offset)) {
            return false;
        }
        at = offset;
    }
    if (at > r.size || (r.size - at) / unit < entry.count) {
        return false;
    }
    out.reserve(entry.count);
    for (std::uint32_t i = 0; i < entry.count; ++i) {
        std::uint32_t value = 0;
        if (unit == 1) {
            value = r.data[at + i];
        } else if (unit == 2) {
            r.u16(at + i * 2, value);
        } else {
            r.u32(at + i * 4, value);
        }
        out.push_back(value);
    }
    return true;
}

std::uint32_t first(const Reader& r, const Entry& entry, std::uint32_t fallback) {
    std::vector<std::uint32_t> list;
    return values(r, entry, list) && !list.empty() ? list[0] : fallback;
}

bool packBits(const std::uint8_t* in, size_t size, std::uint8_t* out, size_t want) {
    size_t i = 0;
    size_t o = 0;
    while (i < size && o < want) {
        const int n = static_cast<std::int8_t>(in[i++]);
        if (n >= 0) {
            const size_t count = static_cast<size_t>(n) + 1;
            if (i + count > size) {
                return false;
            }
            const size_t copy = std::min(count, want - o);
            std::memcpy(out + o, in + i, copy);
            o += copy;
            i += count;
        } else if (n != -128) {
            if (i >= size) {
                return false;
            }
            const size_t count = static_cast<size_t>(1 - n);
            const size_t copy = std::min(count, want - o);
            std::memset(out + o, in[i++], copy);
            o += copy;
        }
    }
    return true;
}

bool lzw(const std::uint8_t* in, size_t size, std::uint8_t* out, size_t want) {
    std::vector<std::uint16_t> prefix(4096);
    std::vector<std::uint8_t> suffix(4096);
    std::vector<std::uint16_t> length(4096);
    std::vector<std::uint8_t> stack(4097);
    for (int i = 0; i < 256; ++i) {
        prefix[static_cast<size_t>(i)] = 0xffff;
        suffix[static_cast<size_t>(i)] = static_cast<std::uint8_t>(i);
        length[static_cast<size_t>(i)] = 1;
    }
    size_t bitPos = 0;
    int width = 9;
    int next = 258;
    int previous = -1;
    size_t o = 0;
    const size_t totalBits = size * 8;
    auto emit = [&](int code) -> std::uint8_t {
        int depth = length[static_cast<size_t>(code)];
        int c = code;
        for (int k = depth - 1; k >= 0; --k) {
            stack[static_cast<size_t>(k)] = suffix[static_cast<size_t>(c)];
            c = prefix[static_cast<size_t>(c)];
        }
        for (int k = 0; k < depth && o < want; ++k) {
            out[o++] = stack[static_cast<size_t>(k)];
        }
        return stack[0];
    };
    while (o < want && bitPos + static_cast<size_t>(width) <= totalBits) {
        int code = 0;
        for (int b = 0; b < width; ++b) {
            const size_t bit = bitPos + static_cast<size_t>(b);
            code = (code << 1) | ((in[bit >> 3] >> (7 - (bit & 7))) & 1);
        }
        bitPos += static_cast<size_t>(width);
        if (code == 256) {
            width = 9;
            next = 258;
            previous = -1;
            continue;
        }
        if (code == 257) {
            break;
        }
        if (previous < 0) {
            if (code > 255) {
                return false;
            }
            emit(code);
            previous = code;
            continue;
        }
        auto add = [&](std::uint8_t head) {
            if (next < 4096) {
                prefix[static_cast<size_t>(next)] = static_cast<std::uint16_t>(previous);
                suffix[static_cast<size_t>(next)] = head;
                length[static_cast<size_t>(next)] = static_cast<std::uint16_t>(length[static_cast<size_t>(previous)] + 1);
                ++next;
            }
        };
        if (code < next) {
            add(emit(code));
        } else if (code == next && next < 4096) {
            int c = previous;
            while (prefix[static_cast<size_t>(c)] != 0xffff) {
                c = prefix[static_cast<size_t>(c)];
            }
            add(suffix[static_cast<size_t>(c)]);
            emit(code);
        } else {
            return false;
        }
        if (next >= (1 << width) - 1 && width < 12) {
            ++width;
        }
        previous = code;
    }
    return true;
}

bool inflate(const std::uint8_t* in, size_t size, std::uint8_t* out, size_t want) {
    if (size > 0x7fffffffu || want > 0x7fffffffu) {
        return false;
    }
    int got = 0;
    char* raw = stbi_zlib_decode_malloc_guesssize_headerflag(reinterpret_cast<const char*>(in), static_cast<int>(size), static_cast<int>(std::max<size_t>(want, 1)), &got, 1);
    if (raw == nullptr) {
        return false;
    }
    std::memcpy(out, raw, std::min(static_cast<size_t>(std::max(got, 0)), want));
    std::free(raw);
    return true;
}

}

bool isTiff(const std::uint8_t* data, size_t size) {
    return data != nullptr && size >= 8 && ((data[0] == 'I' && data[1] == 'I' && data[2] == 42 && data[3] == 0) || (data[0] == 'M' && data[1] == 'M' && data[2] == 0 && data[3] == 42));
}

bool decodeTiff(const std::uint8_t* data, size_t size, int maxDimension, size_t maxBytes, TiffImage& out, std::string& error) {
    if (!isTiff(data, size)) {
        error = "not a TIFF file";
        return false;
    }
    Reader r{data, size, data[0] == 'I'};
    std::uint32_t ifd = 0;
    std::uint32_t entries = 0;
    if (!r.u32(4, ifd) || !r.u16(ifd, entries) || entries == 0 || entries > 4096) {
        error = "the TIFF file is damaged";
        return false;
    }
    Entry tags[400];
    for (std::uint32_t i = 0; i < entries; ++i) {
        const size_t at = static_cast<size_t>(ifd) + 2 + static_cast<size_t>(i) * 12;
        std::uint32_t tag = 0;
        Entry entry;
        if (!r.u16(at, tag) || !r.u16(at + 2, entry.type) || !r.u32(at + 4, entry.count)) {
            error = "the TIFF file is damaged";
            return false;
        }
        entry.valueAt = at + 8;
        entry.present = true;
        if (tag < 400) {
            tags[tag] = entry;
        }
    }
    const Entry& colorMapTag = tags[320];
    const Entry& tileWidthTag = tags[322];
    const Entry& tileLengthTag = tags[323];
    const Entry& tileOffsetsTag = tags[324];
    const Entry& tileCountsTag = tags[325];
    const Entry& extraTag = tags[338];
    const Entry& sampleFormatTag = tags[339];

    const std::uint32_t width = first(r, tags[256], 0);
    const std::uint32_t height = first(r, tags[257], 0);
    if (width == 0 || height == 0 || width > static_cast<std::uint32_t>(maxDimension) || height > static_cast<std::uint32_t>(maxDimension)) {
        error = "image dimensions exceed the limit";
        return false;
    }
    const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (pixels * 4 > maxBytes) {
        error = "image memory budget exceeded";
        return false;
    }
    const std::uint32_t spp = first(r, tags[277], 1);
    std::vector<std::uint32_t> bitsList;
    values(r, tags[258], bitsList);
    const std::uint32_t bits = bitsList.empty() ? 1 : bitsList[0];
    const std::uint32_t compression = first(r, tags[259], 1);
    const std::uint32_t photometric = first(r, tags[262], 1);
    const std::uint32_t planar = first(r, tags[284], 1);
    const std::uint32_t predictor = first(r, tags[317], 1);
    const std::uint32_t sampleFormat = first(r, sampleFormatTag, 1);
    const std::uint32_t extra = first(r, extraTag, 0);
    if (spp < 1 || spp > 4 || !(bits == 1 || bits == 4 || bits == 8 || bits == 16) || planar != 1 || sampleFormat != 1) {
        error = "this kind of TIFF file is not read (only 1, 4, 8 and 16 bit, one plane)";
        return false;
    }
    for (std::uint32_t b : bitsList) {
        if (b != bits) {
            error = "this kind of TIFF file is not read (only 1, 4, 8 and 16 bit, one plane)";
            return false;
        }
    }
    if (!(photometric <= 3) || (photometric == 2 && spp < 3) || ((photometric == 0 || photometric == 1 || photometric == 3) && spp > 2) || (bits < 8 && spp != 1)) {
        error = "this TIFF colour type is not read (grey, RGB and palette are read)";
        return false;
    }
    if (!(compression == 1 || compression == 5 || compression == 8 || compression == 32946 || compression == 32773)) {
        error = "this TIFF compression is not read (none, LZW, Deflate and PackBits are read)";
        return false;
    }
    const size_t rowBytes = (static_cast<size_t>(width) * spp * bits + 7) / 8;
    if (rowBytes * height > maxBytes * 2) {
        error = "image memory budget exceeded";
        return false;
    }
    std::vector<std::uint8_t> raw(rowBytes * height, 0);

    const bool tiled = tileOffsetsTag.present;
    std::vector<std::uint32_t> offsets;
    std::vector<std::uint32_t> counts;
    if (!values(r, tiled ? tileOffsetsTag : tags[273], offsets) || !values(r, tiled ? tileCountsTag : tags[279], counts) || offsets.size() != counts.size()) {
        error = "the TIFF file is damaged";
        return false;
    }
    std::uint32_t chunkWidth = width;
    std::uint32_t chunkHeight = std::min(first(r, tags[278], height), height);
    if (tiled) {
        chunkWidth = first(r, tileWidthTag, 0);
        chunkHeight = first(r, tileLengthTag, 0);
        if (chunkWidth == 0 || chunkHeight == 0 || chunkWidth > 65536 || chunkHeight > 65536 || (bits < 8)) {
            error = "the TIFF file is damaged";
            return false;
        }
    }
    if (chunkHeight == 0) {
        chunkHeight = height;
    }
    const size_t chunkRow = (static_cast<size_t>(chunkWidth) * spp * bits + 7) / 8;
    const std::uint32_t across = (width + chunkWidth - 1) / chunkWidth;
    const std::uint32_t down = (height + chunkHeight - 1) / chunkHeight;
    if (static_cast<size_t>(across) * down > offsets.size()) {
        error = "the TIFF file is damaged";
        return false;
    }
    const size_t chunkBytes = chunkRow * chunkHeight;
    if (chunkBytes > maxBytes * 2) {
        error = "image memory budget exceeded";
        return false;
    }
    std::vector<std::uint8_t> chunk(chunkBytes);
    const size_t bytesPerSample = bits == 16 ? 2 : 1;
    for (std::uint32_t ty = 0; ty < down; ++ty) {
        for (std::uint32_t tx = 0; tx < across; ++tx) {
            const size_t index = static_cast<size_t>(ty) * across + tx;
            const size_t offset = offsets[index];
            const size_t count = counts[index];
            if (offset > size || size - offset < count) {
                error = "the TIFF file is damaged";
                return false;
            }
            const std::uint32_t rows = tiled ? chunkHeight : std::min(chunkHeight, height - ty * chunkHeight);
            const size_t want = chunkRow * rows;
            std::fill(chunk.begin(), chunk.end(), 0);
            bool ok = true;
            if (compression == 1) {
                std::memcpy(chunk.data(), data + offset, std::min(count, want));
            } else if (compression == 32773) {
                ok = packBits(data + offset, count, chunk.data(), want);
            } else if (compression == 5) {
                ok = lzw(data + offset, count, chunk.data(), want);
            } else {
                ok = inflate(data + offset, count, chunk.data(), want);
            }
            if (!ok) {
                error = "the TIFF picture data could not be unpacked";
                return false;
            }
            if (predictor == 2 && bits >= 8) {
                for (std::uint32_t y = 0; y < rows; ++y) {
                    std::uint8_t* row = chunk.data() + static_cast<size_t>(y) * chunkRow;
                    if (bits == 8) {
                        for (size_t i = spp; i < static_cast<size_t>(chunkWidth) * spp; ++i) {
                            row[i] = static_cast<std::uint8_t>(row[i] + row[i - spp]);
                        }
                    } else {
                        for (size_t i = spp; i < static_cast<size_t>(chunkWidth) * spp; ++i) {
                            std::uint32_t a = 0;
                            std::uint32_t b = 0;
                            Reader cr{row, chunkRow, r.little};
                            cr.u16(i * 2, a);
                            cr.u16((i - spp) * 2, b);
                            const std::uint32_t v = (a + b) & 0xffffu;
                            if (r.little) {
                                row[i * 2] = static_cast<std::uint8_t>(v & 0xff);
                                row[i * 2 + 1] = static_cast<std::uint8_t>(v >> 8);
                            } else {
                                row[i * 2] = static_cast<std::uint8_t>(v >> 8);
                                row[i * 2 + 1] = static_cast<std::uint8_t>(v & 0xff);
                            }
                        }
                    }
                }
            }
            const std::uint32_t x0 = tx * chunkWidth;
            const std::uint32_t y0 = ty * chunkHeight;
            const std::uint32_t copyRows = std::min(rows, height - y0);
            if (tiled) {
                const size_t copyBytes = static_cast<size_t>(std::min(chunkWidth, width - x0)) * spp * bytesPerSample;
                for (std::uint32_t y = 0; y < copyRows; ++y) {
                    std::memcpy(raw.data() + static_cast<size_t>(y0 + y) * rowBytes + static_cast<size_t>(x0) * spp * bytesPerSample, chunk.data() + static_cast<size_t>(y) * chunkRow, copyBytes);
                }
            } else {
                std::memcpy(raw.data() + static_cast<size_t>(y0) * rowBytes, chunk.data(), rowBytes * copyRows);
            }
        }
    }

    std::vector<std::uint32_t> palette;
    if (photometric == 3) {
        if (!values(r, colorMapTag, palette) || palette.size() != 3u * (1u << bits)) {
            error = "the TIFF palette is missing";
            return false;
        }
    }
    auto sample = [&](const std::uint8_t* row, std::uint32_t x, std::uint32_t s) -> std::uint32_t {
        const size_t i = static_cast<size_t>(x) * spp + s;
        if (bits == 8) {
            return row[i];
        }
        if (bits == 16) {
            return r.little ? row[i * 2 + 1] : row[i * 2];
        }
        if (bits == 4) {
            const std::uint8_t byte = row[i / 2];
            return (i & 1) ? (byte & 0x0fu) : (byte >> 4);
        }
        return (row[i / 8] >> (7 - (i & 7))) & 1u;
    };
    auto paletteIndex = [&](const std::uint8_t* row, std::uint32_t x) -> std::uint32_t {
        const size_t i = x;
        if (bits == 8) {
            return row[i];
        }
        if (bits == 16) {
            std::uint32_t v = 0;
            Reader pr{row, rowBytes, r.little};
            pr.u16(i * 2, v);
            return v;
        }
        if (bits == 4) {
            return (i & 1) ? (row[i / 2] & 0x0fu) : (row[i / 2] >> 4);
        }
        return (row[i / 8] >> (7 - (i & 7))) & 1u;
    };
    const std::uint32_t top = bits == 1 ? 1u : (bits == 4 ? 15u : 255u);
    const bool associated = extra == 1;
    out.width = static_cast<int>(width);
    out.height = static_cast<int>(height);
    out.rgba.assign(pixels * 4, 255);
    for (std::uint32_t y = 0; y < height; ++y) {
        const std::uint8_t* row = raw.data() + static_cast<size_t>(y) * rowBytes;
        std::uint8_t* dst = out.rgba.data() + static_cast<size_t>(y) * width * 4;
        for (std::uint32_t x = 0; x < width; ++x) {
            std::uint32_t red = 0;
            std::uint32_t green = 0;
            std::uint32_t blue = 0;
            std::uint32_t alpha = 255;
            if (photometric == 3) {
                const std::uint32_t entry = std::min<std::uint32_t>(paletteIndex(row, x), (1u << bits) - 1);
                const size_t n = static_cast<size_t>(1u << bits);
                red = palette[entry] >> 8;
                green = palette[n + entry] >> 8;
                blue = palette[2 * n + entry] >> 8;
            } else if (photometric == 2) {
                red = sample(row, x, 0);
                green = sample(row, x, 1);
                blue = sample(row, x, 2);
                if (spp == 4) {
                    alpha = sample(row, x, 3);
                }
            } else {
                std::uint32_t grey = sample(row, x, 0) * 255u / top;
                if (photometric == 0) {
                    grey = 255u - grey;
                }
                red = green = blue = grey;
                if (spp == 2) {
                    alpha = sample(row, x, 1);
                }
            }
            if (associated && alpha > 0 && alpha < 255) {
                red = std::min<std::uint32_t>(red * 255u / alpha, 255u);
                green = std::min<std::uint32_t>(green * 255u / alpha, 255u);
                blue = std::min<std::uint32_t>(blue * 255u / alpha, 255u);
            }
            dst[x * 4] = static_cast<std::uint8_t>(red);
            dst[x * 4 + 1] = static_cast<std::uint8_t>(green);
            dst[x * 4 + 2] = static_cast<std::uint8_t>(blue);
            dst[x * 4 + 3] = static_cast<std::uint8_t>(alpha);
        }
    }
    return true;
}

}
