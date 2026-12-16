#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {
namespace laser {

struct Point {
    float x = 0.0f;
    float y = 0.0f;
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;

    bool lit() const { return r > 0.0f || g > 0.0f || b > 0.0f; }
};

struct Frame {
    std::vector<Point> points;
};

struct PathPoint {
    float x = 0.0f;
    float y = 0.0f;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
};

struct Path {
    std::vector<PathPoint> points;
    bool closed = false;
};

enum class Source { Picture = 0, Shape = 1 };
enum class Shape { Circle = 0, Square, Triangle, Star, Line, Lissajous, Spiral, Count };

constexpr int kMinPps = 1000;
constexpr int kMaxPps = 100000;
constexpr int kMinFps = 10;
constexpr int kMaxFps = 60;
constexpr int kMaxFramePoints = 4000;

struct Settings {
    Source source = Source::Picture;
    Shape shape = Shape::Circle;
    float threshold = 0.5f;
    int pictureWidth = 160;
    float simplify = 1.0f;
    float minLength = 6.0f;
    int pps = 30000;
    int fps = 30;
    float size = 0.5f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float rotation = 0.0f;
    bool flipX = false;
    bool flipY = false;
    float brightness = 0.5f;
    int blankPoints = 8;
    int dwellPoints = 4;
    int cornerDwell = 3;
    float maxStep = 0.03f;
    bool pictureColour = true;
    std::array<float, 3> colour{0.0f, 1.0f, 0.2f};
    float speed = 0.3f;

    bool operator==(const Settings&) const = default;
};

Settings sanitised(const Settings& settings);
int framePointBudget(const Settings& settings);
const char* shapeName(Shape shape);
Shape shapeFromName(const std::string& name);

std::vector<Path> tracePicture(const std::uint8_t* rgba, int width, int height, float threshold, bool colour);
Path simplifyPath(const Path& path, float tolerance);
std::vector<Path> picturePaths(const std::uint8_t* rgba, int width, int height, const Settings& settings);
std::vector<Path> shapePaths(Shape shape, double time, const Settings& settings);
Frame scan(const std::vector<Path>& paths, const Settings& settings);
Frame place(const Frame& frame, const Settings& settings, bool blackout);
Frame blankFrame(int points);
size_t litPoints(const Frame& frame);

std::vector<std::uint8_t> ildaFile(const std::vector<Frame>& frames, const std::string& name);
bool readIlda(const std::vector<std::uint8_t>& data, std::vector<Frame>& frames, std::string& error);

std::vector<std::uint8_t> heliosFrame(const Frame& frame, int pps, std::uint8_t flags);

constexpr int kEtherDreamPort = 7765;
constexpr int kEtherDreamBroadcastPort = 7654;
constexpr size_t kEtherDreamPointBytes = 18;
constexpr size_t kEtherDreamStatusBytes = 20;
constexpr size_t kEtherDreamResponseBytes = 22;
constexpr size_t kEtherDreamBroadcastBytes = 36;

struct DacStatus {
    int protocol = 0;
    int lightEngine = 0;
    int playback = 0;
    int source = 0;
    int lightEngineFlags = 0;
    int playbackFlags = 0;
    int sourceFlags = 0;
    int bufferFullness = 0;
    std::uint32_t pointRate = 0;
    std::uint32_t pointCount = 0;
};

struct DacResponse {
    char response = 0;
    char command = 0;
    DacStatus status;
};

struct DacBroadcast {
    std::array<std::uint8_t, 6> mac{};
    int hardware = 0;
    int software = 0;
    int bufferCapacity = 0;
    std::uint32_t maxPointRate = 0;
    DacStatus status;
};

DacStatus parseDacStatus(const std::uint8_t* data);
bool parseDacResponse(const std::uint8_t* data, size_t size, DacResponse& out);
bool parseDacBroadcast(const std::uint8_t* data, size_t size, DacBroadcast& out);
std::vector<std::uint8_t> etherDreamData(const Point* points, size_t count, bool rateChangeFirst);
std::vector<std::uint8_t> etherDreamBegin(std::uint32_t rate);
std::vector<std::uint8_t> etherDreamRate(std::uint32_t rate);
std::string macText(const std::array<std::uint8_t, 6>& mac);

}
}
