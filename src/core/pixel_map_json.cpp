#include "core/pixel_map.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

using Json = nlohmann::json;

const char* const kKinds[] = {"matrix", "strip", "points"};
const char* const kCorners[] = {"top-left", "top-right", "bottom-left", "bottom-right"};
const char* const kAxes[] = {"rows", "columns"};
const char* const kWraps[] = {"whole", "continuous"};

template <size_t N>
const char* nameOf(const char* const (&names)[N], int index) {
    return index >= 0 && static_cast<size_t>(index) < N ? names[index] : names[0];
}

template <size_t N>
bool readChoice(const Json& item, const char* key, const char* const (&names)[N], int& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_string()) {
        return false;
    }
    const std::string value = it->get<std::string>();
    for (size_t i = 0; i < N; ++i) {
        if (value == names[i]) {
            out = static_cast<int>(i);
            return true;
        }
    }
    return false;
}

bool readInt(const Json& item, const char* key, int low, int high, int& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_number_integer()) {
        return false;
    }
    const long long value = it->get<long long>();
    if (value < low || value > high) {
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

bool readFloat(const Json& item, const char* key, float low, float high, float& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_number()) {
        return false;
    }
    const double value = it->get<double>();
    if (!std::isfinite(value) || value < low || value > high) {
        return false;
    }
    out = static_cast<float>(value);
    return true;
}

bool readBool(const Json& item, const char* key, bool& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_boolean()) {
        return false;
    }
    out = it->get<bool>();
    return true;
}

bool readText(const Json& item, const char* key, size_t limit, std::string& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_string()) {
        return false;
    }
    const std::string value = it->get<std::string>();
    if (value.size() > limit) {
        return false;
    }
    out = value;
    return true;
}

bool readFixture(const Json& item, PixelFixture& f) {
    if (!item.is_object()) {
        return false;
    }
    int kind = static_cast<int>(f.kind);
    int corner = static_cast<int>(f.start);
    int axis = static_cast<int>(f.axis);
    int wrap = static_cast<int>(f.wrap);
    std::string order = pixelOrderName(f.order);
    bool ok = readText(item, "name", kPixelMaxNameLength, f.name) && readBool(item, "enabled", f.enabled) && readChoice(item, "kind", kKinds, kind) && readInt(item, "group", 0, kPixelGroups, f.group) && readInt(item, "columns", 1, kPixelMaxPerFixture, f.columns) && readInt(item, "rows", 1, kPixelMaxSide, f.rows) && readChoice(item, "start", kCorners, corner) && readChoice(item, "axis", kAxes, axis) && readBool(item, "serpentine", f.serpentine) && readInt(item, "rotation", 0, 270, f.rotation) && readBool(item, "flipX", f.flipX) && readBool(item, "flipY", f.flipY) && readFloat(item, "x", -2.0f, 3.0f, f.x) && readFloat(item, "y", -2.0f, 3.0f, f.y) && readFloat(item, "w", 0.001f, 5.0f, f.w) && readFloat(item, "h", 0.001f, 5.0f, f.h) && readFloat(item, "angle", -360.0f, 360.0f, f.angle) && readInt(item, "universe", 0, kPixelMaxArtnetUniverse, f.universe) && readInt(item, "channel", 1, kPixelChannels, f.channel) && readText(item, "order", 8, order) && readChoice(item, "wrap", kWraps, wrap) && readFloat(item, "brightness", 0.0f, 1.0f, f.brightness);
    if (!ok || f.rotation % 90 != 0) {
        return false;
    }
    if (!pixelOrderFromName(order, f.order)) {
        return false;
    }
    if (!readText(item, "personality", kPersonalityMaxNameLength, f.personality)) {
        return false;
    }
    f.kind = static_cast<FixtureKind>(kind);
    f.start = static_cast<StartCorner>(corner);
    f.axis = static_cast<WireAxis>(axis);
    f.wrap = static_cast<UniverseWrap>(wrap);
    if (f.kind == FixtureKind::Matrix && f.columns > kPixelMaxSide) {
        return false;
    }
    if (f.kind == FixtureKind::Matrix && f.columns * f.rows > kPixelMaxPerFixture) {
        return false;
    }
    f.points.clear();
    const auto points = item.find("points");
    if (points != item.end()) {
        if (!points->is_array() || points->size() > static_cast<size_t>(kPixelMaxPerFixture)) {
            return false;
        }
        for (const Json& entry : *points) {
            if (!entry.is_array() || entry.size() != 2 || !entry[0].is_number() || !entry[1].is_number()) {
                return false;
            }
            const double x = entry[0].get<double>();
            const double y = entry[1].get<double>();
            if (!std::isfinite(x) || !std::isfinite(y) || x < -2.0 || x > 3.0 || y < -2.0 || y > 3.0) {
                return false;
            }
            f.points.push_back(PixelPoint{static_cast<float>(x), static_cast<float>(y)});
        }
    }
    return true;
}

}

std::string pixelMapToJson(const PixelMapConfig& source) {
    PixelMapConfig config = source;
    normalizePixelMap(config);
    Json doc;
    doc["version"] = kPixelFileVersion;
    doc["host"] = config.host;
    doc["port"] = config.port;
    doc["rate"] = config.rate;
    doc["master"] = config.master;
    doc["maxLevel"] = config.maxLevel;
    doc["powerLimit"] = config.powerLimit;
    doc["gamma"] = config.gamma;
    doc["extractWhite"] = config.extractWhite;
    doc["sampleWidth"] = config.sampleWidth;
    Json groups = Json::array();
    for (const float level : config.groups) {
        groups.push_back(level);
    }
    doc["groups"] = groups;
    Json fixtures = Json::array();
    for (const PixelFixture& f : config.fixtures) {
        Json item;
        item["name"] = f.name;
        item["enabled"] = f.enabled;
        item["kind"] = nameOf(kKinds, static_cast<int>(f.kind));
        item["group"] = f.group;
        item["columns"] = f.columns;
        item["rows"] = f.rows;
        item["start"] = nameOf(kCorners, static_cast<int>(f.start));
        item["axis"] = nameOf(kAxes, static_cast<int>(f.axis));
        item["serpentine"] = f.serpentine;
        item["rotation"] = f.rotation;
        item["flipX"] = f.flipX;
        item["flipY"] = f.flipY;
        item["x"] = f.x;
        item["y"] = f.y;
        item["w"] = f.w;
        item["h"] = f.h;
        item["angle"] = f.angle;
        item["universe"] = f.universe;
        item["channel"] = f.channel;
        item["order"] = pixelOrderName(f.order);
        if (!f.personality.empty()) {
            item["personality"] = f.personality;
        }
        item["wrap"] = nameOf(kWraps, static_cast<int>(f.wrap));
        item["brightness"] = f.brightness;
        if (f.kind == FixtureKind::Points) {
            Json points = Json::array();
            for (const PixelPoint& point : f.points) {
                points.push_back(Json::array({point.x, point.y}));
            }
            item["points"] = points;
        }
        fixtures.push_back(item);
    }
    doc["fixtures"] = fixtures;
    if (!config.personalities.empty()) {
        Json personalities = Json::array();
        for (const Personality& personality : config.personalities) {
            personalities.push_back(personalityToJson(personality));
        }
        doc["personalities"] = personalities;
        doc["version"] = kPixelFileVersionPersonality;
    }
    return doc.dump(2, ' ', false, Json::error_handler_t::replace);
}

bool pixelMapFromJson(const std::string& text, PixelMapConfig& config) {
    if (text.size() > kPixelMaxFileBytes) {
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer() || version->get<long long>() < 1 || version->get<long long>() > kPixelFileVersionPersonality) {
        return false;
    }
    PixelMapConfig out;
    const bool ok = readText(doc, "host", 64, out.host) && readInt(doc, "port", 1, 65535, out.port) && readInt(doc, "rate", 1, kPixelMaxRate, out.rate) && readFloat(doc, "master", 0.0f, 1.0f, out.master) && readFloat(doc, "maxLevel", kPixelMinLimit, 1.0f, out.maxLevel) && readFloat(doc, "powerLimit", kPixelMinLimit, 1.0f, out.powerLimit) && readFloat(doc, "gamma", 1.0f, 3.0f, out.gamma) && readBool(doc, "extractWhite", out.extractWhite) && readInt(doc, "sampleWidth", kPixelMinSampleWidth, kPixelMaxSampleWidth, out.sampleWidth);
    if (!ok) {
        return false;
    }
    const auto groups = doc.find("groups");
    if (groups != doc.end()) {
        if (!groups->is_array() || groups->size() != static_cast<size_t>(kPixelGroups)) {
            return false;
        }
        for (size_t i = 0; i < groups->size(); ++i) {
            const Json& level = (*groups)[i];
            if (!level.is_number()) {
                return false;
            }
            const double value = level.get<double>();
            if (!std::isfinite(value) || value < 0.0 || value > 1.0) {
                return false;
            }
            out.groups[i] = static_cast<float>(value);
        }
    }
    const auto personalities = doc.find("personalities");
    if (personalities != doc.end()) {
        if (!personalities->is_array() || personalities->size() > kPersonalityMaxPerMap) {
            return false;
        }
        for (const Json& item : *personalities) {
            Personality personality;
            if (!personalityFromJson(item, personality) || isBuiltinPersonalityName(personality.name)) {
                return false;
            }
            for (const Personality& other : out.personalities) {
                if (other.name == personality.name) {
                    return false;
                }
            }
            out.personalities.push_back(std::move(personality));
        }
    }
    const auto fixtures = doc.find("fixtures");
    if (fixtures != doc.end()) {
        if (!fixtures->is_array() || fixtures->size() > kPixelMaxFixtures) {
            return false;
        }
        for (const Json& item : *fixtures) {
            PixelFixture fixture;
            if (!readFixture(item, fixture)) {
                return false;
            }
            out.fixtures.push_back(fixture);
        }
    }
    normalizePixelMap(out);
    config = out;
    return true;
}

}
