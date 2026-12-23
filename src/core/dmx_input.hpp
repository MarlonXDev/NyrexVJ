#pragma once

#include "core/stage.hpp"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr size_t kMaxLiveUniverses = 64;
constexpr size_t kMaxUniverseSources = 4;
constexpr double kDmxSourceTimeout = 2.5;
constexpr double kDmxUniverseTimeout = 30.0;
constexpr int kDmxDefaultPriority = 100;

using DmxCid = std::array<std::uint8_t, 16>;
using DmxChannelSet = std::bitset<static_cast<size_t>(kDmxChannels)>;

struct SacnFrame {
    int universe = 0;
    int sequence = 0;
    int priority = kDmxDefaultPriority;
    bool preview = false;
    bool terminated = false;
    DmxCid cid{};
    std::string name;
    const std::uint8_t* data = nullptr;
    int length = 0;
};

bool parseSacn(const std::uint8_t* data, size_t size, SacnFrame& frame);
bool parseChannelSet(const std::string& text, DmxChannelSet& set);

struct DmxPacket {
    DmxInputKind kind = DmxInputKind::ArtNet;
    int universe = 0;
    int sequence = 0;
    int priority = kDmxDefaultPriority;
    bool terminated = false;
    std::string source;
    std::string name;
    const std::uint8_t* data = nullptr;
    int length = 0;
};

struct DmxLiveSource {
    std::string source;
    std::string name;
    int priority = kDmxDefaultPriority;
    int sequence = -1;
    double seen = 0.0;
    int length = 0;
    std::array<std::uint8_t, kDmxChannels> data{};
};

struct DmxLiveUniverse {
    DmxInputKind kind = DmxInputKind::ArtNet;
    int universe = 0;
    std::vector<DmxLiveSource> sources;
    std::array<std::uint8_t, kDmxChannels> data{};
    double seen = 0.0;
    bool ended = false;
    unsigned long long packets = 0;
    float rate = 0.0f;
    unsigned counted = 0;
};

class DmxInputTable {
public:
    bool store(const DmxPacket& packet, double now);
    void update(double now);
    void clear();
    void prefer(DmxInputKind kind, std::vector<int> universes);
    const DmxLiveUniverse* find(DmxInputKind kind, int universe) const;
    const std::vector<DmxLiveUniverse>& universes() const { return universes_; }
    unsigned long long ignored() const { return ignored_; }

private:
    void merge(DmxLiveUniverse& universe) const;
    bool preferred(DmxInputKind kind, int universe) const;

    std::vector<DmxLiveUniverse> universes_;
    std::vector<int> preferredArtnet_;
    std::vector<int> preferredSacn_;
    unsigned long long ignored_ = 0;
    double rateFrom_ = -1.0;
};

enum class DmxFeedState { Off = 0, Waiting, Live, Holding, Fading, Dark };

class DmxInputMixer {
public:
    void configure(const DmxInputConfig& config);
    void update(double now, const DmxInputTable* table);
    void reset();
    void apply(const DmxUniverses& own, float level, bool dark, DmxUniverses& out) const;
    DmxFeedState state(int index) const { return feeds_[static_cast<size_t>(index)].state; }
    bool present(int index) const;
    const DmxChannelSet& followers() const { return followers_; }
    static int inputUniverse(const DmxInputConfig& config, int index);

private:
    struct Feed {
        DmxFeedState state = DmxFeedState::Off;
        float gain = 0.0f;
        double lostAt = -1.0;
        std::array<std::uint8_t, kDmxChannels> data{};
    };

    DmxInputConfig config_;
    DmxChannelSet followers_ = DmxChannelSet().set();
    std::array<Feed, kDmxUniverses> feeds_{};
};

}
