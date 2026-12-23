#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nvj {

constexpr int kDmxUniverses = 9;
constexpr int kDmxChannels = 512;
constexpr size_t kMaxDmxLanes = 128;
constexpr size_t kMaxVrchatParams = 32;
constexpr size_t kMaxVrchatChat = 400;
constexpr const char* kDefaultVrchatChat = "{title}";
constexpr int kVrslColumns = 120;
constexpr int kVrslRows = 13;
constexpr int kVrslBlock = 16;
constexpr int kVrslCells = kVrslColumns * kVrslRows;
constexpr int kVrslSectorsPerUniverse = 40;
constexpr int kVrslVerticalSectors = 67;
constexpr int kVrslColors = 3;
constexpr size_t kMaxFollowerText = 96;

int stageSourceCount();

struct SourceBinding {
    int source = 0;
    float fixed = 0.0f;
    float low = 0.0f;
    float high = 1.0f;
    bool invert = false;

    bool operator==(const SourceBinding& other) const = default;
};

struct DmxLane {
    std::string name;
    int universe = 1;
    int channel = 1;
    bool fine = false;
    bool followsLight = true;
    SourceBinding binding;

    bool operator==(const DmxLane& other) const = default;
};

enum class VrchatType { Float = 0, Bool = 1, Int = 2 };

struct VrchatParam {
    std::string name;
    VrchatType type = VrchatType::Float;
    SourceBinding binding;

    bool operator==(const VrchatParam& other) const = default;
};

enum class StripSide { None = 0, Left, Right };
enum class StripSize { Full = 0, Medium, Small };
enum class DmxInputKind { Off = 0, ArtNet, Sacn };
enum class DmxFeed { Own = 0, Input, Merge };
enum class DmxLoss { Hold = 0, Fade };

struct DmxInputConfig {
    DmxInputKind kind = DmxInputKind::Off;
    int artnetFirst = 0;
    int sacnFirst = 1;
    std::string sacnBind;
    std::array<DmxFeed, kDmxUniverses> feeds = [] {
        std::array<DmxFeed, kDmxUniverses> merged{};
        merged.fill(DmxFeed::Merge);
        return merged;
    }();
    std::string followers;
    DmxLoss loss = DmxLoss::Hold;
    float lossSeconds = 3.0f;
    float fadeSeconds = 2.0f;
    bool toOutputs = false;

    bool operator==(const DmxInputConfig& other) const = default;
};

struct DmxConfig {
    bool artnetEnabled = false;
    std::string artnetHost = "127.0.0.1";
    std::string artnetBind;
    int artnetPort = 6454;
    int artnetNet = 0;
    int artnetFirstUniverse = 0;
    int artnetRate = 30;
    bool stripEnabled = false;
    bool stripAtTop = true;
    bool stripPadUniverses = true;
    int stripOutput = 0;
    StripSide stripSide = StripSide::None;
    StripSize stripSize = StripSize::Full;
    float stripOffset = 0.0f;
    bool stripRgb = false;
    float lightLevel = 1.0f;
    bool blackoutLight = true;
    DmxInputConfig input;
    std::vector<DmxLane> lanes;
    bool artSync = false;
    bool sacnEnabled = false;
    bool sacnMulticast = true;
    std::string sacnHost = "127.0.0.1";
    std::string sacnBind;
    int sacnFirstUniverse = 1;
    int sacnPriority = 100;

    bool operator==(const DmxConfig& other) const = default;
};

struct VrchatConfig {
    bool enabled = false;
    std::string host = "127.0.0.1";
    int port = 9000;
    int rate = 30;
    std::vector<VrchatParam> params;
    bool chat = false;
    std::string chatText = kDefaultVrchatChat;

    bool operator==(const VrchatConfig& other) const = default;
};

using DmxUniverses = std::array<std::array<std::uint8_t, kDmxChannels>, kDmxUniverses>;
using SourceFunction = std::function<float(int)>;

bool validStageHost(const std::string& host);
bool validVrchatName(const std::string& name);
float evaluateBinding(const SourceBinding& binding, const SourceFunction& source);
void normalizeDmx(DmxConfig& config);
void normalizeVrchat(VrchatConfig& config);
void computeDmx(const DmxConfig& config, const SourceFunction& source, DmxUniverses& out, float light = 1.0f);
void fillDmxChase(DmxUniverses& out, int step, int length);
void fillDmxFull(DmxUniverses& out);
void fillDmxRamp(DmxUniverses& out);

struct VrchatWire {
    VrchatType type = VrchatType::Float;
    float number = 0.0f;
    int whole = 0;
    bool on = false;
};

VrchatWire vrchatWire(VrchatType type, float value);
std::string vrchatAddress(const std::string& name);
std::string describeVrchatWire(const VrchatWire& wire);

std::vector<std::uint8_t> artnetDmxPacket(int universe, std::uint8_t sequence, const std::uint8_t* data, int length);
int artnetUniverse(const DmxConfig& config, int universeIndex);
std::vector<std::uint8_t> artSyncPacket();
std::vector<std::uint8_t> sacnDataPacket(int universe, std::uint8_t sequence, int priority, const std::uint8_t* cid, const std::string& sourceName, const std::uint8_t* data, int length, bool terminated = false);
std::string sacnMulticastHost(int universe);
int sacnUniverse(const DmxConfig& config, int universeIndex);
constexpr int kSacnPort = 5568;

int vrslCell(int universe, int channel, bool padUniverses);
void vrslPixel(int cell, int& column, int& row);
void renderVrslGrid(const DmxUniverses& universes, bool padUniverses, std::uint8_t* grid);
std::string vrslPlace(int universe, int channel, bool padUniverses);
bool vrslChannelOfCell(int cell, bool padUniverses, int& universe, int& channel);
bool vrslUnreadable(int universe, int channel, bool rgb);
int vrslFirstUnreadable(int universe, bool rgb);

struct StripShape {
    bool atTop = true;
    bool pad = true;
    bool rgb = false;
    StripSide side = StripSide::None;
    StripSize size = StripSize::Full;
    float offset = 0.0f;

    bool vertical() const { return side != StripSide::None; }
    bool operator==(const StripShape& other) const = default;
};

struct StripArea {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    float block = 0.0f;
};

StripShape stripShape(const DmxConfig& config);
float stripScale(StripSize size);
StripArea stripArea(const StripShape& shape, int width, int height);
int stripCell(const StripShape& shape, int universe, int channel, int& color);
std::string stripPlace(const StripShape& shape, int universe, int channel);
void renderStrip(const DmxUniverses& universes, const StripShape& shape, std::uint8_t* pixels);

}
