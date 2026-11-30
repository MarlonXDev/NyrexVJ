#include "core/pixel_edit.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace nvj {

namespace {

constexpr float kPi = 3.14159265358979f;

bool finite(float value) {
    return std::isfinite(value);
}

float clampUnit(float value) {
    if (!finite(value)) {
        return 0.0f;
    }
    return std::clamp(value, kPixelPointMin, kPixelPointMax);
}

std::vector<int> validIndices(const std::vector<PixelPoint>& points, const std::vector<int>& selection) {
    return cleanSelection(selection, points.size());
}

struct Box {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
};

bool boxOf(const std::vector<PixelPoint>& points, const std::vector<int>& indices, Box& box) {
    if (indices.empty()) {
        return false;
    }
    box.x0 = box.y0 = std::numeric_limits<float>::max();
    box.x1 = box.y1 = std::numeric_limits<float>::lowest();
    for (const int index : indices) {
        const PixelPoint& point = points[static_cast<size_t>(index)];
        box.x0 = std::min(box.x0, point.x);
        box.x1 = std::max(box.x1, point.x);
        box.y0 = std::min(box.y0, point.y);
        box.y1 = std::max(box.y1, point.y);
    }
    return true;
}

void fitInside(std::vector<PixelPoint>& points, const std::vector<int>& indices) {
    Box box;
    if (!boxOf(points, indices, box)) {
        return;
    }
    const float width = box.x1 - box.x0;
    const float height = box.y1 - box.y0;
    const float cx = (box.x0 + box.x1) * 0.5f;
    const float cy = (box.y0 + box.y1) * 0.5f;
    const float shrink = std::min({1.0f, width > 1.0f ? 1.0f / width : 1.0f, height > 1.0f ? 1.0f / height : 1.0f});
    if (shrink < 1.0f) {
        for (const int index : indices) {
            PixelPoint& point = points[static_cast<size_t>(index)];
            point.x = cx + (point.x - cx) * shrink;
            point.y = cy + (point.y - cy) * shrink;
        }
        boxOf(points, indices, box);
    }
    float shiftX = 0.0f;
    float shiftY = 0.0f;
    if (box.x0 < kPixelPointMin) {
        shiftX = kPixelPointMin - box.x0;
    } else if (box.x1 > kPixelPointMax) {
        shiftX = kPixelPointMax - box.x1;
    }
    if (box.y0 < kPixelPointMin) {
        shiftY = kPixelPointMin - box.y0;
    } else if (box.y1 > kPixelPointMax) {
        shiftY = kPixelPointMax - box.y1;
    }
    for (const int index : indices) {
        PixelPoint& point = points[static_cast<size_t>(index)];
        point.x = clampUnit(point.x + shiftX);
        point.y = clampUnit(point.y + shiftY);
    }
}

std::vector<int> allIndices(size_t count) {
    std::vector<int> indices(count);
    for (size_t i = 0; i < count; ++i) {
        indices[i] = static_cast<int>(i);
    }
    return indices;
}

}

float snapToGrid(float value, float grid) {
    if (!finite(value)) {
        return 0.0f;
    }
    if (!validPixelGrid(grid) || grid <= 0.0f) {
        return value;
    }
    return std::round(value / grid) * grid;
}

PixelPoint snapPoint(PixelPoint point, float grid) {
    point.x = clampUnit(snapToGrid(point.x, grid));
    point.y = clampUnit(snapToGrid(point.y, grid));
    return point;
}

bool validPixelGrid(float grid) {
    return finite(grid) && grid >= 0.0f && grid <= 0.5f && (grid == 0.0f || grid >= 1.0f / 256.0f);
}

std::vector<int> cleanSelection(std::vector<int> selection, size_t count) {
    selection.erase(std::remove_if(selection.begin(), selection.end(), [count](int index) { return index < 0 || static_cast<size_t>(index) >= count; }), selection.end());
    std::sort(selection.begin(), selection.end());
    selection.erase(std::unique(selection.begin(), selection.end()), selection.end());
    return selection;
}

std::vector<int> toggleInSelection(std::vector<int> selection, int index, size_t count) {
    if (index < 0 || static_cast<size_t>(index) >= count) {
        return cleanSelection(std::move(selection), count);
    }
    const auto found = std::find(selection.begin(), selection.end(), index);
    if (found != selection.end()) {
        selection.erase(found);
    } else {
        selection.push_back(index);
    }
    return cleanSelection(std::move(selection), count);
}

std::vector<int> pointsInRect(const std::vector<PixelPoint>& points, float x0, float y0, float x1, float y1) {
    if (!finite(x0) || !finite(y0) || !finite(x1) || !finite(y1)) {
        return {};
    }
    const float left = std::min(x0, x1);
    const float right = std::max(x0, x1);
    const float top = std::min(y0, y1);
    const float bottom = std::max(y0, y1);
    std::vector<int> found;
    for (size_t i = 0; i < points.size(); ++i) {
        const PixelPoint& point = points[i];
        if (point.x >= left && point.x <= right && point.y >= top && point.y <= bottom) {
            found.push_back(static_cast<int>(i));
        }
    }
    return found;
}

int nearestPoint(const std::vector<PixelPoint>& points, float x, float y, float maxDistance) {
    if (!finite(x) || !finite(y) || !finite(maxDistance) || maxDistance < 0.0f) {
        return -1;
    }
    int best = -1;
    float bestDistance = maxDistance * maxDistance;
    for (size_t i = 0; i < points.size(); ++i) {
        const float dx = points[i].x - x;
        const float dy = points[i].y - y;
        const float distance = dx * dx + dy * dy;
        if (distance <= bestDistance) {
            bestDistance = distance;
            best = static_cast<int>(i);
        }
    }
    return best;
}

bool selectionCentre(const std::vector<PixelPoint>& points, const std::vector<int>& selection, PixelPoint& centre) {
    Box box;
    if (!boxOf(points, validIndices(points, selection), box)) {
        return false;
    }
    centre.x = (box.x0 + box.x1) * 0.5f;
    centre.y = (box.y0 + box.y1) * 0.5f;
    return true;
}

void movePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float dx, float dy, float grid) {
    const std::vector<int> indices = validIndices(points, selection);
    Box box;
    if (indices.empty() || !finite(dx) || !finite(dy) || !boxOf(points, indices, box)) {
        return;
    }
    if (validPixelGrid(grid) && grid > 0.0f) {
        const PixelPoint anchor = points[static_cast<size_t>(indices.front())];
        dx = snapToGrid(anchor.x + dx, grid) - anchor.x;
        dy = snapToGrid(anchor.y + dy, grid) - anchor.y;
    }
    dx = std::clamp(dx, kPixelPointMin - box.x0, kPixelPointMax - box.x1);
    dy = std::clamp(dy, kPixelPointMin - box.y0, kPixelPointMax - box.y1);
    for (const int index : indices) {
        PixelPoint& point = points[static_cast<size_t>(index)];
        point.x = clampUnit(point.x + dx);
        point.y = clampUnit(point.y + dy);
    }
}

void snapSelectedPoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float grid) {
    for (const int index : validIndices(points, selection)) {
        PixelPoint& point = points[static_cast<size_t>(index)];
        point = snapPoint(point, grid);
    }
}

void mirrorPoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, bool horizontal) {
    const std::vector<int> indices = validIndices(points, selection);
    Box box;
    if (!boxOf(points, indices, box)) {
        return;
    }
    for (const int index : indices) {
        PixelPoint& point = points[static_cast<size_t>(index)];
        if (horizontal) {
            point.x = clampUnit(box.x0 + box.x1 - point.x);
        } else {
            point.y = clampUnit(box.y0 + box.y1 - point.y);
        }
    }
}

void rotatePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float degrees, float aspect) {
    const std::vector<int> indices = validIndices(points, selection);
    Box box;
    if (!boxOf(points, indices, box) || !finite(degrees)) {
        return;
    }
    const float stretch = finite(aspect) ? std::clamp(aspect, 0.1f, 10.0f) : 1.0f;
    const float cx = (box.x0 + box.x1) * 0.5f;
    const float cy = (box.y0 + box.y1) * 0.5f;
    const float radians = degrees * kPi / 180.0f;
    const float cosine = std::cos(radians);
    const float sine = std::sin(radians);
    for (const int index : indices) {
        PixelPoint& point = points[static_cast<size_t>(index)];
        const float x = (point.x - cx) * stretch;
        const float y = point.y - cy;
        const float rx = x * cosine - y * sine;
        const float ry = x * sine + y * cosine;
        point.x = cx + rx / stretch;
        point.y = cy + ry;
    }
    fitInside(points, indices);
}

void scalePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float factorX, float factorY) {
    const std::vector<int> indices = validIndices(points, selection);
    Box box;
    if (!boxOf(points, indices, box) || !finite(factorX) || !finite(factorY)) {
        return;
    }
    factorX = std::clamp(factorX, 0.05f, 20.0f);
    factorY = std::clamp(factorY, 0.05f, 20.0f);
    const float cx = (box.x0 + box.x1) * 0.5f;
    const float cy = (box.y0 + box.y1) * 0.5f;
    for (const int index : indices) {
        PixelPoint& point = points[static_cast<size_t>(index)];
        point.x = cx + (point.x - cx) * factorX;
        point.y = cy + (point.y - cy) * factorY;
    }
    fitInside(points, indices);
}

void alignPoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, PointAlign edge) {
    const std::vector<int> indices = validIndices(points, selection);
    Box box;
    if (!boxOf(points, indices, box)) {
        return;
    }
    for (const int index : indices) {
        PixelPoint& point = points[static_cast<size_t>(index)];
        switch (edge) {
        case PointAlign::Left:
            point.x = box.x0;
            break;
        case PointAlign::Right:
            point.x = box.x1;
            break;
        case PointAlign::Top:
            point.y = box.y0;
            break;
        case PointAlign::Bottom:
            point.y = box.y1;
            break;
        case PointAlign::MiddleX:
            point.x = (box.x0 + box.x1) * 0.5f;
            break;
        case PointAlign::MiddleY:
            point.y = (box.y0 + box.y1) * 0.5f;
            break;
        }
    }
}

void distributePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, bool horizontal) {
    std::vector<int> indices = validIndices(points, selection);
    if (indices.size() < 3) {
        return;
    }
    const auto key = [&](int index) {
        const PixelPoint& point = points[static_cast<size_t>(index)];
        return horizontal ? point.x : point.y;
    };
    std::stable_sort(indices.begin(), indices.end(), [&](int a, int b) { return key(a) < key(b); });
    const float first = key(indices.front());
    const float last = key(indices.back());
    const float step = (last - first) / static_cast<float>(indices.size() - 1);
    for (size_t i = 0; i < indices.size(); ++i) {
        PixelPoint& point = points[static_cast<size_t>(indices[i])];
        const float value = first + step * static_cast<float>(i);
        if (horizontal) {
            point.x = value;
        } else {
            point.y = value;
        }
    }
}

std::vector<int> duplicatePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float dx, float dy, size_t limit) {
    const std::vector<int> indices = validIndices(points, selection);
    std::vector<int> created;
    if (!finite(dx) || !finite(dy)) {
        return created;
    }
    for (const int index : indices) {
        if (points.size() >= limit) {
            break;
        }
        PixelPoint copy = points[static_cast<size_t>(index)];
        copy.x = clampUnit(copy.x + dx);
        copy.y = clampUnit(copy.y + dy);
        points.push_back(copy);
        created.push_back(static_cast<int>(points.size()) - 1);
    }
    return created;
}

std::vector<int> deletePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection) {
    const std::vector<int> indices = validIndices(points, selection);
    for (auto it = indices.rbegin(); it != indices.rend(); ++it) {
        points.erase(points.begin() + *it);
    }
    return {};
}

void reversePointOrder(std::vector<PixelPoint>& points) {
    std::reverse(points.begin(), points.end());
}

std::string personalityNameOf(const PixelFixture& fixture) {
    return fixture.personality.empty() ? std::string(pixelOrderName(fixture.order)) : fixture.personality;
}

void assignPersonality(PixelFixture& fixture, const std::string& name) {
    PixelOrder order = PixelOrder::RGB;
    if (name.empty() || pixelOrderFromName(name, order)) {
        fixture.personality.clear();
        if (!name.empty()) {
            fixture.order = order;
        }
        return;
    }
    fixture.personality = name;
}

bool applyMultiEdit(PixelMapConfig& config, const std::vector<int>& fixtures, const PixelMultiEdit& edit) {
    bool changed = false;
    for (const int index : cleanSelection(fixtures, config.fixtures.size())) {
        PixelFixture before = config.fixtures[static_cast<size_t>(index)];
        PixelFixture& fixture = config.fixtures[static_cast<size_t>(index)];
        if (edit.setEnabled) {
            fixture.enabled = edit.enabled;
        }
        if (edit.setGroup) {
            fixture.group = std::clamp(edit.group, 0, kPixelGroups);
        }
        if (edit.setBrightness) {
            fixture.brightness = std::isfinite(edit.brightness) ? std::clamp(edit.brightness, 0.0f, 1.0f) : 1.0f;
        }
        if (edit.setPersonality) {
            assignPersonality(fixture, edit.personality);
        }
        if (edit.setWrap) {
            fixture.wrap = edit.wrap;
        }
        changed = changed || !(before == fixture);
    }
    return changed;
}

int moveFixtures(PixelMapConfig& config, const std::vector<int>& fixtures, float dx, float dy, float grid) {
    if (!finite(dx) || !finite(dy)) {
        return 0;
    }
    int moved = 0;
    for (const int index : cleanSelection(fixtures, config.fixtures.size())) {
        PixelFixture& fixture = config.fixtures[static_cast<size_t>(index)];
        if (fixture.kind == FixtureKind::Points) {
            if (fixture.points.empty()) {
                continue;
            }
            movePoints(fixture.points, allIndices(fixture.points.size()), dx, dy, grid);
        } else {
            fixture.x = clampUnit(snapToGrid(fixture.x + dx, grid));
            fixture.y = clampUnit(snapToGrid(fixture.y + dy, grid));
        }
        ++moved;
    }
    return moved;
}

int snapFixtures(PixelMapConfig& config, const std::vector<int>& fixtures, float grid) {
    if (!validPixelGrid(grid) || grid <= 0.0f) {
        return 0;
    }
    int snapped = 0;
    for (const int index : cleanSelection(fixtures, config.fixtures.size())) {
        PixelFixture& fixture = config.fixtures[static_cast<size_t>(index)];
        if (fixture.kind == FixtureKind::Points) {
            snapSelectedPoints(fixture.points, allIndices(fixture.points.size()), grid);
        } else {
            const float right = clampUnit(snapToGrid(fixture.x + fixture.w, grid));
            const float bottom = clampUnit(snapToGrid(fixture.y + fixture.h, grid));
            fixture.x = clampUnit(snapToGrid(fixture.x, grid));
            fixture.y = clampUnit(snapToGrid(fixture.y, grid));
            fixture.w = std::max(grid, right - fixture.x);
            fixture.h = std::max(grid, bottom - fixture.y);
        }
        ++snapped;
    }
    return snapped;
}

int repatchFixtures(PixelMapConfig& config, const std::vector<int>& fixtures, int firstUniverse) {
    int universe = std::clamp(firstUniverse, 0, kPixelMaxArtnetUniverse);
    int patched = 0;
    for (const int index : cleanSelection(fixtures, config.fixtures.size())) {
        PixelFixture& fixture = config.fixtures[static_cast<size_t>(index)];
        fixture.universe = universe;
        fixture.channel = 1;
        PixelMapConfig single;
        single.personalities = config.personalities;
        single.fixtures.push_back(fixture);
        const int next = pixelNextUniverse(single);
        if (next > universe) {
            universe = next;
        }
        ++patched;
        if (universe >= kPixelMaxArtnetUniverse) {
            break;
        }
    }
    return patched;
}

}
