#include "check.hpp"

#include "core/fixture_library.hpp"
#include "core/log.hpp"
#include "core/pixel_edit.hpp"
#include "core/pixel_map.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

namespace {

using namespace nvj;
namespace fs = std::filesystem;

constexpr float kAspect = 16.0f / 9.0f;

bool near(double a, double b, double tolerance = 0.0005) {
    return std::fabs(a - b) <= tolerance;
}

bool closeByte(int a, int b, int tolerance = 1) {
    return std::abs(a - b) <= tolerance;
}

struct Picture {
    int width = 8;
    int height = 8;
    std::vector<std::uint8_t> rgba;

    PixelSource source() const {
        PixelSource out;
        out.width = width;
        out.height = height;
        out.rgba = rgba.data();
        out.bottomUp = false;
        return out;
    }
};

Picture flat(int r, int g, int b) {
    Picture picture;
    picture.rgba.resize(static_cast<size_t>(picture.width) * static_cast<size_t>(picture.height) * 4u);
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

Result run(const PixelMapConfig& input, const PixelSource* source) {
    PixelMapConfig config = input;
    normalizePixelMap(config);
    Result result;
    result.plan = compilePixelMap(config, kAspect);
    composePixels(config, result.plan, source, PixelTest::Off, 0.0, result.channels, &result.dots, result.stats);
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

PixelMapConfig stripConfig(const std::string& personality, int count = 2) {
    PixelMapConfig config;
    PixelFixture fixture = makePixelStrip(count);
    fixture.x = 0.0f;
    fixture.y = 0.0f;
    fixture.w = 1.0f;
    fixture.h = 1.0f;
    assignPersonality(fixture, personality);
    config.fixtures.push_back(fixture);
    return config;
}

Personality custom(const std::string& name, std::vector<PersonalityChannel> channels) {
    Personality personality;
    personality.name = name;
    personality.channels = std::move(channels);
    return personality;
}

PersonalityChannel role(ChannelRole value, int fixedValue = 0) {
    PersonalityChannel entry;
    entry.role = value;
    entry.value = fixedValue;
    return entry;
}

void testBuiltins() {
    const std::vector<Personality>& list = builtinPersonalities();
    CHECK(list.size() == 12);
    for (size_t i = 0; i < list.size(); ++i) {
        std::string why;
        CHECK(personalityValid(list[i], why));
        CHECK(isBuiltinPersonalityName(list[i].name));
        for (size_t j = i + 1; j < list.size(); ++j) {
            CHECK(list[i].name != list[j].name);
        }
    }
    for (int i = 0; i < 8; ++i) {
        const PixelOrder order = static_cast<PixelOrder>(i);
        const Personality* personality = findBuiltinPersonality(pixelOrderName(order));
        CHECK(personality != nullptr);
        CHECK(personality != nullptr && static_cast<int>(personality->channels.size()) == pixelOrderChannels(order));
    }
    CHECK(findBuiltinPersonality("Dimmer RGB") != nullptr);
    CHECK(findBuiltinPersonality("Nothing") == nullptr);

    const PersonalityShape rgbw = personalityShape(*findBuiltinPersonality("RGBW Dimmer"));
    CHECK(rgbw.colour == 4 && rgbw.white && rgbw.intensity);
    const PersonalityShape dimmer = personalityShape(*findBuiltinPersonality("Dimmer"));
    CHECK(dimmer.colour == 0 && !dimmer.white && dimmer.intensity);
}

void testValidation() {
    std::string why;
    CHECK(personalityNameValid("Par 12"));
    CHECK(!personalityNameValid(""));
    CHECK(!personalityNameValid(" Par"));
    CHECK(!personalityNameValid("Par "));
    CHECK(!personalityNameValid(std::string("a\nb")));
    CHECK(!personalityNameValid(std::string(49, 'x')));
    CHECK(personalityNameValid(std::string(48, 'x')));

    CHECK(personalityValid(custom("Par", {role(ChannelRole::Red), role(ChannelRole::Green)}), why));
    CHECK(!personalityValid(custom("Par", {}), why));
    CHECK(!personalityValid(custom("Par", {role(ChannelRole::Fixed, 5), role(ChannelRole::Off)}), why));
    CHECK(!personalityValid(custom("", {role(ChannelRole::Red)}), why));
    CHECK(!personalityValid(custom("Par", std::vector<PersonalityChannel>(17, role(ChannelRole::Red))), why));
    CHECK(personalityValid(custom("Par", std::vector<PersonalityChannel>(16, role(ChannelRole::Red))), why));
    CHECK(!personalityValid(custom("Par", {role(ChannelRole::Red), role(ChannelRole::Fixed, 300)}), why));

    CHECK(personalityValid(custom("Cmy", {role(ChannelRole::Cyan), role(ChannelRole::Magenta), role(ChannelRole::Yellow)}), why));
    CHECK(personalityValid(custom("Lum", {role(ChannelRole::Luminance)}), why));
    {
        Personality cmy = custom("Cmy", {role(ChannelRole::Cyan), role(ChannelRole::Amber), role(ChannelRole::Luminance)});
        cmy.gamma = 2.0f;
        Personality back;
        CHECK(personalityFromJson(personalityToJson(cmy), back) && back.gamma == 2.0f && back.channels[1].role == ChannelRole::Amber);
        Personality wild = cmy;
        wild.gamma = 99.0f;
        normalizePersonality(wild);
        CHECK(wild.gamma == kMaxFixtureGamma);
        ChannelRole parsed = ChannelRole::Off;
        CHECK(channelRoleFromName("magenta", parsed) && parsed == ChannelRole::Magenta);
    }
    Personality dirty = custom("  Par\tone  ", {role(ChannelRole::Red, 77), role(ChannelRole::Fixed, 300)});
    normalizePersonality(dirty);
    CHECK(dirty.name == "Par one");
    CHECK(dirty.channels[0].value == 0);
    CHECK(dirty.channels[1].value == 255);

    Personality longName = custom(std::string(60, 'a'), {role(ChannelRole::Red)});
    normalizePersonality(longName);
    CHECK(longName.name.size() == kPersonalityMaxNameLength);

    Personality multibyte = custom(std::string(47, 'a') + "\xC3\xA4\xC3\xA4", {role(ChannelRole::Red)});
    normalizePersonality(multibyte);
    CHECK(multibyte.name.size() <= kPersonalityMaxNameLength);
    CHECK(multibyte.name.size() == 47);

    CHECK(uniquePersonalityName({}, "Par") == "Par");
    CHECK(uniquePersonalityName({custom("Par", {role(ChannelRole::Red)})}, "Par") == "Par 2");
    CHECK(uniquePersonalityName({}, "RGB") == "RGB 2");
    CHECK(uniquePersonalityName({}, "  ") == "Fixture");

    ChannelRole parsed = ChannelRole::Off;
    CHECK(channelRoleFromName("white", parsed) && parsed == ChannelRole::White);
    CHECK(!channelRoleFromName("pink", parsed));
    for (int i = 0; i < kChannelRoleCount; ++i) {
        ChannelRole back = ChannelRole::Red;
        CHECK(channelRoleFromName(channelRoleName(static_cast<ChannelRole>(i)), back) && back == static_cast<ChannelRole>(i));
    }
}

void testLibraryJson() {
    std::vector<Personality> list;
    list.push_back(custom("Par 8ch", {role(ChannelRole::Intensity), role(ChannelRole::Red), role(ChannelRole::Green), role(ChannelRole::Blue), role(ChannelRole::Off), role(ChannelRole::Fixed, 200), role(ChannelRole::Off), role(ChannelRole::Off)}));
    list.push_back(custom("Bar", {role(ChannelRole::Blue), role(ChannelRole::Green)}));
    const std::string text = libraryToJson(list);
    std::vector<Personality> back;
    int skipped = 0;
    std::string error;
    CHECK(libraryFromJson(text, back, skipped, error));
    CHECK(skipped == 0);
    CHECK(back == list);
    CHECK(libraryToJson(back) == text);

    CHECK(!libraryFromJson("", back, skipped, error));
    CHECK(!libraryFromJson("[]", back, skipped, error));
    CHECK(!libraryFromJson("{\"format\":\"other\",\"version\":1,\"personalities\":[]}", back, skipped, error));
    CHECK(!libraryFromJson("{\"format\":\"nyrexvj-fixtures\",\"version\":2,\"personalities\":[]}", back, skipped, error));
    CHECK(!libraryFromJson("{\"format\":\"nyrexvj-fixtures\",\"personalities\":[]}", back, skipped, error));
    CHECK(!libraryFromJson("{\"format\":\"nyrexvj-fixtures\",\"version\":1}", back, skipped, error));
    CHECK(back == list);

    const std::string mixed =
        "{\"format\":\"nyrexvj-fixtures\",\"version\":1,\"personalities\":["
        "{\"name\":\"Good\",\"channels\":[{\"role\":\"red\"}]},"
        "{\"name\":\"Good\",\"channels\":[{\"role\":\"green\"}]},"
        "{\"name\":\"RGB\",\"channels\":[{\"role\":\"green\"}]},"
        "{\"name\":\"NoChannels\",\"channels\":[]},"
        "{\"name\":\"BadRole\",\"channels\":[{\"role\":\"pink\"}]},"
        "{\"name\":\"BadValue\",\"channels\":[{\"role\":\"fixed\",\"value\":256}]},"
        "{\"name\":\"OnlyFixed\",\"channels\":[{\"role\":\"fixed\",\"value\":3}]},"
        "{\"name\":5,\"channels\":[{\"role\":\"red\"}]},"
        "7,"
        "{\"name\":\"Fine\",\"channels\":[{\"role\":\"fixed\",\"value\":9},{\"role\":\"blue\"}]}]}";
    CHECK(libraryFromJson(mixed, back, skipped, error));
    CHECK(back.size() == 2);
    CHECK(skipped == 8);
    CHECK(back.size() == 2 && back[0].name == "Good" && back[1].name == "Fine");
    CHECK(back.size() == 2 && back[1].channels[0].role == ChannelRole::Fixed && back[1].channels[0].value == 9);

    std::string many = "{\"format\":\"nyrexvj-fixtures\",\"version\":1,\"personalities\":[";
    for (size_t i = 0; i <= kLibraryMaxPersonalities; ++i) {
        many += std::string(i == 0 ? "" : ",") + "{\"name\":\"P" + std::to_string(i) + "\",\"channels\":[{\"role\":\"red\"}]}";
    }
    many += "]}";
    CHECK(!libraryFromJson(many, back, skipped, error));
    CHECK(!libraryFromJson(std::string(kLibraryMaxFileBytes + 1, ' '), back, skipped, error));
}

void testLibraryFile() {
    const fs::path dir = fs::temp_directory_path() / ("nvj_fixture_lib_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", dir.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", dir.string().c_str(), 1);
#endif
    std::vector<Personality> loaded;
    int skipped = 0;
    bool damaged = false;
    CHECK(!loadFixtureLibrary(loaded, skipped, damaged));
    CHECK(!damaged);

    const std::vector<Personality> list = {custom("Par", {role(ChannelRole::Red), role(ChannelRole::Green), role(ChannelRole::Blue)})};
    CHECK(saveFixtureLibrary(list));
    CHECK(fs::exists(fixtureLibraryPath()));
    CHECK(loadFixtureLibrary(loaded, skipped, damaged));
    CHECK(loaded == list && !damaged);

    {
        std::ofstream out(fixtureLibraryPath(), std::ios::binary | std::ios::trunc);
        out << "{ this is not json";
    }
    loaded.clear();
    CHECK(!loadFixtureLibrary(loaded, skipped, damaged));
    CHECK(damaged);
    fs::path copy = fixtureLibraryPath();
    copy += ".damaged";
    CHECK(fs::exists(copy));
    CHECK(loaded.empty());

    std::error_code ec;
    fs::remove_all(dir, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", "");
#else
    unsetenv("NYREXVJ_DATA_DIR");
#endif
}

void testCompose() {
    const Picture orange = flat(255, 128, 0);
    const PixelSource orangeSource = orange.source();

    Result result = run(stripConfig("Dimmer RGB"), &orangeSource);
    CHECK(result.plan.issues.empty());
    CHECK(result.plan.channelCount == 8);
    CHECK(closeByte(byteAt(result, 0, 0), 255) && closeByte(byteAt(result, 0, 1), 255) && closeByte(byteAt(result, 0, 2), 128) && closeByte(byteAt(result, 0, 3), 0));
    CHECK(closeByte(byteAt(result, 0, 4), 255) && closeByte(byteAt(result, 0, 5), 255));

    const Picture dim = flat(128, 64, 0);
    const PixelSource dimSource = dim.source();
    result = run(stripConfig("Dimmer RGB"), &dimSource);
    CHECK(closeByte(byteAt(result, 0, 0), 128) && closeByte(byteAt(result, 0, 1), 255) && closeByte(byteAt(result, 0, 2), 127) && closeByte(byteAt(result, 0, 3), 0));

    result = run(stripConfig("RGB Dimmer"), &dimSource);
    CHECK(closeByte(byteAt(result, 0, 0), 255) && closeByte(byteAt(result, 0, 1), 127) && closeByte(byteAt(result, 0, 2), 0) && closeByte(byteAt(result, 0, 3), 128));

    const Picture black = flat(0, 0, 0);
    const PixelSource blackSource = black.source();
    result = run(stripConfig("Dimmer RGB"), &blackSource);
    CHECK(byteAt(result, 0, 0) == 0 && byteAt(result, 0, 1) == 0 && byteAt(result, 0, 2) == 0 && byteAt(result, 0, 3) == 0);

    const Picture warm = flat(255, 128, 64);
    const PixelSource warmSource = warm.source();
    result = run(stripConfig("RGBW Dimmer"), &warmSource);
    CHECK(result.plan.channelCount == 10);
    CHECK(closeByte(byteAt(result, 0, 0), 255) && closeByte(byteAt(result, 0, 1), 85) && closeByte(byteAt(result, 0, 2), 0) && closeByte(byteAt(result, 0, 3), 85) && closeByte(byteAt(result, 0, 4), 191));

    const Picture white = flat(255, 255, 255);
    const PixelSource whiteSource = white.source();
    result = run(stripConfig("Dimmer"), &whiteSource);
    CHECK(result.plan.channelCount == 2);
    CHECK(closeByte(byteAt(result, 0, 0), 255) && closeByte(byteAt(result, 0, 1), 255));
    const Picture green = flat(0, 255, 0);
    const PixelSource greenSource = green.source();
    result = run(stripConfig("Dimmer"), &greenSource);
    CHECK(closeByte(byteAt(result, 0, 0), 182, 2));
    const Picture red = flat(255, 0, 0);
    const PixelSource redSource = red.source();
    result = run(stripConfig("Dimmer"), &redSource);
    CHECK(closeByte(byteAt(result, 0, 0), 54, 2));

    PixelMapConfig config = stripConfig("Par");
    CHECK(addMapPersonality(config, custom("Par", {role(ChannelRole::Fixed, 200), role(ChannelRole::Red), role(ChannelRole::Off), role(ChannelRole::Green), role(ChannelRole::Blue)})));
    result = run(config, &orangeSource);
    CHECK(result.plan.issues.empty());
    CHECK(result.plan.channelCount == 10);
    CHECK(byteAt(result, 0, 0) == 200 && closeByte(byteAt(result, 0, 1), 255) && byteAt(result, 0, 2) == 0 && closeByte(byteAt(result, 0, 3), 128) && closeByte(byteAt(result, 0, 4), 0));
    CHECK(byteAt(result, 0, 5) == 200 && closeByte(byteAt(result, 0, 6), 255));
    CHECK(result.stats.peak == 255);

    config.master = 0.5f;
    result = run(config, &orangeSource);
    CHECK(byteAt(result, 0, 0) == 200);
    CHECK(closeByte(byteAt(result, 0, 1), 128, 2));

    PixelMapConfig missing = stripConfig("Nowhere");
    result = run(missing, &orangeSource);
    CHECK(hasIssue(result.plan, "This fixture uses a type that does not exist: ", true));
    CHECK(result.plan.hasErrors());

    PixelMapConfig power = stripConfig("Dimmer RGB", 4);
    power.powerLimit = 0.5f;
    result = run(power, &whiteSource);
    CHECK(result.stats.powerScale < 0.999f);
    CHECK(closeByte(byteAt(result, 0, 1), 255));
    CHECK(byteAt(result, 0, 0) < 200);
    CHECK(result.stats.level <= 0.51f);

    PixelMapConfig same = stripConfig("RGB");
    PixelMapConfig legacy = stripConfig("");
    legacy.fixtures[0].order = PixelOrder::RGB;
    const Result a = run(same, &orangeSource);
    const Result b = run(legacy, &orangeSource);
    CHECK(a.channels == b.channels);
    CHECK(a.plan.channelCount == b.plan.channelCount);
    CHECK(same.fixtures[0].personality.empty());

    PixelMapConfig wide = stripConfig("RGBW Dimmer", 103);
    result = run(wide, &orangeSource);
    CHECK(result.plan.universes.size() == 2);
    PixelMapConfig sixteen = stripConfig("Sixteen", 40);
    std::vector<PersonalityChannel> channels(16, role(ChannelRole::Off));
    channels[0] = role(ChannelRole::Red);
    channels[15] = role(ChannelRole::Blue);
    CHECK(addMapPersonality(sixteen, custom("Sixteen", channels)));
    result = run(sixteen, &orangeSource);
    CHECK(result.plan.channelCount == 640);
    CHECK(result.plan.universes.size() == 2);
    CHECK(closeByte(byteAt(result, 0, 0), 255));
    CHECK(byteAt(result, 0, 15) == 0);
}

void testMapStorage() {
    PixelMapConfig config = stripConfig("Par");
    CHECK(addMapPersonality(config, custom("Par", {role(ChannelRole::Intensity), role(ChannelRole::Red)})));
    CHECK(addMapPersonality(config, custom("Par", {role(ChannelRole::Intensity), role(ChannelRole::Red)})));
    CHECK(!addMapPersonality(config, custom("Par", {role(ChannelRole::Red)})));
    CHECK(!addMapPersonality(config, custom("RGB", {role(ChannelRole::Red)})));
    CHECK(!addMapPersonality(config, custom("Empty", {})));
    CHECK(config.personalities.size() == 1);
    CHECK(pixelPersonalityInUse(config, "Par"));
    CHECK(!pixelPersonalityInUse(config, "Other"));

    const std::string text = pixelMapToJson(config);
    CHECK(text.find("\"version\": 2") != std::string::npos);
    CHECK(text.find("\"personality\": \"Par\"") != std::string::npos);
    PixelMapConfig back;
    CHECK(pixelMapFromJson(text, back));
    CHECK(back == config);
    CHECK(pixelMapToJson(back) == text);

    PixelMapConfig plain = stripConfig("GRB");
    const std::string plainText = pixelMapToJson(plain);
    CHECK(plainText.find("\"version\": 1") != std::string::npos);
    CHECK(plainText.find("personalit") == std::string::npos);
    PixelMapConfig plainBack;
    CHECK(pixelMapFromJson(plainText, plainBack));
    CHECK(plainBack == plain);
    CHECK(plainBack.fixtures[0].order == PixelOrder::GRB);

    PixelMapConfig builtinUse = stripConfig("Dimmer RGB");
    const std::string builtinText = pixelMapToJson(builtinUse);
    CHECK(builtinText.find("\"version\": 1") != std::string::npos);
    CHECK(builtinText.find("\"personality\": \"Dimmer RGB\"") != std::string::npos);
    PixelMapConfig builtinBack;
    CHECK(pixelMapFromJson(builtinText, builtinBack));
    CHECK(builtinBack == builtinUse);

    const char* refused[] = {
        "{\"version\":2,\"personalities\":5}",
        "{\"version\":2,\"personalities\":[5]}",
        "{\"version\":2,\"personalities\":[{\"name\":\"RGB\",\"channels\":[{\"role\":\"red\"}]}]}",
        "{\"version\":2,\"personalities\":[{\"name\":\"A\",\"channels\":[{\"role\":\"red\"}]},{\"name\":\"A\",\"channels\":[{\"role\":\"green\"}]}]}",
        "{\"version\":2,\"personalities\":[{\"name\":\"A\",\"channels\":[]}]}",
        "{\"version\":2,\"personalities\":[{\"name\":\"A\",\"channels\":[{\"role\":\"nope\"}]}]}",
        "{\"version\":2,\"fixtures\":[{\"personality\":5}]}",
        "{\"version\":3}",
    };
    for (const char* entry : refused) {
        PixelMapConfig out;
        CHECK(!pixelMapFromJson(entry, out));
    }
    PixelMapConfig untouched = plain;
    CHECK(!pixelMapFromJson("{\"version\":2,\"personalities\":5}", untouched));
    CHECK(untouched == plain);

    std::string tooMany = "{\"version\":2,\"personalities\":[";
    for (size_t i = 0; i <= kPersonalityMaxPerMap; ++i) {
        tooMany += std::string(i == 0 ? "" : ",") + "{\"name\":\"P" + std::to_string(i) + "\",\"channels\":[{\"role\":\"red\"}]}";
    }
    tooMany += "]}";
    PixelMapConfig out;
    CHECK(!pixelMapFromJson(tooMany, out));

    PixelMapConfig dirty;
    dirty.personalities.push_back(custom("RGB", {role(ChannelRole::Red)}));
    dirty.personalities.push_back(custom("Ok", {role(ChannelRole::Red)}));
    dirty.personalities.push_back(custom("Ok", {role(ChannelRole::Green)}));
    dirty.personalities.push_back(custom("Bad", {}));
    normalizePixelMap(dirty);
    CHECK(dirty.personalities.size() == 1 && dirty.personalities[0].name == "Ok");
}

void testNextUniverse() {
    PixelMapConfig config = stripConfig("RGBW Dimmer", 103);
    CHECK(pixelNextUniverse(config) == 2);
    config.fixtures[0].personality = "Dimmer";
    CHECK(pixelNextUniverse(config) == 1);
    config.fixtures[0].personality = "Gone";
    CHECK(pixelNextUniverse(config) >= 0);
}

void testGridAndSelection() {
    CHECK(near(snapToGrid(0.26f, 0.25f), 0.25));
    CHECK(near(snapToGrid(0.37f, 0.25f), 0.25));
    CHECK(near(snapToGrid(0.38f, 0.25f), 0.5));
    CHECK(near(snapToGrid(0.3f, 0.0f), 0.3));
    CHECK(near(snapToGrid(0.3f, -1.0f), 0.3));
    CHECK(near(snapToGrid(0.3f, std::numeric_limits<float>::quiet_NaN()), 0.3));
    CHECK(snapToGrid(std::numeric_limits<float>::quiet_NaN(), 0.25f) == 0.0f);
    CHECK(validPixelGrid(0.0f) && validPixelGrid(0.125f) && validPixelGrid(0.5f));
    CHECK(!validPixelGrid(0.6f) && !validPixelGrid(-0.1f) && !validPixelGrid(0.001f));
    CHECK(!validPixelGrid(std::numeric_limits<float>::infinity()));

    const PixelPoint snapped = snapPoint({1.4f, -0.2f}, 0.1f);
    CHECK(near(snapped.x, 1.0) && near(snapped.y, 0.0));

    CHECK(cleanSelection({3, 1, 1, -2, 9, 0}, 4) == std::vector<int>({0, 1, 3}));
    CHECK(toggleInSelection({1, 2}, 2, 5) == std::vector<int>({1}));
    CHECK(toggleInSelection({1, 2}, 4, 5) == std::vector<int>({1, 2, 4}));
    CHECK(toggleInSelection({1, 2}, 9, 5) == std::vector<int>({1, 2}));
    CHECK(toggleInSelection({}, -1, 5).empty());

    const std::vector<PixelPoint> points = {{0.1f, 0.1f}, {0.5f, 0.5f}, {0.9f, 0.2f}, {0.5f, 0.9f}};
    CHECK(pointsInRect(points, 0.0f, 0.0f, 0.6f, 0.6f) == std::vector<int>({0, 1}));
    CHECK(pointsInRect(points, 0.6f, 0.6f, 0.0f, 0.0f) == std::vector<int>({0, 1}));
    CHECK(pointsInRect(points, 0.95f, 0.95f, 1.0f, 1.0f).empty());
    CHECK(pointsInRect(points, std::numeric_limits<float>::quiet_NaN(), 0.0f, 1.0f, 1.0f).empty());
    CHECK(nearestPoint(points, 0.52f, 0.48f, 0.05f) == 1);
    CHECK(nearestPoint(points, 0.3f, 0.3f, 0.05f) == -1);
    CHECK(nearestPoint({}, 0.3f, 0.3f, 1.0f) == -1);
    CHECK(nearestPoint(points, 0.5f, 0.5f, -1.0f) == -1);
}

void testPointEdits() {
    std::vector<PixelPoint> points = {{0.2f, 0.2f}, {0.4f, 0.2f}, {0.4f, 0.6f}, {0.8f, 0.8f}};
    PixelPoint centre;
    CHECK(selectionCentre(points, {0, 1, 2}, centre) && near(centre.x, 0.3) && near(centre.y, 0.4));
    CHECK(!selectionCentre(points, {}, centre));
    CHECK(!selectionCentre(points, {7}, centre));

    movePoints(points, {0, 1}, 0.1f, 0.05f, 0.0f);
    CHECK(near(points[0].x, 0.3) && near(points[0].y, 0.25) && near(points[1].x, 0.5) && near(points[1].y, 0.25));
    CHECK(near(points[2].x, 0.4) && near(points[3].x, 0.8));

    movePoints(points, {0, 1}, 0.04f, 0.0f, 0.1f);
    CHECK(near(points[0].x, 0.3) && near(points[1].x, 0.5));
    movePoints(points, {0, 1}, 0.06f, 0.0f, 0.1f);
    CHECK(near(points[0].x, 0.4) && near(points[1].x, 0.6));
    CHECK(near(points[1].x - points[0].x, 0.2));

    movePoints(points, {0, 1}, 5.0f, -5.0f, 0.0f);
    CHECK(near(points[1].x, 1.0) && near(points[0].x, 0.8));
    CHECK(near(points[0].y, 0.0) && near(points[1].y, 0.0));
    movePoints(points, {}, 0.3f, 0.3f, 0.0f);
    movePoints(points, {0}, std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f);
    CHECK(near(points[0].x, 0.8));

    points = {{0.21f, 0.33f}, {0.52f, 0.77f}};
    snapSelectedPoints(points, {0, 1}, 0.25f);
    CHECK(near(points[0].x, 0.25) && near(points[0].y, 0.25) && near(points[1].x, 0.5) && near(points[1].y, 0.75));

    points = {{0.2f, 0.2f}, {0.6f, 0.4f}, {0.8f, 0.9f}};
    mirrorPoints(points, {0, 1}, true);
    CHECK(near(points[0].x, 0.6) && near(points[1].x, 0.2) && near(points[2].x, 0.8));
    mirrorPoints(points, {0, 1}, false);
    CHECK(near(points[0].y, 0.4) && near(points[1].y, 0.2) && near(points[2].y, 0.9));

    points = {{0.4f, 0.5f}, {0.6f, 0.5f}};
    rotatePoints(points, {0, 1}, 90.0f, 1.0f);
    CHECK(near(points[0].x, 0.5) && near(points[1].x, 0.5));
    CHECK(near(points[0].y, 0.4) && near(points[1].y, 0.6));
    rotatePoints(points, {0, 1}, 90.0f, 1.0f);
    CHECK(near(points[0].y, 0.5) && near(points[1].y, 0.5));
    CHECK(near(points[0].x, 0.6) && near(points[1].x, 0.4));

    points = {{0.0f, 0.5f}, {1.0f, 0.5f}};
    rotatePoints(points, {0, 1}, 90.0f, 16.0f / 9.0f);
    for (const PixelPoint& point : points) {
        CHECK(point.x >= 0.0f && point.x <= 1.0f && point.y >= 0.0f && point.y <= 1.0f);
    }
    CHECK(near(points[0].x, points[1].x));
    CHECK(near(points[0].y, 0.0) && near(points[1].y, 1.0));
    rotatePoints(points, {0, 1}, std::numeric_limits<float>::quiet_NaN(), 1.0f);
    CHECK(near(points[0].y, 0.0));

    points = {{0.4f, 0.4f}, {0.6f, 0.6f}};
    scalePoints(points, {0, 1}, 2.0f, 3.0f);
    CHECK(near(points[0].x, 0.3) && near(points[1].x, 0.7) && near(points[0].y, 0.2) && near(points[1].y, 0.8));
    scalePoints(points, {0, 1}, 20.0f, 20.0f);
    CHECK(near(points[0].y, 0.0) && near(points[1].y, 1.0));
    CHECK(near(points[0].x, 1.0 / 6.0) && near(points[1].x, 5.0 / 6.0));
    scalePoints(points, {0, 1}, 0.0f, 0.0f);
    CHECK(near(points[1].y - points[0].y, 0.05) && near(points[1].x - points[0].x, 2.0 / 3.0 * 0.05));

    points = {{0.2f, 0.6f}, {0.5f, 0.3f}, {0.9f, 0.8f}};
    alignPoints(points, {0, 1, 2}, PointAlign::Left);
    CHECK(near(points[0].x, 0.2) && near(points[1].x, 0.2) && near(points[2].x, 0.2) && near(points[1].y, 0.3));
    alignPoints(points, {0, 1, 2}, PointAlign::Top);
    CHECK(near(points[0].y, 0.3) && near(points[2].y, 0.3));
    points = {{0.2f, 0.6f}, {0.5f, 0.3f}, {0.9f, 0.8f}};
    alignPoints(points, {0, 1, 2}, PointAlign::Right);
    CHECK(near(points[0].x, 0.9) && near(points[1].x, 0.9));
    alignPoints(points, {0, 1, 2}, PointAlign::Bottom);
    CHECK(near(points[0].y, 0.8) && near(points[1].y, 0.8));
    points = {{0.2f, 0.6f}, {0.5f, 0.3f}, {0.9f, 0.8f}};
    alignPoints(points, {0, 2}, PointAlign::MiddleX);
    CHECK(near(points[0].x, 0.55) && near(points[2].x, 0.55) && near(points[1].x, 0.5));
    alignPoints(points, {0, 1, 2}, PointAlign::MiddleY);
    CHECK(near(points[0].y, 0.55) && near(points[1].y, 0.55) && near(points[2].y, 0.55));

    points = {{0.0f, 0.1f}, {0.1f, 0.2f}, {0.7f, 0.3f}, {1.0f, 0.4f}};
    distributePoints(points, {0, 1, 2, 3}, true);
    CHECK(near(points[0].x, 0.0) && near(points[1].x, 1.0 / 3.0) && near(points[2].x, 2.0 / 3.0) && near(points[3].x, 1.0));
    CHECK(near(points[1].y, 0.2));
    points = {{0.5f, 0.0f}, {0.5f, 0.9f}, {0.5f, 0.1f}};
    distributePoints(points, {0, 1, 2}, false);
    CHECK(near(points[0].y, 0.0) && near(points[2].y, 0.45) && near(points[1].y, 0.9));
    points = {{0.1f, 0.0f}, {0.9f, 0.0f}};
    distributePoints(points, {0, 1}, true);
    CHECK(near(points[0].x, 0.1) && near(points[1].x, 0.9));

    points = {{0.2f, 0.2f}, {0.9f, 0.9f}, {0.5f, 0.5f}};
    std::vector<int> made = duplicatePoints(points, {0, 1}, 0.2f, 0.2f, 10);
    CHECK(points.size() == 5 && made == std::vector<int>({3, 4}));
    CHECK(near(points[3].x, 0.4) && near(points[4].x, 1.0) && near(points[4].y, 1.0));
    made = duplicatePoints(points, {0, 1, 2}, 0.0f, 0.0f, 6);
    CHECK(points.size() == 6 && made.size() == 1);
    made = duplicatePoints(points, {0}, 0.0f, 0.0f, 6);
    CHECK(made.empty() && points.size() == 6);
    made = duplicatePoints(points, {0}, std::numeric_limits<float>::infinity(), 0.0f, 100);
    CHECK(made.empty() && points.size() == 6);

    points = {{0.1f, 0.1f}, {0.2f, 0.2f}, {0.3f, 0.3f}, {0.4f, 0.4f}};
    CHECK(deletePoints(points, {1, 3, 9, -1, 1}).empty());
    CHECK(points.size() == 2 && near(points[0].x, 0.1) && near(points[1].x, 0.3));
    reversePointOrder(points);
    CHECK(near(points[0].x, 0.3) && near(points[1].x, 0.1));
    deletePoints(points, {});
    CHECK(points.size() == 2);
}

void testFixtureEdits() {
    PixelMapConfig config;
    for (int i = 0; i < 4; ++i) {
        PixelFixture fixture = makePixelMatrix(8, 8);
        fixture.name = "M" + std::to_string(i);
        fixture.x = 0.1f * static_cast<float>(i);
        fixture.y = 0.2f;
        fixture.w = 0.2f;
        fixture.h = 0.3f;
        config.fixtures.push_back(fixture);
    }
    PixelFixture ring = makePixelRing(12);
    ring.name = "Ring";
    config.fixtures.push_back(ring);

    PixelMultiEdit edit;
    edit.setGroup = true;
    edit.group = 3;
    edit.setBrightness = true;
    edit.brightness = 0.5f;
    CHECK(applyMultiEdit(config, {0, 2, 9, -1}, edit));
    CHECK(config.fixtures[0].group == 3 && config.fixtures[2].group == 3 && config.fixtures[1].group == 0);
    CHECK(near(config.fixtures[0].brightness, 0.5) && near(config.fixtures[3].brightness, 1.0));
    CHECK(!applyMultiEdit(config, {0, 2}, edit));
    CHECK(!applyMultiEdit(config, {}, edit));

    PixelMultiEdit toggle;
    toggle.setEnabled = true;
    toggle.enabled = false;
    toggle.setWrap = true;
    toggle.wrap = UniverseWrap::Continuous;
    CHECK(applyMultiEdit(config, {1, 3}, toggle));
    CHECK(!config.fixtures[1].enabled && !config.fixtures[3].enabled && config.fixtures[2].enabled);
    CHECK(config.fixtures[1].wrap == UniverseWrap::Continuous);

    PixelMultiEdit clamp;
    clamp.setGroup = true;
    clamp.group = 99;
    clamp.setBrightness = true;
    clamp.brightness = std::numeric_limits<float>::quiet_NaN();
    CHECK(applyMultiEdit(config, {4}, clamp));
    CHECK(config.fixtures[4].group == kPixelGroups && near(config.fixtures[4].brightness, 1.0));

    PixelMultiEdit persona;
    persona.setPersonality = true;
    persona.personality = "Dimmer RGB";
    CHECK(applyMultiEdit(config, {0, 1}, persona));
    CHECK(config.fixtures[0].personality == "Dimmer RGB" && config.fixtures[1].personality == "Dimmer RGB");
    persona.personality = "GRB";
    CHECK(applyMultiEdit(config, {0}, persona));
    CHECK(config.fixtures[0].personality.empty() && config.fixtures[0].order == PixelOrder::GRB);
    CHECK(personalityNameOf(config.fixtures[0]) == "GRB");
    CHECK(personalityNameOf(config.fixtures[1]) == "Dimmer RGB");
    persona.personality = "";
    CHECK(applyMultiEdit(config, {1}, persona));
    CHECK(config.fixtures[1].personality.empty() && personalityNameOf(config.fixtures[1]) == "RGB");

    PixelMapConfig moved = config;
    CHECK(moveFixtures(moved, {0, 1, 4}, 0.05f, -0.1f, 0.0f) == 3);
    CHECK(near(moved.fixtures[0].x, 0.05) && near(moved.fixtures[0].y, 0.1) && near(moved.fixtures[1].x, 0.15));
    CHECK(near(moved.fixtures[2].x, config.fixtures[2].x));
    CHECK(moved.fixtures[4].points.size() == 12);
    CHECK(!(moved.fixtures[4].points == config.fixtures[4].points));
    CHECK(moveFixtures(moved, {0}, 10.0f, 10.0f, 0.0f) == 1);
    CHECK(near(moved.fixtures[0].x, 1.0) && near(moved.fixtures[0].y, 1.0));
    CHECK(moveFixtures(moved, {0}, std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f) == 0);
    CHECK(moveFixtures(moved, {}, 0.1f, 0.1f, 0.0f) == 0);
    PixelMapConfig empty = config;
    empty.fixtures[4].points.clear();
    CHECK(moveFixtures(empty, {4}, 0.1f, 0.1f, 0.0f) == 0);

    PixelMapConfig snapped = config;
    snapped.fixtures[0].x = 0.13f;
    snapped.fixtures[0].y = 0.27f;
    snapped.fixtures[0].w = 0.31f;
    snapped.fixtures[0].h = 0.12f;
    CHECK(snapFixtures(snapped, {0, 4}, 0.1f) == 2);
    CHECK(near(snapped.fixtures[0].x, 0.1) && near(snapped.fixtures[0].y, 0.3) && near(snapped.fixtures[0].w, 0.3) && near(snapped.fixtures[0].h, 0.1));
    for (const PixelPoint& point : snapped.fixtures[4].points) {
        CHECK(near(std::fabs(point.x * 10.0 - std::round(point.x * 10.0)), 0.0, 0.001));
    }
    CHECK(snapFixtures(snapped, {0}, 0.0f) == 0);
    CHECK(snapFixtures(snapped, {0}, 0.7f) == 0);
    snapped.fixtures[1].w = 0.02f;
    snapped.fixtures[1].x = 0.5f;
    CHECK(snapFixtures(snapped, {1}, 0.25f) == 1);
    CHECK(snapped.fixtures[1].w >= 0.25f);

    PixelMapConfig patched = config;
    for (PixelFixture& fixture : patched.fixtures) {
        fixture.universe = 0;
    }
    CHECK(repatchFixtures(patched, {0, 1, 2}, 4) == 3);
    CHECK(patched.fixtures[0].universe == 4 && patched.fixtures[1].universe == 5 && patched.fixtures[2].universe == 6);
    CHECK(patched.fixtures[0].channel == 1 && patched.fixtures[2].channel == 1);
    CHECK(patched.fixtures[3].universe == 0);
    CHECK(pixelNextUniverse(patched) == 7);

    PixelMapConfig big;
    PixelFixture wide = makePixelMatrix(40, 40);
    wide.universe = 0;
    big.fixtures = {wide, wide};
    CHECK(repatchFixtures(big, {0, 1}, 10) == 2);
    CHECK(big.fixtures[0].universe == 10 && big.fixtures[1].universe == 10 + 10);

    PixelMapConfig dimmerPatch = config;
    persona.personality = "RGBW Dimmer";
    applyMultiEdit(dimmerPatch, {0, 1}, persona);
    CHECK(repatchFixtures(dimmerPatch, {0, 1}, 0) == 2);
    CHECK(dimmerPatch.fixtures[0].universe == 0);
    CHECK(dimmerPatch.fixtures[1].universe == 1);

    CHECK(repatchFixtures(config, {}, 0) == 0);
    PixelMapConfig edge = config;
    CHECK(repatchFixtures(edge, {0, 1, 2}, 40000) >= 1);
    CHECK(edge.fixtures[0].universe == kPixelMaxArtnetUniverse);
}

void testEditedPlanStaysValid() {
    PixelMapConfig config;
    PixelFixture ring = makePixelRing(24);
    ring.universe = 0;
    config.fixtures.push_back(ring);
    PixelFixture second = makePixelMatrix(8, 8);
    second.universe = 0;
    config.fixtures.push_back(second);
    PixelPlan plan = compilePixelMap(config, kAspect);
    CHECK(hasIssue(plan, "Writes channels that another fixture already uses: ", false));
    CHECK(repatchFixtures(config, {0, 1}, 0) == 2);
    plan = compilePixelMap(config, kAspect);
    CHECK(plan.issues.empty());
    CHECK(config.fixtures[0].universe == 0 && config.fixtures[1].universe == 1);
}

}

int main() {
    testBuiltins();
    testValidation();
    testLibraryJson();
    testLibraryFile();
    testCompose();
    testMapStorage();
    testNextUniverse();
    testGridAndSelection();
    testPointEdits();
    testFixtureEdits();
    testEditedPlanStaysValid();
    return testing::finish();
}
