#include "check.hpp"

#include "control/pixel_out.hpp"
#include "control/udp_socket.hpp"
#include "core/pixel_map.hpp"
#include "core/settings.hpp"
#include "core/stage.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <nlohmann/json.hpp>
#include <thread>
#include <vector>

namespace {

using namespace nvj;

constexpr float kAspect = 16.0f / 9.0f;

bool near(double a, double b, double tolerance = 0.0005) {
    return std::fabs(a - b) <= tolerance;
}

bool closeByte(int a, int b, int tolerance = 1) {
    return std::abs(a - b) <= tolerance;
}

PixelFixture stripAt(int count, int universe = 0, int channel = 1) {
    PixelFixture fixture = makePixelStrip(count);
    fixture.x = 0.0f;
    fixture.y = 0.0f;
    fixture.w = 1.0f;
    fixture.h = 1.0f;
    fixture.universe = universe;
    fixture.channel = channel;
    return fixture;
}

PixelFixture matrixAt(int columns, int rows, int universe = 0) {
    PixelFixture fixture = makePixelMatrix(columns, rows);
    fixture.serpentine = false;
    fixture.universe = universe;
    return fixture;
}

PixelMapConfig configOf(std::initializer_list<PixelFixture> fixtures) {
    PixelMapConfig config;
    for (const PixelFixture& fixture : fixtures) {
        config.fixtures.push_back(fixture);
    }
    return config;
}

struct Picture {
    int width = 8;
    int height = 8;
    std::vector<std::uint8_t> rgba;
    bool bottomUp = false;

    PixelSource source() const {
        PixelSource out;
        out.width = width;
        out.height = height;
        out.rgba = rgba.data();
        out.bottomUp = bottomUp;
        return out;
    }
};

Picture flat(int r, int g, int b, int width = 8, int height = 8) {
    Picture picture;
    picture.width = width;
    picture.height = height;
    picture.rgba.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    for (size_t i = 0; i < picture.rgba.size(); i += 4) {
        picture.rgba[i] = static_cast<std::uint8_t>(r);
        picture.rgba[i + 1] = static_cast<std::uint8_t>(g);
        picture.rgba[i + 2] = static_cast<std::uint8_t>(b);
        picture.rgba[i + 3] = 255;
    }
    return picture;
}

struct Result {
    PixelPlan plan;
    std::vector<std::uint8_t> channels;
    std::vector<PixelDot> dots;
    PixelFrameStats stats;
};

Result run(const PixelMapConfig& input, const PixelSource* source, PixelTest test = PixelTest::Off, double clock = 0.0) {
    PixelMapConfig config = input;
    normalizePixelMap(config);
    Result result;
    result.plan = compilePixelMap(config, kAspect);
    composePixels(config, result.plan, source, test, clock, result.channels, &result.dots, result.stats);
    return result;
}

int byteAt(const Result& result, int universe, int channel) {
    const int index = result.plan.universeIndex(universe);
    if (index < 0) {
        return -1;
    }
    return result.channels[static_cast<size_t>(index) * kPixelChannels + static_cast<size_t>(channel)];
}

bool hasIssue(const PixelPlan& plan, const std::string& text, bool error) {
    for (const PixelIssue& issue : plan.issues) {
        if (issue.text == text && issue.error == error) {
            return true;
        }
    }
    return false;
}

void testLayoutOrder() {
    PixelFixture f = matrixAt(4, 3);
    std::vector<PixelPoint> p = pixelWirePositions(f, kAspect);
    CHECK(p.size() == 12);
    CHECK(near(p[0].x, 0.125) && near(p[0].y, 1.0 / 6.0));
    CHECK(near(p[3].x, 0.875) && near(p[3].y, 1.0 / 6.0));
    CHECK(near(p[4].x, 0.125) && near(p[4].y, 0.5));
    CHECK(near(p[11].x, 0.875) && near(p[11].y, 5.0 / 6.0));

    f.serpentine = true;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[3].x, 0.875) && near(p[4].x, 0.875) && near(p[4].y, 0.5));
    CHECK(near(p[7].x, 0.125) && near(p[8].x, 0.125) && near(p[8].y, 5.0 / 6.0));
    CHECK(near(p[11].x, 0.875));

    f.serpentine = false;
    f.start = StartCorner::TopRight;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 0.875) && near(p[0].y, 1.0 / 6.0));
    f.start = StartCorner::BottomLeft;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 0.125) && near(p[0].y, 5.0 / 6.0));
    f.start = StartCorner::BottomRight;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 0.875) && near(p[0].y, 5.0 / 6.0));
    CHECK(near(p[11].x, 0.125) && near(p[11].y, 1.0 / 6.0));

    f.start = StartCorner::TopLeft;
    f.axis = WireAxis::Columns;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[1].x, 0.125) && near(p[1].y, 0.5));
    CHECK(near(p[2].x, 0.125) && near(p[2].y, 5.0 / 6.0));
    CHECK(near(p[3].x, 0.375) && near(p[3].y, 1.0 / 6.0));
    f.serpentine = true;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[3].x, 0.375) && near(p[3].y, 5.0 / 6.0));
    CHECK(near(p[5].x, 0.375) && near(p[5].y, 1.0 / 6.0));
}

void testRotationAndFlips() {
    PixelFixture f = matrixAt(4, 3);
    f.rotation = 90;
    std::vector<PixelPoint> p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 5.0 / 6.0) && near(p[0].y, 0.125));
    f.rotation = 180;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 0.875) && near(p[0].y, 5.0 / 6.0));
    f.rotation = 270;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 1.0 / 6.0) && near(p[0].y, 0.875));
    f.rotation = 0;
    f.flipX = true;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 0.875) && near(p[0].y, 1.0 / 6.0));
    f.flipX = false;
    f.flipY = true;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 0.125) && near(p[0].y, 5.0 / 6.0));
    f.flipX = true;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 0.875) && near(p[0].y, 5.0 / 6.0));

    f = matrixAt(4, 3);
    f.rotation = 450;
    normalizePixelFixture(f);
    CHECK(f.rotation == 90);
    f.rotation = -90;
    normalizePixelFixture(f);
    CHECK(f.rotation == 270);
}

void testRectAndAngle() {
    PixelFixture f = makePixelStrip(5);
    f.x = 0.25f;
    f.y = 0.45f;
    f.w = 0.5f;
    f.h = 0.1f;
    std::vector<PixelPoint> p = pixelWirePositions(f, kAspect);
    CHECK(p.size() == 5);
    CHECK(near(p[0].x, 0.3) && near(p[0].y, 0.5));
    CHECK(near(p[4].x, 0.7) && near(p[4].y, 0.5));

    f.angle = 90.0f;
    p = pixelWirePositions(f, kAspect);
    CHECK(near(p[0].x, 0.5) && near(p[0].y, 0.5 - 0.4 * 0.5 * kAspect, 0.002));
    CHECK(near(p[4].x, 0.5) && near(p[4].y, 0.5 + 0.4 * 0.5 * kAspect, 0.002));
    p = pixelWirePositions(f, 1.0f);
    CHECK(near(p[0].y, 0.3, 0.002));

    PixelFixture ring = makePixelRing(8);
    CHECK(ring.points.size() == 8);
    p = pixelWirePositions(ring, kAspect);
    CHECK(p.size() == 8);
    CHECK(near(p[0].x, 0.5 + 0.4 * 9.0 / 16.0) && near(p[0].y, 0.5));
    CHECK(near(p[2].x, 0.5) && near(p[2].y, 0.9));
}

void testPatch() {
    PixelFixture f = stripAt(200, 5, 1);
    PixelPlan plan = compilePixelMap(configOf({f}), kAspect);
    CHECK(plan.universes == std::vector<int>({5, 6}));
    CHECK(plan.channelCount == 600);
    CHECK(plan.pixels.size() == 200);
    CHECK(plan.pixels[0].slot[0] == 0 && plan.pixels[0].slot[2] == 2);
    CHECK(plan.pixels[169].slot[0] == 507 && plan.pixels[169].slot[2] == 509);
    CHECK(plan.pixels[170].slot[0] == 512 && plan.pixels[170].slot[2] == 514);
    CHECK(plan.pixels[199].slot[2] == 512 + 29 * 3 + 2);
    CHECK(plan.issues.empty());

    f.channel = 10;
    plan = compilePixelMap(configOf({f}), kAspect);
    CHECK(plan.pixels[0].slot[0] == 9);
    CHECK(plan.pixels[166].slot[2] == 9 + 166 * 3 + 2);
    CHECK(plan.pixels[167].slot[0] == 512);

    f.channel = 1;
    f.wrap = UniverseWrap::Continuous;
    plan = compilePixelMap(configOf({f}), kAspect);
    CHECK(plan.pixels[170].slot[0] == 510 && plan.pixels[170].slot[1] == 511 && plan.pixels[170].slot[2] == 512);
    CHECK(plan.pixels[171].slot[0] == 513);

    f = stripAt(130, 0, 1);
    f.order = PixelOrder::RGBW;
    plan = compilePixelMap(configOf({f}), kAspect);
    CHECK(plan.channelCount == 520);
    CHECK(plan.pixels[127].slot[3] == 511);
    CHECK(plan.pixels[128].slot[0] == 512);
    CHECK(plan.universes == std::vector<int>({0, 1}));

    CHECK(pixelNextUniverse(PixelMapConfig{}) == 0);
    CHECK(pixelNextUniverse(configOf({stripAt(200, 5, 1)})) == 7);
    CHECK(pixelNextUniverse(configOf({stripAt(100, 5, 1)})) == 6);
}

void testColorOrders() {
    const Picture picture = flat(255, 128, 0);
    const PixelSource source = picture.source();
    const struct {
        PixelOrder order;
        int bytes[3];
    } cases[] = {
        {PixelOrder::RGB, {255, 128, 0}},
        {PixelOrder::RBG, {255, 0, 128}},
        {PixelOrder::GRB, {128, 255, 0}},
        {PixelOrder::GBR, {128, 0, 255}},
        {PixelOrder::BRG, {0, 255, 128}},
        {PixelOrder::BGR, {0, 128, 255}},
    };
    for (const auto& entry : cases) {
        PixelFixture f = stripAt(2, 0, 1);
        f.order = entry.order;
        const Result result = run(configOf({f}), &source);
        for (int k = 0; k < 3; ++k) {
            CHECK(closeByte(byteAt(result, 0, k), entry.bytes[k]));
            CHECK(closeByte(byteAt(result, 0, 3 + k), entry.bytes[k]));
        }
    }

    const Picture warm = flat(255, 128, 64);
    const PixelSource warmSource = warm.source();
    PixelFixture f = stripAt(1, 0, 1);
    f.order = PixelOrder::RGBW;
    PixelMapConfig config = configOf({f});
    Result result = run(config, &warmSource);
    CHECK(closeByte(byteAt(result, 0, 0), 191) && closeByte(byteAt(result, 0, 1), 64) && closeByte(byteAt(result, 0, 2), 0) && closeByte(byteAt(result, 0, 3), 64));
    config.fixtures[0].order = PixelOrder::GRBW;
    result = run(config, &warmSource);
    CHECK(closeByte(byteAt(result, 0, 0), 64) && closeByte(byteAt(result, 0, 1), 191) && closeByte(byteAt(result, 0, 2), 0) && closeByte(byteAt(result, 0, 3), 64));
    config.extractWhite = false;
    result = run(config, &warmSource);
    CHECK(closeByte(byteAt(result, 0, 0), 128) && closeByte(byteAt(result, 0, 1), 255) && closeByte(byteAt(result, 0, 2), 64) && closeByte(byteAt(result, 0, 3), 0));
    CHECK(byteAt(result, 0, 4) == 0);
}

void testLevels() {
    const Picture white = flat(255, 255, 255);
    const PixelSource source = white.source();
    PixelMapConfig config = configOf({stripAt(4)});
    Result result = run(config, &source);
    CHECK(byteAt(result, 0, 0) == 255 && byteAt(result, 0, 11) == 255);
    CHECK(result.stats.lit == 4 && result.stats.peak == 255);

    config.master = 0.5f;
    result = run(config, &source);
    CHECK(closeByte(byteAt(result, 0, 0), 128));
    config.master = 0.0f;
    result = run(config, &source);
    CHECK(byteAt(result, 0, 0) == 0 && result.stats.lit == 0);

    config = configOf({stripAt(4)});
    config.maxLevel = 0.5f;
    result = run(config, &source);
    CHECK(closeByte(byteAt(result, 0, 0), 128) && closeByte(byteAt(result, 0, 1), 128) && closeByte(byteAt(result, 0, 2), 128));
    CHECK(result.stats.peak <= 128);
    const Picture bright = flat(255, 200, 0);
    const PixelSource brightSource = bright.source();
    result = run(config, &brightSource);
    CHECK(closeByte(byteAt(result, 0, 0), 128) && closeByte(byteAt(result, 0, 1), 128) && byteAt(result, 0, 2) == 0);

    config = configOf({stripAt(4)});
    config.fixtures[0].brightness = 0.25f;
    result = run(config, &source);
    CHECK(closeByte(byteAt(result, 0, 2), 64));

    config = configOf({stripAt(4)});
    config.fixtures[0].group = 1;
    config.groups[0] = 0.5f;
    result = run(config, &source);
    CHECK(closeByte(byteAt(result, 0, 0), 128));
    config.fixtures[0].group = 2;
    config.groups[1] = 0.0f;
    result = run(config, &source);
    CHECK(byteAt(result, 0, 0) == 0);
    config.fixtures[0].group = 0;
    result = run(config, &source);
    CHECK(byteAt(result, 0, 0) == 255);

    const Picture gray = flat(128, 128, 128);
    const PixelSource graySource = gray.source();
    config = configOf({stripAt(4)});
    config.gamma = 2.0f;
    result = run(config, &graySource);
    CHECK(closeByte(byteAt(result, 0, 0), 64));
    config.gamma = 1.0f;
    result = run(config, &graySource);
    CHECK(closeByte(byteAt(result, 0, 0), 128));
}

void testPowerLimit() {
    const Picture white = flat(255, 255, 255);
    const PixelSource source = white.source();
    PixelMapConfig config = configOf({stripAt(10)});
    config.powerLimit = 0.5f;
    Result result = run(config, &source);
    CHECK(closeByte(byteAt(result, 0, 0), 128));
    CHECK(closeByte(byteAt(result, 0, 29), 128));
    CHECK(near(result.stats.powerScale, 0.5, 0.01));

    const Picture dim = flat(64, 64, 64);
    const PixelSource dimSource = dim.source();
    result = run(config, &dimSource);
    CHECK(closeByte(byteAt(result, 0, 0), 64));
    CHECK(near(result.stats.powerScale, 1.0, 0.0001));

    config.powerLimit = 1.0f;
    result = run(config, &source);
    CHECK(byteAt(result, 0, 0) == 255 && near(result.stats.powerScale, 1.0, 0.0001));

    config = configOf({stripAt(10), stripAt(10, 1)});
    config.powerLimit = 0.25f;
    result = run(config, &source);
    CHECK(closeByte(byteAt(result, 0, 0), 64));
    CHECK(closeByte(byteAt(result, 1, 0), 64));
}

void testSampling() {
    Picture picture = flat(0, 0, 0, 2, 2);
    for (int x = 0; x < 2; ++x) {
        picture.rgba[static_cast<size_t>(x) * 4u] = 255;
        picture.rgba[(2u + static_cast<size_t>(x)) * 4u + 2u] = 255;
    }
    PixelFixture f = makePixelMatrix(1, 2);
    f.serpentine = false;
    PixelMapConfig config = configOf({f});
    PixelSource source = picture.source();
    source.bottomUp = false;
    Result result = run(config, &source);
    CHECK(byteAt(result, 0, 0) == 255 && byteAt(result, 0, 1) == 0 && byteAt(result, 0, 2) == 0);
    CHECK(byteAt(result, 0, 3) == 0 && byteAt(result, 0, 4) == 0 && byteAt(result, 0, 5) == 255);
    source.bottomUp = true;
    result = run(config, &source);
    CHECK(byteAt(result, 0, 2) == 255 && byteAt(result, 0, 3) == 255 && byteAt(result, 0, 5) == 0);

    Picture checker = flat(0, 0, 0, 16, 16);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            const int value = ((x + y) % 2) == 0 ? 255 : 0;
            std::uint8_t* p = &checker.rgba[(static_cast<size_t>(y) * 16u + static_cast<size_t>(x)) * 4u];
            p[0] = p[1] = p[2] = static_cast<std::uint8_t>(value);
        }
    }
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    Picture ramp = flat(0, 0, 0, 1, 2);
    ramp.rgba[4] = ramp.rgba[5] = ramp.rgba[6] = 255;
    PixelSource rampSource = ramp.source();
    rampSource.bottomUp = false;
    samplePixelSource(rampSource, 0.5f, 0.5f, r, g, b);
    CHECK(near(r, 0.5, 0.01) && near(g, 0.5, 0.01) && near(b, 0.5, 0.01));
    samplePixelSource(rampSource, 0.5f, 0.375f, r, g, b);
    CHECK(near(r, 0.25, 0.01));
    samplePixelSource(rampSource, 0.5f, 0.0f, r, g, b);
    CHECK(r == 0.0f);
    samplePixelSource(rampSource, 0.5f, 1.0f, r, g, b);
    CHECK(near(r, 1.0, 0.001));
    PixelSource checkSource = checker.source();
    samplePixelSource(checkSource, 0.5f, 0.5f, r, g, b);
    CHECK(r > 0.45f && r < 0.55f && r == g && g == b);

    samplePixelSource(checkSource, -3.0f, std::numeric_limits<float>::quiet_NaN(), r, g, b);
    CHECK(std::isfinite(r) && r >= 0.0f && r <= 1.0f);
    PixelSource empty;
    samplePixelSource(empty, 0.5f, 0.5f, r, g, b);
    CHECK(r == 0.0f && g == 0.0f && b == 0.0f);

    result = run(configOf({stripAt(4)}), nullptr);
    CHECK(byteAt(result, 0, 0) == 0 && result.stats.lit == 0);
}

void testTestPatterns() {
    PixelMapConfig config = configOf({stripAt(10)});
    Result result = run(config, nullptr, PixelTest::White);
    CHECK(byteAt(result, 0, 0) == 255 && byteAt(result, 0, 29) == 255 && byteAt(result, 0, 30) == 0);
    result = run(config, nullptr, PixelTest::Red);
    CHECK(byteAt(result, 0, 0) == 255 && byteAt(result, 0, 1) == 0 && byteAt(result, 0, 2) == 0 && byteAt(result, 0, 3) == 255);
    result = run(config, nullptr, PixelTest::Green);
    CHECK(byteAt(result, 0, 0) == 0 && byteAt(result, 0, 1) == 255 && byteAt(result, 0, 2) == 0);
    result = run(config, nullptr, PixelTest::Blue);
    CHECK(byteAt(result, 0, 2) == 255 && byteAt(result, 0, 0) == 0);

    result = run(config, nullptr, PixelTest::WireChase, 0.0);
    CHECK(byteAt(result, 0, 0) == 255 && byteAt(result, 0, 1) == 255 && byteAt(result, 0, 3) == 0 && result.stats.lit == 1);
    result = run(config, nullptr, PixelTest::WireChase, 0.05);
    CHECK(byteAt(result, 0, 0) == 0 && byteAt(result, 0, 3) == 255 && result.stats.lit == 1);

    result = run(config, nullptr, PixelTest::WireRamp);
    CHECK(byteAt(result, 0, 0) == 0 && byteAt(result, 0, 27) == 255);
    CHECK(byteAt(result, 0, 12) > byteAt(result, 0, 9) && byteAt(result, 0, 9) > byteAt(result, 0, 6));

    result = run(config, nullptr, PixelTest::FirstPixels);
    CHECK(byteAt(result, 0, 0) == 255 && byteAt(result, 0, 1) == 255 && byteAt(result, 0, 2) == 255);
    CHECK(byteAt(result, 0, 3) == 255 && byteAt(result, 0, 4) == 0 && byteAt(result, 0, 5) == 0);
    CHECK(byteAt(result, 0, 7) == 255 && byteAt(result, 0, 6) == 0);
    CHECK(byteAt(result, 0, 8) == 0 && byteAt(result, 0, 9) == 0 && byteAt(result, 0, 10) == 0 && byteAt(result, 0, 11) == 255);
    CHECK(byteAt(result, 0, 27) == 255 && byteAt(result, 0, 28) == 255 && byteAt(result, 0, 29) == 0);

    std::vector<std::uint8_t> picture;
    fillPixelTestPicture(PixelTest::Corners, 0.0, 128, 72, picture);
    CHECK(picture.size() == 128u * 72u * 4u);
    CHECK(picture[(2u * 128u + 2u) * 4u] == 255 && picture[(2u * 128u + 2u) * 4u + 1] == 0);
    CHECK(picture[(2u * 128u + 125u) * 4u + 1] == 255 && picture[(2u * 128u + 125u) * 4u] == 0);
    CHECK(picture[(69u * 128u + 2u) * 4u + 2] == 255 && picture[(69u * 128u + 2u) * 4u] == 0);
    CHECK(picture[(69u * 128u + 125u) * 4u] == 255 && picture[(69u * 128u + 125u) * 4u + 2] == 255);

    PixelFixture matrix = matrixAt(4, 4);
    PixelSource source;
    source.width = 128;
    source.height = 72;
    source.rgba = picture.data();
    source.bottomUp = false;
    config = configOf({matrix});
    result = run(config, &source);
    CHECK(byteAt(result, 0, 0) == 255 && byteAt(result, 0, 1) == 0 && byteAt(result, 0, 2) == 0);
    CHECK(byteAt(result, 0, 9) == 0 && byteAt(result, 0, 10) == 255 && byteAt(result, 0, 11) == 0);
    CHECK(byteAt(result, 0, 36) == 0 && byteAt(result, 0, 38) == 255);
    CHECK(byteAt(result, 0, 45) == 255 && byteAt(result, 0, 46) == 255 && byteAt(result, 0, 47) == 255);
    CHECK(byteAt(result, 0, 15) == 0 && byteAt(result, 0, 16) == 0 && byteAt(result, 0, 17) == 0);

    fillPixelTestPicture(PixelTest::Bars, 0.0, 128, 72, picture);
    CHECK(picture[(5u * 128u + 4u) * 4u] == 255 && picture[(5u * 128u + 4u) * 4u + 2] == 255);
    CHECK(picture[(5u * 128u + 84u) * 4u] == 255 && picture[(5u * 128u + 84u) * 4u + 1] == 0);
    CHECK(picture[(70u * 128u + 1u) * 4u] < 10 && picture[(70u * 128u + 126u) * 4u] > 245);

    fillPixelTestPicture(PixelTest::MovingBar, 0.0, 128, 72, picture);
    CHECK(picture[(10u * 128u + 2u) * 4u] == 255 && picture[(10u * 128u + 60u) * 4u] == 0);
    fillPixelTestPicture(PixelTest::MovingBar, 2.0, 128, 72, picture);
    CHECK(picture[(10u * 128u + 64u) * 4u] == 255 && picture[(10u * 128u + 2u) * 4u] == 0);

    CHECK(pixelTestIsWire(PixelTest::FirstPixels) && !pixelTestIsWire(PixelTest::Bars) && !pixelTestIsWire(PixelTest::Off));
    CHECK(pixelTestIsPicture(PixelTest::MovingBar) && !pixelTestIsPicture(PixelTest::White));
    for (int i = 0; i < kPixelTestCount; ++i) {
        CHECK(std::strlen(pixelTestName(static_cast<PixelTest>(i))) > 0);
    }
}

void testLimits() {
    PixelFixture big = stripAt(4096, 0, 1);
    PixelFixture second = stripAt(4096, 100, 1);
    PixelFixture third = stripAt(10, 400, 1);
    PixelPlan plan = compilePixelMap(configOf({big, second, third}), kAspect);
    CHECK(plan.pixels.size() == 8192);
    CHECK(plan.fixtures.size() == 2);
    CHECK(plan.hasErrors() && plan.errorCount() == 1);
    CHECK(hasIssue(plan, "Too many pixels in total: ", true));
    CHECK(plan.issues[0].fixture == 2);

    PixelFixture wideA = stripAt(4000, 0, 1);
    wideA.order = PixelOrder::RGBW;
    PixelFixture wideB = stripAt(4000, 100, 1);
    wideB.order = PixelOrder::RGBW;
    PixelFixture lone = stripAt(1, 2000, 1);
    plan = compilePixelMap(configOf({wideA, wideB, lone}), kAspect);
    CHECK(plan.universes.size() == 64);
    CHECK(plan.fixtures.size() == 2);
    CHECK(hasIssue(plan, "Too many universes: ", true));
    CHECK(plan.issues[0].fixture == 2);

    PixelFixture edge = stripAt(400, 32767, 1);
    plan = compilePixelMap(configOf({edge}), kAspect);
    CHECK(hasIssue(plan, "The patch runs past the last Art-Net universe: ", true));
    CHECK(plan.pixels.empty() && plan.universes.empty());
    edge = stripAt(100, 32767, 1);
    plan = compilePixelMap(configOf({edge}), kAspect);
    CHECK(!plan.hasErrors() && plan.universes == std::vector<int>({32767}));
    edge = stripAt(200, 32767, 1);
    plan = compilePixelMap(configOf({edge}), kAspect);
    CHECK(hasIssue(plan, "The patch runs past the last Art-Net universe: ", true));
    CHECK(plan.pixels.empty() && plan.universes.empty());
    edge = stripAt(170, 32767, 1);
    plan = compilePixelMap(configOf({edge}), kAspect);
    CHECK(!plan.hasErrors() && plan.universes == std::vector<int>({32767}));
    edge = stripAt(10, 99999, 1);
    plan = compilePixelMap(configOf({edge}), kAspect);
    CHECK(!plan.hasErrors() && plan.universes == std::vector<int>({32767}));

    PixelFixture tail = stripAt(3, 4, 512);
    tail.order = PixelOrder::RGBW;
    plan = compilePixelMap(configOf({tail}), kAspect);
    CHECK(hasIssue(plan, "No pixel fits behind that channel, the pixels start in the next universe: ", false));
    CHECK(plan.universes == std::vector<int>({4, 5}));
    CHECK(plan.pixels[0].slot[0] == 512);
    tail.wrap = UniverseWrap::Continuous;
    plan = compilePixelMap(configOf({tail}), kAspect);
    CHECK(plan.issues.empty());
    CHECK(plan.pixels[0].slot[0] == 511 && plan.pixels[0].slot[1] == 512);

    plan = compilePixelMap(configOf({stripAt(10, 3, 1), stripAt(10, 3, 20)}), kAspect);
    CHECK(hasIssue(plan, "Writes channels that another fixture already uses: ", false));
    CHECK(plan.warningCount() == 1 && plan.errorCount() == 0);
    CHECK(plan.pixels.size() == 20);
    plan = compilePixelMap(configOf({stripAt(10, 3, 1), stripAt(10, 3, 31)}), kAspect);
    CHECK(plan.issues.empty());

    PixelFixture off = stripAt(10);
    off.enabled = false;
    plan = compilePixelMap(configOf({off}), kAspect);
    CHECK(plan.pixels.empty() && plan.universes.empty() && plan.issues.empty());

    PixelFixture empty = makePixelRing(1);
    empty.points.clear();
    plan = compilePixelMap(configOf({empty}), kAspect);
    CHECK(plan.pixels.empty() && hasIssue(plan, "This fixture has no pixels: ", false));

    PixelPlan blank = compilePixelMap(PixelMapConfig{}, kAspect);
    CHECK(blank.pixels.empty() && blank.universes.empty() && blank.bufferSize() == 0);
    std::vector<std::uint8_t> channels;
    PixelFrameStats stats;
    composePixels(PixelMapConfig{}, blank, nullptr, PixelTest::White, 0.0, channels, nullptr, stats);
    CHECK(channels.empty() && stats.lit == 0);

    PixelMapConfig crowded;
    for (int i = 0; i < kPixelMaxFixtures + 24; ++i) {
        crowded.fixtures.push_back(stripAt(1, i % 40, 1));
    }
    normalizePixelMap(crowded);
    CHECK(crowded.fixtures.size() == kPixelMaxFixtures);

    CHECK(pixelEffectiveRate(PixelMapConfig{}, 0) == 30);
    PixelMapConfig fast;
    fast.rate = 44;
    CHECK(pixelEffectiveRate(fast, 1) == 44);
    CHECK(pixelEffectiveRate(fast, 40) == 37);
    CHECK(pixelEffectiveRate(fast, 64) == 23);
    fast.rate = 10;
    CHECK(pixelEffectiveRate(fast, 64) == 10);
}

void testNormalize() {
    PixelMapConfig config;
    config.port = 0;
    config.rate = 400;
    config.master = std::numeric_limits<float>::quiet_NaN();
    config.maxLevel = -1.0f;
    config.powerLimit = 0.0f;
    config.gamma = 9.0f;
    config.sampleWidth = 10;
    config.host.clear();
    PixelFixture f = makePixelMatrix(256, 256);
    f.universe = -4;
    f.channel = 9000;
    f.brightness = std::numeric_limits<float>::infinity();
    f.w = 0.0f;
    f.group = 99;
    config.fixtures.push_back(f);
    normalizePixelMap(config);
    CHECK(config.port == 1 && config.rate == kPixelMaxRate);
    CHECK(config.master == 1.0f && config.maxLevel == kPixelMinLimit && config.powerLimit == kPixelMinLimit);
    CHECK(config.gamma == 3.0f && config.sampleWidth == kPixelMinSampleWidth && config.host == "127.0.0.1");
    const PixelFixture& g = config.fixtures[0];
    CHECK(g.columns == 256 && g.rows == 16);
    CHECK(g.universe == 0 && g.channel == 512 && g.brightness == 1.0f && g.w > 0.0f && g.group == kPixelGroups);

    PixelFixture named = makePixelStrip(4);
    named.name = "a";
    for (int i = 0; i < 30; ++i) {
        named.name += "\xC3\xA4";
    }
    normalizePixelFixture(named);
    CHECK(named.name.size() == 47);

    PixelFixture ring = makePixelRing(5000);
    CHECK(ring.points.size() == static_cast<size_t>(kPixelMaxPerFixture));
    PixelFixture strip = makePixelStrip(99999);
    CHECK(strip.columns == kPixelMaxPerFixture && strip.rows == 1);
}

void testDmxConflicts() {
    PixelMapConfig config = configOf({stripAt(10, 0, 1)});
    const PixelPlan plan = compilePixelMap(config, kAspect);
    DmxConfig dmx;
    dmx.artnetEnabled = true;
    DmxLane lane;
    lane.universe = 1;
    dmx.lanes = {lane};
    CHECK(pixelDmxConflicts(plan, config, dmx) == std::vector<std::string>({"0"}));
    lane.universe = 2;
    dmx.lanes = {lane};
    CHECK(pixelDmxConflicts(plan, config, dmx).empty());
    dmx.artnetFirstUniverse = 0;
    dmx.artnetNet = 1;
    lane.universe = 1;
    dmx.lanes = {lane};
    CHECK(pixelDmxConflicts(plan, config, dmx).empty());
    config.fixtures[0].universe = 256;
    const PixelPlan shifted = compilePixelMap(config, kAspect);
    CHECK(pixelDmxConflicts(shifted, config, dmx) == std::vector<std::string>({"256"}));
    dmx.artnetPort = 6455;
    CHECK(pixelDmxConflicts(shifted, config, dmx).empty());
    dmx.artnetPort = 6454;
    dmx.artnetHost = "10.1.1.1";
    CHECK(pixelDmxConflicts(shifted, config, dmx).empty());
    dmx.artnetHost = "127.0.0.1";
    dmx.artnetEnabled = false;
    CHECK(pixelDmxConflicts(shifted, config, dmx).empty());
}

PixelMapConfig sample() {
    PixelMapConfig config;
    config.host = "10.0.0.5";
    config.port = 6455;
    config.rate = 20;
    config.master = 0.8f;
    config.maxLevel = 0.9f;
    config.powerLimit = 0.7f;
    config.gamma = 2.2f;
    config.extractWhite = false;
    config.sampleWidth = 128;
    config.groups[2] = 0.5f;
    PixelFixture wall = makePixelMatrix(8, 4);
    wall.name = "Wand";
    wall.group = 2;
    wall.start = StartCorner::BottomRight;
    wall.axis = WireAxis::Columns;
    wall.serpentine = false;
    wall.rotation = 90;
    wall.flipX = true;
    wall.x = 0.1f;
    wall.y = 0.2f;
    wall.w = 0.5f;
    wall.h = 0.6f;
    wall.angle = 15.0f;
    wall.universe = 12;
    wall.channel = 7;
    wall.order = PixelOrder::GRBW;
    wall.wrap = UniverseWrap::Continuous;
    wall.brightness = 0.5f;
    PixelFixture line = makePixelStrip(60);
    line.start = StartCorner::TopRight;
    line.universe = 30;
    PixelFixture ring = makePixelRing(12);
    ring.universe = 40;
    ring.enabled = false;
    config.fixtures = {wall, line, ring};
    normalizePixelMap(config);
    return config;
}

void testJson() {
    const PixelMapConfig config = sample();
    const std::string text = pixelMapToJson(config);
    PixelMapConfig back;
    CHECK(pixelMapFromJson(text, back));
    CHECK(back == config);
    CHECK(back.fixtures.size() == 3 && back.fixtures[2].points.size() == 12);
    CHECK(pixelMapToJson(back) == text);

    PixelMapConfig untouched = sample();
    untouched.port = 1234;
    PixelMapConfig target = untouched;
    CHECK(!pixelMapFromJson("{\"version\":3}", target));
    CHECK(target == untouched);

    PixelMapConfig base;
    CHECK(pixelMapFromJson("{\"version\":1}", base));
    CHECK(base == PixelMapConfig{});
    CHECK(pixelMapFromJson("{\"version\":1,\"somethingNew\":[1,2,3]}", base));
    CHECK(pixelMapFromJson("{\"version\":1,\"fixtures\":[{\"kind\":\"strip\",\"columns\":4096,\"future\":true}]}", base));

    const char* const refused[] = {
        "",
        "[]",
        "null",
        "{}",
        "{\"version\":0}",
        "{\"version\":3}",
        "{\"version\":\"1\"}",
        "{\"version\":1.5}",
        "{\"version\":1,\"port\":0}",
        "{\"version\":1,\"port\":70000}",
        "{\"version\":1,\"port\":\"6454\"}",
        "{\"version\":1,\"rate\":0}",
        "{\"version\":1,\"rate\":45}",
        "{\"version\":1,\"master\":1.5}",
        "{\"version\":1,\"gamma\":0.5}",
        "{\"version\":1,\"powerLimit\":0.01}",
        "{\"version\":1,\"sampleWidth\":32}",
        "{\"version\":1,\"sampleWidth\":4096}",
        "{\"version\":1,\"extractWhite\":1}",
        "{\"version\":1,\"host\":5}",
        "{\"version\":1,\"groups\":[1,1,1]}",
        "{\"version\":1,\"groups\":[1,1,1,1,1,1,1,\"a\"]}",
        "{\"version\":1,\"groups\":[1,1,1,1,1,1,1,2]}",
        "{\"version\":1,\"fixtures\":{}}",
        "{\"version\":1,\"fixtures\":[5]}",
        "{\"version\":1,\"fixtures\":[{\"rotation\":45}]}",
        "{\"version\":1,\"fixtures\":[{\"rotation\":360}]}",
        "{\"version\":1,\"fixtures\":[{\"order\":\"XYZ\"}]}",
        "{\"version\":1,\"fixtures\":[{\"order\":7}]}",
        "{\"version\":1,\"fixtures\":[{\"kind\":\"cube\"}]}",
        "{\"version\":1,\"fixtures\":[{\"start\":\"middle\"}]}",
        "{\"version\":1,\"fixtures\":[{\"axis\":3}]}",
        "{\"version\":1,\"fixtures\":[{\"wrap\":\"never\"}]}",
        "{\"version\":1,\"fixtures\":[{\"universe\":40000}]}",
        "{\"version\":1,\"fixtures\":[{\"universe\":-1}]}",
        "{\"version\":1,\"fixtures\":[{\"channel\":0}]}",
        "{\"version\":1,\"fixtures\":[{\"channel\":513}]}",
        "{\"version\":1,\"fixtures\":[{\"columns\":0}]}",
        "{\"version\":1,\"fixtures\":[{\"columns\":300}]}",
        "{\"version\":1,\"fixtures\":[{\"columns\":100,\"rows\":100}]}",
        "{\"version\":1,\"fixtures\":[{\"columns\":5000,\"kind\":\"strip\"}]}",
        "{\"version\":1,\"fixtures\":[{\"enabled\":\"yes\"}]}",
        "{\"version\":1,\"fixtures\":[{\"brightness\":2}]}",
        "{\"version\":1,\"fixtures\":[{\"w\":0}]}",
        "{\"version\":1,\"fixtures\":[{\"x\":100}]}",
        "{\"version\":1,\"fixtures\":[{\"angle\":400}]}",
        "{\"version\":1,\"fixtures\":[{\"kind\":\"points\",\"points\":[[1,2,3]]}]}",
        "{\"version\":1,\"fixtures\":[{\"kind\":\"points\",\"points\":[[\"a\",1]]}]}",
        "{\"version\":1,\"fixtures\":[{\"kind\":\"points\",\"points\":[[9,1]]}]}",
        "{\"version\":1,\"fixtures\":[{\"kind\":\"points\",\"points\":5}]}",
        "{\"version\":1,\"fixtures\":[{\"name\":\"123456789012345678901234567890123456789012345678901\"}]}",
        "{\"version\":1,\"fixtures\":[{\"name\":5}]}",
    };
    for (const char* text : refused) {
        PixelMapConfig out;
        const bool accepted = pixelMapFromJson(text, out);
        if (accepted) {
            std::fprintf(stderr, "accepted: %s\n", text);
        }
        CHECK(!accepted);
    }

    std::string seventeen = "{\"version\":1,\"fixtures\":[";
    for (int i = 0; i < kPixelMaxFixtures + 1; ++i) {
        seventeen += i == 0 ? "{}" : ",{}";
    }
    seventeen += "]}";
    PixelMapConfig out;
    CHECK(!pixelMapFromJson(seventeen, out));

    std::string sixteen = "{\"version\":1,\"fixtures\":[";
    for (int i = 0; i < kPixelMaxFixtures; ++i) {
        sixteen += i == 0 ? "{}" : ",{}";
    }
    sixteen += "]}";
    CHECK(pixelMapFromJson(sixteen, out) && out.fixtures.size() == static_cast<size_t>(kPixelMaxFixtures));

    std::string huge = "{\"version\":1,\"filler\":\"" + std::string(kPixelMaxFileBytes + 10, 'a') + "\"}";
    CHECK(!pixelMapFromJson(huge, out));
}

void testJsonFuzz() {
    const std::string text = pixelMapToJson(sample());
    std::uint32_t state = 12345u;
    const auto next = [&state]() {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    };
    const std::string alphabet = "{}[]\",:0123456789-.eE abcdefxyztrufalsn\\";
    int accepted = 0;
    for (int i = 0; i < 4000; ++i) {
        std::string mutated = text;
        const int edits = 1 + static_cast<int>(next() % 4);
        for (int e = 0; e < edits && !mutated.empty(); ++e) {
            const size_t at = next() % mutated.size();
            switch (next() % 5) {
            case 0:
                mutated.resize(at);
                break;
            case 1:
                mutated.erase(at, 1 + next() % 8);
                break;
            case 2:
                mutated[at] = alphabet[next() % alphabet.size()];
                break;
            case 3:
                mutated.insert(at, std::string(1, alphabet[next() % alphabet.size()]));
                break;
            default:
                mutated.insert(at, mutated.substr(next() % mutated.size(), 1 + next() % 40));
                break;
            }
        }
        PixelMapConfig out;
        if (pixelMapFromJson(mutated, out)) {
            ++accepted;
            PixelMapConfig again = out;
            normalizePixelMap(again);
            CHECK(again == out);
            const PixelPlan plan = compilePixelMap(out, kAspect);
            std::vector<std::uint8_t> channels;
            PixelFrameStats stats;
            composePixels(out, plan, nullptr, PixelTest::WireRamp, 1.0, channels, nullptr, stats);
            CHECK(channels.size() == plan.bufferSize());
            CHECK(plan.universes.size() <= static_cast<size_t>(kPixelMaxUniverses));
            CHECK(plan.pixels.size() <= static_cast<size_t>(kPixelMaxTotal));
        }
    }
    CHECK(accepted > 0);

    for (int i = 0; i < 2000; ++i) {
        std::string noise;
        const size_t length = next() % 300;
        for (size_t k = 0; k < length; ++k) {
            noise += static_cast<char>(next() % 256);
        }
        PixelMapConfig out;
        CHECK(!pixelMapFromJson(noise, out));
    }
}

int drain(UdpSocket& socket, std::vector<std::vector<unsigned char>>& packets) {
    unsigned char buffer[2048];
    int count = 0;
    for (int attempt = 0; attempt < 50; ++attempt) {
        const int size = socket.receive(buffer, sizeof(buffer));
        if (size > 0) {
            packets.emplace_back(buffer, buffer + size);
            ++count;
            attempt = 0;
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }
    return count;
}

bool allZero(const std::vector<unsigned char>& packet) {
    for (size_t i = 18; i < packet.size(); ++i) {
        if (packet[i] != 0) {
            return false;
        }
    }
    return packet.size() == 18u + 512u;
}

void testOutputOff() {
    PixelOutput output;
    CHECK(output.mode() == PixelMode::Off);
    output.setConfig(configOf({stripAt(10)}));
    for (int i = 0; i < 20; ++i) {
        output.update(0.05, 100.0 + i * 0.05);
    }
    CHECK(output.stats().frames == 0 && output.stats().packets == 0 && output.stats().offlinePackets == 0);
    CHECK(!output.socketOpen() && !output.sending());
    CHECK(!output.wantsSource());
    CHECK(output.dots().empty());
    CHECK(output.stats().pixels == 10 && output.stats().universes == 1 && output.stats().channels == 30);

    Settings settings;
    CHECK(settings.pixelMapMode == "off");
    CHECK(pixelModeFromName("live") == PixelMode::Live && pixelModeFromName("offline") == PixelMode::Offline);
    CHECK(pixelModeFromName("") == PixelMode::Off && pixelModeFromName("LIVE") == PixelMode::Off && pixelModeFromName("x") == PixelMode::Off);
}

void testOutputOffline() {
    PixelOutput output;
    PixelMapConfig config = configOf({stripAt(10)});
    config.rate = 10;
    output.setConfig(config);
    output.setMode(PixelMode::Offline);
    output.setTest(PixelTest::White);
    CHECK(!output.wantsSource());
    double now = 50.0;
    for (int i = 0; i < 100; ++i) {
        now += 0.016;
        output.update(0.016, now);
    }
    CHECK(output.stats().frames >= 15 && output.stats().frames <= 18);
    CHECK(output.stats().offlinePackets == output.stats().frames);
    CHECK(output.stats().packets == 0 && output.stats().bytes == 0);
    CHECK(!output.socketOpen());
    CHECK(output.dots().size() == 10);
    CHECK(output.dots()[0].r == 255 && output.dots()[0].g == 255 && output.dots()[9].b == 255);
    CHECK(output.channels().size() == 512 && output.channels()[0] == 255);

    output.setTest(PixelTest::Red);
    output.update(0.2, now + 0.2);
    CHECK(output.dots()[3].r == 255 && output.dots()[3].g == 0);

    output.setTest(PixelTest::Off);
    CHECK(output.wantsSource());
    const Picture picture = flat(0, 0, 200);
    output.setSource(picture.source(), now);
    output.update(0.2, now + 0.4);
    CHECK(output.dots()[0].b == 200 && output.dots()[0].r == 0);
    output.clearSource();
    output.update(0.2, now + 0.6);
    CHECK(output.dots()[0].b == 0);
    output.setMode(PixelMode::Off);
    CHECK(output.dots().empty() && !output.wantsSource());
}

void testOutputLive() {
    UdpSocket receiver;
    std::string error;
    CHECK(receiver.open(46571, false, error));

    PixelOutput output;
    PixelMapConfig config = configOf({stripAt(10, 3, 1)});
    config.port = 46571;
    config.rate = 40;
    output.setConfig(config);
    output.setMode(PixelMode::Live);
    CHECK(output.sending() && output.error().empty());
    output.setTest(PixelTest::White);
    double now = 100.0;
    for (int i = 0; i < 6; ++i) {
        output.update(0.05, now);
        now += 0.05;
    }
    CHECK(output.stats().packets == 1);
    CHECK(output.stats().skipped == 5);
    CHECK(output.stats().bytes == 18u + 512u);

    std::vector<std::vector<unsigned char>> packets;
    CHECK(drain(receiver, packets) == 1);
    if (packets.size() == 1) {
        const std::vector<unsigned char>& p = packets[0];
        CHECK(p.size() == 18u + 512u);
        CHECK(std::memcmp(p.data(), "Art-Net\0", 8) == 0);
        CHECK(p[8] == 0x00 && p[9] == 0x50 && p[10] == 0 && p[11] == 14);
        CHECK(p[12] == 1);
        CHECK(p[14] == 3 && p[15] == 0);
        CHECK(p[16] == 0x02 && p[17] == 0x00);
        CHECK(p[18] == 255 && p[18 + 29] == 255 && p[18 + 30] == 0);
    }

    output.setTest(PixelTest::Red);
    output.update(0.05, now);
    now += 0.05;
    packets.clear();
    CHECK(drain(receiver, packets) == 1);
    if (packets.size() == 1) {
        CHECK(packets[0][12] == 2);
        CHECK(packets[0][18] == 255 && packets[0][19] == 0 && packets[0][20] == 0 && packets[0][21] == 255);
    }

    for (int i = 0; i < 40; ++i) {
        output.update(0.05, now);
        now += 0.05;
    }
    packets.clear();
    CHECK(drain(receiver, packets) >= 1);
    CHECK(output.stats().packets >= 3);

    const unsigned long long beforeOff = output.stats().packets;
    output.setMode(PixelMode::Off);
    CHECK(!output.socketOpen());
    CHECK(output.stats().packets == beforeOff + 2);
    CHECK(output.stats().blackouts == 1);
    packets.clear();
    CHECK(drain(receiver, packets) == 2);
    for (const std::vector<unsigned char>& p : packets) {
        CHECK(allZero(p) && p[14] == 3);
    }
    output.update(0.05, now);
    packets.clear();
    CHECK(drain(receiver, packets) == 0);
}

void testOutputBlackoutOnShrink() {
    UdpSocket receiver;
    std::string error;
    CHECK(receiver.open(46572, false, error));
    PixelOutput output;
    PixelMapConfig config = configOf({stripAt(200, 3, 1)});
    config.port = 46572;
    output.setConfig(config);
    output.setMode(PixelMode::Live);
    output.setTest(PixelTest::White);
    output.update(0.05, 10.0);
    std::vector<std::vector<unsigned char>> packets;
    CHECK(drain(receiver, packets) == 2);
    CHECK(output.plan().universes == std::vector<int>({3, 4}));

    config.fixtures[0] = stripAt(100, 3, 1);
    output.setConfig(config);
    CHECK(output.plan().universes == std::vector<int>({3}));
    packets.clear();
    CHECK(drain(receiver, packets) == 2);
    for (const std::vector<unsigned char>& p : packets) {
        CHECK(allZero(p) && p[14] == 4);
    }

    output.setMode(PixelMode::Offline);
    packets.clear();
    CHECK(drain(receiver, packets) == 2);
    for (const std::vector<unsigned char>& p : packets) {
        CHECK(allZero(p) && p[14] == 3);
    }
}

void testOutputQuiet() {
    UdpSocket receiver;
    std::string error;
    CHECK(receiver.open(46577, false, error));
    PixelOutput output;
    PixelMapConfig config = configOf({stripAt(200, 3, 1)});
    config.port = 46577;
    output.setConfig(config);
    output.setQuiet(true);
    output.setMode(PixelMode::Live);
    CHECK(output.quiet() && !output.sending() && !output.wantsSource());
    double now = 10.0;
    const auto step = [&](double dt) {
        now += dt;
        output.update(dt, now);
    };
    for (int i = 0; i < 10; ++i) {
        step(0.05);
    }
    output.setTest(PixelTest::White);
    step(0.05);
    output.setTest(PixelTest::Off);
    std::vector<std::vector<unsigned char>> packets;
    CHECK(drain(receiver, packets) == 0);

    output.setQuiet(false);
    CHECK(output.sending() && output.wantsSource());
    step(0.05);
    step(0.05);
    CHECK(drain(receiver, packets) == 0);
    const Picture picture = flat(0, 0, 200);
    output.setSource(picture.source(), now);
    step(0.001);
    CHECK(drain(receiver, packets) == 2);
    for (const std::vector<unsigned char>& p : packets) {
        CHECK(p.size() == 18u + 512u && p[18] == 0 && p[20] == 200);
    }

    packets.clear();
    output.setQuiet(true);
    step(0.05);
    config.fixtures[0] = stripAt(100, 3, 1);
    output.setConfig(config);
    step(0.05);
    config.port = 46578;
    output.setConfig(config);
    config.port = 46577;
    output.setConfig(config);
    output.setMode(PixelMode::Offline);
    CHECK(output.wantsSource());
    output.setMode(PixelMode::Live);
    step(0.05);
    CHECK(drain(receiver, packets) == 0);

    output.setTest(PixelTest::White);
    output.setQuiet(false);
    step(0.001);
    CHECK(drain(receiver, packets) == 1 && packets[0][18] == 255);
    packets.clear();
    output.setQuiet(true);
    output.setMode(PixelMode::Off);
    CHECK(drain(receiver, packets) == 0 && output.stats().blackouts == 0);
}

void testOutputClockClamp() {
    PixelOutput output;
    PixelMapConfig config = configOf({stripAt(10, 0, 1)});
    output.setConfig(config);
    output.setMode(PixelMode::Offline);
    output.setTest(PixelTest::WireChase);
    output.update(100.3, 50.0);
    const std::vector<std::uint8_t>& channels = output.channels();
    int head = -1;
    for (int i = 0; i < 10; ++i) {
        if (channels[static_cast<size_t>(i) * 3u] > 0) {
            head = i;
        }
    }
    CHECK(head == 2);
    CHECK(output.stats().frames == 1);
    output.update(-5.0, 51.0);
    CHECK(std::isfinite(output.stats().latencyMs));
}

void testOutputFailedSends() {
    PixelOutput output;
    PixelMapConfig config = configOf({stripAt(4, 0, 1)});
    config.host = "255.255.255.255";
    config.port = 46599;
    output.setConfig(config);
    output.setMode(PixelMode::Live);
    output.setTest(PixelTest::White);
    for (int i = 0; i < 10; ++i) {
        output.update(0.05, 20.0 + i * 0.05);
    }
    CHECK(output.stats().packets + output.stats().failedSends > 0);
    if (output.sending() && output.stats().packets == 0) {
        CHECK(output.stats().failedSends > 0);
    }
    output.setMode(PixelMode::Off);
}

void testOutputSequence() {
    UdpSocket receiver;
    std::string error;
    CHECK(receiver.open(46574, false, error));
    PixelOutput output;
    PixelMapConfig config = configOf({stripAt(10, 1, 1)});
    config.port = 46574;
    config.rate = 40;
    output.setConfig(config);
    output.setMode(PixelMode::Live);
    output.setTest(PixelTest::WireChase);
    std::vector<int> sequences;
    unsigned char buffer[2048];
    const auto pull = [&]() {
        for (;;) {
            const int size = receiver.receive(buffer, sizeof(buffer));
            if (size <= 0) {
                break;
            }
            if (size == 18 + 512) {
                sequences.push_back(buffer[12]);
            }
        }
    };
    double now = 500.0;
    for (int i = 0; i < 300; ++i) {
        output.update(0.05, now);
        now += 0.05;
        pull();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    pull();
    CHECK(output.stats().packets >= 280);
    CHECK(sequences.size() == output.stats().packets);
    bool zero = false;
    bool counted = true;
    bool wrapped = false;
    for (size_t i = 0; i < sequences.size(); ++i) {
        zero = zero || sequences[i] == 0;
        if (i > 0) {
            const int expected = sequences[i - 1] == 255 ? 1 : sequences[i - 1] + 1;
            counted = counted && sequences[i] == expected;
            wrapped = wrapped || (sequences[i - 1] == 255 && sequences[i] == 1);
        }
    }
    CHECK(!zero && counted && wrapped);
    output.setMode(PixelMode::Off);
}

void testOutputLatencyAndFaults() {
    UdpSocket receiver;
    std::string error;
    CHECK(receiver.open(46573, false, error));
    PixelOutput output;
    PixelMapConfig config = configOf({stripAt(4, 0, 1)});
    config.port = 46573;
    output.setConfig(config);
    output.setMode(PixelMode::Live);
    const Picture picture = flat(255, 255, 255);
    output.setSource(picture.source(), 99.9);
    output.update(0.1, 100.0);
    CHECK(near(output.stats().latencyMs, 100.0, 1.0));
    CHECK(output.stats().packets == 1);
    output.setSource(picture.source(), 100.0);
    output.update(0.1, 100.1);
    CHECK(output.stats().packets == 1 && output.stats().skipped == 1);
    output.update(0.1, 101.2);
    CHECK(output.stats().packets == 2);
    std::vector<std::vector<unsigned char>> packets;
    CHECK(drain(receiver, packets) == 2);
    output.stop();
    packets.clear();
    CHECK(drain(receiver, packets) == 2);

    PixelOutput broken;
    PixelMapConfig bad = configOf({stripAt(4, 0, 1)});
    bad.host = "not.an.address";
    broken.setConfig(bad);
    broken.setMode(PixelMode::Live);
    CHECK(!broken.sending());
    CHECK(!broken.error().empty());
    for (int i = 0; i < 10; ++i) {
        broken.update(0.05, 10.0 + i);
    }
    CHECK(broken.stats().packets == 0);
    bad.host = "127.0.0.1";
    bad.port = 46573;
    broken.setConfig(bad);
    CHECK(broken.sending() && broken.error().empty());
    broken.setMode(PixelMode::Off);
    CHECK(broken.error().empty());
}

void testSettingKey() {
    namespace fs = std::filesystem;
    const fs::path scratch = fs::temp_directory_path() / "nyrexvj_pixelmap_settings";
    std::error_code ec;
    fs::remove_all(scratch, ec);
    fs::create_directories(scratch);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", scratch.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", scratch.string().c_str(), 1);
#endif
    const auto readText = [&]() {
        std::ifstream in(scratch / "settings.json", std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    const auto loadWith = [&](const std::string& text) {
        std::ofstream out(scratch / "settings.json", std::ios::binary | std::ios::trunc);
        out << text;
        out.close();
        Settings result;
        loadSettings(result);
        return result;
    };
    const Settings defaults;
    CHECK(defaults.pixelMapMode == "off");
    CHECK(saveSettings(defaults));
    CHECK(!nlohmann::json::parse(readText()).contains("pixelMapMode"));
    Settings live;
    live.pixelMapMode = "live";
    CHECK(saveSettings(live));
    const nlohmann::json written = nlohmann::json::parse(readText());
    CHECK(written.contains("pixelMapMode") && written["pixelMapMode"] == "live");
    Settings loaded;
    CHECK(loadSettings(loaded));
    CHECK(loaded.pixelMapMode == "live");
    CHECK(loadWith("{}").pixelMapMode == "off");
    CHECK(loadWith("{\"pixelMapMode\": \"offline\"}").pixelMapMode == "offline");
    CHECK(loadWith("{\"pixelMapMode\": \"LIVE\"}").pixelMapMode == "off");
    CHECK(loadWith("{\"pixelMapMode\": 3}").pixelMapMode == "off");
    CHECK(loadWith("{\"pixelMapMode\": \"dry\"}").pixelMapMode == "off");
    CHECK(loadWith("{\"eventMode\": \"live\"}").pixelMapMode == "off");
    fs::remove_all(scratch, ec);
}

void testBenchmark(bool report) {
    PixelMapConfig config;
    for (int i = 0; i < 4; ++i) {
        PixelFixture panel = makePixelMatrix(64, 32);
        panel.universe = i * 13;
        panel.x = 0.25f * static_cast<float>(i);
        panel.w = 0.25f;
        config.fixtures.push_back(panel);
    }
    normalizePixelMap(config);
    const auto begin = std::chrono::steady_clock::now();
    PixelPlan plan;
    for (int i = 0; i < 20; ++i) {
        plan = compilePixelMap(config, kAspect);
    }
    const double compileMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count() / 20.0;
    CHECK(plan.pixels.size() == 8192 && !plan.hasErrors());

    Picture picture = flat(0, 0, 0, 256, 144);
    for (size_t i = 0; i < picture.rgba.size(); i += 4) {
        picture.rgba[i] = static_cast<std::uint8_t>((i / 4) % 251);
        picture.rgba[i + 1] = static_cast<std::uint8_t>((i / 4) % 241);
        picture.rgba[i + 2] = static_cast<std::uint8_t>((i / 4) % 239);
    }
    const PixelSource source = picture.source();
    std::vector<std::uint8_t> channels;
    PixelFrameStats stats;
    config.gamma = 2.2f;
    config.powerLimit = 0.5f;
    const int rounds = report ? 400 : 20;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < rounds; ++i) {
        composePixels(config, plan, &source, PixelTest::Off, 0.0, channels, nullptr, stats);
    }
    const double composeMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / rounds;
    CHECK(channels.size() == plan.bufferSize());
    CHECK(composeMicros < 50000.0);
    CHECK(compileMicros < 200000.0);
    PixelOutput idle;
    idle.setConfig(config);
    const int idleRounds = report ? 2000000 : 20000;
    const auto idleStart = std::chrono::steady_clock::now();
    for (int i = 0; i < idleRounds; ++i) {
        idle.update(0.016, 10.0 + i * 0.016);
    }
    const double idleNanos = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - idleStart).count() / idleRounds;
    CHECK(idle.stats().frames == 0 && idle.stats().packets == 0);
    if (report) {
        std::printf("pixels %zu universes %zu compile %.0f us compose %.0f us per frame, off %.1f ns per update\n", plan.pixels.size(), plan.universes.size(), compileMicros, composeMicros, idleNanos);
    }
}

}

int main(int argc, char** argv) {
    const bool bench = argc > 1 && std::strcmp(argv[1], "--bench") == 0;
    CHECK(nvj::dmxDipSwitches(1) == 1u && nvj::dmxDipSwitches(37) == 37u && nvj::dmxDipSwitches(511) == 511u && nvj::dmxDipSwitches(512) == 256u && nvj::dmxDipSwitches(0) == 0u);
    testLayoutOrder();
    testRotationAndFlips();
    testRectAndAngle();
    testPatch();
    testColorOrders();
    testLevels();
    testPowerLimit();
    testSampling();
    testTestPatterns();
    testLimits();
    testNormalize();
    testDmxConflicts();
    testJson();
    testJsonFuzz();
    testOutputOff();
    testOutputOffline();
    testOutputLive();
    testOutputBlackoutOnShrink();
    testOutputQuiet();
    testOutputClockClamp();
    testOutputFailedSends();
    testOutputSequence();
    testOutputLatencyAndFaults();
    testSettingKey();
    testBenchmark(bench);
    return testing::finish();
}
