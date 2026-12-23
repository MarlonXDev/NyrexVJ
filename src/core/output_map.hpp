#pragma once

#include "core/color_model.hpp"
#include "core/monitor_id.hpp"
#include "core/spatial_map.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr int kMaxOutputs = 4;
constexpr int kMinWarpPoints = 2;
constexpr int kMaxWarpPoints = 17;
constexpr int kMeshDivisions = 32;
constexpr int kMaxMeshDivisions = 128;
constexpr int kMaxSlices = 16;
constexpr float kMinSliceSide = 0.0005f;
constexpr int kMinMaskPoints = 3;
constexpr int kMaxMaskPoints = 32;
constexpr int kMaskWidth = 1024;
constexpr int kMaskHeight = 576;
constexpr float kMaxMaskFeather = 0.25f;
constexpr int kBezierSegments = 16;
constexpr size_t kMaxMaskImageNameLength = 120;
constexpr size_t kOutputGpuBudgetBytes = 384u * 1024u * 1024u;
constexpr int kMaxNdiFrameSize = 4096;
constexpr std::uint32_t kPrimarySliceId = 1;
constexpr std::uint32_t kFirstExtraSliceId = 2;

struct Vec2f {
    float x = 0.0f;
    float y = 0.0f;
    bool operator==(const Vec2f&) const = default;
};

struct EdgeBlend {
    float left = 0.0f;
    float right = 0.0f;
    float top = 0.0f;
    float bottom = 0.0f;
    float power = 2.0f;
    float gamma = 2.2f;
    float blackLevel = 0.0f;
    float luminance = 0.5f;
    float gammaRed = 1.0f;
    float gammaGreen = 1.0f;
    float gammaBlue = 1.0f;
    bool operator==(const EdgeBlend&) const = default;
};

struct MaskHandle {
    Vec2f in;
    Vec2f out;
    bool operator==(const MaskHandle&) const = default;
};

struct SliceMask {
    bool enabled = false;
    std::vector<Vec2f> points;
    float feather = 0.0f;
    bool invert = false;
    std::vector<MaskHandle> handles;
    std::string image;
    bool operator==(const SliceMask&) const = default;
};

struct MaskBitmap {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> coverage;
};

struct OutputColor {
    float contrast = 1.0f;
    float saturation = 1.0f;
    float gamma = 1.0f;
    float red = 1.0f;
    float green = 1.0f;
    float blue = 1.0f;
    float black = 0.0f;
    float limit = 1.0f;
    bool operator==(const OutputColor&) const = default;
};

struct OutputMapping {
    std::array<float, 4> slice{0.0f, 0.0f, 1.0f, 1.0f};
    std::array<Vec2f, 4> corners{{{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}};
    int warpColumns = 2;
    int warpRows = 2;
    std::vector<Vec2f> warp = std::vector<Vec2f>(4);
    std::vector<Vec2f> warpHandles;
    EdgeBlend blend;
    float brightness = 1.0f;
    bool flipX = false;
    bool flipY = false;
    bool fill = false;
    bool blackBackground = false;
    bool isKey = false;
    SliceMask mask;
    std::vector<SliceMask> extraMasks;
    float inputRotation = 0.0f;
    OutputColor sliceColor;
    SpatialMapping spatial;
    std::string source;
    std::vector<Vec2f> polyIn;
    std::vector<Vec2f> polyOut;
    float feather = 0.0f;
    bool operator==(const OutputMapping&) const = default;
};

Vec2f snapMapPoint(Vec2f point, float grid, const std::vector<Vec2f>& anchors, float radius);

constexpr const char* kPreviewSliceSource = "preview";
constexpr const char* kOutputSliceSourcePrefix = "output:";

struct OutputSlice {
    std::string name;
    bool enabled = true;
    OutputMapping map;
    std::uint32_t id = 0;
    bool operator==(const OutputSlice&) const = default;
};

constexpr int kMaxSliceGroups = 8;

struct SliceGroup {
    std::string name;
    std::vector<std::uint32_t> ids;
    bool operator==(const SliceGroup&) const = default;
};

struct OutputSpec {
    std::string name;
    bool enabled = false;
    int monitor = 0;
    MonitorId monitorId;
    bool fullscreen = false;
    int delayFrames = 0;
    OutputMapping map;
    bool firstSliceShown = true;
    std::uint32_t sliceId = kPrimarySliceId;
    std::uint32_t nextSliceId = kFirstExtraSliceId;
    OutputColor color;
    DisplayColor display;
    bool tenBit = false;
    std::vector<OutputSlice> slices;
    std::vector<SliceGroup> sliceGroups;
    bool ndi = false;
    std::string ndiName;
    bool ndiAlpha = false;
    bool ndi16 = false;
    bool omt = false;
    std::string omtName;
    int omtQuality = 0;
    bool virtualScreen = false;
    int virtualWidth = 1920;
    int virtualHeight = 1080;
    bool spout = false;
    std::string spoutName;
    std::string guideImage;
    float guideOpacity = 0.5f;
    int ledColumns = 0;
    int ledRows = 0;
    bool operator==(const OutputSpec&) const = default;
};

struct MeshVertex {
    float x = 0.0f;
    float y = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
};

void normalizeMapping(OutputMapping& map);
void normalizeMask(SliceMask& mask);
void normalizeColor(OutputColor& color);
void normalizeSpec(OutputSpec& spec);
bool isDefaultColor(const OutputColor& color);
void applyColor(const OutputColor& color, float rgb[3]);
int meshDivisionsFor(const OutputMapping& map);
int sliceCount(const OutputSpec& spec);
const OutputMapping& sliceMapping(const OutputSpec& spec, int index);
OutputMapping& sliceMapping(OutputSpec& spec, int index);
std::string sliceName(const OutputSpec& spec, int index);
bool sliceShown(const OutputSpec& spec, int index);
void showSlice(OutputSpec& spec, int index, bool on);
std::uint32_t sliceIdOf(const OutputSpec& spec, int index);
int findSliceById(const OutputSpec& spec, std::uint32_t id);
bool addSlice(OutputSpec& spec);
std::uint32_t sliceGroupMask(const OutputSpec& spec, std::uint32_t sliceId);
bool sliceInGroup(const OutputSpec& spec, int group, std::uint32_t sliceId);
void setSliceInGroup(OutputSpec& spec, int group, std::uint32_t sliceId, bool member);
int addSliceGroup(OutputSpec& spec, const std::string& name);
void setGroupEnabled(OutputSpec& spec, int group, bool enabled);
void setGroupColor(OutputSpec& spec, int group, const OutputColor& color);
bool removeSlice(OutputSpec& spec, int index);
bool duplicateSlice(OutputSpec& spec, int index);
bool moveSliceToOutput(OutputSpec& from, int index, OutputSpec& to);
bool repeatSlice(OutputSpec& spec, int index);
bool splitIntoSliceGrid(OutputSpec& spec, int columns, int rows);
bool moveSlice(OutputSpec& spec, int index, int delta);
void centerSlice(OutputMapping& map);
void mirrorSlicePosition(OutputMapping& map, bool horizontal);
void fitSliceToInput(OutputMapping& map);
bool turnSlice(OutputMapping& map, bool clockwise);
void resizeWarp(OutputMapping& map, int columns, int rows);
bool isDefaultMapping(const OutputMapping& map);
void resetCorners(OutputMapping& map);
void resetWarp(OutputMapping& map);

Vec2f warpOffsetAt(const OutputMapping& map, float s, float t);
bool warpHasHandles(const OutputMapping& map);
std::vector<Vec2f> sliceOutline(const OutputMapping& map);
void setWarpHandles(OutputMapping& map, bool on);
Vec2f warpAutoTangent(const OutputMapping& map, int column, int row, int axis);
Vec2f warpTangent(const OutputMapping& map, int column, int row, int axis);
Vec2f mapPoint(const OutputMapping& map, float s, float t);
std::vector<MeshVertex> buildMesh(const OutputMapping& map, int divisions = kMeshDivisions, float sourceAspect = 16.0f / 9.0f);
std::vector<uint32_t> buildMeshIndices(int divisions = kMeshDivisions);
constexpr int kMaxPolyPoints = 32;
bool isPolySlice(const OutputMapping& map);
std::vector<MeshVertex> buildPolyMesh(const OutputMapping& map);
std::vector<uint32_t> triangulatePolygon(const std::vector<Vec2f>& points);
void makePolySlice(OutputMapping& map, int corners, bool star);

float edgeRamp(float t, float power, float gamma);
float edgeRampLum(float t, float power, float gamma, float luminance);
float edgeFactor(const EdgeBlend& blend, float x, float y);
bool hasEdgeBlend(const EdgeBlend& blend);
float blendZone(const EdgeBlend& blend, float x, float y);
float blackLift(const EdgeBlend& blend, float x, float y);

bool maskUsable(const SliceMask& mask);
bool maskIsImage(const SliceMask& mask);
bool maskHasCurves(const SliceMask& mask);
bool maskImageNameValid(const std::string& name);
std::vector<Vec2f> maskOutline(const SliceMask& mask, int segments = kBezierSegments);
void maskSmooth(SliceMask& mask, float tension);
void maskClearCurves(SliceMask& mask);
std::vector<Vec2f> simplifyStroke(const std::vector<Vec2f>& stroke, int maxPoints);
bool maskFromStroke(SliceMask& mask, const std::vector<Vec2f>& stroke);
bool decodeMaskBitmap(const uint8_t* data, size_t size, MaskBitmap& out, std::string& error);
SliceMask maskRectangle(float left, float top, float right, float bottom);
SliceMask maskPolygon(float centerX, float centerY, float radiusX, float radiusY, int sides);
SliceMask maskEllipse(float centerX, float centerY, float radiusX, float radiusY, int segments = 32);
bool maskContains(const SliceMask& mask, float x, float y);
int maskInsertPoint(SliceMask& mask);
bool maskRemovePoint(SliceMask& mask, int index);
std::vector<uint8_t> buildMaskImage(const SliceMask& mask, int width = kMaskWidth, int height = kMaskHeight, const MaskBitmap* bitmap = nullptr);
constexpr size_t kMaxExtraMasks = 7;
bool maskStackUsable(const SliceMask& main, const std::vector<SliceMask>& extras);
std::vector<uint8_t> combineMaskImages(const std::vector<std::vector<uint8_t>>& images);

void layoutGrid(int columns, int rows, float overlap, std::vector<OutputMapping>& maps);

struct OutputBudget {
    size_t meshBytes = 0;
    size_t maskBytes = 0;
    size_t delayBytes = 0;
    size_t ndiBytes = 0;
    size_t total() const { return meshBytes + maskBytes + delayBytes + ndiBytes; }
};

size_t ndiReadbackBytes(int width, int height, bool deep = false);
OutputBudget estimateOutputBudget(const std::array<OutputSpec, kMaxOutputs>& outputs, int pictureWidth, int pictureHeight, int windowWidth, int windowHeight);
std::string defaultNdiName(int index);

OutputSpec defaultOutputSpec(int index);
std::array<OutputSpec, kMaxOutputs> defaultOutputs();

}
