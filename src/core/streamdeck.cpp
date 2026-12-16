#include "core/streamdeck.hpp"

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>

namespace nvj {
namespace streamdeck {

namespace {

Model v2(std::uint16_t product, const char* name, int keys, int columns, int rows, int pixels) {
    Model m;
    m.product = product;
    m.name = name;
    m.family = Family::V2;
    m.keys = keys;
    m.columns = columns;
    m.rows = rows;
    m.keyPixels = pixels;
    m.jpeg = true;
    m.flipX = true;
    m.flipY = true;
    m.reportLength = 1024;
    m.headerLength = 8;
    m.inputLength = 4 + keys;
    m.inputOffset = 4;
    return m;
}

Model mini(std::uint16_t product, const char* name) {
    Model m;
    m.product = product;
    m.name = name;
    m.family = Family::Mini;
    m.keys = 6;
    m.columns = 3;
    m.rows = 2;
    m.keyPixels = 80;
    m.jpeg = false;
    m.flipX = false;
    m.flipY = true;
    m.rotation = 90;
    m.reportLength = 1024;
    m.headerLength = 16;
    m.inputLength = 1 + 6;
    m.inputOffset = 1;
    return m;
}

std::vector<Model> buildModels() {
    std::vector<Model> list;
    list.push_back(v2(0x006D, "Stream Deck Original (V2)", 15, 5, 3, 72));
    list.push_back(v2(0x0080, "Stream Deck MK.2", 15, 5, 3, 72));
    list.push_back(v2(0x00A5, "Stream Deck MK.2", 15, 5, 3, 72));
    list.push_back(v2(0x00B9, "Stream Deck MK.2", 15, 5, 3, 72));
    list.push_back(v2(0x006C, "Stream Deck XL", 32, 8, 4, 96));
    list.push_back(v2(0x008F, "Stream Deck XL", 32, 8, 4, 96));
    list.push_back(v2(0x00BA, "Stream Deck XL", 32, 8, 4, 96));
    Model neo = v2(0x009A, "Stream Deck Neo", 8, 4, 2, 96);
    neo.inputLength = 4 + 8 + 2;
    list.push_back(neo);
    Model plus = v2(0x0084, "Stream Deck +", 8, 4, 2, 120);
    plus.family = Family::Plus;
    plus.flipX = false;
    plus.flipY = false;
    plus.inputLength = 14;
    plus.inputOffset = 4;
    plus.dials = 4;
    list.push_back(plus);
    list.push_back(mini(0x0063, "Stream Deck Mini"));
    list.push_back(mini(0x00B3, "Stream Deck Mini"));
    list.push_back(mini(0x0090, "Stream Deck Mini"));
    list.push_back(mini(0x00B8, "Stream Deck Mini"));
    return list;
}

std::vector<std::uint8_t> padded(std::vector<std::uint8_t> bytes, size_t length) {
    bytes.resize(std::max(bytes.size(), length), 0);
    return bytes;
}

}

const std::vector<Model>& models() {
    static const std::vector<Model> list = buildModels();
    return list;
}

const Model* modelFor(std::uint16_t product) {
    for (const Model& model : models()) {
        if (model.product == product) {
            return &model;
        }
    }
    return nullptr;
}

std::vector<std::vector<std::uint8_t>> keyImageReports(const Model& model, int key, const std::vector<std::uint8_t>& image) {
    std::vector<std::vector<std::uint8_t>> reports;
    if (key < 0 || key >= model.keys || image.empty()) {
        return reports;
    }
    const size_t payload = static_cast<size_t>(model.reportLength - model.headerLength);
    size_t sent = 0;
    int page = 0;
    while (sent < image.size()) {
        const size_t length = std::min(payload, image.size() - sent);
        const bool last = sent + length == image.size();
        std::vector<std::uint8_t> report;
        report.reserve(static_cast<size_t>(model.reportLength));
        if (model.family == Family::Mini) {
            report = {0x02, 0x01, static_cast<std::uint8_t>(page), 0, static_cast<std::uint8_t>(last ? 1 : 0), static_cast<std::uint8_t>(key + 1), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        } else {
            report = {0x02, 0x07, static_cast<std::uint8_t>(key), static_cast<std::uint8_t>(last ? 1 : 0), static_cast<std::uint8_t>(length & 0xff), static_cast<std::uint8_t>((length >> 8) & 0xff), static_cast<std::uint8_t>(page & 0xff), static_cast<std::uint8_t>((page >> 8) & 0xff)};
        }
        report.insert(report.end(), image.begin() + static_cast<std::ptrdiff_t>(sent), image.begin() + static_cast<std::ptrdiff_t>(sent + length));
        reports.push_back(padded(std::move(report), static_cast<size_t>(model.reportLength)));
        sent += length;
        ++page;
    }
    return reports;
}

std::vector<std::uint8_t> brightnessReport(const Model& model, int percent) {
    const std::uint8_t value = static_cast<std::uint8_t>(std::clamp(percent, 0, 100));
    if (model.family == Family::Mini) {
        return padded({0x05, 0x55, 0xAA, 0xD1, 0x01, value}, 17);
    }
    return padded({0x03, 0x08, value}, 32);
}

std::vector<std::uint8_t> resetReport(const Model& model) {
    if (model.family == Family::Mini) {
        return padded({0x0B, 0x63}, 17);
    }
    return padded({0x03, 0x02}, 32);
}

std::vector<std::uint8_t> resetStreamReport(const Model& model) {
    return padded({0x02}, static_cast<size_t>(model.reportLength));
}

std::vector<InputEvent> parseInput(const Model& model, const std::uint8_t* report, size_t size, InputState& state) {
    std::vector<InputEvent> events;
    if (report == nullptr || size < 2) {
        return events;
    }
    state.keys.resize(static_cast<size_t>(model.keys), false);
    state.dials.resize(static_cast<size_t>(model.dials), false);
    const auto keyStates = [&](size_t offset) {
        for (int k = 0; k < model.keys; ++k) {
            const size_t at = offset + static_cast<size_t>(k);
            if (at >= size) {
                break;
            }
            const bool down = report[at] != 0;
            if (down != state.keys[static_cast<size_t>(k)]) {
                state.keys[static_cast<size_t>(k)] = down;
                InputEvent event;
                event.kind = InputEvent::Kind::Key;
                event.index = k;
                event.down = down;
                events.push_back(event);
            }
        }
    };
    if (model.family != Family::Plus) {
        keyStates(static_cast<size_t>(model.inputOffset));
        return events;
    }
    if (size < 5) {
        return events;
    }
    const std::uint8_t type = report[1];
    if (type == 0x00) {
        keyStates(4);
    } else if (type == 0x03 && size >= 5 + static_cast<size_t>(model.dials)) {
        const bool turn = report[4] == 0x01;
        for (int d = 0; d < model.dials; ++d) {
            const std::uint8_t raw = report[5 + d];
            if (turn) {
                if (raw != 0) {
                    InputEvent event;
                    event.kind = InputEvent::Kind::DialTurn;
                    event.index = d;
                    event.delta = raw < 0x80 ? raw : static_cast<int>(raw) - 256;
                    events.push_back(event);
                }
            } else {
                const bool down = raw != 0;
                if (down != state.dials[static_cast<size_t>(d)]) {
                    state.dials[static_cast<size_t>(d)] = down;
                    InputEvent event;
                    event.kind = InputEvent::Kind::DialPress;
                    event.index = d;
                    event.down = down;
                    events.push_back(event);
                }
            }
        }
    }
    return events;
}

std::vector<std::uint8_t> transformedKey(const Model& model, const std::vector<std::uint8_t>& rgba) {
    const int n = model.keyPixels;
    std::vector<std::uint8_t> out(static_cast<size_t>(n * n * 3));
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            int sx = x;
            int sy = y;
            if (model.flipY) {
                sy = n - 1 - sy;
            }
            if (model.flipX) {
                sx = n - 1 - sx;
            }
            if (model.rotation == 90) {
                const int rx = n - 1 - sy;
                const int ry = sx;
                sx = rx;
                sy = ry;
            }
            const std::uint8_t* p = rgba.data() + static_cast<size_t>((sy * n + sx) * 4);
            std::uint8_t* q = out.data() + static_cast<size_t>((y * n + x) * 3);
            q[0] = p[0];
            q[1] = p[1];
            q[2] = p[2];
        }
    }
    return out;
}

std::vector<std::uint8_t> encodeBmp(const std::vector<std::uint8_t>& rgb, int width, int height) {
    const int rowBytes = (width * 3 + 3) & ~3;
    const std::uint32_t pixels = static_cast<std::uint32_t>(rowBytes * height);
    const std::uint32_t total = 54 + pixels;
    std::vector<std::uint8_t> out(total, 0);
    const auto put32 = [&](size_t at, std::uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            out[at + static_cast<size_t>(i)] = static_cast<std::uint8_t>((v >> (8 * i)) & 0xff);
        }
    };
    out[0] = 'B';
    out[1] = 'M';
    put32(2, total);
    put32(10, 54);
    put32(14, 40);
    put32(18, static_cast<std::uint32_t>(width));
    put32(22, static_cast<std::uint32_t>(height));
    out[26] = 1;
    out[28] = 24;
    put32(34, pixels);
    put32(38, 3780);
    put32(42, 3780);
    for (int y = 0; y < height; ++y) {
        const std::uint8_t* source = rgb.data() + static_cast<size_t>((height - 1 - y) * width * 3);
        std::uint8_t* target = out.data() + 54 + static_cast<size_t>(y * rowBytes);
        for (int x = 0; x < width; ++x) {
            target[3 * x] = source[3 * x + 2];
            target[3 * x + 1] = source[3 * x + 1];
            target[3 * x + 2] = source[3 * x];
        }
    }
    return out;
}

std::vector<std::uint8_t> nativeKeyImage(const Model& model, const std::vector<std::uint8_t>& rgba, int width, int height) {
    const int n = model.keyPixels;
    std::vector<std::uint8_t> square(static_cast<size_t>(n * n * 4), 0);
    if (width > 0 && height > 0 && rgba.size() >= static_cast<size_t>(width * height * 4)) {
        for (int y = 0; y < n; ++y) {
            const int sy = std::min(height - 1, y * height / n);
            for (int x = 0; x < n; ++x) {
                const int sx = std::min(width - 1, x * width / n);
                const std::uint8_t* p = rgba.data() + static_cast<size_t>((sy * width + sx) * 4);
                std::uint8_t* q = square.data() + static_cast<size_t>((y * n + x) * 4);
                q[0] = p[0];
                q[1] = p[1];
                q[2] = p[2];
                q[3] = 255;
            }
        }
    }
    const std::vector<std::uint8_t> rgb = transformedKey(model, square);
    if (!model.jpeg) {
        return encodeBmp(rgb, n, n);
    }
    std::vector<std::uint8_t> jpeg;
    stbi_write_jpg_to_func([](void* context, void* data, int size) {
        auto* out = static_cast<std::vector<std::uint8_t>*>(context);
        const std::uint8_t* bytes = static_cast<const std::uint8_t*>(data);
        out->insert(out->end(), bytes, bytes + size);
    }, &jpeg, n, n, 3, rgb.data(), 90);
    return jpeg;
}

}

namespace {

std::string clippedText(std::string text, size_t limit) {
    if (text.size() > limit) {
        text.resize(limit);
    }
    return text;
}

}

StreamDeckSettings sanitisedStreamDeck(StreamDeckSettings settings) {
    settings.brightness = std::clamp(settings.brightness, 0, 100);
    settings.firstLayer = std::clamp(settings.firstLayer, 0, 15);
    settings.serial = clippedText(settings.serial, 64);
    if (settings.keys.size() > static_cast<size_t>(kStreamDeckMaxKeys)) {
        settings.keys.resize(static_cast<size_t>(kStreamDeckMaxKeys));
    }
    for (StreamDeckKey& key : settings.keys) {
        key.label = clippedText(key.label, 24);
        key.target = clippedText(key.target, 96);
        key.value = std::clamp(key.value, 0.0f, 1.0f);
    }
    if (settings.dials.size() > static_cast<size_t>(kStreamDeckMaxDials)) {
        settings.dials.resize(static_cast<size_t>(kStreamDeckMaxDials));
    }
    for (StreamDeckDial& dial : settings.dials) {
        dial.target = clippedText(dial.target, 96);
        dial.press = clippedText(dial.press, 96);
        dial.step = std::clamp(dial.step, 0.001f, 0.25f);
    }
    while (!settings.keys.empty() && settings.keys.back().label.empty() && settings.keys.back().target.empty()) {
        settings.keys.pop_back();
    }
    while (!settings.dials.empty() && settings.dials.back().target.empty() && settings.dials.back().press.empty()) {
        settings.dials.pop_back();
    }
    return settings;
}

const char* streamDeckModeName(StreamDeckMode mode) {
    return mode == StreamDeckMode::Buttons ? "buttons" : "clips";
}

StreamDeckMode streamDeckModeFromName(const std::string& name) {
    return name == "buttons" ? StreamDeckMode::Buttons : StreamDeckMode::ClipGrid;
}

bool defaultStreamDeck(const StreamDeckSettings& settings) {
    const StreamDeckSettings plain;
    return settings.enabled == plain.enabled && settings.serial.empty() && settings.brightness == plain.brightness && settings.mode == plain.mode && settings.firstLayer == plain.firstLayer && settings.keys.empty() && settings.dials.empty();
}

int streamDeckGridColumns(const streamdeck::Model& model) {
    return model.columns >= 5 ? model.columns - 1 : model.columns;
}

StreamDeckGridKey streamDeckGridKey(const streamdeck::Model& model, int key, int firstLayer, int page) {
    StreamDeckGridKey out;
    if (key < 0 || key >= model.keys || model.columns <= 0) {
        return out;
    }
    const int row = key / model.columns;
    const int column = key % model.columns;
    const int clipColumns = streamDeckGridColumns(model);
    const int layer = firstLayer + (model.rows - 1 - row);
    if (column >= clipColumns) {
        if (row == 0) {
            out.pageStep = -1;
        } else if (row == model.rows - 1) {
            out.pageStep = 1;
        } else if (layer < 16) {
            out.clearLayer = layer;
        }
        return out;
    }
    const int clip = std::max(page, 0) * clipColumns + column;
    if (layer < 16 && clip < 32) {
        out.layer = layer;
        out.column = clip;
    }
    return out;
}

}
