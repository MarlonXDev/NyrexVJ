#include "core/slice_mask.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace nvj {

namespace {

constexpr int kDivisions = 24;

struct Corner {
    float x = 0.0f;
    float y = 0.0f;
    float outX = 0.0f;
    float outY = 0.0f;
};

float sampled(const std::vector<std::uint8_t>& image, int width, int height, float x, float y) {
    if (x < 0.0f || y < 0.0f || x > 1.0f || y > 1.0f) {
        return 0.0f;
    }
    const float px = std::clamp(x * static_cast<float>(width) - 0.5f, 0.0f, static_cast<float>(width - 1));
    const float py = std::clamp(y * static_cast<float>(height) - 0.5f, 0.0f, static_cast<float>(height - 1));
    const int left = static_cast<int>(px);
    const int top = static_cast<int>(py);
    const int right = std::min(left + 1, width - 1);
    const int bottom = std::min(top + 1, height - 1);
    const float fx = px - static_cast<float>(left);
    const float fy = py - static_cast<float>(top);
    const auto at = [&](int column, int row) { return static_cast<float>(image[static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(column)]); };
    const float upper = at(left, top) * (1.0f - fx) + at(right, top) * fx;
    const float lower = at(left, bottom) * (1.0f - fx) + at(right, bottom) * fx;
    return upper * (1.0f - fy) + lower * fy;
}

}

std::vector<const SliceMask*> usableMasks(const OutputMapping& map) {
    std::vector<const SliceMask*> masks;
    if (maskUsable(map.mask)) {
        masks.push_back(&map.mask);
    }
    for (const SliceMask& extra : map.extraMasks) {
        if (maskUsable(extra)) {
            masks.push_back(&extra);
        }
    }
    return masks;
}

std::vector<std::uint8_t> maskOverInput(const OutputMapping& map, const std::vector<std::uint8_t>& outputMask, int maskWidth, int maskHeight, int width, int height, float sourceAspect) {
    std::vector<std::uint8_t> image;
    if (width <= 0 || height <= 0 || maskWidth <= 0 || maskHeight <= 0 || outputMask.size() < static_cast<size_t>(maskWidth) * static_cast<size_t>(maskHeight)) {
        return image;
    }
    image.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0);
    const bool shape = isPolySlice(map);
    const std::vector<MeshVertex> mesh = shape ? buildPolyMesh(map) : buildMesh(map, kDivisions, sourceAspect);
    const std::vector<std::uint32_t> triangles = shape ? triangulatePolygon(map.polyOut) : buildMeshIndices(kDivisions);
    const float spanX = std::max(map.slice[2], 1.0e-5f);
    const float spanY = std::max(map.slice[3], 1.0e-5f);
    std::vector<Corner> corners(mesh.size());
    for (size_t i = 0; i < mesh.size(); ++i) {
        corners[i].x = (mesh[i].u - map.slice[0]) / spanX * static_cast<float>(width);
        corners[i].y = (1.0f - mesh[i].v - map.slice[1]) / spanY * static_cast<float>(height);
        corners[i].outX = mesh[i].x;
        corners[i].outY = mesh[i].y;
    }
    for (size_t t = 0; t + 2 < triangles.size(); t += 3) {
        const Corner& a = corners[triangles[t]];
        const Corner& b = corners[triangles[t + 1]];
        const Corner& c = corners[triangles[t + 2]];
        const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
        if (std::fabs(area) < 1.0e-6f || !std::isfinite(area)) {
            continue;
        }
        const int left = std::max(static_cast<int>(std::floor(std::min({a.x, b.x, c.x}) - 0.5f)), 0);
        const int right = std::min(static_cast<int>(std::ceil(std::max({a.x, b.x, c.x}) + 0.5f)), width);
        const int top = std::max(static_cast<int>(std::floor(std::min({a.y, b.y, c.y}) - 0.5f)), 0);
        const int bottom = std::min(static_cast<int>(std::ceil(std::max({a.y, b.y, c.y}) + 0.5f)), height);
        for (int row = top; row < bottom; ++row) {
            for (int column = left; column < right; ++column) {
                const float px = static_cast<float>(column) + 0.5f;
                const float py = static_cast<float>(row) + 0.5f;
                const float shareB = ((px - a.x) * (c.y - a.y) - (c.x - a.x) * (py - a.y)) / area;
                const float shareC = ((b.x - a.x) * (py - a.y) - (px - a.x) * (b.y - a.y)) / area;
                const float shareA = 1.0f - shareB - shareC;
                constexpr float kEdge = -1.0e-3f;
                if (shareA < kEdge || shareB < kEdge || shareC < kEdge) {
                    continue;
                }
                const float x = a.outX * shareA + b.outX * shareB + c.outX * shareC;
                const float y = a.outY * shareA + b.outY * shareB + c.outY * shareC;
                image[static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(column)] = static_cast<std::uint8_t>(std::lround(sampled(outputMask, maskWidth, maskHeight, x, y)));
            }
        }
    }
    return image;
}

}
