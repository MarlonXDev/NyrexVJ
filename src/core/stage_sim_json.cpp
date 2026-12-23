#include "core/stage_sim.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

using Json = nlohmann::json;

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

bool readVec3(const Json& item, const char* key, float limit, Vec3f& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_array() || it->size() != 3) {
        return false;
    }
    float values[3] = {0.0f, 0.0f, 0.0f};
    for (size_t i = 0; i < 3; ++i) {
        const Json& entry = (*it)[i];
        if (!entry.is_number()) {
            return false;
        }
        const double value = entry.get<double>();
        if (!std::isfinite(value) || std::fabs(value) > static_cast<double>(limit)) {
            return false;
        }
        values[i] = static_cast<float>(value);
    }
    out = {values[0], values[1], values[2]};
    return true;
}

Json vecJson(const Vec3f& v) {
    return Json::array({v.x, v.y, v.z});
}

bool readArray(const Json& doc, const char* key, size_t limit, const Json*& out) {
    out = nullptr;
    const auto it = doc.find(key);
    if (it == doc.end()) {
        return true;
    }
    if (!it->is_array() || it->size() > limit) {
        return false;
    }
    out = &*it;
    return true;
}

Json issueJson(const StageIssue& issue) {
    Json item;
    item["error"] = issue.error;
    item["index"] = issue.index;
    item["text"] = issue.text;
    item["detail"] = issue.detail;
    return item;
}

}

Json stageConfigToJson(const StageSimConfig& input) {
    StageSimConfig config = input;
    normalizeStage(config);
    Json doc;
    doc["format"] = kStageFormat;
    doc["version"] = kStageFileVersion;
    doc["room"] = {{"min", vecJson(config.room.low)}, {"max", vecJson(config.room.high)}};
    Json platforms = Json::array();
    for (const StagePlatform& p : config.platforms) {
        platforms.push_back({{"name", p.name}, {"enabled", p.enabled}, {"center", vecJson(p.center)}, {"size", vecJson(p.size)}, {"yaw", p.yaw}});
    }
    doc["platforms"] = platforms;
    Json walls = Json::array();
    for (const StageWall& w : config.walls) {
        walls.push_back({{"name", w.name}, {"enabled", w.enabled}, {"fixture", w.fixture}, {"center", vecJson(w.center)}, {"width", w.width}, {"height", w.height}, {"yaw", w.yaw}, {"pitch", w.pitch}});
    }
    doc["walls"] = walls;
    Json views = Json::array();
    for (const StageView& v : config.views) {
        views.push_back({{"name", v.name}, {"position", vecJson(v.pose.position)}, {"yaw", v.pose.yaw}, {"pitch", v.pose.pitch}, {"roll", v.pose.roll}, {"fovY", v.fovY}});
    }
    doc["views"] = views;
    const StageViewSettings& s = config.settings;
    doc["settings"] = {{"size", s.size}, {"rate", s.rate}, {"picture", stagePictureName(s.picture)}, {"showCones", s.showCones}, {"showLabels", s.showLabels}, {"showFloor", s.showFloor}, {"showPlatforms", s.showPlatforms}, {"showWalls", s.showWalls}};
    if (s.depthMode != StageDepthMode::Buffer) {
        doc["settings"]["depth"] = stageDepthModeName(s.depthMode);
    }
    if (!s.showOutlines) {
        doc["settings"]["showOutlines"] = false;
    }
    return doc;
}

bool stageConfigFromJson(const Json& doc, StageSimConfig& config) {
    if (!doc.is_object()) {
        return false;
    }
    const auto format = doc.find("format");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != kStageFormat) {
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer() || version->get<int>() != kStageFileVersion) {
        return false;
    }
    StageSimConfig parsed;
    const float limit = kMaxSpatialCoordinate;
    const auto room = doc.find("room");
    if (room != doc.end()) {
        if (!room->is_object() || !readVec3(*room, "min", limit, parsed.room.low) || !readVec3(*room, "max", limit, parsed.room.high)) {
            return false;
        }
    }
    const Json* list = nullptr;
    if (!readArray(doc, "platforms", static_cast<size_t>(kStageMaxPlatforms), list)) {
        return false;
    }
    if (list != nullptr) {
        for (const Json& item : *list) {
            StagePlatform p;
            if (!item.is_object() || !readText(item, "name", kStageMaxNameLength, p.name) || !readBool(item, "enabled", p.enabled) || !readVec3(item, "center", limit, p.center) || !readVec3(item, "size", kStageMaxBox, p.size) || !readFloat(item, "yaw", -360.0f, 360.0f, p.yaw)) {
                return false;
            }
            parsed.platforms.push_back(p);
        }
    }
    if (!readArray(doc, "walls", static_cast<size_t>(kStageMaxWalls), list)) {
        return false;
    }
    if (list != nullptr) {
        for (const Json& item : *list) {
            StageWall w;
            if (!item.is_object() || !readText(item, "name", kStageMaxNameLength, w.name) || !readBool(item, "enabled", w.enabled) || !readInt(item, "fixture", -1, static_cast<int>(kPixelMaxFixtures) - 1, w.fixture) || !readVec3(item, "center", limit, w.center) || !readFloat(item, "width", 0.01f, kStageMaxBox, w.width) || !readFloat(item, "height", 0.01f, kStageMaxBox, w.height) || !readFloat(item, "yaw", -360.0f, 360.0f, w.yaw) || !readFloat(item, "pitch", -90.0f, 90.0f, w.pitch)) {
                return false;
            }
            parsed.walls.push_back(w);
        }
    }
    if (!readArray(doc, "views", static_cast<size_t>(kStageMaxViews), list)) {
        return false;
    }
    if (list != nullptr) {
        for (const Json& item : *list) {
            StageView v;
            if (!item.is_object() || !readText(item, "name", kStageMaxNameLength, v.name) || !readVec3(item, "position", limit, v.pose.position) || !readFloat(item, "yaw", -360.0f, 360.0f, v.pose.yaw) || !readFloat(item, "pitch", -90.0f, 90.0f, v.pose.pitch) || !readFloat(item, "roll", -180.0f, 180.0f, v.pose.roll) || !readFloat(item, "fovY", 5.0f, 120.0f, v.fovY)) {
                return false;
            }
            parsed.views.push_back(v);
        }
    }
    const auto settings = doc.find("settings");
    if (settings != doc.end()) {
        if (!settings->is_object()) {
            return false;
        }
        StageViewSettings& s = parsed.settings;
        if (!readInt(*settings, "size", 0, kStageSizeCount - 1, s.size) || !readInt(*settings, "rate", kStageMinRate, kStageMaxRate, s.rate) || !readBool(*settings, "showCones", s.showCones) || !readBool(*settings, "showLabels", s.showLabels) || !readBool(*settings, "showFloor", s.showFloor) || !readBool(*settings, "showPlatforms", s.showPlatforms) || !readBool(*settings, "showWalls", s.showWalls) || !readBool(*settings, "showOutlines", s.showOutlines)) {
            return false;
        }
        const auto depth = settings->find("depth");
        if (depth != settings->end()) {
            if (!depth->is_string() || !stageDepthModeFromName(depth->get<std::string>(), s.depthMode)) {
                return false;
            }
        }
        const auto picture = settings->find("picture");
        if (picture != settings->end()) {
            if (!picture->is_string() || !stagePictureFromName(picture->get<std::string>(), s.picture)) {
                return false;
            }
        }
    }
    normalizeStage(parsed);
    config = parsed;
    return true;
}

std::string stageToJson(const StageSimConfig& config) {
    return stageConfigToJson(config).dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool stageFromJson(const std::string& text, StageSimConfig& config) {
    if (text.size() > kStageMaxFileBytes) {
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded()) {
        return false;
    }
    return stageConfigFromJson(doc, config);
}

Json stagePlanToJson(const std::string& venueName, const OutputSet& outputs, const PixelMapConfig* pixels, const StageSimConfig& config, const StageScene& scene, const StageCoverage* coverage) {
    Json doc;
    doc["format"] = kStagePlanFormat;
    doc["version"] = kStageFileVersion;
    doc["convention"] = kSpatialConvention;
    doc["venue"] = venueToJson(venueName, outputs);
    doc["stage"] = stageConfigToJson(config);
    if (pixels != nullptr && !pixels->fixtures.empty()) {
        const Json parsed = Json::parse(pixelMapToJson(*pixels), nullptr, false);
        if (!parsed.is_discarded()) {
            doc["pixelmap"] = parsed;
        }
    }
    Json projectors = Json::array();
    for (const StageProjector& projector : scene.projectors) {
        const SpatialDevice& device = projector.map.spatial.projector;
        Json item;
        item["output"] = projector.output;
        item["slice"] = projector.slice;
        item["name"] = projector.name;
        item["position"] = vecJson(device.pose.position);
        item["yaw"] = device.pose.yaw;
        item["pitch"] = device.pose.pitch;
        item["roll"] = device.pose.roll;
        item["fovY"] = device.lens.fovY;
        item["throwRatio"] = projector.throwRatio;
        item["source"] = projector.viewerSource ? "camera" : "surface";
        item["edgeBlend"] = projector.hasBlend;
        item["matrices"] = deviceMatricesToJson(device);
        Json cone = Json::array();
        for (size_t k = 0; k < 4; ++k) {
            cone.push_back({{"point", vecJson(projector.coneEnd[k])}, {"hit", projector.coneHit[k]}});
        }
        item["cone"] = cone;
        Json surfaces = Json::array();
        for (const SpatialSurface& surface : projector.map.spatial.surfaces) {
            if (!surfaceUsable(surface)) {
                continue;
            }
            Json corners = Json::array();
            for (const Vec3f& corner : surface.corners) {
                corners.push_back(vecJson(corner));
            }
            surfaces.push_back({{"name", surface.name}, {"corners", corners}, {"area", surfaceArea(surface)}, {"normal", vecJson(surfaceNormal(surface))}, {"doubleSided", surface.doubleSided}});
        }
        item["surfaces"] = surfaces;
        projectors.push_back(item);
    }
    doc["projectors"] = projectors;
    Json walls = Json::array();
    for (const StageWallLayout& wall : scene.walls) {
        Json corners = Json::array();
        for (const Vec3f& corner : wall.corners) {
            corners.push_back(vecJson(corner));
        }
        walls.push_back({{"name", wall.name}, {"fixture", wall.fixture}, {"fixtureName", wall.fixtureName}, {"linked", wall.linked}, {"corners", corners}, {"pixelCount", wall.pixels.size()}, {"pitch", wall.pitch}});
    }
    doc["walls"] = walls;
    if (coverage != nullptr) {
        Json cov;
        cov["totalArea"] = coverage->totalArea;
        cov["unlit"] = coverage->lit0;
        cov["lit"] = coverage->lit1;
        cov["overlap"] = coverage->lit2;
        cov["overlapUnblended"] = coverage->overlapUnblended;
        cov["surfaces"] = coverage->surfaces;
        cov["samples"] = coverage->samples;
        cov["rayCasts"] = coverage->rayCasts;
        cov["truncated"] = coverage->truncated;
        Json per = Json::array();
        for (const StageSurfaceCoverage& s : coverage->perSurface) {
            per.push_back({{"name", s.name}, {"area", s.area}, {"lit", s.lit}, {"overlap", s.overlap}});
        }
        cov["perSurface"] = per;
        doc["coverage"] = cov;
    }
    Json issues = Json::array();
    for (const StageIssue& issue : scene.issues) {
        issues.push_back(issueJson(issue));
    }
    if (coverage != nullptr) {
        for (const StageIssue& issue : coverage->issues) {
            issues.push_back(issueJson(issue));
        }
    }
    doc["issues"] = issues;
    return doc;
}

bool stagePlanLayout(const std::string& text, StageSimConfig& config) {
    if (text.size() > kStageMaxPlanBytes) {
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return false;
    }
    const auto format = doc.find("format");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != kStagePlanFormat) {
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer() || version->get<int>() != kStageFileVersion) {
        return false;
    }
    const auto stage = doc.find("stage");
    if (stage == doc.end()) {
        return false;
    }
    return stageConfigFromJson(*stage, config);
}

}
