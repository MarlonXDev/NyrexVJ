#include "core/output_map.hpp"

#include "core/frame_lease.hpp"

#include "core/frame_lock.hpp"

#include "core/output_map_json.hpp"
#include "core/slice_edit.hpp"
#include "core/spatial_mesh.hpp"
#include "core/utf.hpp"

#include "scene3d/image_decode.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace nvj {

namespace {

float clampf(float value, float low, float high) {
    if (!(value >= low)) {
        return low;
    }
    return value > high ? high : value;
}

struct Homography {
    float a = 1.0f, b = 0.0f, c = 0.0f, d = 0.0f, e = 1.0f, f = 0.0f, g = 0.0f, h = 0.0f;
};

Homography squareToQuad(const std::array<Vec2f, 4>& q) {
    Homography result;
    const float sx = q[0].x - q[1].x + q[2].x - q[3].x;
    const float sy = q[0].y - q[1].y + q[2].y - q[3].y;
    if (std::fabs(sx) < 1e-7f && std::fabs(sy) < 1e-7f) {
        result.a = q[1].x - q[0].x;
        result.b = q[3].x - q[0].x;
        result.c = q[0].x;
        result.d = q[1].y - q[0].y;
        result.e = q[3].y - q[0].y;
        result.f = q[0].y;
        return result;
    }
    const float dx1 = q[1].x - q[2].x;
    const float dx2 = q[3].x - q[2].x;
    const float dy1 = q[1].y - q[2].y;
    const float dy2 = q[3].y - q[2].y;
    const float den = dx1 * dy2 - dx2 * dy1;
    if (std::fabs(den) < 1e-9f) {
        result.a = q[1].x - q[0].x;
        result.b = q[3].x - q[0].x;
        result.c = q[0].x;
        result.d = q[1].y - q[0].y;
        result.e = q[3].y - q[0].y;
        result.f = q[0].y;
        return result;
    }
    result.g = (sx * dy2 - dx2 * sy) / den;
    result.h = (dx1 * sy - sx * dy1) / den;
    result.a = q[1].x - q[0].x + result.g * q[1].x;
    result.b = q[3].x - q[0].x + result.h * q[3].x;
    result.c = q[0].x;
    result.d = q[1].y - q[0].y + result.g * q[1].y;
    result.e = q[3].y - q[0].y + result.h * q[3].y;
    result.f = q[0].y;
    return result;
}

Vec2f applyHomography(const Homography& m, float s, float t) {
    const float w = m.g * s + m.h * t + 1.0f;
    const float inv = std::fabs(w) < 1e-7f ? 1.0f : 1.0f / w;
    return {(m.a * s + m.b * t + m.c) * inv, (m.d * s + m.e * t + m.f) * inv};
}

Vec2f catmull(const Vec2f& p0, const Vec2f& p1, const Vec2f& p2, const Vec2f& p3, float u) {
    const float u2 = u * u;
    const float u3 = u2 * u;
    const auto channel = [&](float a, float b, float c, float d) {
        return 0.5f * ((2.0f * b) + (-a + c) * u + (2.0f * a - 5.0f * b + 4.0f * c - d) * u2 + (-a + 3.0f * b - 3.0f * c + d) * u3);
    };
    return {channel(p0.x, p1.x, p2.x, p3.x), channel(p0.y, p1.y, p2.y, p3.y)};
}

Vec2f pointAt(const std::vector<Vec2f>& grid, int columns, int rows, int column, int row) {
    const int c = std::clamp(column, 0, columns - 1);
    const int r = std::clamp(row, 0, rows - 1);
    return grid[static_cast<size_t>(r) * static_cast<size_t>(columns) + static_cast<size_t>(c)];
}

Vec2f rowSample(const std::vector<Vec2f>& grid, int columns, int rows, int row, float x) {
    const int base = std::clamp(static_cast<int>(std::floor(x)), 0, columns - 2);
    const float u = x - static_cast<float>(base);
    const auto at = [&](int column) -> Vec2f {
        if (column < 0) {
            const Vec2f a = pointAt(grid, columns, rows, 0, row);
            const Vec2f b = pointAt(grid, columns, rows, 1, row);
            return {2.0f * a.x - b.x, 2.0f * a.y - b.y};
        }
        if (column > columns - 1) {
            const Vec2f a = pointAt(grid, columns, rows, columns - 1, row);
            const Vec2f b = pointAt(grid, columns, rows, columns - 2, row);
            return {2.0f * a.x - b.x, 2.0f * a.y - b.y};
        }
        return pointAt(grid, columns, rows, column, row);
    };
    return catmull(at(base - 1), at(base), at(base + 1), at(base + 2), u);
}

}

void resizeWarp(OutputMapping& map, int columns, int rows) {
    columns = std::clamp(columns, kMinWarpPoints, kMaxWarpPoints);
    rows = std::clamp(rows, kMinWarpPoints, kMaxWarpPoints);
    std::vector<Vec2f> grid(static_cast<size_t>(columns) * static_cast<size_t>(rows));
    const bool same = static_cast<int>(map.warp.size()) == map.warpColumns * map.warpRows && map.warpColumns >= kMinWarpPoints && map.warpRows >= kMinWarpPoints;
    if (same) {
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < columns; ++c) {
                const float s = static_cast<float>(c) / static_cast<float>(columns - 1);
                const float t = static_cast<float>(r) / static_cast<float>(rows - 1);
                grid[static_cast<size_t>(r) * static_cast<size_t>(columns) + static_cast<size_t>(c)] = warpOffsetAt(map, s, t);
            }
        }
    }
    const bool handles = warpHasHandles(map);
    map.warpColumns = columns;
    map.warpRows = rows;
    map.warp = std::move(grid);
    map.warpHandles.clear();
    if (handles) {
        setWarpHandles(map, true);
    }
}

bool maskImageNameValid(const std::string& name) {
    if (name.empty() || name.size() > kMaxMaskImageNameLength || name == "." || name == "..") {
        return false;
    }
    for (char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 32 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            return false;
        }
    }
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot + 1 >= name.size()) {
        return false;
    }
    std::string extension = name.substr(dot + 1);
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension == "png" || extension == "jpg" || extension == "jpeg" || extension == "bmp" || extension == "tga" || extension == "svg";
}

void normalizeMask(SliceMask& mask) {
    if (mask.points.size() > static_cast<size_t>(kMaxMaskPoints)) {
        mask.points.resize(static_cast<size_t>(kMaxMaskPoints));
    }
    for (Vec2f& point : mask.points) {
        point.x = clampf(point.x, -0.5f, 1.5f);
        point.y = clampf(point.y, -0.5f, 1.5f);
    }
    mask.feather = clampf(mask.feather, 0.0f, kMaxMaskFeather);
    if (!mask.image.empty() && !maskImageNameValid(mask.image)) {
        mask.image.clear();
    }
    if (mask.handles.size() != mask.points.size()) {
        mask.handles.clear();
    }
    bool anyCurve = false;
    for (MaskHandle& handle : mask.handles) {
        handle.in.x = clampf(handle.in.x, -1.0f, 1.0f);
        handle.in.y = clampf(handle.in.y, -1.0f, 1.0f);
        handle.out.x = clampf(handle.out.x, -1.0f, 1.0f);
        handle.out.y = clampf(handle.out.y, -1.0f, 1.0f);
        anyCurve = anyCurve || handle.in != Vec2f{} || handle.out != Vec2f{};
    }
    if (!anyCurve) {
        mask.handles.clear();
    }
    if (mask.image.empty() && mask.points.size() < static_cast<size_t>(kMinMaskPoints)) {
        mask.enabled = false;
    }
}

void normalizeColor(OutputColor& color) {
    color.contrast = clampf(color.contrast, 0.25f, 2.0f);
    color.saturation = clampf(color.saturation, 0.0f, 2.0f);
    color.gamma = clampf(color.gamma, 0.4f, 2.5f);
    color.red = clampf(color.red, 0.0f, 1.5f);
    color.green = clampf(color.green, 0.0f, 1.5f);
    color.blue = clampf(color.blue, 0.0f, 1.5f);
    color.black = clampf(color.black, 0.0f, 0.3f);
    color.limit = clampf(color.limit, 0.2f, 1.0f);
}

bool isDefaultColor(const OutputColor& color) {
    OutputColor copy = color;
    normalizeColor(copy);
    return copy == OutputColor{};
}

void applyColor(const OutputColor& color, float rgb[3]) {
    OutputColor c = color;
    normalizeColor(c);
    float r = rgb[0] * c.red;
    float g = rgb[1] * c.green;
    float b = rgb[2] * c.blue;
    const float luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    r = luma + (r - luma) * c.saturation;
    g = luma + (g - luma) * c.saturation;
    b = luma + (b - luma) * c.saturation;
    r = clampf((r - 0.5f) * c.contrast + 0.5f, 0.0f, 1.0f);
    g = clampf((g - 0.5f) * c.contrast + 0.5f, 0.0f, 1.0f);
    b = clampf((b - 0.5f) * c.contrast + 0.5f, 0.0f, 1.0f);
    const float inverse = 1.0f / c.gamma;
    r = std::pow(r, inverse);
    g = std::pow(g, inverse);
    b = std::pow(b, inverse);
    rgb[0] = c.black + (1.0f - c.black) * r;
    rgb[1] = c.black + (1.0f - c.black) * g;
    rgb[2] = c.black + (1.0f - c.black) * b;
    rgb[0] = std::min(rgb[0], c.limit);
    rgb[1] = std::min(rgb[1], c.limit);
    rgb[2] = std::min(rgb[2], c.limit);
}

int meshDivisionsFor(const OutputMapping& map) {
    const int points = std::max(map.warpColumns, map.warpRows);
    return std::clamp((points - 1) * 4, kMeshDivisions, kMaxMeshDivisions);
}

int sliceCount(const OutputSpec& spec) {
    return 1 + static_cast<int>(spec.slices.size());
}

const OutputMapping& sliceMapping(const OutputSpec& spec, int index) {
    if (index <= 0 || spec.slices.empty()) {
        return spec.map;
    }
    const size_t k = std::min(static_cast<size_t>(index - 1), spec.slices.size() - 1);
    return spec.slices[k].map;
}

OutputMapping& sliceMapping(OutputSpec& spec, int index) {
    if (index <= 0 || spec.slices.empty()) {
        return spec.map;
    }
    const size_t k = std::min(static_cast<size_t>(index - 1), spec.slices.size() - 1);
    return spec.slices[k].map;
}

std::string sliceName(const OutputSpec& spec, int index) {
    if (index <= 0) {
        return "Slice 1";
    }
    if (static_cast<size_t>(index - 1) < spec.slices.size()) {
        const std::string& name = spec.slices[static_cast<size_t>(index - 1)].name;
        if (!name.empty()) {
            return name;
        }
    }
    return "Slice " + std::to_string(index + 1);
}

bool sliceShown(const OutputSpec& spec, int index) {
    if (index <= 0) {
        return index == 0 && spec.firstSliceShown;
    }
    return index < sliceCount(spec) && spec.slices[static_cast<size_t>(index - 1)].enabled;
}

void showSlice(OutputSpec& spec, int index, bool on) {
    if (index == 0) {
        spec.firstSliceShown = on;
    } else if (index > 0 && index < sliceCount(spec)) {
        spec.slices[static_cast<size_t>(index - 1)].enabled = on;
    }
}

std::uint32_t sliceIdOf(const OutputSpec& spec, int index) {
    if (index <= 0) {
        return spec.sliceId;
    }
    if (static_cast<size_t>(index - 1) < spec.slices.size()) {
        return spec.slices[static_cast<size_t>(index - 1)].id;
    }
    return 0;
}

int findSliceById(const OutputSpec& spec, std::uint32_t id) {
    if (id == 0) {
        return -1;
    }
    const int count = sliceCount(spec);
    for (int i = 0; i < count; ++i) {
        if (sliceIdOf(spec, i) == id) {
            return i;
        }
    }
    return -1;
}

bool addSlice(OutputSpec& spec) {
    if (sliceCount(spec) >= kMaxSlices) {
        return false;
    }
    OutputSlice slice;
    slice.id = spec.nextSliceId++;
    slice.name = "Slice " + std::to_string(sliceCount(spec) + 1);
    spec.slices.push_back(slice);
    return true;
}

bool removeSlice(OutputSpec& spec, int index) {
    if (spec.slices.empty() || index < 0 || index >= sliceCount(spec)) {
        return false;
    }
    if (index == 0) {
        const bool fill = spec.map.fill;
        spec.sliceId = spec.slices.front().id;
        spec.map = spec.slices.front().map;
        spec.map.fill = fill;
        spec.firstSliceShown = spec.slices.front().enabled;
        spec.slices.erase(spec.slices.begin());
        return true;
    }
    spec.slices.erase(spec.slices.begin() + (index - 1));
    return true;
}

bool moveSliceToOutput(OutputSpec& from, int index, OutputSpec& to) {
    if (&from == &to || sliceCount(from) <= 1 || index < 0 || index >= sliceCount(from) || sliceCount(to) >= kMaxSlices) {
        return false;
    }
    OutputSlice moved;
    moved.map = sliceMapping(from, index);
    moved.map.fill = false;
    moved.name = utf::cut(sliceName(from, index), 40);
    moved.enabled = sliceShown(from, index);
    moved.id = to.nextSliceId++;
    to.slices.push_back(moved);
    return removeSlice(from, index);
}

bool duplicateSlice(OutputSpec& spec, int index) {
    if (sliceCount(spec) >= kMaxSlices || index < 0 || index >= sliceCount(spec)) {
        return false;
    }
    OutputSlice copy;
    copy.map = sliceMapping(spec, index);
    copy.map.fill = false;
    copy.name = utf::cut(sliceName(spec, index) + " copy", 40);
    copy.id = spec.nextSliceId++;
    spec.slices.push_back(copy);
    return true;
}

namespace {

void cornerBounds(const OutputMapping& map, float& minX, float& minY, float& maxX, float& maxY) {
    minX = minY = 1e9f;
    maxX = maxY = -1e9f;
    for (const Vec2f& corner : map.corners) {
        minX = std::min(minX, corner.x);
        minY = std::min(minY, corner.y);
        maxX = std::max(maxX, corner.x);
        maxY = std::max(maxY, corner.y);
    }
}

}

bool repeatSlice(OutputSpec& spec, int index) {
    if (!duplicateSlice(spec, index)) {
        return false;
    }
    OutputMapping& map = spec.slices.back().map;
    float minX = 0.0f;
    float minY = 0.0f;
    float maxX = 0.0f;
    float maxY = 0.0f;
    cornerBounds(map, minX, minY, maxX, maxY);
    if (isPolySlice(map)) {
        const auto [left, right] = std::minmax_element(map.polyOut.begin(), map.polyOut.end(), [](const Vec2f& a, const Vec2f& b) { return a.x < b.x; });
        const auto [top, bottom] = std::minmax_element(map.polyOut.begin(), map.polyOut.end(), [](const Vec2f& a, const Vec2f& b) { return a.y < b.y; });
        minX = left->x;
        maxX = right->x;
        minY = top->y;
        maxY = bottom->y;
    }
    float dx = maxX - minX;
    float dy = 0.0f;
    if (maxX + dx > 1.0001f) {
        dx = -minX;
        dy = maxY - minY;
    }
    for (Vec2f& corner : map.corners) {
        corner.x += dx;
        corner.y += dy;
    }
    for (Vec2f& point : map.polyOut) {
        point.x += dx;
        point.y += dy;
    }
    float sx = map.slice[2];
    float sy = 0.0f;
    if (map.slice[0] + 2.0f * map.slice[2] > 1.0001f) {
        sx = -map.slice[0];
        sy = map.slice[3];
    }
    sliceedit::place(map, {clampf(map.slice[0] + sx, 0.0f, 1.0f - map.slice[2]), clampf(map.slice[1] + sy, 0.0f, 1.0f - map.slice[3]), map.slice[2], map.slice[3]});
    spec.slices.back().name = utf::cut(sliceName(spec, index), 36) + " " + std::to_string(sliceCount(spec));
    return true;
}

bool splitIntoSliceGrid(OutputSpec& spec, int columns, int rows) {
    if (columns < 1 || rows < 1 || columns * rows > kMaxSlices) {
        return false;
    }
    const OutputMapping base = spec.map;
    spec.slices.clear();
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < columns; ++c) {
            OutputMapping cell = base;
            cell.fill = false;
            cell.slice = {static_cast<float>(c) / static_cast<float>(columns), static_cast<float>(r) / static_cast<float>(rows), 1.0f / static_cast<float>(columns), 1.0f / static_cast<float>(rows)};
            cell.warpColumns = 2;
            cell.warpRows = 2;
            cell.warp.assign(4, Vec2f{});
            fitSliceToInput(cell);
            if (r == 0 && c == 0) {
                spec.map = cell;
                continue;
            }
            OutputSlice slice;
            slice.map = cell;
            slice.name = std::string("Cell ") + std::to_string(r + 1) + "-" + std::to_string(c + 1);
            slice.id = spec.nextSliceId++;
            spec.slices.push_back(slice);
        }
    }
    return true;
}

bool moveSlice(OutputSpec& spec, int index, int delta) {
    const int target = index + delta;
    if (index < 1 || target < 1 || index >= sliceCount(spec) || target >= sliceCount(spec)) {
        return false;
    }
    std::swap(spec.slices[static_cast<size_t>(index - 1)], spec.slices[static_cast<size_t>(target - 1)]);
    return true;
}

void centerSlice(OutputMapping& map) {
    float minX = 0.0f;
    float minY = 0.0f;
    float maxX = 0.0f;
    float maxY = 0.0f;
    cornerBounds(map, minX, minY, maxX, maxY);
    const float dx = 0.5f - (minX + maxX) * 0.5f;
    const float dy = 0.5f - (minY + maxY) * 0.5f;
    for (Vec2f& corner : map.corners) {
        corner.x += dx;
        corner.y += dy;
    }
}

void mirrorSlicePosition(OutputMapping& map, bool horizontal) {
    for (Vec2f& corner : map.corners) {
        if (horizontal) {
            corner.x = 1.0f - corner.x;
        } else {
            corner.y = 1.0f - corner.y;
        }
    }
    if (horizontal) {
        std::swap(map.corners[0], map.corners[1]);
        std::swap(map.corners[2], map.corners[3]);
    } else {
        std::swap(map.corners[0], map.corners[3]);
        std::swap(map.corners[1], map.corners[2]);
    }
}

bool turnSlice(OutputMapping& map, bool clockwise) {
    if (isPolySlice(map)) {
        return false;
    }
    const int turns = clockwise ? 1 : 3;
    for (int turn = 0; turn < turns; ++turn) {
        const std::array<Vec2f, 4> old = map.corners;
        map.corners = {old[1], old[2], old[3], old[0]};
        const int columns = map.warpColumns;
        const int rows = map.warpRows;
        if (columns >= 2 && rows >= 2 && static_cast<int>(map.warp.size()) == columns * rows) {
            std::vector<Vec2f> turned(map.warp.size());
            for (int j = 0; j < columns; ++j) {
                for (int i = 0; i < rows; ++i) {
                    turned[static_cast<size_t>(j * rows + i)] = map.warp[static_cast<size_t>(i * columns + (columns - 1 - j))];
                }
            }
            map.warp = std::move(turned);
            map.warpColumns = rows;
            map.warpRows = columns;
            if (!map.warpHandles.empty()) {
                map.warpHandles.assign(map.warp.size() * 2u, Vec2f{});
            }
        }
        const EdgeBlend blend = map.blend;
        map.blend.left = blend.top;
        map.blend.top = blend.right;
        map.blend.right = blend.bottom;
        map.blend.bottom = blend.left;
    }
    return true;
}

void fitSliceToInput(OutputMapping& map) {
    const float x0 = map.slice[0];
    const float y0 = map.slice[1];
    const float x1 = map.slice[0] + map.slice[2];
    const float y1 = map.slice[1] + map.slice[3];
    map.corners = {{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}};
}

void normalizeSpec(OutputSpec& spec) {
    spec.delayFrames = clampDelay(spec.delayFrames);
    utf::clamp(spec.ndiName, 60);
    if (spec.guideImage.size() > 1024) {
        spec.guideImage.clear();
    }
    spec.guideOpacity = clampf(spec.guideOpacity, 0.0f, 1.0f);
    spec.ledColumns = std::clamp(spec.ledColumns, 0, 64);
    spec.ledRows = std::clamp(spec.ledRows, 0, 64);
    normalizeMapping(spec.map);
    normalizeColor(spec.color);
    spec.display = sanitized(spec.display);
    if (spec.slices.size() > static_cast<size_t>(kMaxSlices - 1)) {
        spec.slices.resize(static_cast<size_t>(kMaxSlices - 1));
    }
    for (size_t i = 0; i < spec.slices.size(); ++i) {
        OutputSlice& slice = spec.slices[i];
        utf::clamp(slice.name, 40);
        if (slice.name.empty()) {
            slice.name = "Slice " + std::to_string(i + 2);
        }
        normalizeMapping(slice.map);
    }
    std::uint32_t highest = 0;
    std::vector<std::uint32_t> taken;
    const auto usable = [&](std::uint32_t id) {
        return id != 0 && std::find(taken.begin(), taken.end(), id) == taken.end();
    };
    if (!usable(spec.sliceId)) {
        spec.sliceId = 0;
    } else {
        taken.push_back(spec.sliceId);
        highest = std::max(highest, spec.sliceId);
    }
    for (OutputSlice& slice : spec.slices) {
        if (usable(slice.id)) {
            taken.push_back(slice.id);
            highest = std::max(highest, slice.id);
        } else {
            slice.id = 0;
        }
    }
    spec.nextSliceId = std::max({spec.nextSliceId, highest + 1, kFirstExtraSliceId});
    if (spec.sliceId == 0) {
        spec.sliceId = spec.nextSliceId++;
    }
    for (OutputSlice& slice : spec.slices) {
        if (slice.id == 0) {
            slice.id = spec.nextSliceId++;
        }
    }
    if (spec.sliceGroups.size() > static_cast<size_t>(kMaxSliceGroups)) {
        spec.sliceGroups.resize(static_cast<size_t>(kMaxSliceGroups));
    }
    for (size_t g = 0; g < spec.sliceGroups.size(); ++g) {
        SliceGroup& group = spec.sliceGroups[g];
        utf::clamp(group.name, 40);
        if (group.name.empty()) {
            group.name = "Group " + std::to_string(g + 1);
        }
        std::vector<std::uint32_t> kept;
        for (const std::uint32_t id : group.ids) {
            const bool exists = id == spec.sliceId || std::any_of(spec.slices.begin(), spec.slices.end(), [id](const OutputSlice& slice) { return slice.id == id; });
            if (exists && std::find(kept.begin(), kept.end(), id) == kept.end()) {
                kept.push_back(id);
            }
        }
        group.ids = std::move(kept);
    }
}

std::uint32_t sliceGroupMask(const OutputSpec& spec, std::uint32_t sliceId) {
    std::uint32_t mask = 0;
    for (size_t g = 0; g < spec.sliceGroups.size() && g < 32; ++g) {
        const std::vector<std::uint32_t>& ids = spec.sliceGroups[g].ids;
        if (std::find(ids.begin(), ids.end(), sliceId) != ids.end()) {
            mask |= 1u << static_cast<unsigned>(g);
        }
    }
    return mask;
}

bool sliceInGroup(const OutputSpec& spec, int group, std::uint32_t sliceId) {
    return group >= 0 && group < static_cast<int>(spec.sliceGroups.size()) && (sliceGroupMask(spec, sliceId) & (1u << static_cast<unsigned>(group))) != 0;
}

void setSliceInGroup(OutputSpec& spec, int group, std::uint32_t sliceId, bool member) {
    if (group < 0 || group >= static_cast<int>(spec.sliceGroups.size())) {
        return;
    }
    std::vector<std::uint32_t>& ids = spec.sliceGroups[static_cast<size_t>(group)].ids;
    const auto found = std::find(ids.begin(), ids.end(), sliceId);
    if (member && found == ids.end()) {
        ids.push_back(sliceId);
    } else if (!member && found != ids.end()) {
        ids.erase(found);
    }
}

int addSliceGroup(OutputSpec& spec, const std::string& name) {
    if (spec.sliceGroups.size() >= static_cast<size_t>(kMaxSliceGroups)) {
        return -1;
    }
    SliceGroup group;
    group.name = name.empty() ? "Group " + std::to_string(spec.sliceGroups.size() + 1) : utf::cut(name, 40);
    spec.sliceGroups.push_back(std::move(group));
    return static_cast<int>(spec.sliceGroups.size()) - 1;
}

void setGroupEnabled(OutputSpec& spec, int group, bool enabled) {
    if (group < 0 || group >= static_cast<int>(spec.sliceGroups.size())) {
        return;
    }
    for (int i = 0; i < sliceCount(spec); ++i) {
        if (sliceInGroup(spec, group, sliceIdOf(spec, i))) {
            showSlice(spec, i, enabled);
        }
    }
}

void setGroupColor(OutputSpec& spec, int group, const OutputColor& color) {
    if (group < 0 || group >= static_cast<int>(spec.sliceGroups.size())) {
        return;
    }
    for (int i = 0; i < sliceCount(spec); ++i) {
        if (sliceInGroup(spec, group, sliceIdOf(spec, i))) {
            sliceMapping(spec, i).sliceColor = color;
        }
    }
}

void normalizeMapping(OutputMapping& map) {
    map.slice[2] = clampf(map.slice[2], kMinSliceSide, 1.0f);
    map.slice[3] = clampf(map.slice[3], kMinSliceSide, 1.0f);
    map.slice[0] = clampf(map.slice[0], 0.0f, 1.0f - map.slice[2]);
    map.slice[1] = clampf(map.slice[1], 0.0f, 1.0f - map.slice[3]);
    for (Vec2f& corner : map.corners) {
        corner.x = clampf(corner.x, -0.5f, 1.5f);
        corner.y = clampf(corner.y, -0.5f, 1.5f);
    }
    map.warpColumns = std::clamp(map.warpColumns, kMinWarpPoints, kMaxWarpPoints);
    map.warpRows = std::clamp(map.warpRows, kMinWarpPoints, kMaxWarpPoints);
    const size_t wanted = static_cast<size_t>(map.warpColumns) * static_cast<size_t>(map.warpRows);
    if (map.warp.size() != wanted) {
        map.warp.assign(wanted, Vec2f{});
    }
    for (Vec2f& offset : map.warp) {
        offset.x = clampf(offset.x, -0.5f, 0.5f);
        offset.y = clampf(offset.y, -0.5f, 0.5f);
    }
    if (!map.warpHandles.empty() && map.warpHandles.size() != map.warp.size() * 2u) {
        map.warpHandles.clear();
    }
    for (Vec2f& handle : map.warpHandles) {
        handle.x = clampf(handle.x, -0.5f, 0.5f);
        handle.y = clampf(handle.y, -0.5f, 0.5f);
    }
    map.blend.left = clampf(map.blend.left, 0.0f, 0.5f);
    map.blend.right = clampf(map.blend.right, 0.0f, 0.5f);
    map.blend.top = clampf(map.blend.top, 0.0f, 0.5f);
    map.blend.bottom = clampf(map.blend.bottom, 0.0f, 0.5f);
    map.blend.power = clampf(map.blend.power, 1.0f, 4.0f);
    map.blend.gamma = clampf(map.blend.gamma, 1.0f, 3.0f);
    map.blend.blackLevel = clampf(map.blend.blackLevel, 0.0f, 0.3f);
    map.blend.luminance = clampf(map.blend.luminance, 0.05f, 0.95f);
    map.blend.gammaRed = clampf(map.blend.gammaRed, 0.5f, 2.0f);
    map.blend.gammaGreen = clampf(map.blend.gammaGreen, 0.5f, 2.0f);
    map.blend.gammaBlue = clampf(map.blend.gammaBlue, 0.5f, 2.0f);
    map.brightness = clampf(map.brightness, 0.0f, 1.0f);
    normalizeMask(map.mask);
    map.inputRotation = std::isfinite(map.inputRotation) ? std::clamp(map.inputRotation, -180.0f, 180.0f) : 0.0f;
    if (map.extraMasks.size() > kMaxExtraMasks) {
        map.extraMasks.resize(kMaxExtraMasks);
    }
    for (SliceMask& extra : map.extraMasks) {
        normalizeMask(extra);
    }
    normalizeColor(map.sliceColor);
    normalizeSpatial(map.spatial);
    map.feather = std::isfinite(map.feather) ? clampf(map.feather, 0.0f, 0.25f) : 0.0f;
}

std::vector<Vec2f> sliceOutline(const OutputMapping& map) {
    if (map.polyOut.size() >= 3) {
        return map.polyOut;
    }
    std::vector<Vec2f> outline;
    const int steps = warpHasHandles(map) || map.warpColumns > 2 || map.warpRows > 2 ? 6 : 1;
    const auto edge = [&](float s0, float t0, float s1, float t1) {
        for (int k = 0; k < steps; ++k) {
            const float f = static_cast<float>(k) / static_cast<float>(steps);
            outline.push_back(mapPoint(map, s0 + (s1 - s0) * f, t0 + (t1 - t0) * f));
        }
    };
    edge(0.0f, 0.0f, 1.0f, 0.0f);
    edge(1.0f, 0.0f, 1.0f, 1.0f);
    edge(1.0f, 1.0f, 0.0f, 1.0f);
    edge(0.0f, 1.0f, 0.0f, 0.0f);
    return outline;
}

bool isDefaultMapping(const OutputMapping& map) {
    OutputMapping fresh;
    OutputMapping copy = map;
    normalizeMapping(copy);
    return copy == fresh;
}

void resetCorners(OutputMapping& map) {
    map.corners = OutputMapping{}.corners;
}

void resetWarp(OutputMapping& map) {
    map.warp.assign(static_cast<size_t>(map.warpColumns) * static_cast<size_t>(map.warpRows), Vec2f{});
}

bool warpHasHandles(const OutputMapping& map) {
    return !map.warpHandles.empty() && map.warpHandles.size() == map.warp.size() * 2u && static_cast<int>(map.warp.size()) == map.warpColumns * map.warpRows;
}

void setWarpHandles(OutputMapping& map, bool on) {
    if (on) {
        if (!warpHasHandles(map)) {
            map.warpHandles.assign(map.warp.size() * 2u, Vec2f{});
        }
    } else {
        map.warpHandles.clear();
    }
}

Vec2f warpAutoTangent(const OutputMapping& map, int column, int row, int axis) {
    const int columns = map.warpColumns;
    const int rows = map.warpRows;
    if (columns < kMinWarpPoints || rows < kMinWarpPoints || static_cast<int>(map.warp.size()) != columns * rows) {
        return {};
    }
    const int c = std::clamp(column, 0, columns - 1);
    const int r = std::clamp(row, 0, rows - 1);
    if (axis == 0) {
        const Vec2f a = pointAt(map.warp, columns, rows, c == 0 ? 0 : c - 1, r);
        const Vec2f b = pointAt(map.warp, columns, rows, c == columns - 1 ? c : c + 1, r);
        const float span = (c == 0 || c == columns - 1) ? 1.0f : 2.0f;
        return {(b.x - a.x) / span, (b.y - a.y) / span};
    }
    const Vec2f a = pointAt(map.warp, columns, rows, c, r == 0 ? 0 : r - 1);
    const Vec2f b = pointAt(map.warp, columns, rows, c, r == rows - 1 ? r : r + 1);
    const float span = (r == 0 || r == rows - 1) ? 1.0f : 2.0f;
    return {(b.x - a.x) / span, (b.y - a.y) / span};
}

Vec2f warpTangent(const OutputMapping& map, int column, int row, int axis) {
    Vec2f tangent = warpAutoTangent(map, column, row, axis);
    if (warpHasHandles(map)) {
        const int c = std::clamp(column, 0, map.warpColumns - 1);
        const int r = std::clamp(row, 0, map.warpRows - 1);
        const Vec2f& extra = map.warpHandles[(static_cast<size_t>(r) * static_cast<size_t>(map.warpColumns) + static_cast<size_t>(c)) * 2u + (axis == 0 ? 0u : 1u)];
        tangent.x += extra.x;
        tangent.y += extra.y;
    }
    return tangent;
}

namespace {

Vec2f hermite(const Vec2f& p0, const Vec2f& p1, const Vec2f& m0, const Vec2f& m1, float u) {
    const float u2 = u * u;
    const float u3 = u2 * u;
    const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
    const float h10 = u3 - 2.0f * u2 + u;
    const float h01 = -2.0f * u3 + 3.0f * u2;
    const float h11 = u3 - u2;
    return {h00 * p0.x + h10 * m0.x + h01 * p1.x + h11 * m1.x, h00 * p0.y + h10 * m0.y + h01 * p1.y + h11 * m1.y};
}

Vec2f handleWarpOffset(const OutputMapping& map, float s, float t) {
    const int columns = map.warpColumns;
    const int rows = map.warpRows;
    const float x = clampf(s, 0.0f, 1.0f) * static_cast<float>(columns - 1);
    const float y = clampf(t, 0.0f, 1.0f) * static_cast<float>(rows - 1);
    const int c = std::clamp(static_cast<int>(std::floor(x)), 0, columns - 2);
    const int r = std::clamp(static_cast<int>(std::floor(y)), 0, rows - 2);
    const float u = x - static_cast<float>(c);
    const float v = y - static_cast<float>(r);
    const auto rowValue = [&](int row) {
        return hermite(pointAt(map.warp, columns, rows, c, row), pointAt(map.warp, columns, rows, c + 1, row), warpTangent(map, c, row, 0), warpTangent(map, c + 1, row, 0), u);
    };
    const auto rowTangent = [&](int row) {
        const int before = row == 0 ? 0 : row - 1;
        const int after = row == rows - 1 ? row : row + 1;
        const float span = (row == 0 || row == rows - 1) ? 1.0f : 2.0f;
        const Vec2f a = rowValue(before);
        const Vec2f b = rowValue(after);
        Vec2f tangent{(b.x - a.x) / span, (b.y - a.y) / span};
        const size_t left = (static_cast<size_t>(row) * static_cast<size_t>(columns) + static_cast<size_t>(c)) * 2u + 1u;
        const size_t right = left + 2u;
        tangent.x += map.warpHandles[left].x + (map.warpHandles[right].x - map.warpHandles[left].x) * u;
        tangent.y += map.warpHandles[left].y + (map.warpHandles[right].y - map.warpHandles[left].y) * u;
        return tangent;
    };
    return hermite(rowValue(r), rowValue(r + 1), rowTangent(r), rowTangent(r + 1), v);
}

}

Vec2f warpOffsetAt(const OutputMapping& map, float s, float t) {
    const int columns = map.warpColumns;
    const int rows = map.warpRows;
    if (columns < kMinWarpPoints || rows < kMinWarpPoints || static_cast<int>(map.warp.size()) != columns * rows) {
        return {};
    }
    if (warpHasHandles(map)) {
        return handleWarpOffset(map, s, t);
    }
    const float x = clampf(s, 0.0f, 1.0f) * static_cast<float>(columns - 1);
    const float y = clampf(t, 0.0f, 1.0f) * static_cast<float>(rows - 1);
    const int base = std::clamp(static_cast<int>(std::floor(y)), 0, rows - 2);
    const float v = y - static_cast<float>(base);
    const auto rowAt = [&](int row) -> Vec2f {
        if (row < 0) {
            const Vec2f a = rowSample(map.warp, columns, rows, 0, x);
            const Vec2f b = rowSample(map.warp, columns, rows, 1, x);
            return {2.0f * a.x - b.x, 2.0f * a.y - b.y};
        }
        if (row > rows - 1) {
            const Vec2f a = rowSample(map.warp, columns, rows, rows - 1, x);
            const Vec2f b = rowSample(map.warp, columns, rows, rows - 2, x);
            return {2.0f * a.x - b.x, 2.0f * a.y - b.y};
        }
        return rowSample(map.warp, columns, rows, row, x);
    };
    return catmull(rowAt(base - 1), rowAt(base), rowAt(base + 1), rowAt(base + 2), v);
}

Vec2f mapPoint(const OutputMapping& map, float s, float t) {
    const Homography h = squareToQuad(map.corners);
    const Vec2f base = applyHomography(h, s, t);
    const Vec2f offset = warpOffsetAt(map, s, t);
    return {base.x + offset.x, base.y + offset.y};
}

std::vector<MeshVertex> buildMesh(const OutputMapping& map, int divisions, float sourceAspect) {
    divisions = std::clamp(divisions, 1, 128);
    const Homography h = squareToQuad(map.corners);
    std::vector<MeshVertex> vertices;
    vertices.reserve(static_cast<size_t>(divisions + 1) * static_cast<size_t>(divisions + 1));
    for (int j = 0; j <= divisions; ++j) {
        const float t = static_cast<float>(j) / static_cast<float>(divisions);
        for (int i = 0; i <= divisions; ++i) {
            const float s = static_cast<float>(i) / static_cast<float>(divisions);
            const Vec2f base = applyHomography(h, s, t);
            const Vec2f offset = warpOffsetAt(map, s, t);
            const float sourceS = map.flipX ? 1.0f - s : s;
            const float sourceT = map.flipY ? 1.0f - t : t;
            MeshVertex vertex;
            vertex.x = base.x + offset.x;
            vertex.y = base.y + offset.y;
            float u = map.slice[0] + map.slice[2] * sourceS;
            float v = map.slice[1] + map.slice[3] * sourceT;
            if (map.inputRotation != 0.0f) {
                const float aspect = std::isfinite(sourceAspect) && sourceAspect > 0.01f ? sourceAspect : 16.0f / 9.0f;
                const float cx = map.slice[0] + map.slice[2] * 0.5f;
                const float cy = map.slice[1] + map.slice[3] * 0.5f;
                const float angle = map.inputRotation * 0.0174532925f;
                const float dx = (u - cx) * aspect;
                const float dy = v - cy;
                u = cx + (dx * std::cos(angle) - dy * std::sin(angle)) / aspect;
                v = cy + dx * std::sin(angle) + dy * std::cos(angle);
            }
            vertex.u = u;
            vertex.v = 1.0f - v;
            vertices.push_back(vertex);
        }
    }
    return vertices;
}

bool isPolySlice(const OutputMapping& map) {
    return map.polyOut.size() >= 3 && map.polyOut.size() == map.polyIn.size() && map.polyOut.size() <= static_cast<size_t>(kMaxPolyPoints);
}

std::vector<MeshVertex> buildPolyMesh(const OutputMapping& map) {
    std::vector<MeshVertex> vertices;
    if (!isPolySlice(map)) {
        return vertices;
    }
    for (size_t i = 0; i < map.polyOut.size(); ++i) {
        MeshVertex vertex;
        vertex.x = map.polyOut[i].x;
        vertex.y = map.polyOut[i].y;
        const float u = map.flipX ? 2.0f * (map.slice[0] + map.slice[2] * 0.5f) - map.polyIn[i].x : map.polyIn[i].x;
        const float v = map.flipY ? 2.0f * (map.slice[1] + map.slice[3] * 0.5f) - map.polyIn[i].y : map.polyIn[i].y;
        vertex.u = u;
        vertex.v = 1.0f - v;
        vertices.push_back(vertex);
    }
    return vertices;
}

std::vector<uint32_t> triangulatePolygon(const std::vector<Vec2f>& points) {
    std::vector<uint32_t> result;
    const size_t n = points.size();
    if (n < 3) {
        return result;
    }
    float area = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        const Vec2f& a = points[i];
        const Vec2f& b = points[(i + 1) % n];
        area += a.x * b.y - b.x * a.y;
    }
    const float orientation = area >= 0.0f ? 1.0f : -1.0f;
    std::vector<uint32_t> left(n);
    for (size_t i = 0; i < n; ++i) {
        left[i] = static_cast<uint32_t>(i);
    }
    const auto cross = [](const Vec2f& o, const Vec2f& a, const Vec2f& b) {
        return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
    };
    const auto inside = [&](const Vec2f& p, const Vec2f& a, const Vec2f& b, const Vec2f& c) {
        const float d1 = cross(a, b, p) * orientation;
        const float d2 = cross(b, c, p) * orientation;
        const float d3 = cross(c, a, p) * orientation;
        return d1 > 0.0f && d2 > 0.0f && d3 > 0.0f;
    };
    size_t guard = 0;
    while (left.size() > 3 && guard < n * n + 8) {
        ++guard;
        bool clipped = false;
        for (size_t k = 0; k < left.size(); ++k) {
            const uint32_t ia = left[(k + left.size() - 1) % left.size()];
            const uint32_t ib = left[k];
            const uint32_t ic = left[(k + 1) % left.size()];
            const Vec2f& a = points[ia];
            const Vec2f& b = points[ib];
            const Vec2f& c = points[ic];
            if (cross(a, b, c) * orientation <= 0.0f) {
                continue;
            }
            bool ear = true;
            for (uint32_t other : left) {
                if (other != ia && other != ib && other != ic && inside(points[other], a, b, c)) {
                    ear = false;
                    break;
                }
            }
            if (!ear) {
                continue;
            }
            result.insert(result.end(), {ia, ib, ic});
            left.erase(left.begin() + static_cast<std::ptrdiff_t>(k));
            clipped = true;
            break;
        }
        if (!clipped) {
            break;
        }
    }
    if (left.size() == 3) {
        result.insert(result.end(), {left[0], left[1], left[2]});
    } else if (left.size() > 3) {
        for (size_t k = 1; k + 1 < left.size(); ++k) {
            result.insert(result.end(), {left[0], left[k], left[k + 1]});
        }
    }
    return result;
}

void makePolySlice(OutputMapping& map, int corners, bool star) {
    map.polyIn.clear();
    map.polyOut.clear();
    corners = std::clamp(corners, 3, star ? kMaxPolyPoints / 2 : kMaxPolyPoints);
    const int count = star ? corners * 2 : corners;
    float minX = 1e9f;
    float minY = 1e9f;
    float maxX = -1e9f;
    float maxY = -1e9f;
    for (const Vec2f& corner : map.corners) {
        minX = std::min(minX, corner.x);
        minY = std::min(minY, corner.y);
        maxX = std::max(maxX, corner.x);
        maxY = std::max(maxY, corner.y);
    }
    for (int i = 0; i < count; ++i) {
        const float angle = -1.5707963f + 6.2831853f * static_cast<float>(i) / static_cast<float>(count);
        const float radius = star && (i % 2 == 1) ? 0.45f : 1.0f;
        const float s = 0.5f + 0.5f * radius * std::cos(angle);
        const float t = 0.5f + 0.5f * radius * std::sin(angle);
        map.polyIn.push_back({map.slice[0] + map.slice[2] * s, map.slice[1] + map.slice[3] * t});
        map.polyOut.push_back({minX + (maxX - minX) * s, minY + (maxY - minY) * t});
    }
}

std::vector<uint32_t> buildMeshIndices(int divisions) {
    divisions = std::clamp(divisions, 1, 128);
    std::vector<uint32_t> indices;
    indices.reserve(static_cast<size_t>(divisions) * static_cast<size_t>(divisions) * 6u);
    const uint32_t stride = static_cast<uint32_t>(divisions + 1);
    for (int j = 0; j < divisions; ++j) {
        for (int i = 0; i < divisions; ++i) {
            const uint32_t a = static_cast<uint32_t>(j) * stride + static_cast<uint32_t>(i);
            const uint32_t b = a + 1;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1;
            indices.insert(indices.end(), {a, b, d, a, d, c});
        }
    }
    return indices;
}

float edgeRamp(float t, float power, float gamma) {
    t = clampf(t, 0.0f, 1.0f);
    power = clampf(power, 1.0f, 4.0f);
    gamma = clampf(gamma, 1.0f, 3.0f);
    const float shaped = t < 0.5f ? 0.5f * std::pow(2.0f * t, power) : 1.0f - 0.5f * std::pow(2.0f * (1.0f - t), power);
    return std::pow(shaped, 1.0f / gamma);
}

float edgeRampLum(float t, float power, float gamma, float luminance) {
    t = clampf(t, 0.0f, 1.0f);
    power = clampf(power, 1.0f, 4.0f);
    gamma = clampf(gamma, 0.5f, 4.0f);
    luminance = clampf(luminance, 0.05f, 0.95f);
    const float shaped = t < 0.5f ? luminance * std::pow(2.0f * t, power) : 1.0f - (1.0f - luminance) * std::pow(2.0f * (1.0f - t), power);
    return std::pow(shaped, 1.0f / gamma);
}

float edgeFactor(const EdgeBlend& blend, float x, float y) {
    float factor = 1.0f;
    if (blend.left > 0.0f) {
        factor *= edgeRampLum(x / blend.left, blend.power, blend.gamma, blend.luminance);
    }
    if (blend.right > 0.0f) {
        factor *= edgeRampLum((1.0f - x) / blend.right, blend.power, blend.gamma, blend.luminance);
    }
    if (blend.top > 0.0f) {
        factor *= edgeRampLum(y / blend.top, blend.power, blend.gamma, blend.luminance);
    }
    if (blend.bottom > 0.0f) {
        factor *= edgeRampLum((1.0f - y) / blend.bottom, blend.power, blend.gamma, blend.luminance);
    }
    return factor;
}

bool hasEdgeBlend(const EdgeBlend& blend) {
    return blend.left > 0.0f || blend.right > 0.0f || blend.top > 0.0f || blend.bottom > 0.0f;
}

float blendZone(const EdgeBlend& blend, float x, float y) {
    if ((blend.left > 0.0f && x < blend.left) || (blend.right > 0.0f && 1.0f - x < blend.right) || (blend.top > 0.0f && y < blend.top) || (blend.bottom > 0.0f && 1.0f - y < blend.bottom)) {
        return 1.0f;
    }
    return 0.0f;
}

float blackLift(const EdgeBlend& blend, float x, float y) {
    if (!hasEdgeBlend(blend)) {
        return 0.0f;
    }
    return clampf(blend.blackLevel, 0.0f, 0.3f) * (1.0f - blendZone(blend, x, y));
}

bool maskStackUsable(const SliceMask& main, const std::vector<SliceMask>& extras) {
    if (maskUsable(main)) {
        return true;
    }
    for (const SliceMask& extra : extras) {
        if (maskUsable(extra)) {
            return true;
        }
    }
    return false;
}

std::vector<uint8_t> combineMaskImages(const std::vector<std::vector<uint8_t>>& images) {
    if (images.empty()) {
        return {};
    }
    std::vector<uint8_t> out = images.front();
    for (size_t k = 1; k < images.size(); ++k) {
        const std::vector<uint8_t>& next = images[k];
        for (size_t i = 0; i < out.size() && i < next.size(); ++i) {
            out[i] = static_cast<uint8_t>((static_cast<unsigned>(out[i]) * static_cast<unsigned>(next[i]) + 127u) / 255u);
        }
    }
    return out;
}

bool maskUsable(const SliceMask& mask) {
    return mask.enabled && (!mask.image.empty() || mask.points.size() >= static_cast<size_t>(kMinMaskPoints));
}

bool maskIsImage(const SliceMask& mask) {
    return !mask.image.empty();
}

bool maskHasCurves(const SliceMask& mask) {
    return !mask.handles.empty() && mask.handles.size() == mask.points.size();
}

SliceMask maskRectangle(float left, float top, float right, float bottom) {
    SliceMask mask;
    mask.enabled = true;
    mask.points = {{left, top}, {right, top}, {right, bottom}, {left, bottom}};
    normalizeMask(mask);
    return mask;
}

SliceMask maskPolygon(float centerX, float centerY, float radiusX, float radiusY, int sides) {
    sides = std::clamp(sides, 3, kMaxMaskPoints);
    SliceMask mask;
    mask.enabled = true;
    for (int i = 0; i < sides; ++i) {
        const float angle = -1.57079632679f + 6.28318530718f * static_cast<float>(i) / static_cast<float>(sides);
        mask.points.push_back({centerX + radiusX * std::cos(angle), centerY + radiusY * std::sin(angle)});
    }
    normalizeMask(mask);
    return mask;
}

SliceMask maskEllipse(float centerX, float centerY, float radiusX, float radiusY, int segments) {
    segments = std::clamp(segments, 6, kMaxMaskPoints);
    SliceMask mask;
    mask.enabled = true;
    for (int i = 0; i < segments; ++i) {
        const float angle = 6.28318530718f * static_cast<float>(i) / static_cast<float>(segments);
        mask.points.push_back({centerX + radiusX * std::cos(angle), centerY + radiusY * std::sin(angle)});
    }
    normalizeMask(mask);
    return mask;
}

std::vector<Vec2f> maskOutline(const SliceMask& mask, int segments) {
    segments = std::clamp(segments, 1, 64);
    const size_t count = mask.points.size();
    if (!maskHasCurves(mask)) {
        return mask.points;
    }
    std::vector<Vec2f> outline;
    outline.reserve(count * static_cast<size_t>(segments));
    for (size_t i = 0; i < count; ++i) {
        const size_t next = (i + 1) % count;
        const Vec2f p0 = mask.points[i];
        const Vec2f p3 = mask.points[next];
        const Vec2f p1{p0.x + mask.handles[i].out.x, p0.y + mask.handles[i].out.y};
        const Vec2f p2{p3.x + mask.handles[next].in.x, p3.y + mask.handles[next].in.y};
        const bool straight = mask.handles[i].out == Vec2f{} && mask.handles[next].in == Vec2f{};
        outline.push_back(p0);
        if (straight) {
            continue;
        }
        for (int k = 1; k < segments; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(segments);
            const float u = 1.0f - t;
            const float w0 = u * u * u;
            const float w1 = 3.0f * u * u * t;
            const float w2 = 3.0f * u * t * t;
            const float w3 = t * t * t;
            outline.push_back({w0 * p0.x + w1 * p1.x + w2 * p2.x + w3 * p3.x, w0 * p0.y + w1 * p1.y + w2 * p2.y + w3 * p3.y});
        }
    }
    return outline;
}

void maskSmooth(SliceMask& mask, float tension) {
    tension = clampf(tension, 0.0f, 2.0f);
    const size_t count = mask.points.size();
    if (count < static_cast<size_t>(kMinMaskPoints) || tension < 1e-4f) {
        mask.handles.clear();
        return;
    }
    mask.handles.assign(count, MaskHandle{});
    for (size_t i = 0; i < count; ++i) {
        const Vec2f& previous = mask.points[(i + count - 1) % count];
        const Vec2f& next = mask.points[(i + 1) % count];
        const float dx = (next.x - previous.x) * tension / 6.0f;
        const float dy = (next.y - previous.y) * tension / 6.0f;
        mask.handles[i].out = {dx, dy};
        mask.handles[i].in = {-dx, -dy};
    }
    normalizeMask(mask);
}

void maskClearCurves(SliceMask& mask) {
    mask.handles.clear();
}

namespace {

float segmentDistance(const Vec2f& p, const Vec2f& a, const Vec2f& b) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float lengthSquared = dx * dx + dy * dy;
    float t = 0.0f;
    if (lengthSquared > 1e-12f) {
        t = clampf(((p.x - a.x) * dx + (p.y - a.y) * dy) / lengthSquared, 0.0f, 1.0f);
    }
    const float ex = a.x + t * dx - p.x;
    const float ey = a.y + t * dy - p.y;
    return std::sqrt(ex * ex + ey * ey);
}

std::vector<Vec2f> douglasPeucker(const std::vector<Vec2f>& points, float epsilon) {
    const size_t count = points.size();
    if (count < 3) {
        return points;
    }
    std::vector<char> keep(count, 0);
    keep[0] = 1;
    keep[count - 1] = 1;
    std::vector<std::pair<size_t, size_t>> stack;
    stack.emplace_back(0, count - 1);
    while (!stack.empty()) {
        const auto [first, last] = stack.back();
        stack.pop_back();
        float worst = 0.0f;
        size_t index = first;
        for (size_t i = first + 1; i < last; ++i) {
            const float distance = segmentDistance(points[i], points[first], points[last]);
            if (distance > worst) {
                worst = distance;
                index = i;
            }
        }
        if (worst > epsilon && index > first) {
            keep[index] = 1;
            stack.emplace_back(first, index);
            stack.emplace_back(index, last);
        }
    }
    std::vector<Vec2f> result;
    for (size_t i = 0; i < count; ++i) {
        if (keep[i]) {
            result.push_back(points[i]);
        }
    }
    return result;
}

}

std::vector<Vec2f> simplifyStroke(const std::vector<Vec2f>& stroke, int maxPoints) {
    maxPoints = std::clamp(maxPoints, kMinMaskPoints, kMaxMaskPoints);
    std::vector<Vec2f> points;
    points.reserve(stroke.size());
    for (const Vec2f& point : stroke) {
        if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
            continue;
        }
        const Vec2f clamped{clampf(point.x, -0.5f, 1.5f), clampf(point.y, -0.5f, 1.5f)};
        if (points.empty()) {
            points.push_back(clamped);
            continue;
        }
        const float dx = clamped.x - points.back().x;
        const float dy = clamped.y - points.back().y;
        if (dx * dx + dy * dy > 1e-8f) {
            points.push_back(clamped);
        }
    }
    while (points.size() > static_cast<size_t>(kMinMaskPoints)) {
        const float dx = points.back().x - points.front().x;
        const float dy = points.back().y - points.front().y;
        if (dx * dx + dy * dy < 1e-4f) {
            points.pop_back();
        } else {
            break;
        }
    }
    if (points.size() <= static_cast<size_t>(maxPoints)) {
        return points;
    }
    float epsilon = 0.0015f;
    for (int attempt = 0; attempt < 80; ++attempt) {
        std::vector<Vec2f> reduced = douglasPeucker(points, epsilon);
        if (reduced.size() <= static_cast<size_t>(maxPoints)) {
            return reduced;
        }
        epsilon *= 1.35f;
    }
    std::vector<Vec2f> fallback;
    for (int i = 0; i < maxPoints; ++i) {
        fallback.push_back(points[static_cast<size_t>(i) * points.size() / static_cast<size_t>(maxPoints)]);
    }
    return fallback;
}

bool maskFromStroke(SliceMask& mask, const std::vector<Vec2f>& stroke) {
    std::vector<Vec2f> points = simplifyStroke(stroke, kMaxMaskPoints);
    if (points.size() < static_cast<size_t>(kMinMaskPoints)) {
        return false;
    }
    mask.points = std::move(points);
    mask.handles.clear();
    mask.image.clear();
    mask.enabled = true;
    normalizeMask(mask);
    return mask.enabled;
}

bool maskContains(const SliceMask& mask, float x, float y) {
    if (!maskUsable(mask) || maskIsImage(mask)) {
        return true;
    }
    const std::vector<Vec2f> outline = maskOutline(mask);
    bool inside = false;
    const size_t count = outline.size();
    for (size_t i = 0, j = count - 1; i < count; j = i++) {
        const Vec2f& a = outline[i];
        const Vec2f& b = outline[j];
        if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x) {
            inside = !inside;
        }
    }
    return inside != mask.invert;
}

int maskInsertPoint(SliceMask& mask) {
    if (mask.points.size() >= static_cast<size_t>(kMaxMaskPoints)) {
        return -1;
    }
    if (mask.points.size() < 2) {
        mask.points.push_back({0.5f, 0.5f});
        return static_cast<int>(mask.points.size()) - 1;
    }
    size_t best = 0;
    float longest = -1.0f;
    const size_t count = mask.points.size();
    for (size_t i = 0; i < count; ++i) {
        const Vec2f& a = mask.points[i];
        const Vec2f& b = mask.points[(i + 1) % count];
        const float length = (b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y);
        if (length > longest) {
            longest = length;
            best = i;
        }
    }
    const Vec2f a = mask.points[best];
    const size_t nextIndex = (best + 1) % count;
    const Vec2f b = mask.points[nextIndex];
    Vec2f middle{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
    MaskHandle inserted;
    if (maskHasCurves(mask)) {
        const auto mid = [](const Vec2f& u, const Vec2f& v) { return Vec2f{(u.x + v.x) * 0.5f, (u.y + v.y) * 0.5f}; };
        const Vec2f p1{a.x + mask.handles[best].out.x, a.y + mask.handles[best].out.y};
        const Vec2f p2{b.x + mask.handles[nextIndex].in.x, b.y + mask.handles[nextIndex].in.y};
        const Vec2f q0 = mid(a, p1);
        const Vec2f q1 = mid(p1, p2);
        const Vec2f q2 = mid(p2, b);
        const Vec2f r0 = mid(q0, q1);
        const Vec2f r1 = mid(q1, q2);
        middle = mid(r0, r1);
        mask.handles[best].out = {q0.x - a.x, q0.y - a.y};
        mask.handles[nextIndex].in = {q2.x - b.x, q2.y - b.y};
        inserted.in = {r0.x - middle.x, r0.y - middle.y};
        inserted.out = {r1.x - middle.x, r1.y - middle.y};
        mask.handles.insert(mask.handles.begin() + static_cast<std::ptrdiff_t>(best + 1), inserted);
    }
    mask.points.insert(mask.points.begin() + static_cast<std::ptrdiff_t>(best + 1), middle);
    return static_cast<int>(best + 1);
}

bool maskRemovePoint(SliceMask& mask, int index) {
    if (index < 0 || static_cast<size_t>(index) >= mask.points.size() || mask.points.size() <= static_cast<size_t>(kMinMaskPoints)) {
        return false;
    }
    mask.points.erase(mask.points.begin() + index);
    if (static_cast<size_t>(index) < mask.handles.size()) {
        mask.handles.erase(mask.handles.begin() + index);
    }
    return true;
}

namespace {

void blurLine(float* data, int count, int stride, int radius, std::vector<float>& padded) {
    const size_t total = static_cast<size_t>(count) + 2u * static_cast<size_t>(radius);
    padded.resize(total);
    for (int i = 0; i < radius; ++i) {
        padded[static_cast<size_t>(i)] = data[0];
        padded[static_cast<size_t>(radius + count + i)] = data[static_cast<size_t>(count - 1) * static_cast<size_t>(stride)];
    }
    for (int i = 0; i < count; ++i) {
        padded[static_cast<size_t>(radius + i)] = data[static_cast<size_t>(i) * static_cast<size_t>(stride)];
    }
    const int window = 2 * radius + 1;
    float sum = 0.0f;
    for (int i = 0; i < window; ++i) {
        sum += padded[static_cast<size_t>(i)];
    }
    const float scale = 1.0f / static_cast<float>(window);
    for (int i = 0; i < count; ++i) {
        data[static_cast<size_t>(i) * static_cast<size_t>(stride)] = sum * scale;
        if (i + 1 < count) {
            sum += padded[static_cast<size_t>(i + window)] - padded[static_cast<size_t>(i)];
        }
    }
}

void blurImage(std::vector<float>& image, int width, int height, int radius) {
    std::vector<float> padded;
    for (int pass = 0; pass < 3; ++pass) {
        for (int row = 0; row < height; ++row) {
            blurLine(image.data() + static_cast<size_t>(row) * static_cast<size_t>(width), width, 1, radius, padded);
        }
        for (int column = 0; column < width; ++column) {
            blurLine(image.data() + column, height, width, radius, padded);
        }
    }
}

}

namespace {

std::vector<float> halveAxis(const std::vector<float>& source, int width, int height, bool horizontal, int& outWidth, int& outHeight) {
    outWidth = horizontal ? std::max(1, width / 2) : width;
    outHeight = horizontal ? height : std::max(1, height / 2);
    std::vector<float> result(static_cast<size_t>(outWidth) * static_cast<size_t>(outHeight), 0.0f);
    for (int y = 0; y < outHeight; ++y) {
        for (int x = 0; x < outWidth; ++x) {
            const int x0 = horizontal ? x * 2 : x;
            const int y0 = horizontal ? y : y * 2;
            const int x1 = horizontal ? std::min(x0 + 1, width - 1) : x0;
            const int y1 = horizontal ? y0 : std::min(y0 + 1, height - 1);
            const float a = source[static_cast<size_t>(y0) * static_cast<size_t>(width) + static_cast<size_t>(x0)];
            const float b = source[static_cast<size_t>(y1) * static_cast<size_t>(width) + static_cast<size_t>(x1)];
            result[static_cast<size_t>(y) * static_cast<size_t>(outWidth) + static_cast<size_t>(x)] = (a + b) * 0.5f;
        }
    }
    return result;
}

std::vector<float> resamplePlane(std::vector<float> plane, int width, int height, int targetWidth, int targetHeight) {
    while (width >= targetWidth * 2) {
        int nw = 0;
        int nh = 0;
        plane = halveAxis(plane, width, height, true, nw, nh);
        width = nw;
        height = nh;
    }
    while (height >= targetHeight * 2) {
        int nw = 0;
        int nh = 0;
        plane = halveAxis(plane, width, height, false, nw, nh);
        width = nw;
        height = nh;
    }
    if (width == targetWidth && height == targetHeight) {
        return plane;
    }
    std::vector<float> result(static_cast<size_t>(targetWidth) * static_cast<size_t>(targetHeight), 0.0f);
    for (int y = 0; y < targetHeight; ++y) {
        const float fy = std::max(0.0f, (static_cast<float>(y) + 0.5f) * static_cast<float>(height) / static_cast<float>(targetHeight) - 0.5f);
        const int y0 = std::min(static_cast<int>(fy), height - 1);
        const int y1 = std::min(y0 + 1, height - 1);
        const float ty = fy - static_cast<float>(y0);
        for (int x = 0; x < targetWidth; ++x) {
            const float fx = std::max(0.0f, (static_cast<float>(x) + 0.5f) * static_cast<float>(width) / static_cast<float>(targetWidth) - 0.5f);
            const int x0 = std::min(static_cast<int>(fx), width - 1);
            const int x1 = std::min(x0 + 1, width - 1);
            const float tx = fx - static_cast<float>(x0);
            const auto at = [&](int xx, int yy) { return plane[static_cast<size_t>(yy) * static_cast<size_t>(width) + static_cast<size_t>(xx)]; };
            const float top = at(x0, y0) * (1.0f - tx) + at(x1, y0) * tx;
            const float bottom = at(x0, y1) * (1.0f - tx) + at(x1, y1) * tx;
            result[static_cast<size_t>(y) * static_cast<size_t>(targetWidth) + static_cast<size_t>(x)] = top * (1.0f - ty) + bottom * ty;
        }
    }
    return result;
}

}

bool decodeMaskBitmap(const uint8_t* data, size_t size, MaskBitmap& out, std::string& error) {
    SceneImage image;
    if (!decodeMediaImage(data, size, 8192, static_cast<size_t>(256) * 1024u * 1024u, image, error)) {
        return false;
    }
    if (image.width <= 0 || image.height <= 0 || image.rgba.size() < static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4u) {
        error = "The picture has no pixels";
        return false;
    }
    const size_t pixels = static_cast<size_t>(image.width) * static_cast<size_t>(image.height);
    bool hasAlpha = false;
    for (size_t i = 0; i < pixels && !hasAlpha; ++i) {
        hasAlpha = image.rgba[i * 4u + 3u] < 255;
    }
    std::vector<float> plane(pixels);
    for (size_t i = 0; i < pixels; ++i) {
        const float r = static_cast<float>(image.rgba[i * 4u]);
        const float g = static_cast<float>(image.rgba[i * 4u + 1u]);
        const float b = static_cast<float>(image.rgba[i * 4u + 2u]);
        const float a = static_cast<float>(image.rgba[i * 4u + 3u]);
        plane[i] = hasAlpha ? a / 255.0f : (0.2126f * r + 0.7152f * g + 0.0722f * b) / 255.0f;
    }
    const std::vector<float> scaled = resamplePlane(std::move(plane), image.width, image.height, kMaskWidth, kMaskHeight);
    out.width = kMaskWidth;
    out.height = kMaskHeight;
    out.coverage.resize(scaled.size());
    for (size_t i = 0; i < scaled.size(); ++i) {
        out.coverage[i] = static_cast<uint8_t>(std::lround(clampf(scaled[i], 0.0f, 1.0f) * 255.0f));
    }
    return true;
}

std::vector<uint8_t> buildMaskImage(const SliceMask& mask, int width, int height, const MaskBitmap* bitmap) {
    width = std::clamp(width, 1, 4096);
    height = std::clamp(height, 1, 4096);
    std::vector<uint8_t> result(static_cast<size_t>(width) * static_cast<size_t>(height), 255);
    if (!maskUsable(mask)) {
        return result;
    }
    std::vector<float> cover(result.size(), 0.0f);
    if (maskIsImage(mask)) {
        if (bitmap == nullptr || bitmap->width <= 0 || bitmap->height <= 0 || bitmap->coverage.size() != static_cast<size_t>(bitmap->width) * static_cast<size_t>(bitmap->height)) {
            std::fill(result.begin(), result.end(), 0);
            return result;
        }
        std::vector<float> plane(bitmap->coverage.size());
        for (size_t i = 0; i < plane.size(); ++i) {
            plane[i] = static_cast<float>(bitmap->coverage[i]) / 255.0f;
        }
        cover = resamplePlane(std::move(plane), bitmap->width, bitmap->height, width, height);
    } else {
        constexpr int kSub = 4;
        std::vector<float> crossings;
        const std::vector<Vec2f> outline = maskOutline(mask);
        const size_t count = outline.size();
        const float widthF = static_cast<float>(width);
        for (int row = 0; row < height; ++row) {
            float* line = cover.data() + static_cast<size_t>(row) * static_cast<size_t>(width);
            for (int sub = 0; sub < kSub; ++sub) {
                const float y = (static_cast<float>(row) + (static_cast<float>(sub) + 0.5f) / static_cast<float>(kSub)) / static_cast<float>(height);
                crossings.clear();
                for (size_t i = 0; i < count; ++i) {
                    const Vec2f& a = outline[i];
                    const Vec2f& b = outline[(i + 1) % count];
                    if ((a.y <= y) != (b.y <= y)) {
                        const float t = (y - a.y) / (b.y - a.y);
                        crossings.push_back((a.x + t * (b.x - a.x)) * widthF);
                    }
                }
                std::sort(crossings.begin(), crossings.end());
                for (size_t k = 0; k + 1 < crossings.size(); k += 2) {
                    const float x0 = clampf(crossings[k], 0.0f, widthF);
                    const float x1 = clampf(crossings[k + 1], 0.0f, widthF);
                    if (x1 <= x0) {
                        continue;
                    }
                    const int first = std::min(static_cast<int>(std::floor(x0)), width - 1);
                    const int last = std::min(static_cast<int>(std::floor(x1)), width - 1);
                    for (int ix = first; ix <= last; ++ix) {
                        const float overlap = std::min(x1, static_cast<float>(ix + 1)) - std::max(x0, static_cast<float>(ix));
                        if (overlap > 0.0f) {
                            line[ix] += overlap / static_cast<float>(kSub);
                        }
                    }
                }
            }
        }
    }
    if (mask.feather > 0.0f) {
        const int radius = std::max(1, static_cast<int>(std::lround(mask.feather * static_cast<float>(height) * 0.5f)));
        blurImage(cover, width, height, radius);
    }
    for (size_t i = 0; i < result.size(); ++i) {
        const int value = static_cast<int>(std::lround(clampf(cover[i], 0.0f, 1.0f) * 255.0f));
        result[i] = static_cast<uint8_t>(mask.invert ? 255 - value : value);
    }
    return result;
}

void layoutGrid(int columns, int rows, float overlap, std::vector<OutputMapping>& maps) {
    columns = std::clamp(columns, 1, kMaxOutputs);
    rows = std::clamp(rows, 1, kMaxOutputs);
    overlap = clampf(overlap, 0.0f, 0.4f);
    const float width = (1.0f + static_cast<float>(columns - 1) * overlap) / static_cast<float>(columns);
    const float height = (1.0f + static_cast<float>(rows - 1) * overlap) / static_cast<float>(rows);
    const float blendX = columns > 1 ? overlap / width : 0.0f;
    const float blendY = rows > 1 ? overlap / height : 0.0f;
    maps.clear();
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < columns; ++c) {
            OutputMapping map;
            map.fill = columns * rows > 1;
            map.slice = {static_cast<float>(c) * (width - overlap), static_cast<float>(r) * (height - overlap), width, height};
            map.blend.left = c > 0 ? blendX : 0.0f;
            map.blend.right = c < columns - 1 ? blendX : 0.0f;
            map.blend.top = r > 0 ? blendY : 0.0f;
            map.blend.bottom = r < rows - 1 ? blendY : 0.0f;
            normalizeMapping(map);
            maps.push_back(map);
        }
    }
}

std::string defaultNdiName(int index) {
    return "NyrexVJ Output " + std::to_string(index + 1);
}

size_t ndiReadbackBytes(int width, int height, bool deep) {
    if (width <= 0 || height <= 0 || width > kMaxNdiFrameSize || height > kMaxNdiFrameSize) {
        return 0;
    }
    return static_cast<size_t>(kReadbackSlots) * static_cast<size_t>(width) * static_cast<size_t>(height) * (deep ? 8u : 4u);
}

OutputBudget estimateOutputBudget(const std::array<OutputSpec, kMaxOutputs>& outputs, int pictureWidth, int pictureHeight, int windowWidth, int windowHeight) {
    OutputBudget budget;
    int maxDelay = 0;
    for (int index = 0; index < kMaxOutputs; ++index) {
        const OutputSpec& spec = outputs[static_cast<size_t>(index)];
        if (!spec.enabled && index != 0) {
            continue;
        }
        maxDelay = std::max(maxDelay, clampDelay(spec.delayFrames));
        const int count = std::min(sliceCount(spec), kMaxSlices);
        for (int i = 0; i < count; ++i) {
            if (!sliceShown(spec, i)) {
                continue;
            }
            const OutputMapping& map = sliceMapping(spec, i);
            const size_t divisions = static_cast<size_t>(meshDivisionsFor(map));
            if (map.spatial.enabled) {
                budget.meshBytes += spatialMeshBytesEstimate(map.spatial);
            } else {
                budget.meshBytes += (divisions + 1u) * (divisions + 1u) * sizeof(MeshVertex) + divisions * divisions * 6u * sizeof(uint32_t);
            }
            if (maskUsable(map.mask)) {
                const bool soft = map.mask.feather > 0.0f;
                budget.maskBytes += static_cast<size_t>(soft ? kMaskWidth / 2 : kMaskWidth) * static_cast<size_t>(soft ? kMaskHeight / 2 : kMaskHeight);
            }
        }
        if (spec.ndi || spec.omt) {
            budget.ndiBytes += ndiReadbackBytes(windowWidth, windowHeight, spec.ndi && spec.ndi16);
        }
    }
    if (maxDelay > 0 && pictureWidth > 0 && pictureHeight > 0) {
        budget.delayBytes = static_cast<size_t>(maxDelay + 1) * static_cast<size_t>(pictureWidth) * static_cast<size_t>(pictureHeight) * 4u;
    }
    return budget;
}

OutputSpec defaultOutputSpec(int index) {
    OutputSpec spec;
    spec.name = "Output " + std::to_string(index + 1);
    spec.enabled = index == 0;
    spec.monitor = index;
    return spec;
}

std::array<OutputSpec, kMaxOutputs> defaultOutputs() {
    std::array<OutputSpec, kMaxOutputs> outputs;
    for (int i = 0; i < kMaxOutputs; ++i) {
        outputs[static_cast<size_t>(i)] = defaultOutputSpec(i);
    }
    return outputs;
}

nlohmann::json maskToJson(const SliceMask& mask) {
    nlohmann::json doc;
    doc["enabled"] = mask.enabled;
    nlohmann::json points = nlohmann::json::array();
    for (const Vec2f& point : mask.points) {
        points.push_back({point.x, point.y});
    }
    doc["points"] = points;
    doc["feather"] = mask.feather;
    doc["invert"] = mask.invert;
    if (!mask.handles.empty()) {
        nlohmann::json curves = nlohmann::json::array();
        for (const MaskHandle& handle : mask.handles) {
            curves.push_back({handle.in.x, handle.in.y, handle.out.x, handle.out.y});
        }
        doc["curves"] = curves;
    }
    if (!mask.image.empty()) {
        doc["image"] = mask.image;
    }
    return doc;
}

nlohmann::json mappingToJson(const OutputMapping& map) {
    nlohmann::json doc;
    doc["slice"] = {map.slice[0], map.slice[1], map.slice[2], map.slice[3]};
    if (!map.source.empty()) {
        doc["source"] = map.source;
    }
    if (isPolySlice(map)) {
        nlohmann::json in = nlohmann::json::array();
        nlohmann::json out = nlohmann::json::array();
        for (size_t i = 0; i < map.polyOut.size(); ++i) {
            in.push_back({map.polyIn[i].x, map.polyIn[i].y});
            out.push_back({map.polyOut[i].x, map.polyOut[i].y});
        }
        doc["polyIn"] = in;
        doc["polyOut"] = out;
    }
    if (map.inputRotation != 0.0f) {
        doc["inputRotation"] = map.inputRotation;
    }
    if (map.feather > 0.0f) {
        doc["feather"] = map.feather;
    }
    nlohmann::json corners = nlohmann::json::array();
    for (const Vec2f& corner : map.corners) {
        corners.push_back({corner.x, corner.y});
    }
    doc["corners"] = corners;
    doc["warpColumns"] = map.warpColumns;
    doc["warpRows"] = map.warpRows;
    nlohmann::json warp = nlohmann::json::array();
    for (const Vec2f& offset : map.warp) {
        warp.push_back({offset.x, offset.y});
    }
    doc["warp"] = warp;
    if (warpHasHandles(map)) {
        nlohmann::json handles = nlohmann::json::array();
        for (const Vec2f& handle : map.warpHandles) {
            handles.push_back({handle.x, handle.y});
        }
        doc["warpHandles"] = handles;
    }
    doc["blend"] = {{"left", map.blend.left}, {"right", map.blend.right}, {"top", map.blend.top}, {"bottom", map.blend.bottom}, {"power", map.blend.power}, {"gamma", map.blend.gamma}, {"blackLevel", map.blend.blackLevel}};
    if (map.blend.luminance != 0.5f) {
        doc["blend"]["luminance"] = map.blend.luminance;
    }
    if (map.blend.gammaRed != 1.0f || map.blend.gammaGreen != 1.0f || map.blend.gammaBlue != 1.0f) {
        doc["blend"]["gammaRgb"] = {map.blend.gammaRed, map.blend.gammaGreen, map.blend.gammaBlue};
    }
    doc["brightness"] = map.brightness;
    doc["flipX"] = map.flipX;
    doc["flipY"] = map.flipY;
    if (map.blackBackground) {
        doc["blackBackground"] = true;
    }
    if (map.isKey) {
        doc["isKey"] = true;
    }
    doc["fill"] = map.fill;
    doc["mask"] = maskToJson(map.mask);
    if (!map.extraMasks.empty()) {
        nlohmann::json extras = nlohmann::json::array();
        for (const SliceMask& extra : map.extraMasks) {
            extras.push_back(maskToJson(extra));
        }
        doc["extraMasks"] = extras;
    }
    if (!isDefaultColor(map.sliceColor)) {
        doc["sliceColor"] = colorToJson(map.sliceColor);
    }
    if (!isDefaultSpatial(map.spatial)) {
        doc["spatial"] = spatialToJson(map.spatial);
    }
    return doc;
}

nlohmann::json colorToJson(const OutputColor& color) {
    nlohmann::json doc = {{"contrast", color.contrast}, {"saturation", color.saturation}, {"gamma", color.gamma}, {"red", color.red}, {"green", color.green}, {"blue", color.blue}, {"black", color.black}};
    if (color.limit < 1.0f) {
        doc["limit"] = color.limit;
    }
    return doc;
}

namespace {

nlohmann::json monitorIdToJson(const MonitorId& id) {
    return {{"name", id.name}, {"width", id.width}, {"height", id.height}, {"x", id.x}, {"y", id.y}};
}

bool monitorIdFromJson(const nlohmann::json& doc, MonitorId& id) {
    if (!doc.is_object()) {
        return false;
    }
    auto name = doc.find("name");
    if (name == doc.end() || !name->is_string() || name->get<std::string>().empty()) {
        return false;
    }
    const auto number = [&doc](const char* key, int low, int high) {
        auto it = doc.find(key);
        if (it == doc.end() || !it->is_number_integer()) {
            return 0;
        }
        return std::clamp(it->get<int>(), low, high);
    };
    MonitorId result;
    result.name = utf::cut(name->get<std::string>(), kMaxMonitorNameLength);
    result.width = number("width", 0, 65535);
    result.height = number("height", 0, 65535);
    result.x = number("x", -1000000, 1000000);
    result.y = number("y", -1000000, 1000000);
    id = result;
    return true;
}

}

nlohmann::json outputToJson(const OutputSpec& spec) {
    nlohmann::json doc = mappingToJson(spec.map);
    doc["name"] = spec.name;
    doc["enabled"] = spec.enabled;
    doc["monitor"] = spec.monitor;
    if (spec.monitorId.known()) {
        doc["monitorId"] = monitorIdToJson(spec.monitorId);
    }
    doc["fullscreen"] = spec.fullscreen;
    doc["delayFrames"] = spec.delayFrames;
    doc["color"] = colorToJson(spec.color);
    bool numbersAreNatural = spec.sliceId == kPrimarySliceId && spec.nextSliceId == kFirstExtraSliceId + static_cast<std::uint32_t>(spec.slices.size());
    for (size_t i = 0; i < spec.slices.size() && numbersAreNatural; ++i) {
        numbersAreNatural = spec.slices[i].id == kFirstExtraSliceId + static_cast<std::uint32_t>(i);
    }
    if (!spec.firstSliceShown) {
        doc["firstSliceShown"] = false;
    }
    if (!numbersAreNatural) {
        doc["sliceId"] = spec.sliceId;
        doc["nextSliceId"] = spec.nextSliceId;
    }
    if (!sanitized(spec.display).isDefault()) {
        doc["display"] = {{"gamut", primariesName(spec.display.gamut)}, {"transfer", transferName(sanitized(spec.display).transfer)}};
    }
    if (spec.tenBit) {
        doc["tenBit"] = true;
    }
    if (spec.virtualScreen) {
        doc["virtual"] = {{"width", spec.virtualWidth}, {"height", spec.virtualHeight}};
    }
    if (spec.ndi || !spec.ndiName.empty()) {
        doc["ndi"] = {{"enabled", spec.ndi}, {"name", spec.ndiName}};
        if (spec.ndiAlpha) {
            doc["ndi"]["alpha"] = true;
        }
        if (spec.ndi16) {
            doc["ndi"]["bits16"] = true;
        }
    }
    if (spec.omt || !spec.omtName.empty()) {
        doc["omt"] = {{"enabled", spec.omt}, {"name", spec.omtName}};
        if (spec.omtQuality != 0) {
            doc["omt"]["quality"] = spec.omtQuality;
        }
    }
    if (spec.spout || !spec.spoutName.empty()) {
        doc["spout"] = {{"enabled", spec.spout}, {"name", spec.spoutName}};
    }
    if (!spec.guideImage.empty()) {
        doc["guide"] = {{"image", spec.guideImage}, {"opacity", spec.guideOpacity}};
    }
    if (spec.ledColumns > 0 || spec.ledRows > 0) {
        doc["ledGrid"] = {spec.ledColumns, spec.ledRows};
    }
    nlohmann::json slices = nlohmann::json::array();
    for (const OutputSlice& slice : spec.slices) {
        nlohmann::json entry = mappingToJson(slice.map);
        entry["name"] = slice.name;
        entry["enabled"] = slice.enabled;
        if (!numbersAreNatural) {
            entry["id"] = slice.id;
        }
        slices.push_back(entry);
    }
    doc["slices"] = slices;
    if (!spec.sliceGroups.empty()) {
        nlohmann::json groups = nlohmann::json::array();
        for (const SliceGroup& group : spec.sliceGroups) {
            groups.push_back({{"name", group.name}, {"slices", group.ids}});
        }
        doc["sliceGroups"] = groups;
    }
    return doc;
}

namespace {

bool readPair(const nlohmann::json& value, Vec2f& out) {
    if (!value.is_array() || value.size() != 2 || !value[0].is_number() || !value[1].is_number()) {
        return false;
    }
    out.x = value[0].get<float>();
    out.y = value[1].get<float>();
    return true;
}

float readFloat(const nlohmann::json& doc, const char* key, float fallback) {
    auto it = doc.find(key);
    return (it != doc.end() && it->is_number()) ? it->get<float>() : fallback;
}

bool readBool(const nlohmann::json& doc, const char* key, bool fallback) {
    auto it = doc.find(key);
    return (it != doc.end() && it->is_boolean()) ? it->get<bool>() : fallback;
}

std::string readName(const nlohmann::json& doc, const std::string& fallback) {
    auto name = doc.find("name");
    if (name != doc.end() && name->is_string() && !name->get<std::string>().empty()) {
        return utf::cut(name->get<std::string>(), 40);
    }
    return fallback;
}

std::uint32_t readSliceId(const nlohmann::json& doc, const char* key) {
    auto it = doc.find(key);
    if (it == doc.end() || !it->is_number_integer()) {
        return 0;
    }
    const long long value = it->get<long long>();
    return value >= 1 && value <= 1000000 ? static_cast<std::uint32_t>(value) : 0;
}

}

bool maskFromJson(const nlohmann::json& doc, SliceMask& mask) {
    if (!doc.is_object()) {
        return false;
    }
    SliceMask result;
    result.enabled = readBool(doc, "enabled", false);
    result.feather = readFloat(doc, "feather", 0.0f);
    result.invert = readBool(doc, "invert", false);
    auto points = doc.find("points");
    if (points != doc.end() && points->is_array()) {
        for (const nlohmann::json& entry : *points) {
            Vec2f point;
            if (readPair(entry, point) && result.points.size() < static_cast<size_t>(kMaxMaskPoints)) {
                result.points.push_back(point);
            }
        }
    }
    auto curves = doc.find("curves");
    if (curves != doc.end() && curves->is_array() && curves->size() == result.points.size()) {
        for (const nlohmann::json& entry : *curves) {
            MaskHandle handle;
            if (entry.is_array() && entry.size() == 4 && entry[0].is_number() && entry[1].is_number() && entry[2].is_number() && entry[3].is_number()) {
                handle.in = {entry[0].get<float>(), entry[1].get<float>()};
                handle.out = {entry[2].get<float>(), entry[3].get<float>()};
            }
            result.handles.push_back(handle);
        }
    }
    auto image = doc.find("image");
    if (image != doc.end() && image->is_string()) {
        result.image = image->get<std::string>();
    }
    normalizeMask(result);
    mask = result;
    return true;
}

bool mappingFromJson(const nlohmann::json& doc, OutputMapping& out) {
    if (!doc.is_object()) {
        return false;
    }
    OutputMapping map;
    {
        auto source = doc.find("source");
        map.source = source != doc.end() && source->is_string() && source->get<std::string>().size() <= 64 ? source->get<std::string>() : std::string();
        map.inputRotation = std::clamp(readFloat(doc, "inputRotation", 0.0f), -180.0f, 180.0f);
        const auto points = [&](const char* key, std::vector<Vec2f>& into) {
            auto list = doc.find(key);
            if (list == doc.end() || !list->is_array() || list->size() > static_cast<size_t>(kMaxPolyPoints)) {
                return;
            }
            for (const nlohmann::json& item : *list) {
                if (!item.is_array() || item.size() != 2 || !item[0].is_number() || !item[1].is_number()) {
                    into.clear();
                    return;
                }
                into.push_back({std::clamp(item[0].get<float>(), -0.5f, 1.5f), std::clamp(item[1].get<float>(), -0.5f, 1.5f)});
            }
        };
        points("polyIn", map.polyIn);
        points("polyOut", map.polyOut);
        if (!isPolySlice(map)) {
            map.polyIn.clear();
            map.polyOut.clear();
        }
    }
    auto slice = doc.find("slice");
    if (slice != doc.end() && slice->is_array() && slice->size() == 4) {
        for (size_t i = 0; i < 4; ++i) {
            if ((*slice)[i].is_number()) {
                map.slice[i] = (*slice)[i].get<float>();
            }
        }
    }
    auto corners = doc.find("corners");
    if (corners != doc.end() && corners->is_array() && corners->size() == 4) {
        for (size_t i = 0; i < 4; ++i) {
            readPair((*corners)[i], map.corners[i]);
        }
    }
    {
        const auto feather = doc.find("feather");
        map.feather = feather != doc.end() && feather->is_number() ? feather->get<float>() : 0.0f;
    }
    auto columns = doc.find("warpColumns");
    auto rows = doc.find("warpRows");
    if (columns != doc.end() && columns->is_number_integer() && rows != doc.end() && rows->is_number_integer()) {
        map.warpColumns = std::clamp(columns->get<int>(), kMinWarpPoints, kMaxWarpPoints);
        map.warpRows = std::clamp(rows->get<int>(), kMinWarpPoints, kMaxWarpPoints);
    }
    map.warp.assign(static_cast<size_t>(map.warpColumns) * static_cast<size_t>(map.warpRows), Vec2f{});
    auto warp = doc.find("warp");
    if (warp != doc.end() && warp->is_array() && warp->size() == map.warp.size()) {
        for (size_t i = 0; i < map.warp.size(); ++i) {
            readPair((*warp)[i], map.warp[i]);
        }
    }
    map.warpHandles.clear();
    auto handles = doc.find("warpHandles");
    if (handles != doc.end() && handles->is_array() && handles->size() == map.warp.size() * 2u) {
        map.warpHandles.assign(map.warp.size() * 2u, Vec2f{});
        for (size_t i = 0; i < map.warpHandles.size(); ++i) {
            readPair((*handles)[i], map.warpHandles[i]);
        }
    }
    auto blend = doc.find("blend");
    if (blend != doc.end() && blend->is_object()) {
        map.blend.left = readFloat(*blend, "left", 0.0f);
        map.blend.right = readFloat(*blend, "right", 0.0f);
        map.blend.top = readFloat(*blend, "top", 0.0f);
        map.blend.bottom = readFloat(*blend, "bottom", 0.0f);
        map.blend.power = readFloat(*blend, "power", 2.0f);
        map.blend.gamma = readFloat(*blend, "gamma", 2.2f);
        map.blend.blackLevel = readFloat(*blend, "blackLevel", 0.0f);
        map.blend.luminance = readFloat(*blend, "luminance", 0.5f);
        auto rgb = blend->find("gammaRgb");
        if (rgb != blend->end() && rgb->is_array() && rgb->size() == 3 && (*rgb)[0].is_number() && (*rgb)[1].is_number() && (*rgb)[2].is_number()) {
            map.blend.gammaRed = (*rgb)[0].get<float>();
            map.blend.gammaGreen = (*rgb)[1].get<float>();
            map.blend.gammaBlue = (*rgb)[2].get<float>();
        }
    }
    map.brightness = readFloat(doc, "brightness", 1.0f);
    map.flipX = readBool(doc, "flipX", false);
    map.flipY = readBool(doc, "flipY", false);
    map.blackBackground = readBool(doc, "blackBackground", false);
    map.isKey = readBool(doc, "isKey", false);
    map.fill = readBool(doc, "fill", false);
    auto mask = doc.find("mask");
    if (mask != doc.end()) {
        maskFromJson(*mask, map.mask);
    }
    map.extraMasks.clear();
    auto extras = doc.find("extraMasks");
    if (extras != doc.end() && extras->is_array()) {
        for (const nlohmann::json& item : *extras) {
            if (map.extraMasks.size() >= kMaxExtraMasks) {
                break;
            }
            SliceMask extra;
            if (maskFromJson(item, extra)) {
                map.extraMasks.push_back(extra);
            }
        }
    }
    auto sliceColor = doc.find("sliceColor");
    if (sliceColor != doc.end()) {
        colorFromJson(*sliceColor, map.sliceColor);
    }
    map.spatial = SpatialMapping{};
    auto spatial = doc.find("spatial");
    if (spatial != doc.end()) {
        spatialFromJson(*spatial, map.spatial);
    }
    normalizeMapping(map);
    out = map;
    return true;
}

bool colorFromJson(const nlohmann::json& doc, OutputColor& color) {
    if (!doc.is_object()) {
        return false;
    }
    OutputColor result;
    result.contrast = readFloat(doc, "contrast", 1.0f);
    result.saturation = readFloat(doc, "saturation", 1.0f);
    result.gamma = readFloat(doc, "gamma", 1.0f);
    result.red = readFloat(doc, "red", 1.0f);
    result.green = readFloat(doc, "green", 1.0f);
    result.blue = readFloat(doc, "blue", 1.0f);
    result.black = readFloat(doc, "black", 0.0f);
    result.limit = readFloat(doc, "limit", 1.0f);
    normalizeColor(result);
    color = result;
    return true;
}

bool outputFromJson(const nlohmann::json& doc, OutputSpec& spec) {
    if (!doc.is_object()) {
        return false;
    }
    OutputSpec result = spec;
    result.name = readName(doc, result.name);
    result.enabled = readBool(doc, "enabled", result.enabled);
    auto monitor = doc.find("monitor");
    if (monitor != doc.end() && monitor->is_number_integer()) {
        result.monitor = std::clamp(monitor->get<int>(), 0, 15);
    }
    result.monitorId = MonitorId{};
    auto monitorId = doc.find("monitorId");
    if (monitorId != doc.end()) {
        monitorIdFromJson(*monitorId, result.monitorId);
    }
    result.fullscreen = readBool(doc, "fullscreen", result.fullscreen);
    auto delay = doc.find("delayFrames");
    result.delayFrames = delay != doc.end() && delay->is_number_integer() ? clampDelay(delay->get<int>()) : 0;
    mappingFromJson(doc, result.map);
    result.color = OutputColor{};
    auto color = doc.find("color");
    if (color != doc.end()) {
        colorFromJson(*color, result.color);
    }
    result.display = DisplayColor{};
    auto display = doc.find("display");
    if (display != doc.end() && display->is_object()) {
        auto gamut = display->find("gamut");
        if (gamut != display->end() && gamut->is_string()) {
            result.display.gamut = primariesFromName(gamut->get<std::string>(), Primaries::Rec709);
        }
        auto transfer = display->find("transfer");
        if (transfer != display->end() && transfer->is_string()) {
            result.display.transfer = transferFromName(transfer->get<std::string>(), Transfer::Srgb);
        }
        result.display = sanitized(result.display);
    }
    result.tenBit = false;
    auto tenBit = doc.find("tenBit");
    if (tenBit != doc.end() && tenBit->is_boolean()) {
        result.tenBit = tenBit->get<bool>();
    }
    result.virtualScreen = false;
    auto virtualNode = doc.find("virtual");
    if (virtualNode != doc.end() && virtualNode->is_object()) {
        result.virtualScreen = true;
        result.virtualWidth = std::clamp(static_cast<int>(readFloat(*virtualNode, "width", 1920.0f)), 16, 8192);
        result.virtualHeight = std::clamp(static_cast<int>(readFloat(*virtualNode, "height", 1080.0f)), 16, 8192);
    }
    result.ndi = false;
    result.ndiName.clear();
    auto ndi = doc.find("ndi");
    if (ndi != doc.end() && ndi->is_object()) {
        result.ndi = readBool(*ndi, "enabled", false);
        auto ndiName = ndi->find("name");
        if (ndiName != ndi->end() && ndiName->is_string()) {
            result.ndiName = utf::cut(ndiName->get<std::string>(), 60);
        }
        result.ndiAlpha = readBool(*ndi, "alpha", false);
        result.ndi16 = readBool(*ndi, "bits16", false);
    }
    result.omt = false;
    result.omtName.clear();
    result.omtQuality = 0;
    auto omtEntry = doc.find("omt");
    if (omtEntry != doc.end() && omtEntry->is_object()) {
        result.omt = readBool(*omtEntry, "enabled", false);
        auto omtName = omtEntry->find("name");
        if (omtName != omtEntry->end() && omtName->is_string()) {
            result.omtName = utf::cut(omtName->get<std::string>(), 60);
        }
        auto quality = omtEntry->find("quality");
        if (quality != omtEntry->end() && quality->is_number_integer()) {
            const int value = quality->get<int>();
            result.omtQuality = value == 1 || value == 50 || value == 100 ? value : 0;
        }
    }
    result.spout = false;
    result.spoutName.clear();
    auto spout = doc.find("spout");
    if (spout != doc.end() && spout->is_object()) {
        result.spout = readBool(*spout, "enabled", false);
        auto spoutName = spout->find("name");
        if (spoutName != spout->end() && spoutName->is_string()) {
            result.spoutName = utf::cut(spoutName->get<std::string>(), 60);
        }
    }
    result.guideImage.clear();
    result.guideOpacity = 0.5f;
    auto guide = doc.find("guide");
    if (guide != doc.end() && guide->is_object()) {
        auto image = guide->find("image");
        if (image != guide->end() && image->is_string() && image->get<std::string>().size() <= 1024) {
            result.guideImage = image->get<std::string>();
        }
        result.guideOpacity = std::clamp(readFloat(*guide, "opacity", 0.5f), 0.0f, 1.0f);
    }
    result.ledColumns = 0;
    result.ledRows = 0;
    auto led = doc.find("ledGrid");
    if (led != doc.end() && led->is_array() && led->size() == 2 && (*led)[0].is_number_integer() && (*led)[1].is_number_integer()) {
        result.ledColumns = std::clamp((*led)[0].get<int>(), 0, 64);
        result.ledRows = std::clamp((*led)[1].get<int>(), 0, 64);
    }
    result.firstSliceShown = readBool(doc, "firstSliceShown", true);
    result.sliceId = readSliceId(doc, "sliceId");
    if (result.sliceId == 0) {
        result.sliceId = kPrimarySliceId;
    }
    result.nextSliceId = std::max(readSliceId(doc, "nextSliceId"), kFirstExtraSliceId);
    result.slices.clear();
    auto slices = doc.find("slices");
    if (slices != doc.end() && slices->is_array()) {
        for (const nlohmann::json& entry : *slices) {
            if (!entry.is_object() || result.slices.size() >= static_cast<size_t>(kMaxSlices - 1)) {
                continue;
            }
            OutputSlice slice;
            slice.name = readName(entry, "Slice " + std::to_string(result.slices.size() + 2));
            slice.enabled = readBool(entry, "enabled", true);
            slice.id = readSliceId(entry, "id");
            mappingFromJson(entry, slice.map);
            result.slices.push_back(slice);
        }
    }
    auto groups = doc.find("sliceGroups");
    if (groups != doc.end() && groups->is_array()) {
        for (const nlohmann::json& entry : *groups) {
            if (!entry.is_object() || result.sliceGroups.size() >= static_cast<size_t>(kMaxSliceGroups)) {
                continue;
            }
            SliceGroup group;
            group.name = readName(entry, "Group " + std::to_string(result.sliceGroups.size() + 1));
            const auto ids = entry.find("slices");
            if (ids != entry.end() && ids->is_array()) {
                for (const nlohmann::json& id : *ids) {
                    if (id.is_number_unsigned() && group.ids.size() < static_cast<size_t>(kMaxSlices)) {
                        group.ids.push_back(static_cast<std::uint32_t>(id.get<std::uint64_t>() & 0xFFFFFFFFull));
                    }
                }
            }
            result.sliceGroups.push_back(std::move(group));
        }
    }
    normalizeSpec(result);
    spec = result;
    return true;
}

Vec2f snapMapPoint(Vec2f point, float grid, const std::vector<Vec2f>& anchors, float radius) {
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
        return {0.0f, 0.0f};
    }
    float bestX = radius;
    float bestY = radius;
    Vec2f result = point;
    for (const Vec2f& anchor : anchors) {
        const float dx = std::fabs(anchor.x - point.x);
        const float dy = std::fabs(anchor.y - point.y);
        if (dx < bestX) {
            bestX = dx;
            result.x = anchor.x;
        }
        if (dy < bestY) {
            bestY = dy;
            result.y = anchor.y;
        }
    }
    if (grid > 0.0f && std::isfinite(grid)) {
        if (bestX >= radius) {
            result.x = std::round(point.x / grid) * grid;
        }
        if (bestY >= radius) {
            result.y = std::round(point.y / grid) * grid;
        }
    }
    return result;
}

}
