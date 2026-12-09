#include "core/stage.hpp"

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
    binding.source = std::clamp(binding.source, 0, kStageSourceCount - 1);
    binding.fixed = std::clamp(finite(binding.fixed, 0.0f), 0.0f, 1.0f);
    binding.low = std::clamp(finite(binding.low, 0.0f), 0.0f, 1.0f);
    binding.high = std::clamp(finite(binding.high, 1.0f), 0.0f, 1.0f);
}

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
    for (const char c : name) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
        if (!ok) {
            return false;
        }
    }
    return true;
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
    config.artnetFirstUniverse = std::clamp(config.artnetFirstUniverse, 0, 255 - kDmxUniverses);
    config.artnetRate = std::clamp(config.artnetRate, 1, 44);
    if (config.artnetHost.empty()) {
        config.artnetHost = "127.0.0.1";
    }
    config.sacnFirstUniverse = std::clamp(config.sacnFirstUniverse, 1, 63999 - kDmxUniverses);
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

void computeDmx(const DmxConfig& config, const SourceFunction& source, DmxUniverses& out) {
    for (auto& universe : out) {
        universe.fill(0);
    }
    for (const DmxLane& lane : config.lanes) {
        const int universe = std::clamp(lane.universe, 1, kDmxUniverses) - 1;
        const int channel = std::clamp(lane.channel, 1, kDmxChannels) - 1;
        const float value = evaluateBinding(lane.binding, source);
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
    return (config.artnetNet << 8) | (config.artnetFirstUniverse + universeIndex);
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

std::vector<std::uint8_t> sacnDataPacket(int universe, std::uint8_t sequence, int priority, const std::uint8_t* cid, const std::string& sourceName, const std::uint8_t* data, int length) {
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
    packet[112] = 0;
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

}
