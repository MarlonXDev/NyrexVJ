#pragma once

#include "core/output_map.hpp"
#include "core/pixel_map.hpp"
#include "core/spatial_map.hpp"
#include "core/spatial_mesh.hpp"
#include "core/venue_setup.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr int kStageFileVersion = 1;
constexpr int kStageMaxPlatforms = 16;
constexpr int kStageMaxWalls = 8;
constexpr int kStageMaxViews = 8;
constexpr int kStageMaxProjectors = kMaxOutputs * kMaxSlices;
constexpr size_t kStageMaxNameLength = 40;
constexpr size_t kStageMaxFileBytes = 256u * 1024u;
constexpr size_t kStageMaxPlanBytes = 8u * 1024u * 1024u;
constexpr int kStageCoverageSamples = 12;
constexpr int kStageMaxRayCasts = 40000;
constexpr int kStageMinRate = 2;
constexpr int kStageMaxRate = 30;
constexpr int kStageSizeCount = 3;
constexpr float kStageMinRoom = 1.0f;
constexpr float kStageMaxRoom = 200.0f;
constexpr float kStageMaxBox = 100.0f;
constexpr float kStageConeFallback = 6.0f;
constexpr float kStageMinOrbitDistance = 0.5f;
constexpr float kStageMaxOrbitDistance = 300.0f;
constexpr const char* kStageFormat = "nyrexvj-stage";
constexpr const char* kStagePlanFormat = "nyrexvj-stage-plan";

struct StageRoom {
    Vec3f low{-8.0f, 0.0f, -4.0f};
    Vec3f high{8.0f, 6.0f, 10.0f};
    bool operator==(const StageRoom&) const = default;
};

struct StagePlatform {
    std::string name = "Platform";
    bool enabled = true;
    Vec3f center{0.0f, 0.25f, 0.0f};
    Vec3f size{4.0f, 0.5f, 3.0f};
    float yaw = 0.0f;
    bool operator==(const StagePlatform&) const = default;
};

struct StageWall {
    std::string name = "LED wall";
    bool enabled = true;
    int fixture = -1;
    Vec3f center{0.0f, 2.0f, -0.1f};
    float width = 4.0f;
    float height = 2.25f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    bool operator==(const StageWall&) const = default;
};

struct StageView {
    std::string name = "View";
    SpatialPose pose{Vec3f{0.0f, 1.7f, 9.0f}, 0.0f, 0.0f, 0.0f};
    float fovY = 50.0f;
    bool operator==(const StageView&) const = default;
};

enum class StagePicture { Program = 0, Grid, Bars, Corners };

constexpr int kStagePictureCount = 4;

enum class StageDepthMode { Buffer = 0, Improved, Sorted };

constexpr int kStageDepthModeCount = 3;

struct StageViewSettings {
    int size = 1;
    int rate = 15;
    StagePicture picture = StagePicture::Program;
    bool showCones = true;
    bool showLabels = true;
    bool showFloor = true;
    bool showPlatforms = true;
    bool showWalls = true;
    StageDepthMode depthMode = StageDepthMode::Buffer;
    bool showOutlines = true;
    bool operator==(const StageViewSettings&) const = default;
};

struct StageSimConfig {
    StageRoom room;
    std::vector<StagePlatform> platforms;
    std::vector<StageWall> walls;
    std::vector<StageView> views;
    StageViewSettings settings;
    bool operator==(const StageSimConfig&) const = default;
};

struct StageIssue {
    bool error = false;
    int index = -1;
    std::string text;
    std::string detail;
};

struct StageProjector {
    int output = 0;
    int slice = 0;
    std::string name;
    OutputMapping map;
    SpatialWorldMesh mesh;
    std::array<Vec3f, 4> coneEnd{};
    std::array<bool, 4> coneHit{};
    float throwRatio = 0.0f;
    bool viewerSource = false;
    bool hasBlend = false;
};

struct StageWallLayout {
    int wall = 0;
    int fixture = -1;
    std::string name;
    std::string fixtureName;
    bool linked = false;
    std::array<Vec3f, 4> corners{};
    std::vector<Vec3f> pixels;
    float pitch = 0.0f;
};

struct StageScene {
    std::vector<StageProjector> projectors;
    std::vector<StageWallLayout> walls;
    std::vector<StageIssue> issues;
    int outputsPlaced = 0;
    int outputsFlat = 0;
    int surfaces = 0;
    size_t bytes() const;
    bool hasErrors() const;
};

struct StageSurfaceCoverage {
    int projector = 0;
    int surface = 0;
    std::string name;
    float area = 0.0f;
    float lit = 0.0f;
    float overlap = 0.0f;
};

struct StageCoverage {
    float totalArea = 0.0f;
    float lit0 = 0.0f;
    float lit1 = 0.0f;
    float lit2 = 0.0f;
    float overlapUnblended = 0.0f;
    int surfaces = 0;
    int samples = 0;
    int rayCasts = 0;
    bool truncated = false;
    std::vector<StageSurfaceCoverage> perSurface;
    std::vector<StageIssue> issues;
};

enum class StageViewKind { Audience, Top, Side, Projector, Viewer, Saved };

struct StageViewChoice {
    StageViewKind kind = StageViewKind::Audience;
    int index = 0;
    std::string name;
    SpatialDevice device;
};

struct StageOrbit {
    Vec3f target{0.0f, 1.5f, 0.0f};
    float yaw = 0.0f;
    float pitch = -8.0f;
    float distance = 11.0f;
    float fovY = 50.0f;
    bool operator==(const StageOrbit&) const = default;
};

const char* stagePictureName(StagePicture picture);
bool stagePictureFromName(const std::string& name, StagePicture& picture);
const char* stageDepthModeName(StageDepthMode mode);
bool stageDepthModeFromName(const std::string& name, StageDepthMode& mode);
int stageSizeWidth(int size);
int stageSizeHeight(int size);

void normalizeStage(StageSimConfig& config);
bool isDefaultStage(const StageSimConfig& config);
bool addStagePlatform(StageSimConfig& config, const StagePlatform& platform);
bool removeStagePlatform(StageSimConfig& config, int index);
bool addStageWall(StageSimConfig& config, const StageWall& wall);
bool removeStageWall(StageSimConfig& config, int index);
bool addStageView(StageSimConfig& config, const StageView& view);
bool removeStageView(StageSimConfig& config, int index);

std::array<Vec3f, 8> stagePlatformCorners(const StagePlatform& platform);
SpatialSurface stageWallSurface(const StageWall& wall);

StageScene buildStageScene(const StageSimConfig& config, const OutputSet& outputs, const PixelMapConfig* pixels);
StageCoverage computeStageCoverage(const StageScene& scene);
bool stageWallColors(const StageWallLayout& wall, const PixelPlan& plan, const std::vector<PixelDot>& dots, std::vector<std::uint8_t>& rgb);

std::vector<StageViewChoice> stageViewChoices(const StageSimConfig& config, const StageScene& scene);
SpatialDevice stageOrbitDevice(const StageOrbit& orbit, float aspect);
StageOrbit stageOrbitFromDevice(const SpatialDevice& device, float distance);
void stageOrbitDrag(StageOrbit& orbit, float dx, float dy);
void stageOrbitZoom(StageOrbit& orbit, float steps);
void stageOrbitPan(StageOrbit& orbit, float dx, float dy);
StageOrbit stageDefaultOrbit(const StageSimConfig& config);

void fillStagePicture(StagePicture picture, double clock, int width, int height, std::vector<std::uint8_t>& rgba);

std::string stageToJson(const StageSimConfig& config);
bool stageFromJson(const std::string& text, StageSimConfig& config);
nlohmann::json stageConfigToJson(const StageSimConfig& config);
bool stageConfigFromJson(const nlohmann::json& doc, StageSimConfig& config);
nlohmann::json stagePlanToJson(const std::string& venueName, const OutputSet& outputs, const PixelMapConfig* pixels, const StageSimConfig& config, const StageScene& scene, const StageCoverage* coverage);
bool stagePlanLayout(const std::string& text, StageSimConfig& config);

}
