#include "core/stage.hpp"

#include "core/composition.hpp"
#include "core/output_map.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace nvj {

namespace {

float finite(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

void normalizeBinding(SourceBinding& binding) {
    binding.source = std::clamp(binding.source, 0, stageSourceCount() - 1);
    binding.fixed = std::clamp(finite(binding.fixed, 0.0f), 0.0f, 1.0f);
    binding.low = std::clamp(finite(binding.low, 0.0f), 0.0f, 1.0f);
    binding.high = std::clamp(finite(binding.high, 1.0f), 0.0f, 1.0f);
}

}

int stageSourceCount() {
    return AudioBandCount;
}

bool validStageHost(const std::string& host) {
    if (host == "localhost") {
        return true;
    }
    int parts = 0;
    int value = -1;
    for (const char c : host) {
        if (c >= '0' && c <= '9') {
            value = (value < 0 ? 0 : value) * 10 + (c - '0');
            if (value > 255) {
                return false;
            }
        } else if (c == '.' && value >= 0) {
            ++parts;
            value = -1;
        } else {
            return false;
        }
    }
    return parts == 3 && value >= 0;
}

bool validVrchatName(const std::string& name) {
    if (name.empty() || name.size() > 64) {
        return false;
    }
    char previous = '/';
    for (const char c : name) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
        if (!letter && !(c == '/' && previous != '/')) {
            return false;
        }
        previous = c;
    }
    return previous != '/';
}

float evaluateBinding(const SourceBinding& binding, const SourceFunction& source) {
    float value = binding.source == 0 ? binding.fixed : (source ? source(binding.source) : 0.0f);
    value = std::clamp(finite(value, 0.0f), 0.0f, 1.0f);
    if (binding.invert) {
        value = 1.0f - value;
    }
    value = binding.low + (binding.high - binding.low) * value;
    return std::clamp(value, 0.0f, 1.0f);
}

void normalizeDmx(DmxConfig& config) {
    config.artnetPort = std::clamp(config.artnetPort, 1, 65535);
    config.artnetNet = std::clamp(config.artnetNet, 0, 127);
    config.artnetFirstUniverse = std::clamp(config.artnetFirstUniverse, 0, 255);
    config.artnetRate = std::clamp(config.artnetRate, 1, 44);
    config.stripOutput = config.stripOutput >= 1 && config.stripOutput <= kMaxOutputs ? config.stripOutput : 0;
    if (config.artnetHost.empty()) {
        config.artnetHost = "127.0.0.1";
    }
    config.sacnFirstUniverse = std::clamp(config.sacnFirstUniverse, 1, 63999);
    config.stripOffset = std::clamp(finite(config.stripOffset, 0.0f), 0.0f, 1.0f);
    config.lightLevel = std::clamp(finite(config.lightLevel, 1.0f), 0.0f, 1.0f);
    config.input.artnetFirst = std::clamp(config.input.artnetFirst, 0, 32767);
    config.input.sacnFirst = std::clamp(config.input.sacnFirst, 1, 63999);
    config.input.lossSeconds = std::clamp(finite(config.input.lossSeconds, 3.0f), 0.5f, 60.0f);
    config.input.fadeSeconds = std::clamp(finite(config.input.fadeSeconds, 2.0f), 0.0f, 30.0f);
    if (config.input.followers.size() > kMaxFollowerText) {
        config.input.followers.resize(kMaxFollowerText);
    }
    config.sacnPriority = std::clamp(config.sacnPriority, 0, 200);
    if (config.sacnHost.empty()) {
        config.sacnHost = "127.0.0.1";
    }
    if (config.lanes.size() > kMaxDmxLanes) {
        config.lanes.resize(kMaxDmxLanes);
    }
    for (DmxLane& lane : config.lanes) {
        lane.universe = std::clamp(lane.universe, 1, kDmxUniverses);
        lane.channel = std::clamp(lane.channel, 1, kDmxChannels);
        if (lane.channel == kDmxChannels) {
            lane.fine = false;
        }
        normalizeBinding(lane.binding);
    }
}

void normalizeVrchat(VrchatConfig& config) {
    config.port = std::clamp(config.port, 1, 65535);
    config.rate = std::clamp(config.rate, 1, 60);
    if (config.host.empty()) {
        config.host = "127.0.0.1";
    }
    utf::clamp(config.chatText, kMaxVrchatChat);
    std::vector<VrchatParam> kept;
    for (VrchatParam& param : config.params) {
        if (kept.size() >= kMaxVrchatParams || !validVrchatName(param.name)) {
            continue;
        }
        const bool duplicate = std::any_of(kept.begin(), kept.end(), [&param](const VrchatParam& other) { return other.name == param.name; });
        if (duplicate) {
            continue;
        }
        normalizeBinding(param.binding);
        kept.push_back(param);
    }
    config.params = std::move(kept);
}

void computeDmx(const DmxConfig& config, const SourceFunction& source, DmxUniverses& out, float light) {
    for (auto& universe : out) {
        universe.fill(0);
    }
    for (const DmxLane& lane : config.lanes) {
        const int universe = std::clamp(lane.universe, 1, kDmxUniverses) - 1;
        const int channel = std::clamp(lane.channel, 1, kDmxChannels) - 1;
        const float value = evaluateBinding(lane.binding, source) * (lane.followsLight ? std::clamp(light, 0.0f, 1.0f) : 1.0f);
        if (lane.fine && channel + 1 < kDmxChannels) {
            const int wide = static_cast<int>(std::lround(value * 65535.0f));
            out[static_cast<size_t>(universe)][static_cast<size_t>(channel)] = static_cast<std::uint8_t>(wide >> 8);
            out[static_cast<size_t>(universe)][static_cast<size_t>(channel + 1)] = static_cast<std::uint8_t>(wide & 0xff);
        } else {
            out[static_cast<size_t>(universe)][static_cast<size_t>(channel)] = static_cast<std::uint8_t>(std::lround(value * 255.0f));
        }
    }
}

void fillDmxChase(DmxUniverses& out, int step, int length) {
    for (auto& universe : out) {
        universe.fill(0);
    }
    length = std::clamp(length, 1, kDmxChannels);
    const int channel = ((step % length) + length) % length;
    out[0][static_cast<size_t>(channel)] = 255;
}

void fillDmxFull(DmxUniverses& out) {
    for (auto& universe : out) {
        universe.fill(255);
    }
}

void fillDmxRamp(DmxUniverses& out) {
    for (auto& universe : out) {
        for (int c = 0; c < kDmxChannels; ++c) {
            universe[static_cast<size_t>(c)] = static_cast<std::uint8_t>((c * 255 + kDmxChannels / 2) / (kDmxChannels - 1));
        }
    }
}

VrchatWire vrchatWire(VrchatType type, float value) {
    VrchatWire wire;
    wire.type = type;
    wire.number = value;
    wire.whole = static_cast<int>(std::lround(value * 255.0f));
    wire.on = value >= 0.5f;
    return wire;
}

std::string vrchatAddress(const std::string& name) {
    return "/avatar/parameters/" + name;
}

std::string describeVrchatWire(const VrchatWire& wire) {
    char text[32];
    if (wire.type == VrchatType::Float) {
        std::snprintf(text, sizeof(text), "%.3f", static_cast<double>(wire.number));
        return text;
    }
    if (wire.type == VrchatType::Int) {
        return std::to_string(wire.whole);
    }
    return wire.on ? "true" : "false";
}

std::vector<std::uint8_t> artnetDmxPacket(int universe, std::uint8_t sequence, const std::uint8_t* data, int length) {
    length = std::clamp(length, 2, kDmxChannels);
    if (length % 2 != 0) {
        ++length;
    }
    universe = std::clamp(universe, 0, 32767);
    std::vector<std::uint8_t> packet(18u + static_cast<size_t>(length), 0);
    std::memcpy(packet.data(), "Art-Net", 8);
    packet[8] = 0x00;
    packet[9] = 0x50;
    packet[10] = 0;
    packet[11] = 14;
    packet[12] = sequence;
    packet[13] = 0;
    packet[14] = static_cast<std::uint8_t>(universe & 0xff);
    packet[15] = static_cast<std::uint8_t>((universe >> 8) & 0x7f);
    packet[16] = static_cast<std::uint8_t>((length >> 8) & 0xff);
    packet[17] = static_cast<std::uint8_t>(length & 0xff);
    if (data) {
        std::memcpy(packet.data() + 18, data, static_cast<size_t>(std::min(length, kDmxChannels)));
    }
    return packet;
}

int artnetUniverse(const DmxConfig& config, int universeIndex) {
    return ((config.artnetNet << 8) + config.artnetFirstUniverse + universeIndex) & 0x7fff;
}

std::vector<std::uint8_t> artSyncPacket() {
    std::vector<std::uint8_t> packet(14, 0);
    std::memcpy(packet.data(), "Art-Net", 8);
    packet[8] = 0x00;
    packet[9] = 0x52;
    packet[10] = 0;
    packet[11] = 14;
    return packet;
}

std::vector<std::uint8_t> sacnDataPacket(int universe, std::uint8_t sequence, int priority, const std::uint8_t* cid, const std::string& sourceName, const std::uint8_t* data, int length, bool terminated) {
    length = std::clamp(length, 1, kDmxChannels);
    universe = std::clamp(universe, 1, 63999);
    priority = std::clamp(priority, 0, 200);
    const size_t total = 126u + static_cast<size_t>(length);
    std::vector<std::uint8_t> packet(total, 0);
    const auto put16 = [&](size_t at, unsigned value) {
        packet[at] = static_cast<std::uint8_t>((value >> 8) & 0xff);
        packet[at + 1] = static_cast<std::uint8_t>(value & 0xff);
    };
    const auto put32 = [&](size_t at, unsigned value) {
        packet[at] = static_cast<std::uint8_t>((value >> 24) & 0xff);
        packet[at + 1] = static_cast<std::uint8_t>((value >> 16) & 0xff);
        packet[at + 2] = static_cast<std::uint8_t>((value >> 8) & 0xff);
        packet[at + 3] = static_cast<std::uint8_t>(value & 0xff);
    };
    put16(0, 0x0010);
    put16(2, 0x0000);
    std::memcpy(packet.data() + 4, "ASC-E1.17\0\0\0", 12);
    put16(16, 0x7000u | static_cast<unsigned>(total - 16));
    put32(18, 0x00000004u);
    if (cid) {
        std::memcpy(packet.data() + 22, cid, 16);
    }
    put16(38, 0x7000u | static_cast<unsigned>(total - 38));
    put32(40, 0x00000002u);
    const size_t nameLength = std::min<size_t>(sourceName.size(), 63);
    std::memcpy(packet.data() + 44, sourceName.data(), nameLength);
    packet[108] = static_cast<std::uint8_t>(priority);
    put16(109, 0);
    packet[111] = sequence;
    packet[112] = terminated ? 0x40 : 0;
    put16(113, static_cast<unsigned>(universe));
    put16(115, 0x7000u | static_cast<unsigned>(total - 115));
    packet[117] = 0x02;
    packet[118] = 0xa1;
    put16(119, 0x0000);
    put16(121, 0x0001);
    put16(123, static_cast<unsigned>(length + 1));
    packet[125] = 0x00;
    if (data) {
        std::memcpy(packet.data() + 126, data, static_cast<size_t>(length));
    }
    return packet;
}

std::string sacnMulticastHost(int universe) {
    universe = std::clamp(universe, 1, 63999);
    return "239.255." + std::to_string((universe >> 8) & 0xff) + "." + std::to_string(universe & 0xff);
}

int sacnUniverse(const DmxConfig& config, int universeIndex) {
    return std::clamp(config.sacnFirstUniverse + universeIndex, 1, 63999);
}

int vrslCell(int universe, int channel, bool padUniverses) {
    if (universe < 1 || universe > kDmxUniverses || channel < 1 || channel > kDmxChannels) {
        return -1;
    }
    const int stride = padUniverses ? kVrslSectorsPerUniverse * kVrslRows : kDmxChannels;
    const int cell = (universe - 1) * stride + (channel - 1);
    return cell < kVrslCells ? cell : -1;
}

void vrslPixel(int cell, int& column, int& row) {
    column = cell / kVrslRows;
    row = cell % kVrslRows;
}

void renderVrslGrid(const DmxUniverses& universes, bool padUniverses, std::uint8_t* grid) {
    std::memset(grid, 0, static_cast<size_t>(kVrslCells));
    for (int u = 0; u < kDmxUniverses; ++u) {
        for (int c = 0; c < kDmxChannels; ++c) {
            const int cell = vrslCell(u + 1, c + 1, padUniverses);
            if (cell < 0) {
                continue;
            }
            int column = 0;
            int row = 0;
            vrslPixel(cell, column, row);
            grid[row * kVrslColumns + column] = universes[static_cast<size_t>(u)][static_cast<size_t>(c)];
        }
    }
}

bool vrslChannelOfCell(int cell, bool padUniverses, int& universe, int& channel) {
    if (cell < 0 || cell >= kVrslCells) {
        return false;
    }
    const int stride = padUniverses ? kVrslSectorsPerUniverse * kVrslRows : kDmxChannels;
    const int u = cell / stride;
    const int c = cell % stride;
    if (u >= kDmxUniverses || c >= kDmxChannels) {
        return false;
    }
    universe = u + 1;
    channel = c + 1;
    return true;
}

std::string vrslPlace(int universe, int channel, bool padUniverses) {
    const int cell = vrslCell(universe, channel, padUniverses);
    if (cell < 0) {
        return std::string();
    }
    int column = 0;
    int row = 0;
    vrslPixel(cell, column, row);
    return std::to_string(column + 1) + "/" + std::to_string(row + 1);
}

bool vrslUnreadable(int universe, int channel, bool rgb) {
    if (universe < 1 || universe > (rgb ? kDmxUniverses : 3) || channel < 1 || channel > kDmxChannels) {
        return true;
    }
    const int raw = channel + (universe - 1) * kVrslSectorsPerUniverse * kVrslRows;
    const int assumed = (raw + kDmxChannels - 1) / kDmxChannels;
    return (assumed - 1) / 3 != (universe - 1) / 3;
}

int vrslFirstUnreadable(int universe, bool rgb) {
    for (int channel = 1; channel <= kDmxChannels; ++channel) {
        if (vrslUnreadable(universe, channel, rgb)) {
            return channel;
        }
    }
    return 0;
}

StripShape stripShape(const DmxConfig& config) {
    StripShape shape;
    shape.atTop = config.stripAtTop;
    shape.pad = config.stripPadUniverses || config.stripRgb;
    shape.rgb = config.stripRgb;
    shape.side = config.stripSide;
    shape.size = config.stripSize;
    shape.offset = config.stripOffset;
    return shape;
}

float stripScale(StripSize size) {
    switch (size) {
    case StripSize::Medium:
        return 1280.0f / 1920.0f;
    case StripSize::Small:
        return 852.0f / 1920.0f;
    case StripSize::Full:
        break;
    }
    return 1.0f;
}

StripArea stripArea(const StripShape& shape, int width, int height) {
    StripArea area;
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    const float scale = stripScale(shape.size);
    if (shape.vertical()) {
        const float length = h * scale;
        area.block = length * static_cast<float>(kVrslBlock) / 1080.0f;
        area.width = area.block * static_cast<float>(kVrslRows);
        area.height = area.block * static_cast<float>(kVrslVerticalSectors);
        area.x = shape.side == StripSide::Right ? w - area.width : 0.0f;
        area.y = h - area.height - shape.offset * (h - length);
    } else {
        area.block = w * scale / static_cast<float>(kVrslColumns);
        area.width = area.block * static_cast<float>(kVrslColumns);
        area.height = area.block * static_cast<float>(kVrslRows);
        area.x = shape.offset * (w - area.width);
        area.y = shape.atTop ? 0.0f : h - area.height;
    }
    return area;
}

int stripCell(const StripShape& shape, int universe, int channel, int& color) {
    color = shape.rgb ? (universe - 1) / 3 : 0;
    const int cell = vrslCell(shape.rgb ? (universe - 1) % 3 + 1 : universe, channel, shape.pad);
    if (universe < 1 || universe > kDmxUniverses || (shape.vertical() && cell >= kVrslVerticalSectors * kVrslRows)) {
        return -1;
    }
    return cell;
}

std::string stripPlace(const StripShape& shape, int universe, int channel) {
    int color = 0;
    const int cell = stripCell(shape, universe, channel, color);
    if (cell < 0) {
        return std::string();
    }
    int column = 0;
    int row = 0;
    vrslPixel(cell, column, row);
    return shape.vertical() ? std::to_string(row + 1) + "/" + std::to_string(column + 1) : std::to_string(column + 1) + "/" + std::to_string(row + 1);
}

void renderStrip(const DmxUniverses& universes, const StripShape& shape, std::uint8_t* pixels) {
    std::memset(pixels, 0, static_cast<size_t>(kVrslCells) * kVrslColors);
    for (int u = 0; u < kDmxUniverses; ++u) {
        for (int c = 0; c < kDmxChannels; ++c) {
            int color = 0;
            const int cell = stripCell(shape, u + 1, c + 1, color);
            if (cell < 0) {
                continue;
            }
            int column = 0;
            int row = 0;
            vrslPixel(cell, column, row);
            const std::uint8_t value = universes[static_cast<size_t>(u)][static_cast<size_t>(c)];
            std::uint8_t* pixel = pixels + (row * kVrslColumns + column) * kVrslColors;
            if (shape.rgb) {
                pixel[color] = value;
            } else {
                pixel[0] = value;
                pixel[1] = value;
                pixel[2] = value;
            }
        }
    }
}

}
