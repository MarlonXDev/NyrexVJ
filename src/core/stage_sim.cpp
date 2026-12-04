#include "core/stage_sim.hpp"

#include "core/spatial_math.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace nvj {

namespace {

constexpr float kEdgeTolerance = 0.05f;
constexpr float kSameSurfaceTolerance = 0.001f;
constexpr float kUnlitWarnFraction = 0.005f;
constexpr double kPi = 3.14159265358979323846;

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

Vec3f clampPoint(const Vec3f& v, float limit) {
    return {clampFinite(v.x, -limit, limit, 0.0f), clampFinite(v.y, -limit, limit, 0.0f), clampFinite(v.z, -limit, limit, 0.0f)};
}

Vec3f cornerAt(const Vec3f& base, float dx, float dy, float dz) {
    return {base.x + dx, base.y + dy, base.z + dz};
}

bool sameCorners(const SpatialSurface& a, const SpatialSurface& b) {
    for (size_t i = 0; i < 4; ++i) {
        if (std::fabs(a.corners[i].x - b.corners[i].x) > kSameSurfaceTolerance || std::fabs(a.corners[i].y - b.corners[i].y) > kSameSurfaceTolerance || std::fabs(a.corners[i].z - b.corners[i].z) > kSameSurfaceTolerance) {
            return false;
        }
    }
    return true;
}

bool insideRoom(const StageRoom& room, const Vec3f& p) {
    return p.x >= room.low.x - kEdgeTolerance && p.x <= room.high.x + kEdgeTolerance && p.y >= room.low.y - kEdgeTolerance && p.y <= room.high.y + kEdgeTolerance && p.z >= room.low.z - kEdgeTolerance && p.z <= room.high.z + kEdgeTolerance;
}

std::string percentText(float fraction) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f %%", static_cast<double>(fraction) * 100.0);
    return text;
}

std::string squareMetres(float area) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f m2", static_cast<double>(area));
    return text;
}

std::string projectorLabel(const OutputSpec& spec, int output, int slice) {
    std::string label = "Output " + std::to_string(output + 1);
    if (slice > 0 || !spec.slices.empty()) {
        label += " / " + sliceName(spec, slice);
    }
    return label;
}

}

const char* stagePictureName(StagePicture picture) {
    switch (picture) {
    case StagePicture::Grid:
        return "grid";
    case StagePicture::Bars:
        return "bars";
    case StagePicture::Corners:
        return "corners";
    default:
        return "program";
    }
}

bool stagePictureFromName(const std::string& name, StagePicture& picture) {
    for (int i = 0; i < kStagePictureCount; ++i) {
        if (name == stagePictureName(static_cast<StagePicture>(i))) {
            picture = static_cast<StagePicture>(i);
            return true;
        }
    }
    return false;
}

const char* stageDepthModeName(StageDepthMode mode) {
    switch (mode) {
    case StageDepthMode::Improved:
        return "improved";
    case StageDepthMode::Sorted:
        return "sorted";
    default:
        return "buffer";
    }
}

bool stageDepthModeFromName(const std::string& name, StageDepthMode& mode) {
    for (int i = 0; i < kStageDepthModeCount; ++i) {
        if (name == stageDepthModeName(static_cast<StageDepthMode>(i))) {
            mode = static_cast<StageDepthMode>(i);
            return true;
        }
    }
    return false;
}

int stageSizeWidth(int size) {
    static const int widths[kStageSizeCount] = {640, 960, 1280};
    return widths[std::clamp(size, 0, kStageSizeCount - 1)];
}

int stageSizeHeight(int size) {
    static const int heights[kStageSizeCount] = {360, 540, 720};
    return heights[std::clamp(size, 0, kStageSizeCount - 1)];
}

void normalizeStage(StageSimConfig& config) {
    StageRoom& room = config.room;
    room.low = clampPoint(room.low, kMaxSpatialCoordinate);
    room.high = clampPoint(room.high, kMaxSpatialCoordinate);
    float* low[3] = {&room.low.x, &room.low.y, &room.low.z};
    float* high[3] = {&room.high.x, &room.high.y, &room.high.z};
    for (int axis = 0; axis < 3; ++axis) {
        *high[axis] = std::clamp(*high[axis], *low[axis] + kStageMinRoom, *low[axis] + kStageMaxRoom);
    }

    if (config.platforms.size() > static_cast<size_t>(kStageMaxPlatforms)) {
        config.platforms.resize(kStageMaxPlatforms);
    }
    for (StagePlatform& platform : config.platforms) {
        platform.name = cutUtf8(platform.name, kStageMaxNameLength);
        platform.center = clampPoint(platform.center, kMaxSpatialCoordinate);
        platform.size.x = clampFinite(platform.size.x, 0.01f, kStageMaxBox, 1.0f);
        platform.size.y = clampFinite(platform.size.y, 0.01f, kStageMaxBox, 1.0f);
        platform.size.z = clampFinite(platform.size.z, 0.01f, kStageMaxBox, 1.0f);
        platform.yaw = clampFinite(platform.yaw, -360.0f, 360.0f, 0.0f);
    }

    if (config.walls.size() > static_cast<size_t>(kStageMaxWalls)) {
        config.walls.resize(kStageMaxWalls);
    }
    for (StageWall& wall : config.walls) {
        wall.name = cutUtf8(wall.name, kStageMaxNameLength);
        wall.fixture = std::clamp(wall.fixture, -1, static_cast<int>(kPixelMaxFixtures) - 1);
        wall.center = clampPoint(wall.center, kMaxSpatialCoordinate);
        wall.width = clampFinite(wall.width, 0.01f, kStageMaxBox, 1.0f);
        wall.height = clampFinite(wall.height, 0.01f, kStageMaxBox, 1.0f);
        wall.yaw = clampFinite(wall.yaw, -360.0f, 360.0f, 0.0f);
        wall.pitch = clampFinite(wall.pitch, -90.0f, 90.0f, 0.0f);
    }

    if (config.views.size() > static_cast<size_t>(kStageMaxViews)) {
        config.views.resize(kStageMaxViews);
    }
    for (StageView& view : config.views) {
        view.name = cutUtf8(view.name, kStageMaxNameLength);
        view.pose.position = clampPoint(view.pose.position, kMaxSpatialCoordinate);
        view.pose.yaw = clampFinite(view.pose.yaw, -360.0f, 360.0f, 0.0f);
        view.pose.pitch = clampFinite(view.pose.pitch, -90.0f, 90.0f, 0.0f);
        view.pose.roll = clampFinite(view.pose.roll, -180.0f, 180.0f, 0.0f);
        view.fovY = clampFinite(view.fovY, 5.0f, 120.0f, 50.0f);
    }

    StageViewSettings& settings = config.settings;
    settings.size = std::clamp(settings.size, 0, kStageSizeCount - 1);
    settings.rate = std::clamp(settings.rate, kStageMinRate, kStageMaxRate);
    settings.picture = static_cast<StagePicture>(std::clamp(static_cast<int>(settings.picture), 0, kStagePictureCount - 1));
    settings.depthMode = static_cast<StageDepthMode>(std::clamp(static_cast<int>(settings.depthMode), 0, kStageDepthModeCount - 1));
}

bool isDefaultStage(const StageSimConfig& config) {
    return config == StageSimConfig{};
}

bool addStagePlatform(StageSimConfig& config, const StagePlatform& platform) {
    if (config.platforms.size() >= static_cast<size_t>(kStageMaxPlatforms)) {
        return false;
    }
    config.platforms.push_back(platform);
    normalizeStage(config);
    return true;
}

bool removeStagePlatform(StageSimConfig& config, int index) {
    if (index < 0 || static_cast<size_t>(index) >= config.platforms.size()) {
        return false;
    }
    config.platforms.erase(config.platforms.begin() + index);
    return true;
}

bool addStageWall(StageSimConfig& config, const StageWall& wall) {
    if (config.walls.size() >= static_cast<size_t>(kStageMaxWalls)) {
        return false;
    }
    config.walls.push_back(wall);
    normalizeStage(config);
    return true;
}

bool removeStageWall(StageSimConfig& config, int index) {
    if (index < 0 || static_cast<size_t>(index) >= config.walls.size()) {
        return false;
    }
    config.walls.erase(config.walls.begin() + index);
    return true;
}

bool addStageView(StageSimConfig& config, const StageView& view) {
    if (config.views.size() >= static_cast<size_t>(kStageMaxViews)) {
        return false;
    }
    config.views.push_back(view);
    normalizeStage(config);
    return true;
}

bool removeStageView(StageSimConfig& config, int index) {
    if (index < 0 || static_cast<size_t>(index) >= config.views.size()) {
        return false;
    }
    config.views.erase(config.views.begin() + index);
    return true;
}

std::array<Vec3f, 8> stagePlatformCorners(const StagePlatform& platform) {
    const spatial::Mat3 r = spatial::rotationFromAngles(static_cast<double>(platform.yaw), 0.0, 0.0);
    const double hx = static_cast<double>(platform.size.x) * 0.5;
    const double hy = static_cast<double>(platform.size.y) * 0.5;
    const double hz = static_cast<double>(platform.size.z) * 0.5;
    const spatial::V3 c = spatial::toV3(platform.center);
    std::array<Vec3f, 8> out{};
    size_t k = 0;
    for (int yi = 0; yi < 2; ++yi) {
        for (int zi = 0; zi < 2; ++zi) {
            for (int xi = 0; xi < 2; ++xi) {
                const spatial::V3 local{xi == 0 ? -hx : hx, yi == 0 ? -hy : hy, zi == 0 ? -hz : hz};
                out[k++] = spatial::toVec3f(c + spatial::mul(r, local));
            }
        }
    }
    return out;
}

SpatialSurface stageWallSurface(const StageWall& wall) {
    return wallSurface(wall.name, wall.center, wall.width, wall.height, wall.yaw, wall.pitch);
}

size_t StageScene::bytes() const {
    size_t total = 0;
    for (const StageProjector& projector : projectors) {
        total += projector.mesh.bytes();
    }
    for (const StageWallLayout& wall : walls) {
        total += wall.pixels.size() * sizeof(Vec3f);
    }
    return total;
}

bool StageScene::hasErrors() const {
    for (const StageIssue& issue : issues) {
        if (issue.error) {
            return true;
        }
    }
    return false;
}

StageScene buildStageScene(const StageSimConfig& input, const OutputSet& outputs, const PixelMapConfig* pixels) {
    StageSimConfig config = input;
    normalizeStage(config);
    StageScene scene;
    const auto warn = [&scene](int index, const char* text, const std::string& detail) {
        StageIssue issue;
        issue.index = index;
        issue.text = text;
        issue.detail = detail;
        scene.issues.push_back(issue);
    };

    for (int out = 0; out < kMaxOutputs; ++out) {
        const OutputSpec& spec = outputs[static_cast<size_t>(out)];
        if (!spec.enabled) {
            continue;
        }
        for (int slice = 0; slice < sliceCount(spec); ++slice) {
            if (slice > 0 && !spec.slices[static_cast<size_t>(slice - 1)].enabled) {
                continue;
            }
            const OutputMapping& map = sliceMapping(spec, slice);
            if (!map.spatial.enabled) {
                ++scene.outputsFlat;
                continue;
            }
            if (scene.projectors.size() >= static_cast<size_t>(kStageMaxProjectors)) {
                break;
            }
            StageProjector projector;
            projector.output = out;
            projector.slice = slice;
            projector.name = projectorLabel(spec, out, slice);
            projector.map = map;
            projector.mesh = buildSpatialWorldMesh(map);
            projector.throwRatio = throwRatioFromFovY(map.spatial.projector.lens.fovY, map.spatial.projector.lens.aspect);
            projector.viewerSource = map.spatial.source == SpatialSource::ViewerCamera;
            projector.hasBlend = hasEdgeBlend(map.blend);
            static const float corners[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
            for (size_t k = 0; k < 4; ++k) {
                const SpatialHit hit = castProjectorRay(map, corners[k][0], corners[k][1]);
                if (hit.hit) {
                    projector.coneEnd[k] = hit.world;
                    projector.coneHit[k] = true;
                    continue;
                }
                Vec3f origin;
                Vec3f direction;
                if (deviceRay(map.spatial.projector, corners[k][0], corners[k][1], origin, direction)) {
                    projector.coneEnd[k] = cornerAt(origin, direction.x * kStageConeFallback, direction.y * kStageConeFallback, direction.z * kStageConeFallback);
                } else {
                    projector.coneEnd[k] = map.spatial.projector.pose.position;
                }
            }
            if (projector.mesh.surfaces == 0) {
                warn(static_cast<int>(scene.projectors.size()), "A projector has no usable surface: ", projector.name);
            }
            if (!insideRoom(config.room, map.spatial.projector.pose.position)) {
                warn(static_cast<int>(scene.projectors.size()), "A projector sits outside the room: ", projector.name);
            }
            bool surfaceOutside = false;
            for (const SpatialSurface& surface : map.spatial.surfaces) {
                if (!surfaceUsable(surface)) {
                    continue;
                }
                for (const Vec3f& corner : surface.corners) {
                    surfaceOutside = surfaceOutside || !insideRoom(config.room, corner);
                }
            }
            if (surfaceOutside) {
                warn(static_cast<int>(scene.projectors.size()), "A projection surface reaches outside the room: ", projector.name);
            }
            scene.surfaces += projector.mesh.surfaces;
            scene.projectors.push_back(std::move(projector));
            ++scene.outputsPlaced;
        }
    }
    if (scene.projectors.empty()) {
        warn(-1, "No output with a 3D mapping is switched on, the room shows no projection", "");
    }
    if (scene.outputsFlat > 0) {
        warn(-1, "Outputs without a 3D mapping are not placed in the room: ", std::to_string(scene.outputsFlat));
    }

    for (size_t wi = 0; wi < config.walls.size(); ++wi) {
        const StageWall& wall = config.walls[wi];
        if (!wall.enabled) {
            continue;
        }
        StageWallLayout layout;
        layout.wall = static_cast<int>(wi);
        layout.fixture = wall.fixture;
        layout.name = wall.name;
        const SpatialSurface surface = stageWallSurface(wall);
        layout.corners = surface.corners;
        if (wall.fixture >= 0) {
            if (pixels == nullptr || static_cast<size_t>(wall.fixture) >= pixels->fixtures.size()) {
                warn(static_cast<int>(wi), "An LED wall points to a pixel fixture that does not exist: ", wall.name);
            } else {
                const PixelFixture& fixture = pixels->fixtures[static_cast<size_t>(wall.fixture)];
                layout.fixtureName = fixture.name;
                layout.linked = true;
                if (!fixture.enabled) {
                    warn(static_cast<int>(wi), "The pixel fixture of an LED wall is switched off: ", wall.name);
                }
                const std::vector<PixelPoint> panel = pixelPanelPositions(fixture);
                layout.pixels.reserve(panel.size());
                for (const PixelPoint& point : panel) {
                    layout.pixels.push_back(surfacePoint(surface, point.x, point.y));
                }
                const int count = static_cast<int>(panel.size());
                if (fixture.kind == FixtureKind::Matrix) {
                    layout.pitch = std::min(wall.width / static_cast<float>(fixture.columns), wall.height / static_cast<float>(fixture.rows));
                } else if (fixture.kind == FixtureKind::Strip) {
                    layout.pitch = wall.width / static_cast<float>(std::max(1, count));
                } else {
                    layout.pitch = std::sqrt(wall.width * wall.height / static_cast<float>(std::max(1, count)));
                }
                if (!insideRoom(config.room, wall.center)) {
                    warn(static_cast<int>(wi), "An LED wall sits outside the room: ", wall.name);
                }
            }
        } else if (!insideRoom(config.room, wall.center)) {
            warn(static_cast<int>(wi), "An LED wall sits outside the room: ", wall.name);
        }
        scene.walls.push_back(std::move(layout));
    }
    return scene;
}

StageCoverage computeStageCoverage(const StageScene& scene) {
    StageCoverage result;
    struct Unique {
        int projector = 0;
        int surface = 0;
        SpatialSurface geometry;
    };
    std::vector<Unique> unique;
    for (size_t pi = 0; pi < scene.projectors.size(); ++pi) {
        const SpatialMapping& spatialMap = scene.projectors[pi].map.spatial;
        for (size_t si = 0; si < spatialMap.surfaces.size(); ++si) {
            const SpatialSurface& surface = spatialMap.surfaces[si];
            if (!surfaceUsable(surface)) {
                continue;
            }
            bool known = false;
            for (const Unique& other : unique) {
                if (sameCorners(other.geometry, surface)) {
                    known = true;
                    break;
                }
            }
            if (!known) {
                unique.push_back({static_cast<int>(pi), static_cast<int>(si), surface});
            }
        }
    }
    result.surfaces = static_cast<int>(unique.size());
    const int n = kStageCoverageSamples;
    for (const Unique& item : unique) {
        StageSurfaceCoverage entry;
        entry.projector = item.projector;
        entry.surface = item.surface;
        entry.name = item.geometry.name;
        entry.area = surfaceArea(item.geometry);
        const float cell = entry.area / static_cast<float>(n * n);
        for (int j = 0; j < n && !result.truncated; ++j) {
            for (int i = 0; i < n && !result.truncated; ++i) {
                const Vec3f world = surfacePoint(item.geometry, (static_cast<float>(i) + 0.5f) / static_cast<float>(n), (static_cast<float>(j) + 0.5f) / static_cast<float>(n));
                int lit = 0;
                bool allFull = true;
                for (const StageProjector& projector : scene.projectors) {
                    const ProjectedPoint p = projectPoint(projector.map.spatial.projector, world);
                    if (!p.inFront || !p.inside) {
                        continue;
                    }
                    if (++result.rayCasts > kStageMaxRayCasts) {
                        result.truncated = true;
                        break;
                    }
                    if (pointLitByProjector(projector.map, world)) {
                        ++lit;
                        if (edgeFactor(projector.map.blend, p.x, p.y) < 0.999f) {
                            allFull = false;
                        }
                    }
                }
                if (result.truncated) {
                    break;
                }
                ++result.samples;
                if (lit == 0) {
                    result.lit0 += cell;
                } else if (lit == 1) {
                    result.lit1 += cell;
                    entry.lit += cell;
                } else {
                    result.lit2 += cell;
                    entry.lit += cell;
                    entry.overlap += cell;
                    if (allFull) {
                        result.overlapUnblended += cell;
                    }
                }
            }
        }
        result.totalArea += entry.area;
        result.perSurface.push_back(entry);
    }

    const auto warn = [&result](const char* text, const std::string& detail) {
        StageIssue issue;
        issue.text = text;
        issue.detail = detail;
        result.issues.push_back(issue);
    };
    if (result.truncated) {
        warn("The coverage check stopped at its work limit, the numbers are incomplete", "");
    }
    const float measured = result.lit0 + result.lit1 + result.lit2;
    if (measured > 0.0f && result.lit0 / measured > kUnlitWarnFraction) {
        warn("Part of a projection surface is not reached by any projector: ", squareMetres(result.lit0) + " (" + percentText(result.lit0 / measured) + ")");
    }
    if (result.overlapUnblended > 0.0f) {
        warn("Projectors overlap without edge blending: ", squareMetres(result.overlapUnblended));
    }
    return result;
}

bool stageWallColors(const StageWallLayout& wall, const PixelPlan& plan, const std::vector<PixelDot>& dots, std::vector<std::uint8_t>& rgb) {
    rgb.assign(wall.pixels.size() * 3u, 0);
    if (!wall.linked || wall.pixels.empty()) {
        return false;
    }
    for (const PixelFixturePlan& entry : plan.fixtures) {
        if (entry.fixture != wall.fixture) {
            continue;
        }
        if (entry.count != static_cast<int>(wall.pixels.size()) || entry.first < 0 || static_cast<size_t>(entry.first) + static_cast<size_t>(entry.count) > dots.size()) {
            return false;
        }
        for (int i = 0; i < entry.count; ++i) {
            const PixelDot& dot = dots[static_cast<size_t>(entry.first + i)];
            rgb[static_cast<size_t>(i) * 3u] = dot.r;
            rgb[static_cast<size_t>(i) * 3u + 1u] = dot.g;
            rgb[static_cast<size_t>(i) * 3u + 2u] = dot.b;
        }
        return true;
    }
    return false;
}

namespace {

SpatialDevice viewDevice(const Vec3f& position, const Vec3f& target, float fovY) {
    SpatialDevice device;
    device.pose = poseLookAt(position, target);
    device.lens.fovY = fovY;
    device.lens.aspect = 16.0f / 9.0f;
    device.lens.nearPlane = 0.05f;
    device.lens.farPlane = 600.0f;
    return device;
}

Vec3f sceneCentre(const StageSimConfig& config, const StageScene& scene) {
    double sx = 0.0;
    double sy = 0.0;
    double sz = 0.0;
    int count = 0;
    const auto add = [&](const Vec3f& p) {
        sx += p.x;
        sy += p.y;
        sz += p.z;
        ++count;
    };
    for (const StageProjector& projector : scene.projectors) {
        for (const SpatialSurface& surface : projector.map.spatial.surfaces) {
            if (surfaceUsable(surface)) {
                for (const Vec3f& corner : surface.corners) {
                    add(corner);
                }
            }
        }
    }
    for (const StageWallLayout& wall : scene.walls) {
        for (const Vec3f& corner : wall.corners) {
            add(corner);
        }
    }
    if (count == 0) {
        return {(config.room.low.x + config.room.high.x) * 0.5f, config.room.low.y + 1.5f, config.room.low.z + (config.room.high.z - config.room.low.z) * 0.3f};
    }
    const float inv = 1.0f / static_cast<float>(count);
    return {static_cast<float>(sx) * inv, static_cast<float>(sy) * inv, static_cast<float>(sz) * inv};
}

}

std::vector<StageViewChoice> stageViewChoices(const StageSimConfig& input, const StageScene& scene) {
    StageSimConfig config = input;
    normalizeStage(config);
    const StageRoom& room = config.room;
    const Vec3f centre = sceneCentre(config, scene);
    const float width = room.high.x - room.low.x;
    const float depth = room.high.z - room.low.z;
    const float height = room.high.y - room.low.y;
    std::vector<StageViewChoice> choices;

    StageViewChoice audience;
    audience.kind = StageViewKind::Audience;
    audience.name = "Audience";
    audience.device = viewDevice({(room.low.x + room.high.x) * 0.5f, room.low.y + std::min(1.7f, height * 0.5f), room.high.z - 0.5f}, centre, 55.0f);
    choices.push_back(audience);

    const float half = std::tan(25.0f * static_cast<float>(kPi) / 180.0f);
    StageViewChoice top;
    top.kind = StageViewKind::Top;
    top.name = "Top";
    top.device = viewDevice({centre.x, room.high.y + 1.0f, centre.z}, {centre.x, room.low.y, centre.z - 0.001f}, 50.0f);
    top.device.pose.position.y = room.low.y + std::max(depth * 0.5f / half, width * 0.5f / (half * (16.0f / 9.0f))) * 1.05f;
    top.device.pose.yaw = 0.0f;
    top.device.pose.pitch = -90.0f;
    top.device.pose.roll = 0.0f;
    choices.push_back(top);

    StageViewChoice side;
    side.kind = StageViewKind::Side;
    side.name = "Side";
    side.device = viewDevice({room.high.x + std::max(depth, height) * 0.9f, room.low.y + height * 0.4f, centre.z}, {room.low.x + width * 0.5f, room.low.y + height * 0.4f, centre.z}, 50.0f);
    choices.push_back(side);

    for (size_t pi = 0; pi < scene.projectors.size(); ++pi) {
        StageViewChoice choice;
        choice.kind = StageViewKind::Projector;
        choice.index = static_cast<int>(pi);
        choice.name = scene.projectors[pi].name;
        choice.device = scene.projectors[pi].map.spatial.projector;
        choices.push_back(choice);
    }
    for (size_t pi = 0; pi < scene.projectors.size(); ++pi) {
        if (!scene.projectors[pi].viewerSource) {
            continue;
        }
        StageViewChoice choice;
        choice.kind = StageViewKind::Viewer;
        choice.index = static_cast<int>(pi);
        choice.name = scene.projectors[pi].name;
        choice.device = scene.projectors[pi].map.spatial.camera;
        choices.push_back(choice);
    }
    for (size_t vi = 0; vi < config.views.size(); ++vi) {
        StageViewChoice choice;
        choice.kind = StageViewKind::Saved;
        choice.index = static_cast<int>(vi);
        choice.name = config.views[vi].name;
        choice.device.pose = config.views[vi].pose;
        choice.device.lens.fovY = config.views[vi].fovY;
        choice.device.lens.aspect = 16.0f / 9.0f;
        choice.device.lens.nearPlane = 0.05f;
        choice.device.lens.farPlane = 600.0f;
        choices.push_back(choice);
    }
    return choices;
}

SpatialDevice stageOrbitDevice(const StageOrbit& orbit, float aspect) {
    SpatialDevice device;
    device.pose.yaw = clampFinite(orbit.yaw, -3600.0f, 3600.0f, 0.0f);
    device.pose.pitch = clampFinite(orbit.pitch, -89.0f, 89.0f, 0.0f);
    device.pose.roll = 0.0f;
    device.pose.position = clampPoint(orbit.target, kMaxSpatialCoordinate);
    const Vec3f forward = forwardOf(device.pose);
    const float distance = clampFinite(orbit.distance, kStageMinOrbitDistance, kStageMaxOrbitDistance, 10.0f);
    device.pose.position = {device.pose.position.x - forward.x * distance, device.pose.position.y - forward.y * distance, device.pose.position.z - forward.z * distance};
    device.lens.fovY = clampFinite(orbit.fovY, 5.0f, 120.0f, 50.0f);
    device.lens.aspect = clampFinite(aspect, 0.2f, 5.0f, 16.0f / 9.0f);
    device.lens.nearPlane = 0.05f;
    device.lens.farPlane = 600.0f;
    return device;
}

StageOrbit stageOrbitFromDevice(const SpatialDevice& device, float distance) {
    StageOrbit orbit;
    const float d = clampFinite(distance, kStageMinOrbitDistance, kStageMaxOrbitDistance, 10.0f);
    const Vec3f forward = forwardOf(device.pose);
    orbit.target = {device.pose.position.x + forward.x * d, device.pose.position.y + forward.y * d, device.pose.position.z + forward.z * d};
    orbit.yaw = device.pose.yaw;
    orbit.pitch = std::clamp(device.pose.pitch, -89.0f, 89.0f);
    orbit.distance = d;
    orbit.fovY = clampFinite(device.lens.fovY, 5.0f, 120.0f, 50.0f);
    return orbit;
}

void stageOrbitDrag(StageOrbit& orbit, float dx, float dy) {
    orbit.yaw -= finiteOr(dx, 0.0f) * 0.3f;
    orbit.pitch = std::clamp(orbit.pitch - finiteOr(dy, 0.0f) * 0.3f, -89.0f, 89.0f);
    orbit.yaw = std::fmod(orbit.yaw, 360.0f);
}

void stageOrbitZoom(StageOrbit& orbit, float steps) {
    const float factor = std::pow(0.9f, finiteOr(steps, 0.0f));
    orbit.distance = std::clamp(orbit.distance * factor, kStageMinOrbitDistance, kStageMaxOrbitDistance);
}

void stageOrbitPan(StageOrbit& orbit, float dx, float dy) {
    SpatialPose pose;
    pose.yaw = orbit.yaw;
    pose.pitch = orbit.pitch;
    const Vec3f right = rightOf(pose);
    const Vec3f up = upOf(pose);
    const float scale = orbit.distance * 0.0015f;
    const float mx = -finiteOr(dx, 0.0f) * scale;
    const float my = finiteOr(dy, 0.0f) * scale;
    orbit.target = clampPoint({orbit.target.x + right.x * mx + up.x * my, orbit.target.y + right.y * mx + up.y * my, orbit.target.z + right.z * mx + up.z * my}, kMaxSpatialCoordinate);
}

StageOrbit stageDefaultOrbit(const StageSimConfig& input) {
    StageSimConfig config = input;
    normalizeStage(config);
    const StageRoom& room = config.room;
    StageOrbit orbit;
    orbit.target = {(room.low.x + room.high.x) * 0.5f, room.low.y + 1.6f, room.low.z + (room.high.z - room.low.z) * 0.3f};
    orbit.yaw = 0.0f;
    orbit.pitch = -10.0f;
    orbit.distance = std::clamp((room.high.z - room.low.z) * 0.7f, 3.0f, 100.0f);
    orbit.fovY = 50.0f;
    return orbit;
}

void fillStagePicture(StagePicture picture, double clock, int width, int height, std::vector<std::uint8_t>& rgba) {
    width = std::max(width, 1);
    height = std::max(height, 1);
    if (picture == StagePicture::Bars) {
        fillPixelTestPicture(PixelTest::Bars, clock, width, height, rgba);
        return;
    }
    if (picture == StagePicture::Corners) {
        fillPixelTestPicture(PixelTest::Corners, clock, width, height, rgba);
        return;
    }
    rgba.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 0);
    const int columns = 16;
    const int rows = 9;
    const double radius = static_cast<double>(height) * 0.33;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const double fx = (static_cast<double>(x) + 0.5) / width;
            const double fy = (static_cast<double>(y) + 0.5) / height;
            int r = 14;
            int g = 16;
            int b = 24;
            const double gx = fx * columns - std::floor(fx * columns);
            const double gy = fy * rows - std::floor(fy * rows);
            const double lineX = 1.5 * columns / static_cast<double>(width);
            const double lineY = 1.5 * rows / static_cast<double>(height);
            if (gx < lineX || gx > 1.0 - lineX || gy < lineY || gy > 1.0 - lineY) {
                r = 90;
                g = 96;
                b = 120;
            }
            if (std::fabs(fx - 0.5) < 2.0 / width || std::fabs(fy - 0.5) < 2.0 / height) {
                r = 220;
                g = 220;
                b = 230;
            }
            const double dx = x + 0.5 - width * 0.5;
            const double dy = y + 0.5 - height * 0.5;
            if (std::fabs(std::sqrt(dx * dx + dy * dy) - radius) < 2.0) {
                r = 255;
                g = 200;
                b = 40;
            }
            const bool left = fx < 0.06;
            const bool right = fx > 0.94;
            const bool top = fy < 0.1;
            const bool bottom = fy > 0.9;
            if (left && top) {
                r = 255;
                g = 0;
                b = 0;
            } else if (right && top) {
                r = 0;
                g = 255;
                b = 0;
            } else if (right && bottom) {
                r = 0;
                g = 0;
                b = 255;
            } else if (left && bottom) {
                r = 255;
                g = 255;
                b = 0;
            }
            if (x < 3 || y < 3 || x >= width - 3 || y >= height - 3) {
                r = g = b = 255;
            }
            std::uint8_t* p = &rgba[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u];
            p[0] = static_cast<std::uint8_t>(r);
            p[1] = static_cast<std::uint8_t>(g);
            p[2] = static_cast<std::uint8_t>(b);
            p[3] = 255;
        }
    }
    (void)clock;
}

}
