#pragma once

#include "core/fixture_library.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

struct DmxConfig;

constexpr size_t kPixelMaxFixtures = 64;
constexpr int kPixelGroups = 8;
constexpr int kPixelMaxSide = 256;
constexpr int kPixelMaxPerFixture = 4096;
constexpr int kPixelMaxTotal = 8192;
constexpr int kPixelMaxUniverses = 64;
constexpr int kPixelMaxArtnetUniverse = 32767;
constexpr int kPixelMaxPacketsPerSecond = 1500;
constexpr int kPixelMaxRate = 44;
constexpr int kPixelMinSampleWidth = 64;
constexpr int kPixelMaxSampleWidth = 512;
constexpr int kPixelChannels = 512;
constexpr size_t kPixelMaxFileBytes = 512u * 1024u;
constexpr size_t kPixelMaxNameLength = 48;
constexpr float kPixelMinLimit = 0.05f;
constexpr int kPixelFileVersion = 1;
constexpr int kPixelFileVersionPersonality = 2;

enum class PixelMode { Off = 0, Offline = 1, Live = 2 };

enum class PixelOrder { RGB = 0, RBG, GRB, GBR, BRG, BGR, RGBW, GRBW };
enum class FixtureKind { Matrix = 0, Strip = 1, Points = 2 };
enum class StartCorner { TopLeft = 0, TopRight, BottomLeft, BottomRight };
enum class WireAxis { Rows = 0, Columns = 1 };
enum class UniverseWrap { WholePixels = 0, Continuous = 1 };

enum class PixelTest {
    Off = 0,
    White,
    Red,
    Green,
    Blue,
    WireChase,
    WireRamp,
    FirstPixels,
    Bars,
    Corners,
    MovingBar
};

constexpr int kPixelTestCount = 11;

struct PixelPoint {
    float x = 0.0f;
    float y = 0.0f;
    bool operator==(const PixelPoint&) const = default;
};

struct PixelFixture {
    std::string name;
    bool enabled = true;
    FixtureKind kind = FixtureKind::Matrix;
    int group = 0;
    int columns = 16;
    int rows = 16;
    StartCorner start = StartCorner::TopLeft;
    WireAxis axis = WireAxis::Rows;
    bool serpentine = false;
    int rotation = 0;
    bool flipX = false;
    bool flipY = false;
    float x = 0.0f;
    float y = 0.0f;
    float w = 1.0f;
    float h = 1.0f;
    float angle = 0.0f;
    std::vector<PixelPoint> points;
    int universe = 0;
    int channel = 1;
    PixelOrder order = PixelOrder::RGB;
    std::string personality;
    UniverseWrap wrap = UniverseWrap::WholePixels;
    float brightness = 1.0f;

    bool operator==(const PixelFixture&) const = default;
};

struct PixelMapConfig {
    std::string host = "127.0.0.1";
    int port = 6454;
    int rate = 30;
    float master = 1.0f;
    float maxLevel = 1.0f;
    float powerLimit = 1.0f;
    float gamma = 1.0f;
    bool extractWhite = true;
    int sampleWidth = 256;
    std::array<float, kPixelGroups> groups{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    std::vector<PixelFixture> fixtures;
    std::vector<Personality> personalities;

    bool operator==(const PixelMapConfig&) const = default;
};

struct PixelIssue {
    bool error = false;
    int fixture = -1;
    std::string text;
    std::string detail;
};

struct PixelCompiled {
    float u = 0.0f;
    float v = 0.0f;
    std::array<std::uint32_t, kPersonalityMaxChannels> slot{};
};

struct PixelFixturePlan {
    int fixture = 0;
    int first = 0;
    int count = 0;
    int group = 0;
    int channels = 3;
    int colour = 3;
    bool white = false;
    bool intensity = false;
    std::vector<PersonalityChannel> profile;
    float brightness = 1.0f;
    float gamma = 1.0f;
};

struct PixelPlan {
    std::vector<PixelFixturePlan> fixtures;
    std::vector<PixelCompiled> pixels;
    std::vector<int> universes;
    std::vector<PixelIssue> issues;
    int channelCount = 0;

    bool hasErrors() const;
    int errorCount() const;
    int warningCount() const;
    int universeIndex(int universe) const;
    size_t bufferSize() const { return universes.size() * static_cast<size_t>(kPixelChannels); }
};

struct PixelSource {
    int width = 0;
    int height = 0;
    const std::uint8_t* rgba = nullptr;
    bool bottomUp = true;
};

struct PixelDot {
    float u = 0.0f;
    float v = 0.0f;
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t fixture = 0;
};

struct PixelFrameStats {
    float powerScale = 1.0f;
    float level = 0.0f;
    int peak = 0;
    int lit = 0;
};

const char* pixelModeName(PixelMode mode);
PixelMode pixelModeFromName(const std::string& name);
int pixelOrderChannels(PixelOrder order);
const char* pixelOrderName(PixelOrder order);
bool pixelOrderFromName(const std::string& name, PixelOrder& order);
const char* pixelTestName(PixelTest test);
bool pixelTestIsWire(PixelTest test);
bool pixelTestIsPicture(PixelTest test);

void normalizePixelMap(PixelMapConfig& config);
void normalizePixelFixture(PixelFixture& fixture);
PixelFixture makePixelMatrix(int columns, int rows);
PixelFixture makePixelStrip(int count);
PixelFixture makePixelRing(int count);
int pixelNextUniverse(const PixelMapConfig& config);
const Personality* resolvePersonality(const PixelMapConfig& config, const PixelFixture& fixture);
bool pixelPersonalityInUse(const PixelMapConfig& config, const std::string& name);
bool addMapPersonality(PixelMapConfig& config, const Personality& personality);

std::vector<PixelPoint> pixelWirePositions(const PixelFixture& fixture, float aspect);
std::vector<PixelPoint> pixelPanelPositions(const PixelFixture& fixture);
PixelPlan compilePixelMap(const PixelMapConfig& config, float aspect);
int pixelEffectiveRate(const PixelMapConfig& config, int universes);
std::vector<std::string> pixelDmxConflicts(const PixelPlan& plan, const PixelMapConfig& config, const DmxConfig& dmx);

void fillPixelTestPicture(PixelTest test, double clock, int width, int height, std::vector<std::uint8_t>& rgba);
void samplePixelSource(const PixelSource& source, float u, float v, float& r, float& g, float& b);
void composePixels(const PixelMapConfig& config, const PixelPlan& plan, const PixelSource* source, PixelTest test, double clock, std::vector<std::uint8_t>& channels, std::vector<PixelDot>* dots, PixelFrameStats& stats);

std::string pixelMapToJson(const PixelMapConfig& config);
bool pixelMapFromJson(const std::string& text, PixelMapConfig& config);

unsigned dmxDipSwitches(int address);

}
