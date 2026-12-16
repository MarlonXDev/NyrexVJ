#include "core/pixel_map.hpp"

#include "core/stage.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <unordered_map>

namespace nvj {

namespace {

constexpr float kPi = 3.14159265358979f;

float pixelLuma(float r, float g, float b, float w) {
    return std::clamp(0.2126f * r + 0.7152f * g + 0.0722f * b + w, 0.0f, 1.0f);
}

float finiteOr(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

float clampFinite(float value, float low, float high, float fallback) {
    return std::clamp(finiteOr(value, fallback), low, high);
}

std::string cutUtf8(const std::string& text, size_t limit) {
    if (text.size() <= limit) {
        return text;
    }
    size_t end = limit;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
        --end;
    }
    return text.substr(0, end);
}

float safeAspect(float aspect) {
    return clampFinite(aspect, 0.1f, 10.0f, 16.0f / 9.0f);
}

bool slotOf(const PixelFixture& fixture, int channels, int index, int k, int& universe, int& channel) {
    if (fixture.wrap == UniverseWrap::Continuous) {
        const long long absolute = static_cast<long long>(fixture.channel - 1) + static_cast<long long>(index) * channels + k;
        universe = fixture.universe + static_cast<int>(absolute / kPixelChannels);
        channel = static_cast<int>(absolute % kPixelChannels);
        return true;
    }
    const int first = (kPixelChannels - (fixture.channel - 1)) / channels;
    const int per = kPixelChannels / channels;
    if (index < first) {
        universe = fixture.universe;
        channel = (fixture.channel - 1) + index * channels + k;
    } else {
        const int j = index - first;
        universe = fixture.universe + 1 + j / per;
        channel = (j % per) * channels + k;
    }
    return true;
}

int lastUniverse(const PixelFixture& fixture, int channels, int count) {
    int universe = 0;
    int channel = 0;
    slotOf(fixture, channels, count - 1, channels - 1, universe, channel);
    return universe;
}

std::string fixtureLabel(const PixelFixture& fixture, size_t index) {
    return fixture.name.empty() ? "#" + std::to_string(index + 1) : fixture.name;
}

}

bool PixelPlan::hasErrors() const {
    return errorCount() > 0;
}

int PixelPlan::errorCount() const {
    return static_cast<int>(std::count_if(issues.begin(), issues.end(), [](const PixelIssue& issue) { return issue.error; }));
}

int PixelPlan::warningCount() const {
    return static_cast<int>(issues.size()) - errorCount();
}

int PixelPlan::universeIndex(int universe) const {
    const auto it = std::lower_bound(universes.begin(), universes.end(), universe);
    if (it == universes.end() || *it != universe) {
        return -1;
    }
    return static_cast<int>(it - universes.begin());
}

const char* pixelModeName(PixelMode mode) {
    switch (mode) {
    case PixelMode::Offline:
        return "offline";
    case PixelMode::Live:
        return "live";
    case PixelMode::Off:
        break;
    }
    return "off";
}

PixelMode pixelModeFromName(const std::string& name) {
    if (name == "offline") {
        return PixelMode::Offline;
    }
    if (name == "live") {
        return PixelMode::Live;
    }
    return PixelMode::Off;
}

int pixelOrderChannels(PixelOrder order) {
    return order == PixelOrder::RGBW || order == PixelOrder::GRBW ? 4 : 3;
}

const char* pixelOrderName(PixelOrder order) {
    static const char* const names[] = {"RGB", "RBG", "GRB", "GBR", "BRG", "BGR", "RGBW", "GRBW"};
    const int index = static_cast<int>(order);
    return index >= 0 && index < 8 ? names[index] : "RGB";
}

bool pixelOrderFromName(const std::string& name, PixelOrder& order) {
    for (int i = 0; i < 8; ++i) {
        if (name == pixelOrderName(static_cast<PixelOrder>(i))) {
            order = static_cast<PixelOrder>(i);
            return true;
        }
    }
    return false;
}

const char* pixelTestName(PixelTest test) {
    static const char* const names[kPixelTestCount] = {"off", "white", "red", "green", "blue", "wire-chase", "wire-ramp", "first-pixels", "bars", "corners", "moving-bar"};
    const int index = static_cast<int>(test);
    return index >= 0 && index < kPixelTestCount ? names[index] : "off";
}

bool pixelTestIsWire(PixelTest test) {
    switch (test) {
    case PixelTest::White:
    case PixelTest::Red:
    case PixelTest::Green:
    case PixelTest::Blue:
    case PixelTest::WireChase:
    case PixelTest::WireRamp:
    case PixelTest::FirstPixels:
        return true;
    default:
        return false;
    }
}

bool pixelTestIsPicture(PixelTest test) {
    return test == PixelTest::Bars || test == PixelTest::Corners || test == PixelTest::MovingBar;
}

void normalizePixelFixture(PixelFixture& f) {
    f.name = cutUtf8(f.name, kPixelMaxNameLength);
    f.personality = cutUtf8(f.personality, kPersonalityMaxNameLength);
    f.group = std::clamp(f.group, 0, kPixelGroups);
    if (f.kind == FixtureKind::Matrix) {
        f.columns = std::clamp(f.columns, 1, kPixelMaxSide);
        f.rows = std::clamp(f.rows, 1, kPixelMaxSide);
        if (f.columns * f.rows > kPixelMaxPerFixture) {
            f.rows = std::max(1, kPixelMaxPerFixture / f.columns);
        }
        f.points.clear();
    } else if (f.kind == FixtureKind::Strip) {
        f.columns = std::clamp(f.columns, 1, kPixelMaxPerFixture);
        f.rows = 1;
        f.axis = WireAxis::Rows;
        f.serpentine = false;
        f.rotation = 0;
        f.points.clear();
    } else {
        if (f.points.size() > static_cast<size_t>(kPixelMaxPerFixture)) {
            f.points.resize(kPixelMaxPerFixture);
        }
        for (PixelPoint& point : f.points) {
            point.x = clampFinite(point.x, -2.0f, 3.0f, 0.0f);
            point.y = clampFinite(point.y, -2.0f, 3.0f, 0.0f);
        }
        f.columns = std::max<int>(1, static_cast<int>(f.points.size()));
        f.rows = 1;
    }
    const int turns = static_cast<int>(std::lround(static_cast<double>(f.rotation) / 90.0));
    f.rotation = (((turns % 4) + 4) % 4) * 90;
    f.x = clampFinite(f.x, -2.0f, 3.0f, 0.0f);
    f.y = clampFinite(f.y, -2.0f, 3.0f, 0.0f);
    f.w = clampFinite(f.w, 0.001f, 5.0f, 1.0f);
    f.h = clampFinite(f.h, 0.001f, 5.0f, 1.0f);
    f.angle = clampFinite(f.angle, -360.0f, 360.0f, 0.0f);
    f.universe = std::clamp(f.universe, 0, kPixelMaxArtnetUniverse);
    f.channel = std::clamp(f.channel, 1, kPixelChannels);
    f.brightness = clampFinite(f.brightness, 0.0f, 1.0f, 1.0f);
}

void normalizePixelMap(PixelMapConfig& config) {
    config.host = cutUtf8(config.host, 64);
    if (config.host.empty()) {
        config.host = "127.0.0.1";
    }
    config.port = std::clamp(config.port, 1, 65535);
    config.rate = std::clamp(config.rate, 1, kPixelMaxRate);
    config.master = clampFinite(config.master, 0.0f, 1.0f, 1.0f);
    config.maxLevel = clampFinite(config.maxLevel, kPixelMinLimit, 1.0f, 1.0f);
    config.powerLimit = clampFinite(config.powerLimit, kPixelMinLimit, 1.0f, 1.0f);
    config.gamma = clampFinite(config.gamma, 1.0f, 3.0f, 1.0f);
    config.sampleWidth = std::clamp(config.sampleWidth, kPixelMinSampleWidth, kPixelMaxSampleWidth);
    for (float& level : config.groups) {
        level = clampFinite(level, 0.0f, 1.0f, 1.0f);
    }
    if (config.fixtures.size() > kPixelMaxFixtures) {
        config.fixtures.resize(kPixelMaxFixtures);
    }
    for (PixelFixture& fixture : config.fixtures) {
        normalizePixelFixture(fixture);
    }
    std::vector<Personality> kept;
    for (Personality& personality : config.personalities) {
        normalizePersonality(personality);
        std::string why;
        const bool repeated = std::any_of(kept.begin(), kept.end(), [&](const Personality& other) { return other.name == personality.name; });
        if (kept.size() < kPersonalityMaxPerMap && !repeated && !isBuiltinPersonalityName(personality.name) && personalityValid(personality, why)) {
            kept.push_back(personality);
        }
    }
    config.personalities = std::move(kept);
}

const Personality* resolvePersonality(const PixelMapConfig& config, const PixelFixture& fixture) {
    if (fixture.personality.empty()) {
        return findBuiltinPersonality(pixelOrderName(fixture.order));
    }
    for (const Personality& personality : config.personalities) {
        if (personality.name == fixture.personality) {
            return &personality;
        }
    }
    return findBuiltinPersonality(fixture.personality);
}

bool pixelPersonalityInUse(const PixelMapConfig& config, const std::string& name) {
    return std::any_of(config.fixtures.begin(), config.fixtures.end(), [&](const PixelFixture& fixture) { return fixture.personality == name; });
}

bool addMapPersonality(PixelMapConfig& config, const Personality& source) {
    Personality personality = source;
    normalizePersonality(personality);
    std::string why;
    if (!personalityValid(personality, why) || isBuiltinPersonalityName(personality.name)) {
        return false;
    }
    for (const Personality& existing : config.personalities) {
        if (existing.name == personality.name) {
            return existing == personality;
        }
    }
    if (config.personalities.size() >= kPersonalityMaxPerMap) {
        return false;
    }
    config.personalities.push_back(std::move(personality));
    return true;
}

PixelFixture makePixelMatrix(int columns, int rows) {
    PixelFixture fixture;
    fixture.name = "Matrix";
    fixture.kind = FixtureKind::Matrix;
    fixture.columns = columns;
    fixture.rows = rows;
    fixture.serpentine = true;
    normalizePixelFixture(fixture);
    return fixture;
}

PixelFixture makePixelStrip(int count) {
    PixelFixture fixture;
    fixture.name = "Strip";
    fixture.kind = FixtureKind::Strip;
    fixture.columns = count;
    fixture.y = 0.45f;
    fixture.h = 0.1f;
    normalizePixelFixture(fixture);
    return fixture;
}

PixelFixture makePixelRing(int count) {
    PixelFixture fixture;
    fixture.name = "Ring";
    fixture.kind = FixtureKind::Points;
    count = std::clamp(count, 1, kPixelMaxPerFixture);
    for (int i = 0; i < count; ++i) {
        const float angle = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(count);
        PixelPoint point;
        point.x = 0.5f + 0.4f * (9.0f / 16.0f) * std::cos(angle);
        point.y = 0.5f + 0.4f * std::sin(angle);
        fixture.points.push_back(point);
    }
    normalizePixelFixture(fixture);
    return fixture;
}

int pixelNextUniverse(const PixelMapConfig& config) {
    int next = 0;
    for (const PixelFixture& source : config.fixtures) {
        PixelFixture fixture = source;
        normalizePixelFixture(fixture);
        const int count = fixture.kind == FixtureKind::Points ? static_cast<int>(fixture.points.size()) : (fixture.kind == FixtureKind::Strip ? fixture.columns : fixture.columns * fixture.rows);
        if (count <= 0) {
            continue;
        }
        const Personality* personality = resolvePersonality(config, fixture);
        const int channels = personality != nullptr ? static_cast<int>(personality->channels.size()) : pixelOrderChannels(fixture.order);
        next = std::max(next, lastUniverse(fixture, channels, count) + 1);
    }
    return std::min(next, kPixelMaxArtnetUniverse);
}

namespace {

void wireCell(const PixelFixture& f, int i, int& column, int& row) {
    const bool byRows = f.axis == WireAxis::Rows;
    const int lineLength = byRows ? f.columns : f.rows;
    const bool right = f.start == StartCorner::TopRight || f.start == StartCorner::BottomRight;
    const bool bottom = f.start == StartCorner::BottomLeft || f.start == StartCorner::BottomRight;
    const int line = i / lineLength;
    int pos = i % lineLength;
    if (f.serpentine && (line % 2) == 1) {
        pos = lineLength - 1 - pos;
    }
    column = byRows ? pos : line;
    row = byRows ? line : pos;
    if (right) {
        column = f.columns - 1 - column;
    }
    if (bottom) {
        row = f.rows - 1 - row;
    }
}

}

std::vector<PixelPoint> pixelWirePositions(const PixelFixture& source, float aspectIn) {
    PixelFixture f = source;
    normalizePixelFixture(f);
    std::vector<PixelPoint> out;
    if (f.kind == FixtureKind::Points) {
        return f.points;
    }
    const float aspect = safeAspect(aspectIn);
    const int columns = f.columns;
    const int rows = f.rows;
    const int count = columns * rows;
    const float cx = f.x + f.w * 0.5f;
    const float cy = f.y + f.h * 0.5f;
    const float radians = f.angle * kPi / 180.0f;
    const float cs = std::cos(radians);
    const float sn = std::sin(radians);
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        int column = 0;
        int row = 0;
        wireCell(f, i, column, row);
        const float pu = (static_cast<float>(column) + 0.5f) / static_cast<float>(columns);
        const float pv = (static_cast<float>(row) + 0.5f) / static_cast<float>(rows);
        float ru = pu;
        float rv = pv;
        if (f.rotation == 90) {
            ru = 1.0f - pv;
            rv = pu;
        } else if (f.rotation == 180) {
            ru = 1.0f - pu;
            rv = 1.0f - pv;
        } else if (f.rotation == 270) {
            ru = pv;
            rv = 1.0f - pu;
        }
        if (f.flipX) {
            ru = 1.0f - ru;
        }
        if (f.flipY) {
            rv = 1.0f - rv;
        }
        const float dx = (ru - 0.5f) * f.w * aspect;
        const float dy = (rv - 0.5f) * f.h;
        const float rx = dx * cs - dy * sn;
        const float ry = dx * sn + dy * cs;
        PixelPoint point;
        point.x = cx + rx / aspect;
        point.y = cy + ry;
        out.push_back(point);
    }
    return out;
}

std::vector<PixelPoint> pixelPanelPositions(const PixelFixture& source) {
    PixelFixture f = source;
    normalizePixelFixture(f);
    std::vector<PixelPoint> out;
    if (f.kind == FixtureKind::Points) {
        if (f.points.empty()) {
            return out;
        }
        float minX = f.points[0].x;
        float maxX = minX;
        float minY = f.points[0].y;
        float maxY = minY;
        for (const PixelPoint& point : f.points) {
            minX = std::min(minX, point.x);
            maxX = std::max(maxX, point.x);
            minY = std::min(minY, point.y);
            maxY = std::max(maxY, point.y);
        }
        const float spanX = maxX - minX;
        const float spanY = maxY - minY;
        out.reserve(f.points.size());
        for (const PixelPoint& point : f.points) {
            PixelPoint panel;
            panel.x = spanX > 1e-6f ? (point.x - minX) / spanX : 0.5f;
            panel.y = spanY > 1e-6f ? (point.y - minY) / spanY : 0.5f;
            out.push_back(panel);
        }
        return out;
    }
    const int count = f.columns * f.rows;
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        int column = 0;
        int row = 0;
        wireCell(f, i, column, row);
        PixelPoint panel;
        panel.x = (static_cast<float>(column) + 0.5f) / static_cast<float>(f.columns);
        panel.y = (static_cast<float>(row) + 0.5f) / static_cast<float>(f.rows);
        out.push_back(panel);
    }
    return out;
}

PixelPlan compilePixelMap(const PixelMapConfig& input, float aspect) {
    PixelMapConfig config = input;
    normalizePixelMap(config);
    PixelPlan plan;
    std::unordered_map<std::int64_t, int> owner;
    std::set<std::pair<int, int>> reported;
    std::set<int> universes;
    int total = 0;

    auto fail = [&plan](int fixture, const char* text, const std::string& detail) {
        PixelIssue issue;
        issue.error = true;
        issue.fixture = fixture;
        issue.text = text;
        issue.detail = detail;
        plan.issues.push_back(issue);
    };
    auto warn = [&plan](int fixture, const char* text, const std::string& detail) {
        PixelIssue issue;
        issue.error = false;
        issue.fixture = fixture;
        issue.text = text;
        issue.detail = detail;
        plan.issues.push_back(issue);
    };

    for (size_t fi = 0; fi < config.fixtures.size(); ++fi) {
        const PixelFixture& f = config.fixtures[fi];
        if (!f.enabled) {
            continue;
        }
        const std::string label = fixtureLabel(f, fi);
        const std::vector<PixelPoint> positions = pixelWirePositions(f, aspect);
        const int count = static_cast<int>(positions.size());
        if (count == 0) {
            warn(static_cast<int>(fi), "This fixture has no pixels: ", label);
            continue;
        }
        if (total + count > kPixelMaxTotal) {
            fail(static_cast<int>(fi), "Too many pixels in total: ", label);
            continue;
        }
        const Personality* personality = resolvePersonality(config, f);
        if (personality == nullptr) {
            fail(static_cast<int>(fi), "This fixture uses a type that does not exist: ", label + " (" + f.personality + ")");
            continue;
        }
        const int channels = static_cast<int>(personality->channels.size());
        const PersonalityShape shape = personalityShape(*personality);
        const int last = lastUniverse(f, channels, count);
        if (last > kPixelMaxArtnetUniverse) {
            fail(static_cast<int>(fi), "The patch runs past the last Art-Net universe: ", label);
            continue;
        }
        int added = 0;
        for (int u = f.universe; u <= last; ++u) {
            if (universes.count(u) == 0) {
                ++added;
            }
        }
        if (static_cast<int>(universes.size()) + added > kPixelMaxUniverses) {
            fail(static_cast<int>(fi), "Too many universes: ", label);
            continue;
        }
        if (f.wrap == UniverseWrap::WholePixels && (kPixelChannels - (f.channel - 1)) / channels == 0) {
            warn(static_cast<int>(fi), "No pixel fits behind that channel, the pixels start in the next universe: ", label);
        }

        PixelFixturePlan entry;
        entry.fixture = static_cast<int>(fi);
        entry.first = static_cast<int>(plan.pixels.size());
        entry.count = count;
        entry.group = f.group;
        entry.channels = channels;
        entry.colour = shape.colour;
        entry.white = shape.white;
        entry.intensity = shape.intensity;
        entry.profile = personality->channels;
        entry.gamma = personality->gamma;
        entry.brightness = f.brightness;
        for (int i = 0; i < count; ++i) {
            PixelCompiled pixel;
            pixel.u = positions[static_cast<size_t>(i)].x;
            pixel.v = positions[static_cast<size_t>(i)].y;
            for (int k = 0; k < channels; ++k) {
                int universe = 0;
                int channel = 0;
                slotOf(f, channels, i, k, universe, channel);
                pixel.slot[static_cast<size_t>(k)] = (static_cast<std::uint32_t>(universe) << 9) | static_cast<std::uint32_t>(channel);
                const std::int64_t key = static_cast<std::int64_t>(universe) * kPixelChannels + channel;
                const auto found = owner.find(key);
                if (found == owner.end()) {
                    owner.emplace(key, static_cast<int>(fi));
                } else if (found->second != static_cast<int>(fi)) {
                    const std::pair<int, int> pair(found->second, static_cast<int>(fi));
                    if (reported.insert(pair).second) {
                        const PixelFixture& other = config.fixtures[static_cast<size_t>(found->second)];
                        warn(static_cast<int>(fi), "Writes channels that another fixture already uses: ", fixtureLabel(other, static_cast<size_t>(found->second)) + " / " + label);
                    }
                }
            }
            plan.pixels.push_back(pixel);
        }
        for (int u = f.universe; u <= last; ++u) {
            universes.insert(u);
        }
        total += count;
        plan.channelCount += count * channels;
        plan.fixtures.push_back(entry);
    }

    plan.universes.assign(universes.begin(), universes.end());
    for (PixelCompiled& pixel : plan.pixels) {
        for (std::uint32_t& slot : pixel.slot) {
            const int universe = static_cast<int>(slot >> 9);
            const int channel = static_cast<int>(slot & 511u);
            const int index = plan.universeIndex(universe);
            slot = static_cast<std::uint32_t>(std::max(index, 0) * kPixelChannels + channel);
        }
    }
    return plan;
}

int pixelEffectiveRate(const PixelMapConfig& config, int universes) {
    int rate = std::clamp(config.rate, 1, kPixelMaxRate);
    if (universes > 0) {
        rate = std::min(rate, std::max(1, kPixelMaxPacketsPerSecond / universes));
    }
    return std::max(1, rate);
}

std::vector<std::string> pixelDmxConflicts(const PixelPlan& plan, const PixelMapConfig& config, const DmxConfig& dmx) {
    std::vector<std::string> out;
    if (!dmx.artnetEnabled || dmx.artnetHost != config.host || dmx.artnetPort != config.port) {
        return out;
    }
    std::set<int> lanes;
    for (const DmxLane& lane : dmx.lanes) {
        lanes.insert(artnetUniverse(dmx, std::clamp(lane.universe, 1, kDmxUniverses) - 1));
    }
    for (const int universe : plan.universes) {
        if (lanes.count(universe) > 0) {
            out.push_back(std::to_string(universe));
        }
    }
    return out;
}

void fillPixelTestPicture(PixelTest test, double clock, int width, int height, std::vector<std::uint8_t>& rgba) {
    width = std::max(width, 1);
    height = std::max(height, 1);
    rgba.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 0);
    auto put = [&](int x, int y, int r, int g, int b) {
        std::uint8_t* p = &rgba[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u];
        p[0] = static_cast<std::uint8_t>(r);
        p[1] = static_cast<std::uint8_t>(g);
        p[2] = static_cast<std::uint8_t>(b);
        p[3] = 255;
    };
    static const int bars[8][3] = {{255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0}, {255, 0, 255}, {255, 0, 0}, {0, 0, 255}, {0, 0, 0}};
    const double travel = clock * 0.25;
    const double position = travel - std::floor(travel);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const double fx = (static_cast<double>(x) + 0.5) / width;
            const double fy = (static_cast<double>(y) + 0.5) / height;
            int r = 0;
            int g = 0;
            int b = 0;
            if (test == PixelTest::Bars) {
                if (fy < 0.75) {
                    const int bar = std::min(7, static_cast<int>(fx * 8.0));
                    r = bars[bar][0];
                    g = bars[bar][1];
                    b = bars[bar][2];
                } else {
                    r = g = b = static_cast<int>(std::lround(fx * 255.0));
                }
            } else if (test == PixelTest::Corners) {
                const bool left = fx < 0.25;
                const bool right = fx > 0.75;
                const bool top = fy < 0.25;
                const bool bottom = fy > 0.75;
                if (left && top) {
                    r = 255;
                } else if (right && top) {
                    g = 255;
                } else if (left && bottom) {
                    b = 255;
                } else if (right && bottom) {
                    r = g = b = 255;
                } else if (std::fabs(fx - 0.5) < 0.05 && std::fabs(fy - 0.5) < 0.05) {
                    r = g = b = 160;
                }
            } else if (test == PixelTest::MovingBar) {
                if (std::fabs(fx - position) < 0.06) {
                    r = g = b = 255;
                }
            }
            put(x, y, r, g, b);
        }
    }
}

void samplePixelSource(const PixelSource& source, float u, float v, float& r, float& g, float& b) {
    r = g = b = 0.0f;
    if (source.rgba == nullptr || source.width <= 0 || source.height <= 0) {
        return;
    }
    u = clampFinite(u, 0.0f, 1.0f, 0.0f);
    v = clampFinite(v, 0.0f, 1.0f, 0.0f);
    const float fx = u * static_cast<float>(source.width) - 0.5f;
    const float fy = (source.bottomUp ? 1.0f - v : v) * static_cast<float>(source.height) - 0.5f;
    const float flx = std::floor(fx);
    const float fly = std::floor(fy);
    const float tx = fx - flx;
    const float ty = fy - fly;
    const int x0 = std::clamp(static_cast<int>(flx), 0, source.width - 1);
    const int y0 = std::clamp(static_cast<int>(fly), 0, source.height - 1);
    const int x1 = std::clamp(static_cast<int>(flx) + 1, 0, source.width - 1);
    const int y1 = std::clamp(static_cast<int>(fly) + 1, 0, source.height - 1);
    const auto at = [&source](int x, int y) { return source.rgba + (static_cast<size_t>(y) * static_cast<size_t>(source.width) + static_cast<size_t>(x)) * 4u; };
    const std::uint8_t* a = at(x0, y0);
    const std::uint8_t* c = at(x1, y0);
    const std::uint8_t* d = at(x0, y1);
    const std::uint8_t* e = at(x1, y1);
    float out[3];
    for (int k = 0; k < 3; ++k) {
        const float top = static_cast<float>(a[k]) + (static_cast<float>(c[k]) - static_cast<float>(a[k])) * tx;
        const float low = static_cast<float>(d[k]) + (static_cast<float>(e[k]) - static_cast<float>(d[k])) * tx;
        out[k] = (top + (low - top) * ty) * (1.0f / 255.0f);
    }
    r = out[0];
    g = out[1];
    b = out[2];
}

namespace {

void wireColor(PixelTest test, int index, int count, double clock, float& r, float& g, float& b) {
    r = g = b = 0.0f;
    switch (test) {
    case PixelTest::White:
        r = g = b = 1.0f;
        break;
    case PixelTest::Red:
        r = 1.0f;
        break;
    case PixelTest::Green:
        g = 1.0f;
        break;
    case PixelTest::Blue:
        b = 1.0f;
        break;
    case PixelTest::WireChase: {
        const double speed = std::max(24.0, static_cast<double>(count) / 4.0);
        const long long head = static_cast<long long>(std::floor(std::max(clock, 0.0) * speed)) % std::max(count, 1);
        if (index == head) {
            r = g = b = 1.0f;
        }
        break;
    }
    case PixelTest::WireRamp:
        r = g = b = count > 1 ? static_cast<float>(index) / static_cast<float>(count - 1) : 1.0f;
        break;
    case PixelTest::FirstPixels:
        if (index == 0) {
            r = g = b = 1.0f;
        } else if (index == 1) {
            r = 1.0f;
        } else if (index == 2) {
            g = 1.0f;
        } else if (index == 3) {
            b = 1.0f;
        } else if (index == count - 1) {
            r = g = 1.0f;
        }
        break;
    default:
        break;
    }
}

}

void composePixels(const PixelMapConfig& config, const PixelPlan& plan, const PixelSource* source, PixelTest test, double clock, std::vector<std::uint8_t>& channels, std::vector<PixelDot>* dots, PixelFrameStats& stats) {
    channels.assign(plan.bufferSize(), 0);
    if (dots != nullptr) {
        dots->clear();
        dots->reserve(plan.pixels.size());
    }
    stats = PixelFrameStats{};
    if (plan.pixels.empty()) {
        return;
    }
    const bool wire = pixelTestIsWire(test);
    const float gamma = clampFinite(config.gamma, 1.0f, 3.0f, 1.0f);
    const bool curve = gamma > 1.0001f;
    float lut[256];
    if (curve) {
        for (int i = 0; i < 256; ++i) {
            lut[i] = std::pow(static_cast<float>(i) / 255.0f, gamma);
        }
    }
    const float master = clampFinite(config.master, 0.0f, 1.0f, 1.0f);
    const float maxLevel = clampFinite(config.maxLevel, kPixelMinLimit, 1.0f, 1.0f);
    const float powerLimit = clampFinite(config.powerLimit, kPixelMinLimit, 1.0f, 1.0f);

    static thread_local std::vector<float> scratch;
    scratch.assign(plan.pixels.size() * 4u, 0.0f);
    double sum = 0.0;
    double powerChannels = 0.0;
    for (const PixelFixturePlan& fixture : plan.fixtures) {
        float level = master * fixture.brightness;
        if (fixture.group >= 1 && fixture.group <= kPixelGroups) {
            level *= clampFinite(config.groups[static_cast<size_t>(fixture.group - 1)], 0.0f, 1.0f, 1.0f);
        }
        for (int i = 0; i < fixture.count; ++i) {
            const size_t index = static_cast<size_t>(fixture.first + i);
            const PixelCompiled& pixel = plan.pixels[index];
            float r = 0.0f;
            float g = 0.0f;
            float b = 0.0f;
            if (wire) {
                wireColor(test, i, fixture.count, clock, r, g, b);
            } else if (source != nullptr) {
                samplePixelSource(*source, pixel.u, pixel.v, r, g, b);
            }
            if (curve) {
                r = lut[std::clamp(static_cast<int>(std::lround(r * 255.0f)), 0, 255)];
                g = lut[std::clamp(static_cast<int>(std::lround(g * 255.0f)), 0, 255)];
                b = lut[std::clamp(static_cast<int>(std::lround(b * 255.0f)), 0, 255)];
            }
            r = std::min(r * level, maxLevel);
            g = std::min(g * level, maxLevel);
            b = std::min(b * level, maxLevel);
            float w = 0.0f;
            if (fixture.white && config.extractWhite) {
                w = std::min({r, g, b});
                r -= w;
                g -= w;
                b -= w;
            }
            float* out = &scratch[index * 4u];
            out[0] = r;
            out[1] = g;
            out[2] = b;
            out[3] = w;
            if (fixture.colour > 0) {
                sum += static_cast<double>(r) + g + b + w;
                powerChannels += fixture.colour;
            } else {
                sum += pixelLuma(r, g, b, w);
                powerChannels += 1.0;
            }
        }
    }

    const double fullScale = std::max(powerChannels, 1.0);
    const float fraction = static_cast<float>(sum / fullScale);
    float scale = 1.0f;
    if (powerLimit < 1.0f && fraction > powerLimit) {
        scale = powerLimit / fraction;
    }
    stats.powerScale = scale;
    stats.level = fraction * scale;

    for (const PixelFixturePlan& fixture : plan.fixtures) {
        for (int i = 0; i < fixture.count; ++i) {
            const size_t index = static_cast<size_t>(fixture.first + i);
            const PixelCompiled& pixel = plan.pixels[index];
            const float* in = &scratch[index * 4u];
            const float brightest = fixture.colour > 0 ? std::max({in[0], in[1], in[2], in[3]}) : pixelLuma(in[0], in[1], in[2], in[3]);
            const float norm = fixture.intensity && brightest > 1e-6f ? 1.0f / brightest : 1.0f;
            const float colourScale = fixture.intensity ? norm : scale;
            bool any = false;
            for (int k = 0; k < fixture.channels; ++k) {
                const PersonalityChannel& entry = fixture.profile[static_cast<size_t>(k)];
                float value = 0.0f;
                switch (entry.role) {
                case ChannelRole::Red:
                    value = in[0] * colourScale;
                    break;
                case ChannelRole::Green:
                    value = in[1] * colourScale;
                    break;
                case ChannelRole::Blue:
                    value = in[2] * colourScale;
                    break;
                case ChannelRole::White:
                    value = in[3] * colourScale;
                    break;
                case ChannelRole::Intensity:
                    value = brightest * scale;
                    break;
                case ChannelRole::Fixed:
                    value = static_cast<float>(entry.value) / 255.0f;
                    break;
                case ChannelRole::Off:
                    break;
                case ChannelRole::Cyan:
                    value = 1.0f - std::clamp(in[0] * colourScale, 0.0f, 1.0f);
                    break;
                case ChannelRole::Magenta:
                    value = 1.0f - std::clamp(in[1] * colourScale, 0.0f, 1.0f);
                    break;
                case ChannelRole::Yellow:
                    value = 1.0f - std::clamp(in[2] * colourScale, 0.0f, 1.0f);
                    break;
                case ChannelRole::Amber:
                    value = std::min(in[0], in[1] * 2.0f) * colourScale;
                    break;
                case ChannelRole::Luminance:
                    value = pixelLuma(in[0], in[1], in[2], in[3]) * scale;
                    break;
                }
                if (fixture.gamma != 1.0f && entry.role != ChannelRole::Fixed && entry.role != ChannelRole::Off) {
                    value = std::pow(std::clamp(value, 0.0f, 1.0f), fixture.gamma);
                }
                const int byte = std::clamp(static_cast<int>(std::lround(value * 255.0f)), 0, 255);
                channels[pixel.slot[static_cast<size_t>(k)]] = static_cast<std::uint8_t>(byte);
                if (entry.role != ChannelRole::Fixed && entry.role != ChannelRole::Off) {
                    stats.peak = std::max(stats.peak, byte);
                    any = any || byte > 0;
                }
            }
            if (any) {
                ++stats.lit;
            }
            if (dots != nullptr) {
                PixelDot dot;
                dot.u = pixel.u;
                dot.v = pixel.v;
                dot.r = static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround((in[0] + in[3]) * scale * 255.0f)), 0, 255));
                dot.g = static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround((in[1] + in[3]) * scale * 255.0f)), 0, 255));
                dot.b = static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround((in[2] + in[3]) * scale * 255.0f)), 0, 255));
                dot.fixture = static_cast<std::uint8_t>(std::min(fixture.fixture, 255));
                dots->push_back(dot);
            }
        }
    }
}

unsigned dmxDipSwitches(int address) {
    if (address < 1 || address > 511) {
        return address == 512 ? 0x100u : 0u;
    }
    return static_cast<unsigned>(address) & 0x1FFu;
}

}
