#include "check.hpp"

#include "control/stage_sim_store.hpp"
#include "core/pixel_map.hpp"
#include "core/stage_sim.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace nvj;

constexpr float kAspect = 16.0f / 9.0f;

bool near(double a, double b, double tolerance = 0.0005) {
    return std::fabs(a - b) <= tolerance;
}

bool nearVec(const Vec3f& a, const Vec3f& b, double tolerance = 0.001) {
    return near(a.x, b.x, tolerance) && near(a.y, b.y, tolerance) && near(a.z, b.z, tolerance);
}

OutputSet noOutputs() {
    OutputSet outputs = defaultOutputs();
    for (OutputSpec& spec : outputs) {
        spec.enabled = false;
    }
    return outputs;
}

OutputMapping projectorMap(Vec3f position = {0.0f, 1.5f, 6.0f}, float yaw = 0.0f, float fovY = 30.0f) {
    OutputMapping map;
    map.spatial = defaultSpatialSetup();
    map.spatial.projector.pose.position = position;
    map.spatial.projector.pose.yaw = yaw;
    map.spatial.projector.lens.fovY = fovY;
    return map;
}

OutputSet oneProjector() {
    OutputSet outputs = noOutputs();
    outputs[0].enabled = true;
    outputs[0].map = projectorMap();
    return outputs;
}

OutputSet twoSideBySide(bool blend) {
    OutputSet outputs = noOutputs();
    outputs[0].enabled = true;
    outputs[0].map = projectorMap({-1.2f, 1.5f, 4.0f}, 0.0f, 25.0f);
    outputs[1].enabled = true;
    outputs[1].map = projectorMap({1.2f, 1.5f, 4.0f}, 0.0f, 25.0f);
    if (blend) {
        outputs[0].map.blend.right = 0.25f;
        outputs[1].map.blend.left = 0.25f;
    }
    return outputs;
}

PixelMapConfig matrixConfig(int columns, int rows, int rotation = 0) {
    PixelMapConfig config;
    PixelFixture fixture = makePixelMatrix(columns, rows);
    fixture.serpentine = false;
    fixture.x = 0.0f;
    fixture.y = 0.0f;
    fixture.w = 1.0f;
    fixture.h = 1.0f;
    fixture.rotation = rotation;
    fixture.name = "Wall matrix";
    config.fixtures.push_back(fixture);
    return config;
}

void testPanelPositions() {
    PixelFixture f = makePixelMatrix(4, 3);
    f.serpentine = false;
    f.start = StartCorner::TopLeft;
    f.axis = WireAxis::Rows;
    std::vector<PixelPoint> p = pixelPanelPositions(f);
    CHECK(p.size() == 12);
    CHECK(near(p[0].x, 0.125) && near(p[0].y, 1.0 / 6.0));
    CHECK(near(p[3].x, 0.875) && near(p[3].y, 1.0 / 6.0));
    CHECK(near(p[4].x, 0.125) && near(p[4].y, 0.5));
    CHECK(near(p[11].x, 0.875) && near(p[11].y, 5.0 / 6.0));

    f.serpentine = true;
    p = pixelPanelPositions(f);
    CHECK(near(p[4].x, 0.875) && near(p[4].y, 0.5));
    CHECK(near(p[7].x, 0.125) && near(p[7].y, 0.5));
    CHECK(near(p[8].x, 0.125) && near(p[8].y, 5.0 / 6.0));

    f.serpentine = false;
    f.start = StartCorner::BottomRight;
    p = pixelPanelPositions(f);
    CHECK(near(p[0].x, 0.875) && near(p[0].y, 5.0 / 6.0));
    CHECK(near(p[1].x, 0.625) && near(p[1].y, 5.0 / 6.0));

    f.start = StartCorner::TopLeft;
    f.axis = WireAxis::Columns;
    p = pixelPanelPositions(f);
    CHECK(near(p[0].x, 0.125) && near(p[0].y, 1.0 / 6.0));
    CHECK(near(p[1].x, 0.125) && near(p[1].y, 0.5));
    CHECK(near(p[3].x, 0.375) && near(p[3].y, 1.0 / 6.0));

    f.axis = WireAxis::Rows;
    f.rotation = 90;
    f.flipX = true;
    f.flipY = true;
    f.angle = 33.0f;
    const std::vector<PixelPoint> rotated = pixelPanelPositions(f);
    f.rotation = 0;
    f.flipX = false;
    f.flipY = false;
    f.angle = 0.0f;
    const std::vector<PixelPoint> plain = pixelPanelPositions(f);
    bool same = rotated.size() == plain.size();
    for (size_t i = 0; same && i < plain.size(); ++i) {
        same = near(rotated[i].x, plain[i].x) && near(rotated[i].y, plain[i].y);
    }
    CHECK(same);

    f.x = 0.0f;
    f.y = 0.0f;
    f.w = 1.0f;
    f.h = 1.0f;
    const std::vector<PixelPoint> wire = pixelWirePositions(f, kAspect);
    same = wire.size() == plain.size();
    for (size_t i = 0; same && i < plain.size(); ++i) {
        same = near(wire[i].x, plain[i].x) && near(wire[i].y, plain[i].y);
    }
    CHECK(same);
    f.rotation = 90;
    const std::vector<PixelPoint> wireRotated = pixelWirePositions(f, kAspect);
    CHECK(!near(wireRotated[0].x, plain[0].x) || !near(wireRotated[0].y, plain[0].y));

    PixelFixture strip = makePixelStrip(5);
    p = pixelPanelPositions(strip);
    CHECK(p.size() == 5);
    CHECK(near(p[0].x, 0.1) && near(p[0].y, 0.5));
    CHECK(near(p[4].x, 0.9));

    PixelFixture points;
    points.kind = FixtureKind::Points;
    points.points = {{0.2f, 0.3f}, {0.6f, 0.3f}, {0.2f, 0.9f}};
    p = pixelPanelPositions(points);
    CHECK(p.size() == 3);
    CHECK(near(p[0].x, 0.0) && near(p[0].y, 0.0));
    CHECK(near(p[1].x, 1.0) && near(p[1].y, 0.0));
    CHECK(near(p[2].x, 0.0) && near(p[2].y, 1.0));
    points.points = {{0.5f, 0.5f}};
    p = pixelPanelPositions(points);
    CHECK(p.size() == 1 && near(p[0].x, 0.5) && near(p[0].y, 0.5));
    points.points.clear();
    CHECK(pixelPanelPositions(points).empty());
}

void testNormalizeAndLimits() {
    StageSimConfig config;
    CHECK(isDefaultStage(config));
    config.room.low = {5.0f, 5.0f, 5.0f};
    config.room.high = {5.0f, 5.0f, 5.0f};
    normalizeStage(config);
    CHECK(config.room.high.x >= config.room.low.x + kStageMinRoom - 1e-4f);
    CHECK(config.room.high.y >= config.room.low.y + kStageMinRoom - 1e-4f);
    CHECK(config.room.high.z >= config.room.low.z + kStageMinRoom - 1e-4f);

    config.room.low = {0.0f, 0.0f, 0.0f};
    config.room.high = {9999.0f, 9999.0f, 9999.0f};
    normalizeStage(config);
    CHECK(config.room.high.x <= kStageMaxRoom + 1e-3f);
    CHECK(config.room.high.x > kStageMaxRoom - 1e-3f);

    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    config.room.low = {nan, inf, -inf};
    config.room.high = {nan, nan, nan};
    normalizeStage(config);
    CHECK(std::isfinite(config.room.low.x) && std::isfinite(config.room.low.y) && std::isfinite(config.room.low.z));
    CHECK(std::isfinite(config.room.high.x) && std::isfinite(config.room.high.y) && std::isfinite(config.room.high.z));

    StageSimConfig limits;
    for (int i = 0; i < kStageMaxPlatforms; ++i) {
        CHECK(addStagePlatform(limits, StagePlatform{}));
    }
    CHECK(!addStagePlatform(limits, StagePlatform{}));
    CHECK(limits.platforms.size() == static_cast<size_t>(kStageMaxPlatforms));
    for (int i = 0; i < kStageMaxWalls; ++i) {
        CHECK(addStageWall(limits, StageWall{}));
    }
    CHECK(!addStageWall(limits, StageWall{}));
    for (int i = 0; i < kStageMaxViews; ++i) {
        CHECK(addStageView(limits, StageView{}));
    }
    CHECK(!addStageView(limits, StageView{}));
    CHECK(removeStagePlatform(limits, 0));
    CHECK(!removeStagePlatform(limits, 99));
    CHECK(!removeStagePlatform(limits, -1));
    CHECK(removeStageWall(limits, 0));
    CHECK(!removeStageWall(limits, 99));
    CHECK(removeStageView(limits, 0));
    CHECK(!removeStageView(limits, 99));

    StageSimConfig wild;
    StagePlatform platform;
    platform.size = {-3.0f, nan, 5000.0f};
    platform.yaw = 1e9f;
    platform.name = std::string(200, 'x');
    platform.center = {1e9f, nan, -1e9f};
    CHECK(addStagePlatform(wild, platform));
    const StagePlatform& cleaned = wild.platforms[0];
    CHECK(cleaned.size.x >= 0.01f && cleaned.size.y >= 0.01f && cleaned.size.z <= kStageMaxBox);
    CHECK(cleaned.name.size() <= kStageMaxNameLength);
    CHECK(std::fabs(cleaned.yaw) <= 360.0f);
    CHECK(std::isfinite(cleaned.center.y) && std::fabs(cleaned.center.x) <= kMaxSpatialCoordinate);

    StageWall wall;
    wall.fixture = 500;
    wall.pitch = 400.0f;
    wall.width = 0.0f;
    CHECK(addStageWall(wild, wall));
    CHECK(wild.walls[0].fixture == static_cast<int>(kPixelMaxFixtures) - 1);
    CHECK(wild.walls[0].pitch == 90.0f);
    CHECK(wild.walls[0].width >= 0.01f);
    wall.fixture = -50;
    CHECK(addStageWall(wild, wall));
    CHECK(wild.walls[1].fixture == -1);

    StageSimConfig settings;
    settings.settings.size = 17;
    settings.settings.rate = 0;
    settings.settings.picture = static_cast<StagePicture>(99);
    normalizeStage(settings);
    CHECK(settings.settings.size == kStageSizeCount - 1);
    CHECK(settings.settings.rate == kStageMinRate);
    CHECK(settings.settings.picture == StagePicture::Corners);
    settings.settings.rate = 500;
    normalizeStage(settings);
    CHECK(settings.settings.rate == kStageMaxRate);
    CHECK(stageSizeWidth(0) == 640 && stageSizeHeight(0) == 360);
    CHECK(stageSizeWidth(2) == 1280 && stageSizeHeight(2) == 720);
    CHECK(stageSizeWidth(-4) == 640 && stageSizeWidth(40) == 1280);
    for (int size = 0; size < kStageSizeCount; ++size) {
        CHECK(stageSizeWidth(size) * 9 == stageSizeHeight(size) * 16);
    }
}

StageSimConfig sampleConfig() {
    StageSimConfig config;
    config.room.low = {-6.0f, 0.0f, -3.0f};
    config.room.high = {6.0f, 5.0f, 9.0f};
    StagePlatform platform;
    platform.name = "Riser";
    platform.center = {1.0f, 0.2f, 1.0f};
    platform.size = {3.0f, 0.4f, 2.0f};
    platform.yaw = 15.0f;
    addStagePlatform(config, platform);
    StageWall wall;
    wall.name = "Back wall";
    wall.fixture = 0;
    wall.center = {0.0f, 2.0f, -0.5f};
    wall.width = 4.0f;
    wall.height = 2.0f;
    wall.yaw = 5.0f;
    wall.pitch = -3.0f;
    addStageWall(config, wall);
    StageView view;
    view.name = "FOH";
    view.pose.position = {0.0f, 1.6f, 8.0f};
    view.pose.yaw = 3.0f;
    view.fovY = 42.0f;
    addStageView(config, view);
    config.settings.size = 2;
    config.settings.rate = 24;
    config.settings.picture = StagePicture::Grid;
    config.settings.showCones = false;
    config.settings.showLabels = false;
    return config;
}

void testJson() {
    const StageSimConfig config = sampleConfig();
    const std::string text = stageToJson(config);
    StageSimConfig back;
    CHECK(stageFromJson(text, back));
    CHECK(back == config);
    CHECK(stageToJson(back) == text);

    StageSimConfig defaults;
    CHECK(stageFromJson(stageToJson(defaults), back));
    CHECK(back == defaults);

    nlohmann::json doc = nlohmann::json::parse(text);
    const auto reject = [&](const nlohmann::json& changed) {
        StageSimConfig out = sampleConfig();
        const bool ok = stageFromJson(changed.dump(), out);
        return !ok && out == sampleConfig();
    };
    nlohmann::json bad = doc;
    bad["format"] = "other";
    CHECK(reject(bad));
    bad = doc;
    bad["version"] = 2;
    CHECK(reject(bad));
    bad = doc;
    bad.erase("version");
    CHECK(reject(bad));
    bad = doc;
    bad["room"]["min"] = {1.0, 2.0};
    CHECK(reject(bad));
    bad = doc;
    bad["room"]["max"] = {1.0, "x", 3.0};
    CHECK(reject(bad));
    bad = doc;
    bad["platforms"][0]["size"] = {1.0, 1.0, 5000.0};
    CHECK(reject(bad));
    bad = doc;
    bad["platforms"][0]["name"] = std::string(500, 'n');
    CHECK(reject(bad));
    bad = doc;
    bad["walls"][0]["fixture"] = 999;
    CHECK(reject(bad));
    bad = doc;
    bad["walls"][0]["fixture"] = 1.5;
    CHECK(reject(bad));
    bad = doc;
    bad["walls"][0]["pitch"] = 120.0;
    CHECK(reject(bad));
    bad = doc;
    bad["views"][0]["fovY"] = 1.0;
    CHECK(reject(bad));
    bad = doc;
    bad["settings"]["picture"] = "plasma";
    CHECK(reject(bad));
    bad = doc;
    bad["settings"]["rate"] = 99;
    CHECK(reject(bad));
    bad = doc;
    bad["settings"]["showCones"] = "yes";
    CHECK(reject(bad));
    bad = doc;
    bad["platforms"] = "none";
    CHECK(reject(bad));

    nlohmann::json many = doc;
    for (int i = 0; i < kStageMaxPlatforms + 1; ++i) {
        many["platforms"].push_back(doc["platforms"][0]);
    }
    CHECK(reject(many));
    many = doc;
    for (int i = 0; i < kStageMaxWalls + 1; ++i) {
        many["walls"].push_back(doc["walls"][0]);
    }
    CHECK(reject(many));
    many = doc;
    for (int i = 0; i < kStageMaxViews + 1; ++i) {
        many["views"].push_back(doc["views"][0]);
    }
    CHECK(reject(many));

    StageSimConfig out;
    CHECK(!stageFromJson("", out));
    CHECK(!stageFromJson("[]", out));
    CHECK(!stageFromJson("{", out));
    CHECK(!stageFromJson(std::string(kStageMaxFileBytes + 1, ' '), out));

    nlohmann::json minimal;
    minimal["format"] = kStageFormat;
    minimal["version"] = 1;
    CHECK(stageFromJson(minimal.dump(), out));
    CHECK(out == StageSimConfig{});
}

void testJsonFuzz() {
    const std::string text = stageToJson(sampleConfig());
    std::uint32_t state = 12345u;
    const auto next = [&state]() {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    };
    int accepted = 0;
    for (int round = 0; round < 600; ++round) {
        std::string mutated = text;
        const int edits = 1 + static_cast<int>(next() % 4u);
        for (int e = 0; e < edits; ++e) {
            const size_t pos = next() % mutated.size();
            const unsigned kind = next() % 3u;
            if (kind == 0) {
                mutated[pos] = static_cast<char>(next() % 128u);
            } else if (kind == 1) {
                mutated.erase(pos, 1 + next() % 5u);
            } else {
                mutated.insert(pos, 1, static_cast<char>('0' + next() % 10u));
            }
            if (mutated.empty()) {
                mutated = "x";
            }
        }
        StageSimConfig out;
        if (stageFromJson(mutated, out)) {
            ++accepted;
            StageSimConfig again = out;
            normalizeStage(again);
            CHECK(again == out);
        }
    }
    CHECK(accepted >= 0);
}

void testOrbit() {
    StageOrbit orbit;
    orbit.target = {0.0f, 1.0f, 0.0f};
    orbit.yaw = 0.0f;
    orbit.pitch = 0.0f;
    orbit.distance = 10.0f;
    SpatialDevice device = stageOrbitDevice(orbit, kAspect);
    CHECK(nearVec(device.pose.position, {0.0f, 1.0f, 10.0f}));
    CHECK(near(device.lens.aspect, kAspect, 1e-4));
    const Vec3f forward = forwardOf(device.pose);
    CHECK(near(forward.z, -1.0));

    StageOrbit dragged = orbit;
    stageOrbitDrag(dragged, 100.0f, 0.0f);
    device = stageOrbitDevice(dragged, kAspect);
    CHECK(device.pose.position.x < -1.0f);
    CHECK(nearVec({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}));
    const Vec3f toTarget = {dragged.target.x - device.pose.position.x, dragged.target.y - device.pose.position.y, dragged.target.z - device.pose.position.z};
    CHECK(near(std::sqrt(toTarget.x * toTarget.x + toTarget.y * toTarget.y + toTarget.z * toTarget.z), 10.0, 1e-3));

    StageOrbit panCheck = orbit;
    stageOrbitPan(panCheck, 100.0f, 0.0f);
    CHECK(near(panCheck.target.x, orbit.target.x - 1.5, 1e-3) && near(panCheck.target.y, orbit.target.y, 1e-3) && near(panCheck.target.z, orbit.target.z, 1e-3));
    panCheck = orbit;
    stageOrbitPan(panCheck, 0.0f, 100.0f);
    CHECK(near(panCheck.target.y, orbit.target.y + 1.5, 1e-3) && near(panCheck.target.x, orbit.target.x, 1e-3));
    panCheck = orbit;
    panCheck.distance = 20.0f;
    stageOrbitPan(panCheck, 100.0f, 0.0f);
    CHECK(near(panCheck.target.x, orbit.target.x - 3.0, 1e-3));

    dragged = orbit;
    stageOrbitDrag(dragged, 0.0f, 50.0f);
    device = stageOrbitDevice(dragged, kAspect);
    CHECK(device.pose.position.y > orbit.target.y + 1.0f);

    dragged = orbit;
    stageOrbitDrag(dragged, 0.0f, 100000.0f);
    CHECK(dragged.pitch >= -89.0f && dragged.pitch <= 89.0f);
    stageOrbitDrag(dragged, 0.0f, -300000.0f);
    CHECK(dragged.pitch >= -89.0f && dragged.pitch <= 89.0f);
    for (int i = 0; i < 100; ++i) {
        stageOrbitDrag(dragged, 977.0f, 0.0f);
    }
    CHECK(std::fabs(dragged.yaw) < 360.0f);

    StageOrbit zoomed = orbit;
    stageOrbitZoom(zoomed, 1.0f);
    CHECK(zoomed.distance < orbit.distance);
    stageOrbitZoom(zoomed, -2.0f);
    CHECK(zoomed.distance > orbit.distance);
    for (int i = 0; i < 400; ++i) {
        stageOrbitZoom(zoomed, 5.0f);
    }
    CHECK(near(zoomed.distance, kStageMinOrbitDistance, 1e-4));
    for (int i = 0; i < 400; ++i) {
        stageOrbitZoom(zoomed, -5.0f);
    }
    CHECK(near(zoomed.distance, kStageMaxOrbitDistance, 1e-3));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    stageOrbitZoom(zoomed, nan);
    stageOrbitDrag(zoomed, nan, nan);
    stageOrbitPan(zoomed, nan, nan);
    CHECK(std::isfinite(zoomed.distance) && std::isfinite(zoomed.yaw) && std::isfinite(zoomed.pitch));
    CHECK(std::isfinite(zoomed.target.x) && std::isfinite(zoomed.target.y) && std::isfinite(zoomed.target.z));

    StageOrbit panned = orbit;
    stageOrbitPan(panned, 100.0f, 0.0f);
    CHECK(panned.target.x < orbit.target.x);
    CHECK(near(panned.target.z, orbit.target.z, 1e-3));
    panned = orbit;
    stageOrbitPan(panned, 0.0f, 100.0f);
    CHECK(panned.target.y > orbit.target.y);

    SpatialDevice source;
    source.pose = SpatialPose{Vec3f{2.0f, 1.5f, 8.0f}, 20.0f, -10.0f, 0.0f};
    source.lens.fovY = 33.0f;
    const StageOrbit fromDevice = stageOrbitFromDevice(source, 7.0f);
    const SpatialDevice again = stageOrbitDevice(fromDevice, source.lens.aspect);
    CHECK(nearVec(again.pose.position, source.pose.position, 0.001));
    CHECK(near(again.pose.yaw, source.pose.yaw) && near(again.pose.pitch, source.pose.pitch));
    CHECK(near(again.lens.fovY, 33.0));

    SpatialDevice steep = source;
    steep.pose.pitch = -90.0f;
    CHECK(stageOrbitFromDevice(steep, 5.0f).pitch == -89.0f);
    CHECK(stageOrbitFromDevice(steep, nan).distance == 10.0f);

    StageSimConfig room;
    const StageOrbit start = stageDefaultOrbit(room);
    const SpatialDevice startDevice = stageOrbitDevice(start, kAspect);
    CHECK(startDevice.pose.position.z > start.target.z);
    CHECK(startDevice.pose.position.z <= room.room.high.z + 1.0f);
    CHECK(start.distance >= 3.0f);
}

void testWorldMesh() {
    OutputMapping map = projectorMap();
    map.slice = {0.1f, 0.2f, 0.5f, 0.6f};
    map.flipX = true;
    map.spatial.surfaces[0].uv = {0.25f, 0.1f, 0.75f, 0.9f};
    map.spatial.surfaces[0].divisions = 4;
    const SpatialWorldMesh mesh = buildSpatialWorldMesh(map);
    CHECK(mesh.surfaces == 1);
    CHECK(mesh.vertices.size() == 25);
    CHECK(mesh.indices.size() == 4u * 4u * 6u);
    CHECK(mesh.vertices[0].x < mesh.vertices[4].x);
    CHECK(near(mesh.vertices[0].x, -2.5) && near(mesh.vertices[0].y, 3.0) && near(mesh.vertices[0].z, 0.0));
    CHECK(near(mesh.vertices[24].x, 2.5) && near(mesh.vertices[24].y, 0.1875));
    const TextureCoord first = contentCoords(map, 0.25, 0.1);
    const TextureCoord last = contentCoords(map, 0.75, 0.9);
    CHECK(near(mesh.vertices[0].s, first.u) && near(mesh.vertices[0].t, first.v));
    CHECK(near(mesh.vertices[24].s, last.u) && near(mesh.vertices[24].t, last.v));
    CHECK(near(mesh.vertices[0].q, 1.0));
    CHECK(near(mesh.vertices[0].nz, 1.0) && near(mesh.vertices[0].twoSided, 0.0));
    for (uint32_t index : mesh.indices) {
        CHECK(index < mesh.vertices.size());
    }

    OutputMapping turned = projectorMap();
    turned.spatial.surfaces[0] = wallSurface("Turned", {0.0f, 1.5f, 0.0f}, 4.0f, 2.0f, 35.0f, 10.0f);
    turned.spatial.surfaces[0].divisions = 3;
    const Vec3f turnedNormal = surfaceNormal(turned.spatial.surfaces[0]);
    CHECK(std::fabs(turnedNormal.x) > 0.3f && std::fabs(turnedNormal.y) > 0.05f);
    const SpatialWorldMesh turnedMesh = buildSpatialWorldMesh(turned);
    CHECK(turnedMesh.vertices.size() == 16);
    for (const SpatialWorldVertex& vertex : turnedMesh.vertices) {
        CHECK(near(vertex.nx, turnedNormal.x, 1e-4) && near(vertex.ny, turnedNormal.y, 1e-4) && near(vertex.nz, turnedNormal.z, 1e-4));
    }

    map.spatial.surfaces[0].doubleSided = true;
    CHECK(buildSpatialWorldMesh(map).vertices[0].twoSided == 1.0f);

    OutputMapping off = map;
    off.spatial.enabled = false;
    CHECK(buildSpatialWorldMesh(off).vertices.empty());

    OutputMapping twoSurfaces = projectorMap();
    twoSurfaces.spatial.surfaces.push_back(wallSurface("Side", {4.0f, 1.5f, 1.0f}, 3.0f, 2.0f, 90.0f, 0.0f));
    CHECK(buildSpatialWorldMesh(twoSurfaces).surfaces == 2);
    OutputMapping broken = projectorMap();
    broken.spatial.surfaces[0].corners[1] = broken.spatial.surfaces[0].corners[0];
    broken.spatial.surfaces[0].corners[2] = broken.spatial.surfaces[0].corners[0];
    broken.spatial.surfaces[0].corners[3] = broken.spatial.surfaces[0].corners[0];
    CHECK(buildSpatialWorldMesh(broken).surfaces == 0);

    OutputMapping viewer = projectorMap();
    viewer.spatial.source = SpatialSource::ViewerCamera;
    viewer.spatial.camera.pose.position = {1.0f, 1.6f, 8.0f};
    viewer.slice = {0.0f, 0.0f, 1.0f, 1.0f};
    const SpatialWorldMesh viewMesh = buildSpatialWorldMesh(viewer);
    CHECK(viewMesh.vertices.size() == 25);
    bool matches = true;
    for (const SpatialWorldVertex& v : viewMesh.vertices) {
        const ProjectedPoint seen = projectPoint(viewer.spatial.camera, {v.x, v.y, v.z});
        const TextureCoord tc = contentCoords(viewer, seen.x, seen.y);
        matches = matches && v.q > 0.0f && near(v.s / v.q, tc.u, 0.002) && near(v.t / v.q, tc.v, 0.002);
    }
    CHECK(matches);
    viewer.flipY = true;
    const SpatialWorldMesh flipped = buildSpatialWorldMesh(viewer);
    bool flippedMatches = true;
    for (const SpatialWorldVertex& v : flipped.vertices) {
        const ProjectedPoint seen = projectPoint(viewer.spatial.camera, {v.x, v.y, v.z});
        const TextureCoord tc = contentCoords(viewer, seen.x, seen.y);
        flippedMatches = flippedMatches && near(v.s / v.q, tc.u, 0.002) && near(v.t / v.q, tc.v, 0.002);
    }
    CHECK(flippedMatches);

    const SpatialMesh clipMesh = buildSpatialMesh(map);
    CHECK(clipMesh.stats.surfaces == buildSpatialWorldMesh(map).surfaces);
}

void testSceneProjectors() {
    const StageSimConfig config;
    StageScene scene = buildStageScene(config, oneProjector(), nullptr);
    CHECK(scene.projectors.size() == 1);
    CHECK(scene.outputsPlaced == 1 && scene.outputsFlat == 0);
    CHECK(scene.surfaces == 1);
    CHECK(scene.projectors[0].name == "Output 1");
    CHECK(scene.projectors[0].output == 0 && scene.projectors[0].slice == 0);
    CHECK(scene.projectors[0].mesh.surfaces == 1);
    CHECK(near(scene.projectors[0].throwRatio, throwRatioFromFovY(30.0f, kAspect), 1e-4));
    CHECK(!(scene.projectors[0].coneHit[0] && scene.projectors[0].coneHit[1] && scene.projectors[0].coneHit[2] && scene.projectors[0].coneHit[3]));
    OutputSet tight = oneProjector();
    tight[0].map.spatial.projector.lens.fovY = 15.0f;
    const StageScene tightScene = buildStageScene(config, tight, nullptr);
    for (size_t k = 0; k < 4; ++k) {
        CHECK(tightScene.projectors[0].coneHit[k]);
        CHECK(near(tightScene.projectors[0].coneEnd[k].z, 0.0, 1e-3));
    }
    CHECK(tightScene.projectors[0].coneEnd[0].x < tightScene.projectors[0].coneEnd[1].x);
    CHECK(tightScene.projectors[0].coneEnd[0].y > tightScene.projectors[0].coneEnd[3].y);
    CHECK(scene.projectors[0].coneEnd[0].x < scene.projectors[0].coneEnd[1].x);
    CHECK(scene.projectors[0].coneEnd[0].y > scene.projectors[0].coneEnd[3].y);
    CHECK(!scene.hasErrors());
    CHECK(scene.issues.empty());
    CHECK(scene.bytes() > 0);

    OutputSet outputs = noOutputs();
    scene = buildStageScene(config, outputs, nullptr);
    CHECK(scene.projectors.empty());
    CHECK(scene.issues.size() == 1);
    CHECK(scene.issues[0].text.find("No output with a 3D mapping") == 0);

    outputs = oneProjector();
    outputs[1].enabled = true;
    scene = buildStageScene(config, outputs, nullptr);
    CHECK(scene.projectors.size() == 1);
    CHECK(scene.outputsFlat == 1);
    bool flatWarning = false;
    for (const StageIssue& issue : scene.issues) {
        flatWarning = flatWarning || issue.text.find("without a 3D mapping") != std::string::npos;
    }
    CHECK(flatWarning);

    outputs = oneProjector();
    outputs[0].enabled = false;
    CHECK(buildStageScene(config, outputs, nullptr).projectors.empty());

    outputs = oneProjector();
    OutputSlice slice;
    slice.name = "Left";
    slice.map = projectorMap({-1.0f, 1.5f, 6.0f});
    outputs[0].slices.push_back(slice);
    OutputSlice hidden;
    hidden.name = "Hidden";
    hidden.enabled = false;
    hidden.map = projectorMap({1.0f, 1.5f, 6.0f});
    outputs[0].slices.push_back(hidden);
    scene = buildStageScene(config, outputs, nullptr);
    CHECK(scene.projectors.size() == 2);
    CHECK(scene.projectors[0].slice == 0 && scene.projectors[1].slice == 1);
    CHECK(scene.projectors[1].name == "Output 1 / Left");
    CHECK(near(scene.projectors[1].map.spatial.projector.pose.position.x, -1.0));

    outputs = oneProjector();
    outputs[0].map.spatial.projector.pose.position = {0.0f, 1.5f, 40.0f};
    scene = buildStageScene(config, outputs, nullptr);
    bool outside = false;
    for (const StageIssue& issue : scene.issues) {
        outside = outside || issue.text.find("sits outside the room") != std::string::npos;
    }
    CHECK(outside);

    outputs = oneProjector();
    outputs[0].map.spatial.surfaces[0].corners[0].z = -30.0f;
    scene = buildStageScene(config, outputs, nullptr);
    bool reaches = false;
    for (const StageIssue& issue : scene.issues) {
        reaches = reaches || issue.text.find("reaches outside the room") != std::string::npos;
    }
    CHECK(reaches);

    outputs = oneProjector();
    outputs[0].map.spatial.surfaces.clear();
    scene = buildStageScene(config, outputs, nullptr);
    bool noSurface = false;
    for (const StageIssue& issue : scene.issues) {
        noSurface = noSurface || issue.text.find("no usable surface") != std::string::npos;
    }
    CHECK(noSurface);
    for (size_t k = 0; k < 4; ++k) {
        CHECK(!scene.projectors[0].coneHit[k]);
        CHECK(near(std::sqrt(std::pow(scene.projectors[0].coneEnd[k].x - 0.0, 2) + std::pow(scene.projectors[0].coneEnd[k].y - 1.5, 2) + std::pow(scene.projectors[0].coneEnd[k].z - 6.0, 2)), kStageConeFallback, 0.01));
    }

    outputs = noOutputs();
    OutputSlice extra;
    extra.map = projectorMap();
    for (int out = 0; out < kMaxOutputs; ++out) {
        outputs[static_cast<size_t>(out)].enabled = true;
        outputs[static_cast<size_t>(out)].map = projectorMap();
        for (int s = 0; s < kMaxSlices; ++s) {
            outputs[static_cast<size_t>(out)].slices.push_back(extra);
        }
    }
    scene = buildStageScene(config, outputs, nullptr);
    CHECK(scene.projectors.size() <= static_cast<size_t>(kStageMaxProjectors));
    CHECK(!scene.projectors.empty());

    outputs = oneProjector();
    outputs[0].map.spatial.source = SpatialSource::ViewerCamera;
    scene = buildStageScene(config, outputs, nullptr);
    CHECK(scene.projectors[0].viewerSource);
    outputs[0].map.blend.left = 0.1f;
    CHECK(buildStageScene(config, outputs, nullptr).projectors[0].hasBlend);
}

void testSceneWalls() {
    StageSimConfig config;
    StageWall wall;
    wall.name = "Panel";
    wall.fixture = 0;
    wall.center = {0.0f, 2.0f, -0.2f};
    wall.width = 4.0f;
    wall.height = 2.0f;
    addStageWall(config, wall);

    PixelMapConfig pixels = matrixConfig(4, 2);
    StageScene scene = buildStageScene(config, oneProjector(), &pixels);
    CHECK(scene.walls.size() == 1);
    const StageWallLayout layout = scene.walls[0];
    CHECK(layout.linked && layout.fixtureName == "Wall matrix");
    CHECK(layout.pixels.size() == 8);
    CHECK(near(layout.pitch, 1.0, 1e-4));
    CHECK(nearVec(layout.pixels[0], {-1.5f, 2.5f, -0.2f}));
    CHECK(nearVec(layout.pixels[3], {1.5f, 2.5f, -0.2f}));
    CHECK(nearVec(layout.pixels[4], {-1.5f, 1.5f, -0.2f}));
    CHECK(nearVec(layout.pixels[7], {1.5f, 1.5f, -0.2f}));
    CHECK(nearVec(layout.corners[0], {-2.0f, 3.0f, -0.2f}));
    CHECK(nearVec(layout.corners[2], {2.0f, 1.0f, -0.2f}));

    pixels.fixtures[0].rotation = 90;
    pixels.fixtures[0].flipX = true;
    scene = buildStageScene(config, oneProjector(), &pixels);
    CHECK(nearVec(scene.walls[0].pixels[0], layout.pixels[0]));

    pixels.fixtures[0].start = StartCorner::BottomRight;
    scene = buildStageScene(config, oneProjector(), &pixels);
    CHECK(nearVec(scene.walls[0].pixels[0], {1.5f, 1.5f, -0.2f}));

    scene = buildStageScene(config, oneProjector(), nullptr);
    CHECK(scene.walls.size() == 1 && !scene.walls[0].linked && scene.walls[0].pixels.empty());
    bool missing = false;
    for (const StageIssue& issue : scene.issues) {
        missing = missing || issue.text.find("does not exist") != std::string::npos;
    }
    CHECK(missing);

    pixels = matrixConfig(4, 2);
    pixels.fixtures[0].enabled = false;
    scene = buildStageScene(config, oneProjector(), &pixels);
    bool off = false;
    for (const StageIssue& issue : scene.issues) {
        off = off || issue.text.find("switched off") != std::string::npos;
    }
    CHECK(off);

    config.walls[0].fixture = -1;
    scene = buildStageScene(config, oneProjector(), &pixels);
    CHECK(scene.walls.size() == 1 && !scene.walls[0].linked);
    CHECK(scene.issues.empty());

    config.walls[0].fixture = 0;
    config.walls[0].enabled = false;
    CHECK(buildStageScene(config, oneProjector(), &pixels).walls.empty());

    config.walls[0].enabled = true;
    config.walls[0].center = {0.0f, 2.0f, 50.0f};
    pixels.fixtures[0].enabled = true;
    scene = buildStageScene(config, oneProjector(), &pixels);
    bool wallOutside = false;
    for (const StageIssue& issue : scene.issues) {
        wallOutside = wallOutside || issue.text.find("LED wall sits outside") != std::string::npos;
    }
    CHECK(wallOutside);

    PixelMapConfig strip;
    strip.fixtures.push_back(makePixelStrip(10));
    config.walls[0].center = {0.0f, 2.0f, 0.0f};
    config.walls[0].width = 5.0f;
    config.walls[0].height = 0.1f;
    scene = buildStageScene(config, oneProjector(), &strip);
    CHECK(scene.walls[0].pixels.size() == 10);
    CHECK(near(scene.walls[0].pitch, 0.5, 1e-4));
    CHECK(near(scene.walls[0].pixels[0].y, 2.0, 1e-4));

    PixelMapConfig ring;
    ring.fixtures.push_back(makePixelRing(12));
    scene = buildStageScene(config, oneProjector(), &ring);
    CHECK(scene.walls[0].pixels.size() == 12);
    CHECK(scene.walls[0].pitch > 0.0f);
}

void testWallColors() {
    PixelMapConfig config = matrixConfig(4, 2);
    std::vector<std::uint8_t> picture(8u * 8u * 4u, 255);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            std::uint8_t* p = &picture[(static_cast<size_t>(y) * 8u + static_cast<size_t>(x)) * 4u];
            const bool left = x < 4;
            p[0] = left ? 255 : 0;
            p[1] = 0;
            p[2] = left ? 0 : 255;
            p[3] = 255;
        }
    }
    PixelSource source;
    source.width = 8;
    source.height = 8;
    source.rgba = picture.data();
    source.bottomUp = false;

    const auto colorsFor = [&](int rotation, std::vector<std::uint8_t>& rgb, StageWallLayout& layout) {
        PixelMapConfig local = config;
        local.fixtures[0].rotation = rotation;
        normalizePixelMap(local);
        const PixelPlan plan = compilePixelMap(local, kAspect);
        std::vector<std::uint8_t> channels;
        std::vector<PixelDot> dots;
        PixelFrameStats stats;
        composePixels(local, plan, &source, PixelTest::Off, 0.0, channels, &dots, stats);
        StageSimConfig stage;
        StageWall wall;
        wall.fixture = 0;
        wall.center = {0.0f, 2.0f, 0.0f};
        wall.width = 4.0f;
        wall.height = 2.0f;
        addStageWall(stage, wall);
        const StageScene scene = buildStageScene(stage, oneProjector(), &local);
        layout = scene.walls[0];
        return stageWallColors(layout, plan, dots, rgb);
    };

    std::vector<std::uint8_t> rgb;
    StageWallLayout layout;
    CHECK(colorsFor(0, rgb, layout));
    CHECK(rgb.size() == 24);
    for (size_t i = 0; i < layout.pixels.size(); ++i) {
        const bool leftSide = layout.pixels[i].x < 0.0f;
        CHECK(leftSide ? rgb[i * 3] > 200 && rgb[i * 3 + 2] < 20 : rgb[i * 3] < 20 && rgb[i * 3 + 2] > 200);
    }
    CHECK(colorsFor(180, rgb, layout));
    for (size_t i = 0; i < layout.pixels.size(); ++i) {
        const bool leftSide = layout.pixels[i].x < 0.0f;
        CHECK(leftSide ? rgb[i * 3] < 20 && rgb[i * 3 + 2] > 200 : rgb[i * 3] > 200 && rgb[i * 3 + 2] < 20);
    }

    PixelPlan plan;
    PixelFixturePlan entry;
    entry.fixture = 0;
    entry.first = 0;
    entry.count = 8;
    plan.fixtures.push_back(entry);
    std::vector<PixelDot> dots(8);
    for (size_t i = 0; i < 8; ++i) {
        dots[i].r = static_cast<std::uint8_t>(i * 10);
        dots[i].g = static_cast<std::uint8_t>(i * 10 + 1);
        dots[i].b = static_cast<std::uint8_t>(i * 10 + 2);
    }
    StageWallLayout manual;
    manual.fixture = 0;
    manual.linked = true;
    manual.pixels.assign(8, Vec3f{});
    CHECK(stageWallColors(manual, plan, dots, rgb));
    CHECK(rgb[3 * 5] == 50 && rgb[3 * 5 + 1] == 51 && rgb[3 * 5 + 2] == 52);

    manual.pixels.assign(7, Vec3f{});
    CHECK(!stageWallColors(manual, plan, dots, rgb));
    CHECK(rgb.size() == 21);
    bool dark = true;
    for (std::uint8_t byte : rgb) {
        dark = dark && byte == 0;
    }
    CHECK(dark);

    manual.pixels.assign(8, Vec3f{});
    CHECK(!stageWallColors(manual, plan, std::vector<PixelDot>(4), rgb));
    manual.fixture = 3;
    CHECK(!stageWallColors(manual, plan, dots, rgb));
    manual.fixture = 0;
    manual.linked = false;
    CHECK(!stageWallColors(manual, plan, dots, rgb));
    manual.linked = true;
    plan.fixtures[0].first = -1;
    CHECK(!stageWallColors(manual, plan, dots, rgb));
    plan.fixtures[0].first = 4;
    CHECK(!stageWallColors(manual, plan, dots, rgb));
    CHECK(!stageWallColors(manual, PixelPlan{}, dots, rgb));
}

void testCoverage() {
    const StageSimConfig config;
    StageScene scene = buildStageScene(config, oneProjector(), nullptr);
    StageCoverage coverage = computeStageCoverage(scene);
    CHECK(coverage.surfaces == 1);
    CHECK(near(coverage.totalArea, 5.0 * 2.8125, 0.01));
    CHECK(coverage.lit0 < coverage.totalArea * 0.02f);
    CHECK(near(coverage.lit1, coverage.totalArea, coverage.totalArea * 0.03));
    CHECK(coverage.lit2 == 0.0f);
    CHECK(coverage.samples == kStageCoverageSamples * kStageCoverageSamples);
    CHECK(!coverage.truncated);
    CHECK(coverage.issues.empty());
    CHECK(coverage.perSurface.size() == 1 && coverage.perSurface[0].name == "Wall");

    OutputSet away = oneProjector();
    away[0].map.spatial.projector.pose.yaw = 180.0f;
    scene = buildStageScene(config, away, nullptr);
    coverage = computeStageCoverage(scene);
    CHECK(near(coverage.lit0, coverage.totalArea, coverage.totalArea * 0.001));
    CHECK(coverage.lit1 == 0.0f);
    bool unlit = false;
    for (const StageIssue& issue : coverage.issues) {
        unlit = unlit || issue.text.find("not reached by any projector") != std::string::npos;
    }
    CHECK(unlit);

    OutputSet mostly = oneProjector();
    mostly[0].map.spatial.projector.lens.fovY = 24.0f;
    coverage = computeStageCoverage(buildStageScene(config, mostly, nullptr));
    const float unlitShare = coverage.lit0 / (coverage.lit0 + coverage.lit1 + coverage.lit2);
    CHECK(unlitShare > 0.05f && unlitShare < 0.45f);
    bool partlyUnlit = false;
    for (const StageIssue& issue : coverage.issues) {
        partlyUnlit = partlyUnlit || issue.text.find("not reached by any projector") != std::string::npos;
    }
    CHECK(partlyUnlit);
    CHECK(coverage.rayCasts > 0);
    CHECK(computeStageCoverage(buildStageScene(config, away, nullptr)).rayCasts == 0);

    OutputSet narrow = oneProjector();
    narrow[0].map.spatial.projector.lens.fovY = 15.0f;
    coverage = computeStageCoverage(buildStageScene(config, narrow, nullptr));
    CHECK(coverage.lit1 > 0.0f && coverage.lit0 > 0.0f);
    CHECK(near(coverage.lit0 + coverage.lit1 + coverage.lit2, coverage.totalArea, coverage.totalArea * 0.001));

    coverage = computeStageCoverage(buildStageScene(config, twoSideBySide(false), nullptr));
    CHECK(coverage.surfaces == 1);
    CHECK(coverage.lit2 > 0.0f);
    CHECK(coverage.lit1 > 0.0f);
    CHECK(coverage.overlapUnblended > 0.0f);
    CHECK(coverage.perSurface.size() == 1);
    CHECK(coverage.perSurface[0].overlap > 0.0f);
    CHECK(near(coverage.perSurface[0].overlap, coverage.lit2, coverage.lit2 * 0.001));
    CHECK(near(coverage.perSurface[0].lit, coverage.lit1 + coverage.lit2, coverage.totalArea * 0.001));
    bool stacked = false;
    for (const StageIssue& issue : coverage.issues) {
        stacked = stacked || issue.text.find("overlap without edge blending") != std::string::npos;
    }
    CHECK(stacked);

    const StageCoverage blended = computeStageCoverage(buildStageScene(config, twoSideBySide(true), nullptr));
    CHECK(near(blended.lit2, coverage.lit2, coverage.lit2 * 0.001));
    CHECK(blended.overlapUnblended < coverage.overlapUnblended * 0.25f);
    CHECK(blended.overlapUnblended == 0.0f);
    CHECK(blended.issues.size() < coverage.issues.size());

    OutputSet occluded = oneProjector();
    SpatialSurface blocker = wallSurface("Blocker", {0.0f, 1.5f, 3.0f}, 6.0f, 6.0f, 0.0f, 0.0f);
    occluded[0].map.spatial.surfaces.push_back(blocker);
    coverage = computeStageCoverage(buildStageScene(config, occluded, nullptr));
    CHECK(coverage.surfaces == 2);
    float wallLit = 0.0f;
    for (const StageSurfaceCoverage& s : coverage.perSurface) {
        if (s.name == "Wall") {
            wallLit = s.lit;
        }
    }
    CHECK(wallLit < 0.01f);

    OutputSet shared = oneProjector();
    shared[1].enabled = true;
    shared[1].map = projectorMap({0.3f, 1.5f, 6.0f});
    coverage = computeStageCoverage(buildStageScene(config, shared, nullptr));
    CHECK(coverage.surfaces == 1);
    CHECK(near(coverage.totalArea, 5.0 * 2.8125, 0.01));

    CHECK(computeStageCoverage(StageScene{}).surfaces == 0);
    CHECK(computeStageCoverage(StageScene{}).issues.empty());

    OutputSet heavy = noOutputs();
    OutputMapping many = projectorMap();
    many.spatial.surfaces.clear();
    for (int i = 0; i < kMaxSpatialSurfaces; ++i) {
        many.spatial.surfaces.push_back(wallSurface("S" + std::to_string(i), {-3.0f + 0.4f * static_cast<float>(i), 1.5f, 0.0f}, 0.35f, 2.0f, 0.0f, 0.0f));
    }
    for (int out = 0; out < kMaxOutputs; ++out) {
        heavy[static_cast<size_t>(out)].enabled = true;
        heavy[static_cast<size_t>(out)].map = many;
        for (int s = 0; s < kMaxSlices - 1; ++s) {
            OutputSlice slice;
            slice.map = many;
            heavy[static_cast<size_t>(out)].slices.push_back(slice);
        }
    }
    const StageScene big = buildStageScene(config, heavy, nullptr);
    CHECK(big.projectors.size() == static_cast<size_t>(kStageMaxProjectors));
    const auto start = std::chrono::steady_clock::now();
    coverage = computeStageCoverage(big);
    const double millis = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    CHECK(coverage.truncated);
    CHECK(coverage.rayCasts <= kStageMaxRayCasts + 1);
    CHECK(millis < 5000.0);
    bool limited = false;
    for (const StageIssue& issue : coverage.issues) {
        limited = limited || issue.text.find("work limit") != std::string::npos;
    }
    CHECK(limited);
}

void testViewChoices() {
    StageSimConfig config = sampleConfig();
    OutputSet outputs = oneProjector();
    outputs[1].enabled = true;
    outputs[1].map = projectorMap({1.0f, 1.5f, 6.0f});
    outputs[1].map.spatial.source = SpatialSource::ViewerCamera;
    const StageScene scene = buildStageScene(config, outputs, nullptr);
    const std::vector<StageViewChoice> choices = stageViewChoices(config, scene);
    CHECK(choices.size() == 3 + 2 + 1 + 1);
    CHECK(choices[0].kind == StageViewKind::Audience && choices[0].name == "Audience");
    CHECK(choices[1].kind == StageViewKind::Top);
    CHECK(choices[2].kind == StageViewKind::Side);
    CHECK(choices[3].kind == StageViewKind::Projector && choices[3].index == 0);
    CHECK(choices[4].kind == StageViewKind::Projector && choices[4].index == 1);
    CHECK(choices[5].kind == StageViewKind::Viewer && choices[5].index == 1);
    CHECK(choices[6].kind == StageViewKind::Saved && choices[6].name == "FOH");
    CHECK(near(choices[6].device.lens.fovY, 42.0));
    CHECK(nearVec(choices[6].device.pose.position, {0.0f, 1.6f, 8.0f}));

    CHECK(choices[3].device == scene.projectors[0].map.spatial.projector);
    CHECK(choices[5].device == scene.projectors[1].map.spatial.camera);

    const Vec3f topForward = forwardOf(choices[1].device.pose);
    CHECK(topForward.y < -0.99f);
    CHECK(choices[1].device.pose.position.y > config.room.high.y * 0.5f);
    const ProjectedPoint seenFromTop = projectPoint(choices[1].device, {0.0f, 0.0f, 0.0f});
    CHECK(seenFromTop.inFront && seenFromTop.inside);

    const Vec3f audienceForward = forwardOf(choices[0].device.pose);
    CHECK(audienceForward.z < -0.8f);
    CHECK(choices[0].device.pose.position.z > config.room.high.z - 1.0f);
    const ProjectedPoint wallSeen = projectPoint(choices[0].device, {0.0f, 1.6f, 0.0f});
    CHECK(wallSeen.inFront && wallSeen.inside);

    const Vec3f sideForward = forwardOf(choices[2].device.pose);
    CHECK(sideForward.x < -0.8f);
    CHECK(choices[2].device.pose.position.x > config.room.high.x);

    const std::vector<StageViewChoice> empty = stageViewChoices(StageSimConfig{}, StageScene{});
    CHECK(empty.size() == 3);
    for (const StageViewChoice& choice : empty) {
        CHECK(std::isfinite(choice.device.pose.position.x) && std::isfinite(choice.device.pose.position.y) && std::isfinite(choice.device.pose.position.z));
    }
}

void testPictures() {
    std::vector<std::uint8_t> rgba;
    fillStagePicture(StagePicture::Grid, 0.0, 320, 180, rgba);
    CHECK(rgba.size() == 320u * 180u * 4u);
    const auto at = [&](int x, int y, int channel) { return static_cast<int>(rgba[(static_cast<size_t>(y) * 320u + static_cast<size_t>(x)) * 4u + static_cast<size_t>(channel)]); };
    CHECK(at(0, 0, 0) == 255 && at(0, 0, 1) == 255 && at(0, 0, 2) == 255);
    CHECK(at(319, 179, 0) == 255 && at(319, 179, 1) == 255);
    CHECK(at(160, 179, 0) == 255 && at(160, 179, 1) == 255 && at(160, 179, 2) == 255);
    CHECK(at(160, 177, 0) == 255 && at(160, 177, 1) == 255 && at(160, 177, 2) == 255);
    CHECK(at(160, 0, 0) == 255 && at(160, 0, 1) == 255 && at(160, 0, 2) == 255);
    CHECK(at(0, 90, 0) == 255 && at(0, 90, 1) == 255 && at(0, 90, 2) == 255);
    CHECK(at(319, 90, 0) == 255 && at(319, 90, 1) == 255 && at(319, 90, 2) == 255);
    CHECK(at(10, 10, 0) == 255 && at(10, 10, 1) < 60 && at(10, 10, 2) < 60);
    CHECK(at(310, 10, 1) == 255 && at(310, 10, 0) < 60);
    CHECK(at(310, 170, 2) == 255 && at(310, 170, 0) < 100);
    CHECK(at(10, 170, 0) == 255 && at(10, 170, 1) == 255 && at(10, 170, 2) < 100);
    CHECK(at(160, 20, 0) > 200);
    CHECK(at(150, 25, 3) == 255);
    std::vector<std::uint8_t> again;
    fillStagePicture(StagePicture::Grid, 99.0, 320, 180, again);
    CHECK(again == rgba);

    fillStagePicture(StagePicture::Bars, 0.0, 160, 90, rgba);
    CHECK(rgba.size() == 160u * 90u * 4u);
    CHECK(rgba[(10u * 160u + 5u) * 4u] == 255 && rgba[(10u * 160u + 5u) * 4u + 1] == 255);
    fillStagePicture(StagePicture::Corners, 0.0, 160, 90, rgba);
    CHECK(rgba[(5u * 160u + 5u) * 4u] == 255 && rgba[(5u * 160u + 5u) * 4u + 1] == 0);
    fillStagePicture(StagePicture::Program, 0.0, 16, 9, rgba);
    CHECK(rgba.size() == 16u * 9u * 4u);
    fillStagePicture(StagePicture::Grid, 0.0, 0, -5, rgba);
    CHECK(rgba.size() == 4u);

    for (int i = 0; i < kStagePictureCount; ++i) {
        StagePicture back = StagePicture::Program;
        CHECK(stagePictureFromName(stagePictureName(static_cast<StagePicture>(i)), back));
        CHECK(back == static_cast<StagePicture>(i));
    }
    StagePicture unknown = StagePicture::Bars;
    CHECK(!stagePictureFromName("plasma", unknown));
    CHECK(unknown == StagePicture::Bars);
}

void testPlanExport() {
    const StageSimConfig config = sampleConfig();
    PixelMapConfig pixels = matrixConfig(4, 2);
    const OutputSet outputs = twoSideBySide(true);
    const StageScene scene = buildStageScene(config, outputs, &pixels);
    const StageCoverage coverage = computeStageCoverage(scene);
    const nlohmann::json plan = stagePlanToJson("Test venue", outputs, &pixels, config, scene, &coverage);
    CHECK(plan["format"] == kStagePlanFormat);
    CHECK(plan["version"] == 1);
    CHECK(plan["convention"] == kSpatialConvention);
    CHECK(plan["venue"]["format"] == kVenueFormat);
    CHECK(plan["venue"]["name"] == "Test venue");
    CHECK(plan["stage"]["format"] == kStageFormat);
    CHECK(plan.contains("pixelmap"));
    CHECK(plan["projectors"].size() == 2);
    CHECK(plan["projectors"][0]["matrices"].contains("viewProjection"));
    CHECK(plan["projectors"][0]["matrices"]["viewProjection"].size() == 16);
    CHECK(plan["projectors"][0]["cone"].size() == 4);
    CHECK(plan["projectors"][0]["surfaces"].size() == 1);
    CHECK(plan["projectors"][0]["edgeBlend"] == true);
    CHECK(plan["projectors"][0]["source"] == "surface");
    CHECK(plan["walls"].size() == 1);
    CHECK(plan["walls"][0]["pixelCount"] == 8);
    CHECK(plan["coverage"]["surfaces"] == 1);
    CHECK(plan["issues"].is_array());

    const std::string text = plan.dump(2);
    CHECK(text.size() < kStageMaxPlanBytes);
    StageSimConfig layout;
    CHECK(stagePlanLayout(text, layout));
    CHECK(layout == config);

    const nlohmann::json withoutPixels = stagePlanToJson("x", outputs, nullptr, config, scene, nullptr);
    CHECK(!withoutPixels.contains("pixelmap"));
    CHECK(!withoutPixels.contains("coverage"));
    PixelMapConfig emptyPixels;
    CHECK(!stagePlanToJson("x", outputs, &emptyPixels, config, scene, nullptr).contains("pixelmap"));

    CHECK(!stagePlanLayout("", layout));
    CHECK(!stagePlanLayout("{}", layout));
    CHECK(!stagePlanLayout("[1]", layout));
    nlohmann::json wrong = plan;
    wrong["format"] = "nyrexvj-venue";
    CHECK(!stagePlanLayout(wrong.dump(), layout));
    wrong = plan;
    wrong["version"] = 7;
    CHECK(!stagePlanLayout(wrong.dump(), layout));
    wrong = plan;
    wrong.erase("stage");
    CHECK(!stagePlanLayout(wrong.dump(), layout));
    wrong = plan;
    wrong["stage"]["room"]["min"] = {1, 2};
    StageSimConfig keep = sampleConfig();
    CHECK(!stagePlanLayout(wrong.dump(), keep));
    CHECK(keep == sampleConfig());
    CHECK(!stagePlanLayout(std::string(kStageMaxPlanBytes + 1, ' '), layout));

    OutputSet loaded;
    std::string name;
    std::string error;
    CHECK(venueFromJson(plan["venue"], name, loaded, error));
    CHECK(name == "Test venue");
    CHECK(loaded[0].map.spatial.enabled && loaded[1].map.spatial.enabled);
    CHECK(loaded[0].map == outputs[0].map);
}

std::filesystem::path scratchFile(const char* name) {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "nyrexvj-stagesim-test";
    std::filesystem::create_directories(dir);
    const std::filesystem::path file = dir / name;
    std::error_code ec;
    std::filesystem::remove(file, ec);
    std::filesystem::remove(file.string() + ".tmp", ec);
    std::filesystem::remove(file.string() + ".damaged", ec);
    return file;
}

void testStore() {
    const std::filesystem::path file = scratchFile("stagesim.json");
    {
        StageSimStore store(file);
        CHECK(!store.load());
        CHECK(!store.loaded() && !store.damaged() && !store.dirty());
        CHECK(store.config() == StageSimConfig{});
        store.setConfig(StageSimConfig{});
        CHECK(!store.dirty());
        store.update(5.0);
    }
    CHECK(!std::filesystem::exists(file));

    {
        StageSimStore store(file);
        store.setConfig(sampleConfig());
        CHECK(store.dirty());
        store.update(0.2);
        CHECK(store.dirty());
        CHECK(!std::filesystem::exists(file));
        store.update(0.4);
        CHECK(!store.dirty());
        CHECK(std::filesystem::exists(file));
        CHECK(!std::filesystem::exists(file.string() + ".tmp"));
        store.setConfig(sampleConfig());
        CHECK(!store.dirty());
    }
    {
        StageSimStore store(file);
        CHECK(store.load());
        CHECK(store.loaded());
        CHECK(store.config() == sampleConfig());
        StageSimConfig changed = sampleConfig();
        changed.settings.rate = 9;
        store.setConfig(changed);
        CHECK(store.dirty());
    }
    {
        StageSimStore store(file);
        CHECK(store.load());
        CHECK(store.config().settings.rate == 9);
    }

    {
        std::ofstream broken(file, std::ios::binary | std::ios::trunc);
        broken << "{\"format\":\"nyrexvj-stage\",\"version\":1,\"room\":[}";
    }
    {
        StageSimStore store(file);
        CHECK(!store.load());
        CHECK(store.damaged());
        CHECK(store.config() == StageSimConfig{});
        CHECK(std::filesystem::exists(file.string() + ".damaged"));
        std::ifstream copy(file.string() + ".damaged", std::ios::binary);
        std::ostringstream buffer;
        buffer << copy.rdbuf();
        CHECK(buffer.str().find("room") != std::string::npos);
    }

    const std::filesystem::path blocked = std::filesystem::temp_directory_path() / "nyrexvj-stagesim-test" / "missing-dir" / "x.json";
    {
        StageSimStore store(blocked);
        store.setConfig(sampleConfig());
        CHECK(!store.save());
    }
    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::temp_directory_path() / "nyrexvj-stagesim-test", ec);
}

void testBenchmark(bool report) {
    const StageSimConfig config = sampleConfig();
    OutputSet outputs = twoSideBySide(true);
    PixelMapConfig pixels = matrixConfig(64, 64);
    const auto buildStart = std::chrono::steady_clock::now();
    StageScene scene;
    const int rounds = 50;
    for (int i = 0; i < rounds; ++i) {
        scene = buildStageScene(config, outputs, &pixels);
    }
    const double buildMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - buildStart).count() / rounds;
    const auto coverStart = std::chrono::steady_clock::now();
    StageCoverage coverage;
    for (int i = 0; i < rounds; ++i) {
        coverage = computeStageCoverage(scene);
    }
    const double coverMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - coverStart).count() / rounds;
    CHECK(scene.walls[0].pixels.size() == 4096);
    CHECK(buildMicros < 200000.0);
    CHECK(coverMicros < 200000.0);
    if (report) {
        std::printf("scene %.0f us, coverage %.0f us (%d samples, %d casts), scene bytes %zu\n", buildMicros, coverMicros, coverage.samples, coverage.rayCasts, scene.bytes());
    }
}

}

int main(int argc, char** argv) {
    const bool bench = argc > 1 && std::strcmp(argv[1], "--bench") == 0;
    testPanelPositions();
    testNormalizeAndLimits();
    testJson();
    testJsonFuzz();
    testOrbit();
    testWorldMesh();
    testSceneProjectors();
    testSceneWalls();
    testWallColors();
    testCoverage();
    testViewChoices();
    testPictures();
    testPlanExport();
    testStore();
    testBenchmark(bench);
    return testing::finish();
}
