#include "core/slice_edit.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace nvj::sliceedit {

namespace {

bool leftGrip(Grip grip) {
    return grip == Grip::TopLeft || grip == Grip::Left || grip == Grip::BottomLeft;
}

bool rightGrip(Grip grip) {
    return grip == Grip::TopRight || grip == Grip::Right || grip == Grip::BottomRight;
}

bool topGrip(Grip grip) {
    return grip == Grip::TopLeft || grip == Grip::Top || grip == Grip::TopRight;
}

bool bottomGrip(Grip grip) {
    return grip == Grip::BottomLeft || grip == Grip::Bottom || grip == Grip::BottomRight;
}

}

PixelRect toPixels(const Rect& rect, int width, int height) {
    const double w = static_cast<double>(std::max(width, 1));
    const double h = static_cast<double>(std::max(height, 1));
    return {static_cast<double>(rect[0]) * w, static_cast<double>(rect[1]) * h, static_cast<double>(rect[2]) * w, static_cast<double>(rect[3]) * h};
}

Rect fromPixels(const PixelRect& pixels, int width, int height) {
    const double w = static_cast<double>(std::max(width, 1));
    const double h = static_cast<double>(std::max(height, 1));
    return {static_cast<float>(pixels.x / w), static_cast<float>(pixels.y / h), static_cast<float>(pixels.width / w), static_cast<float>(pixels.height / h)};
}

Rect fitted(Rect rect) {
    for (size_t axis = 0; axis < 2; ++axis) {
        float& at = rect[axis];
        float& size = rect[axis + 2];
        size = std::isfinite(size) ? std::clamp(size, kSmallestSide, 1.0f) : 1.0f;
        at = std::isfinite(at) ? std::clamp(at, 0.0f, 1.0f - size) : 0.0f;
    }
    return rect;
}

void place(OutputMapping& map, const Rect& rect) {
    if (isPolySlice(map)) {
        const float scaleX = rect[2] / std::max(map.slice[2], kSmallestSide);
        const float scaleY = rect[3] / std::max(map.slice[3], kSmallestSide);
        for (Vec2f& point : map.polyIn) {
            point = {std::clamp(rect[0] + (point.x - map.slice[0]) * scaleX, -0.5f, 1.5f), std::clamp(rect[1] + (point.y - map.slice[1]) * scaleY, -0.5f, 1.5f)};
        }
    }
    map.slice = rect;
}

Rect boundsOf(const std::vector<Rect>& rects) {
    if (rects.empty()) {
        return {0.0f, 0.0f, 1.0f, 1.0f};
    }
    float left = rects.front()[0];
    float top = rects.front()[1];
    float right = left;
    float bottom = top;
    for (const Rect& rect : rects) {
        left = std::min(left, rect[0]);
        top = std::min(top, rect[1]);
        right = std::max(right, rect[0] + rect[2]);
        bottom = std::max(bottom, rect[1] + rect[3]);
    }
    return {left, top, right - left, bottom - top};
}

std::vector<Rect> moved(const std::vector<Rect>& rects, float dx, float dy) {
    const Rect box = boundsOf(rects);
    const float x = std::clamp(dx, -box[0], std::max(1.0f - box[0] - box[2], -box[0]));
    const float y = std::clamp(dy, -box[1], std::max(1.0f - box[1] - box[3], -box[1]));
    std::vector<Rect> result = rects;
    for (Rect& rect : result) {
        rect[0] += x;
        rect[1] += y;
    }
    return result;
}

std::vector<Rect> stretched(const std::vector<Rect>& rects, const Rect& from, const Rect& to) {
    std::vector<Rect> result = rects;
    const float scaleX = to[2] / std::max(from[2], kSmallestSide);
    const float scaleY = to[3] / std::max(from[3], kSmallestSide);
    for (Rect& rect : result) {
        rect[0] = to[0] + (rect[0] - from[0]) * scaleX;
        rect[1] = to[1] + (rect[1] - from[1]) * scaleY;
        rect[2] *= scaleX;
        rect[3] *= scaleY;
        rect = fitted(rect);
    }
    return result;
}

Rect dragged(const Rect& start, Grip grip, float dx, float dy, bool keepShape) {
    if (grip == Grip::None) {
        return start;
    }
    if (grip == Grip::Move) {
        return moved({start}, dx, dy).front();
    }
    float left = start[0];
    float top = start[1];
    float right = start[0] + start[2];
    float bottom = start[1] + start[3];
    if (leftGrip(grip)) {
        left = std::clamp(left + dx, 0.0f, right - kSmallestSide);
    } else if (rightGrip(grip)) {
        right = std::clamp(right + dx, left + kSmallestSide, 1.0f);
    }
    if (topGrip(grip)) {
        top = std::clamp(top + dy, 0.0f, bottom - kSmallestSide);
    } else if (bottomGrip(grip)) {
        bottom = std::clamp(bottom + dy, top + kSmallestSide, 1.0f);
    }
    const bool corner = (leftGrip(grip) || rightGrip(grip)) && (topGrip(grip) || bottomGrip(grip));
    if (keepShape && corner && start[2] > 0.0f && start[3] > 0.0f) {
        const float roomX = leftGrip(grip) ? right : 1.0f - left;
        const float roomY = topGrip(grip) ? bottom : 1.0f - top;
        const float wanted = std::max((right - left) / start[2], (bottom - top) / start[3]);
        const float scale = std::min({wanted, roomX / start[2], roomY / start[3]});
        const float width = start[2] * scale;
        const float height = start[3] * scale;
        left = leftGrip(grip) ? right - width : left;
        right = left + width;
        top = topGrip(grip) ? bottom - height : top;
        bottom = top + height;
    }
    return {left, top, right - left, bottom - top};
}

void align(std::vector<Rect>& rects, Align how) {
    if (rects.size() < 2) {
        return;
    }
    const Rect box = boundsOf(rects);
    for (Rect& rect : rects) {
        switch (how) {
        case Align::Left:
            rect[0] = box[0];
            break;
        case Align::CenterX:
            rect[0] = box[0] + (box[2] - rect[2]) * 0.5f;
            break;
        case Align::Right:
            rect[0] = box[0] + box[2] - rect[2];
            break;
        case Align::Top:
            rect[1] = box[1];
            break;
        case Align::CenterY:
            rect[1] = box[1] + (box[3] - rect[3]) * 0.5f;
            break;
        case Align::Bottom:
            rect[1] = box[1] + box[3] - rect[3];
            break;
        }
    }
}

void distribute(std::vector<Rect>& rects, bool across) {
    if (rects.size() < 3) {
        return;
    }
    const size_t at = across ? 0 : 1;
    const size_t size = at + 2;
    std::vector<size_t> order(rects.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return rects[a][at] + rects[a][size] * 0.5f < rects[b][at] + rects[b][size] * 0.5f; });
    const Rect box = boundsOf(rects);
    float used = 0.0f;
    for (const Rect& rect : rects) {
        used += rect[size];
    }
    const float gap = (box[size] - used) / static_cast<float>(rects.size() - 1);
    float next = box[at];
    for (const size_t index : order) {
        rects[index][at] = next;
        next += rects[index][size] + gap;
    }
}

std::vector<float> snapLines(const std::vector<Rect>& others, bool across) {
    const size_t at = across ? 0 : 1;
    std::vector<float> lines{0.0f, 0.5f, 1.0f};
    for (const Rect& rect : others) {
        lines.push_back(rect[at]);
        lines.push_back(rect[at] + rect[at + 2] * 0.5f);
        lines.push_back(rect[at] + rect[at + 2]);
    }
    return lines;
}

Snap snapEdges(const std::vector<float>& lines, const std::vector<float>& edges, float reach) {
    Snap best;
    float nearest = reach;
    for (const float edge : edges) {
        for (const float line : lines) {
            const float distance = std::fabs(line - edge);
            if (distance <= nearest) {
                nearest = distance;
                best = {true, line - edge, line};
            }
        }
    }
    return best;
}

std::vector<float> movingEdges(const Rect& rect, Grip grip, bool across) {
    const size_t at = across ? 0 : 1;
    const float low = rect[at];
    const float high = rect[at] + rect[at + 2];
    if (grip == Grip::Move) {
        return {low, (low + high) * 0.5f, high};
    }
    if (across ? leftGrip(grip) : topGrip(grip)) {
        return {low};
    }
    if (across ? rightGrip(grip) : bottomGrip(grip)) {
        return {high};
    }
    return {};
}

int pick(const std::vector<Rect>& rects, const std::vector<bool>& shown, float x, float y) {
    int found = -1;
    float smallest = std::numeric_limits<float>::max();
    for (size_t i = 0; i < rects.size(); ++i) {
        const Rect& rect = rects[i];
        const bool inside = x >= rect[0] && y >= rect[1] && x <= rect[0] + rect[2] && y <= rect[1] + rect[3];
        const float area = rect[2] * rect[3];
        if ((i >= shown.size() || shown[i]) && inside && area <= smallest) {
            smallest = area;
            found = static_cast<int>(i);
        }
    }
    return found;
}

Grip gripAt(const Rect& rect, float x, float y, float reachX, float reachY) {
    const float right = rect[0] + rect[2];
    const float bottom = rect[1] + rect[3];
    if (x < rect[0] - reachX || x > right + reachX || y < rect[1] - reachY || y > bottom + reachY) {
        return Grip::None;
    }
    const bool nearLeft = std::fabs(x - rect[0]) <= reachX && (std::fabs(x - rect[0]) <= std::fabs(x - right));
    const bool nearRight = !nearLeft && std::fabs(x - right) <= reachX;
    const bool nearTop = std::fabs(y - rect[1]) <= reachY && (std::fabs(y - rect[1]) <= std::fabs(y - bottom));
    const bool nearBottom = !nearTop && std::fabs(y - bottom) <= reachY;
    if (nearTop) {
        return nearLeft ? Grip::TopLeft : (nearRight ? Grip::TopRight : Grip::Top);
    }
    if (nearBottom) {
        return nearLeft ? Grip::BottomLeft : (nearRight ? Grip::BottomRight : Grip::Bottom);
    }
    if (nearLeft) {
        return Grip::Left;
    }
    return nearRight ? Grip::Right : Grip::Move;
}

Rect viewArea(const OutputMapping& first, int pictureWidth, int pictureHeight, int windowWidth, int windowHeight) {
    if (first.fill || pictureWidth <= 0 || pictureHeight <= 0 || windowWidth <= 0 || windowHeight <= 0) {
        return {0.0f, 0.0f, 1.0f, 1.0f};
    }
    const float aspect = (std::max(first.slice[2], kSmallestSide) * static_cast<float>(pictureWidth)) / (std::max(first.slice[3], kSmallestSide) * static_cast<float>(pictureHeight));
    int width = windowWidth;
    int height = static_cast<int>(static_cast<float>(windowWidth) / aspect);
    if (height > windowHeight) {
        height = windowHeight;
        width = static_cast<int>(static_cast<float>(windowHeight) * aspect);
    }
    width = std::max(width, 1);
    height = std::max(height, 1);
    const float wide = static_cast<float>(windowWidth);
    const float high = static_cast<float>(windowHeight);
    return {static_cast<float>(windowWidth - width) * 0.5f / wide, static_cast<float>(windowHeight - height) * 0.5f / high, static_cast<float>(width) / wide, static_cast<float>(height) / high};
}

Rect areaToWindow(const Rect& rect, const Rect& area) {
    return {area[0] + rect[0] * area[2], area[1] + rect[1] * area[3], rect[2] * area[2], rect[3] * area[3]};
}

Rect windowToArea(const Rect& rect, const Rect& area) {
    return {(rect[0] - area[0]) / area[2], (rect[1] - area[1]) / area[3], rect[2] / area[2], rect[3] / area[3]};
}

bool uprightRectangle(const OutputMapping& map, Rect& rect) {
    constexpr float kTolerance = 1.0e-4f;
    const std::array<Vec2f, 4>& c = map.corners;
    const auto same = [](float a, float b) { return std::fabs(a - b) <= kTolerance; };
    const bool upright = same(c[0].y, c[1].y) && same(c[2].y, c[3].y) && same(c[0].x, c[3].x) && same(c[1].x, c[2].x) && c[1].x > c[0].x && c[3].y > c[0].y;
    if (!upright || isPolySlice(map)) {
        return false;
    }
    rect = {c[0].x, c[0].y, c[1].x - c[0].x, c[3].y - c[0].y};
    return true;
}

void setCornersFrom(OutputMapping& map, const Rect& rect) {
    map.corners = {{{rect[0], rect[1]}, {rect[0] + rect[2], rect[1]}, {rect[0] + rect[2], rect[1] + rect[3]}, {rect[0], rect[1] + rect[3]}}};
}

}
