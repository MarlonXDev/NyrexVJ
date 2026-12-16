#include "core/laser.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace nvj {
namespace laser {

namespace {

constexpr float kPi = 3.14159265358979f;

float clamp01(float v) {
    return std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f;
}

float brightness(const std::uint8_t* p) {
    return static_cast<float>(std::max({p[0], p[1], p[2]})) / 255.0f;
}

void putU16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xff));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
}

void putU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xff));
    }
}

void putBe16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v >> 8));
    out.push_back(static_cast<std::uint8_t>(v & 0xff));
}

std::uint16_t le16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

std::uint32_t le32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) | (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

std::uint16_t be16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}

float pathLength(const Path& path) {
    float total = 0.0f;
    for (size_t i = 1; i < path.points.size(); ++i) {
        total += std::hypot(path.points[i].x - path.points[i - 1].x, path.points[i].y - path.points[i - 1].y);
    }
    if (path.closed && path.points.size() > 2) {
        total += std::hypot(path.points.front().x - path.points.back().x, path.points.front().y - path.points.back().y);
    }
    return total;
}

void simplifyRange(const std::vector<PathPoint>& points, size_t first, size_t last, float tolerance, std::vector<bool>& keep) {
    if (last <= first + 1) {
        return;
    }
    const float ax = points[first].x;
    const float ay = points[first].y;
    const float dx = points[last].x - ax;
    const float dy = points[last].y - ay;
    const float length = std::hypot(dx, dy);
    float worst = -1.0f;
    size_t index = first;
    for (size_t i = first + 1; i < last; ++i) {
        float distance = 0.0f;
        if (length < 1e-6f) {
            distance = std::hypot(points[i].x - ax, points[i].y - ay);
        } else {
            distance = std::fabs(dy * (points[i].x - ax) - dx * (points[i].y - ay)) / length;
        }
        if (distance > worst) {
            worst = distance;
            index = i;
        }
    }
    if (worst > tolerance) {
        keep[index] = true;
        simplifyRange(points, first, index, tolerance, keep);
        simplifyRange(points, index, last, tolerance, keep);
    }
}

void pushPoint(Frame& frame, float x, float y, float r, float g, float b) {
    Point p;
    p.x = x;
    p.y = y;
    p.r = r;
    p.g = g;
    p.b = b;
    frame.points.push_back(p);
}

void travel(Frame& frame, float fromX, float fromY, float toX, float toY, int count) {
    for (int i = 1; i <= count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(count);
        const float eased = t * t * (3.0f - 2.0f * t);
        pushPoint(frame, fromX + (toX - fromX) * eased, fromY + (toY - fromY) * eased, 0.0f, 0.0f, 0.0f);
    }
}

Frame scanOnce(const std::vector<Path>& ordered, const Settings& s, float step) {
    Frame frame;
    float cx = 0.0f;
    float cy = 0.0f;
    bool started = false;
    for (const Path& path : ordered) {
        if (path.points.empty()) {
            continue;
        }
        const PathPoint& first = path.points.front();
        if (!started) {
            cx = first.x;
            cy = first.y;
            for (int i = 0; i < s.blankPoints; ++i) {
                pushPoint(frame, cx, cy, 0.0f, 0.0f, 0.0f);
            }
            started = true;
        } else {
            travel(frame, cx, cy, first.x, first.y, s.blankPoints);
        }
        for (int i = 0; i < s.dwellPoints; ++i) {
            pushPoint(frame, first.x, first.y, first.r, first.g, first.b);
        }
        std::vector<PathPoint> points = path.points;
        if (path.closed && points.size() > 2) {
            points.push_back(points.front());
        }
        for (size_t i = 1; i < points.size(); ++i) {
            const PathPoint& a = points[i - 1];
            const PathPoint& b = points[i];
            const float length = std::hypot(b.x - a.x, b.y - a.y);
            const int pieces = std::max(1, static_cast<int>(std::ceil(length / step)));
            for (int k = 1; k <= pieces; ++k) {
                const float t = static_cast<float>(k) / static_cast<float>(pieces);
                pushPoint(frame, a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t);
            }
            if (i + 1 < points.size()) {
                const PathPoint& c = points[i + 1];
                const float ux = b.x - a.x;
                const float uy = b.y - a.y;
                const float vx = c.x - b.x;
                const float vy = c.y - b.y;
                const float lu = std::hypot(ux, uy);
                const float lv = std::hypot(vx, vy);
                if (lu > 1e-6f && lv > 1e-6f && (ux * vx + uy * vy) / (lu * lv) < 0.7f) {
                    for (int d = 0; d < s.cornerDwell; ++d) {
                        pushPoint(frame, b.x, b.y, b.r, b.g, b.b);
                    }
                }
            }
        }
        const PathPoint& last = points.back();
        for (int i = 0; i < s.dwellPoints; ++i) {
            pushPoint(frame, last.x, last.y, last.r, last.g, last.b);
        }
        pushPoint(frame, last.x, last.y, 0.0f, 0.0f, 0.0f);
        cx = last.x;
        cy = last.y;
    }
    if (started && !frame.points.empty()) {
        const Point& head = frame.points.front();
        travel(frame, cx, cy, head.x, head.y, s.blankPoints);
    }
    return frame;
}

std::vector<Path> orderPaths(std::vector<Path> paths) {
    std::vector<Path> ordered;
    ordered.reserve(paths.size());
    float cx = 0.0f;
    float cy = 0.0f;
    std::vector<bool> used(paths.size(), false);
    for (size_t n = 0; n < paths.size(); ++n) {
        size_t best = paths.size();
        bool reverse = false;
        float bestDistance = 1e30f;
        for (size_t i = 0; i < paths.size(); ++i) {
            if (used[i] || paths[i].points.empty()) {
                continue;
            }
            const PathPoint& a = paths[i].points.front();
            const float da = std::hypot(a.x - cx, a.y - cy);
            if (da < bestDistance) {
                bestDistance = da;
                best = i;
                reverse = false;
            }
            if (!paths[i].closed) {
                const PathPoint& b = paths[i].points.back();
                const float db = std::hypot(b.x - cx, b.y - cy);
                if (db < bestDistance) {
                    bestDistance = db;
                    best = i;
                    reverse = true;
                }
            }
        }
        if (best == paths.size()) {
            break;
        }
        used[best] = true;
        Path path = paths[best];
        if (reverse) {
            std::reverse(path.points.begin(), path.points.end());
        }
        const PathPoint& end = path.closed ? path.points.front() : path.points.back();
        cx = end.x;
        cy = end.y;
        ordered.push_back(std::move(path));
    }
    return ordered;
}

}

Settings sanitised(const Settings& settings) {
    Settings s = settings;
    s.threshold = std::isfinite(s.threshold) ? std::clamp(s.threshold, 0.02f, 0.98f) : 0.5f;
    s.pictureWidth = std::clamp(s.pictureWidth, 32, 400);
    s.simplify = std::isfinite(s.simplify) ? std::clamp(s.simplify, 0.0f, 8.0f) : 1.0f;
    s.minLength = std::isfinite(s.minLength) ? std::clamp(s.minLength, 0.0f, 200.0f) : 6.0f;
    s.pps = std::clamp(s.pps, kMinPps, kMaxPps);
    s.fps = std::clamp(s.fps, kMinFps, kMaxFps);
    s.size = std::isfinite(s.size) ? std::clamp(s.size, 0.0f, 1.0f) : 0.5f;
    s.offsetX = std::isfinite(s.offsetX) ? std::clamp(s.offsetX, -1.0f, 1.0f) : 0.0f;
    s.offsetY = std::isfinite(s.offsetY) ? std::clamp(s.offsetY, -1.0f, 1.0f) : 0.0f;
    s.rotation = std::isfinite(s.rotation) ? std::fmod(s.rotation, 360.0f) : 0.0f;
    s.brightness = clamp01(s.brightness);
    s.blankPoints = std::clamp(s.blankPoints, 1, 40);
    s.dwellPoints = std::clamp(s.dwellPoints, 0, 20);
    s.cornerDwell = std::clamp(s.cornerDwell, 0, 20);
    s.maxStep = std::isfinite(s.maxStep) ? std::clamp(s.maxStep, 0.005f, 0.2f) : 0.03f;
    for (float& c : s.colour) {
        c = clamp01(c);
    }
    s.speed = std::isfinite(s.speed) ? std::clamp(s.speed, 0.0f, 4.0f) : 0.3f;
    if (static_cast<int>(s.shape) < 0 || s.shape >= Shape::Count) {
        s.shape = Shape::Circle;
    }
    if (s.source != Source::Picture && s.source != Source::Shape) {
        s.source = Source::Picture;
    }
    return s;
}

int framePointBudget(const Settings& settings) {
    const Settings s = sanitised(settings);
    return std::clamp(s.pps / s.fps, 50, kMaxFramePoints);
}

const char* shapeName(Shape shape) {
    switch (shape) {
    case Shape::Square:
        return "square";
    case Shape::Triangle:
        return "triangle";
    case Shape::Star:
        return "star";
    case Shape::Line:
        return "line";
    case Shape::Lissajous:
        return "lissajous";
    case Shape::Spiral:
        return "spiral";
    default:
        return "circle";
    }
}

Shape shapeFromName(const std::string& name) {
    for (int i = 0; i < static_cast<int>(Shape::Count); ++i) {
        if (name == shapeName(static_cast<Shape>(i))) {
            return static_cast<Shape>(i);
        }
    }
    return Shape::Circle;
}

std::vector<Path> tracePicture(const std::uint8_t* rgba, int width, int height, float threshold, bool colour) {
    std::vector<Path> paths;
    if (rgba == nullptr || width < 2 || height < 2) {
        return paths;
    }
    const int w = width;
    const int h = height;
    std::vector<float> lum(static_cast<size_t>(w) * static_cast<size_t>(h));
    for (int i = 0; i < w * h; ++i) {
        lum[static_cast<size_t>(i)] = brightness(rgba + static_cast<size_t>(i) * 4u);
    }
    const auto at = [&](int x, int y) { return lum[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)]; };
    const auto inside = [&](int x, int y) { return at(x, y) >= threshold; };
    const float scale = 2.0f / static_cast<float>(std::max(w, h) - 1);
    const float midX = static_cast<float>(w - 1) * 0.5f;
    const float midY = static_cast<float>(h - 1) * 0.5f;

    struct Segment {
        long long a;
        long long b;
    };
    std::vector<Segment> segments;
    std::unordered_map<long long, PathPoint> edgePoint;
    const auto horizontal = [&](int x, int y) { return (static_cast<long long>(y) * w + x) * 2; };
    const auto vertical = [&](int x, int y) { return (static_cast<long long>(y) * w + x) * 2 + 1; };
    const auto makePoint = [&](int x0, int y0, int x1, int y1) {
        const float a = at(x0, y0);
        const float b = at(x1, y1);
        const float t = std::fabs(b - a) > 1e-6f ? std::clamp((threshold - a) / (b - a), 0.0f, 1.0f) : 0.5f;
        PathPoint p;
        p.x = (static_cast<float>(x0) + (x1 - x0) * t - midX) * scale;
        p.y = (static_cast<float>(y0) + (y1 - y0) * t - midY) * scale;
        const bool firstInside = a >= threshold;
        const std::uint8_t* pixel = rgba + (static_cast<size_t>(firstInside ? y0 : y1) * static_cast<size_t>(w) + static_cast<size_t>(firstInside ? x0 : x1)) * 4u;
        if (colour) {
            const float peak = std::max({pixel[0], pixel[1], pixel[2], static_cast<std::uint8_t>(1)}) / 255.0f;
            p.r = pixel[0] / 255.0f / peak;
            p.g = pixel[1] / 255.0f / peak;
            p.b = pixel[2] / 255.0f / peak;
        }
        return p;
    };
    const auto edgeKey = [&](int edge, int x, int y) -> long long {
        long long key = 0;
        switch (edge) {
        case 0:
            key = horizontal(x, y);
            if (!edgePoint.count(key)) {
                edgePoint[key] = makePoint(x, y, x + 1, y);
            }
            break;
        case 1:
            key = vertical(x + 1, y);
            if (!edgePoint.count(key)) {
                edgePoint[key] = makePoint(x + 1, y, x + 1, y + 1);
            }
            break;
        case 2:
            key = horizontal(x, y + 1);
            if (!edgePoint.count(key)) {
                edgePoint[key] = makePoint(x, y + 1, x + 1, y + 1);
            }
            break;
        default:
            key = vertical(x, y);
            if (!edgePoint.count(key)) {
                edgePoint[key] = makePoint(x, y, x, y + 1);
            }
            break;
        }
        return key;
    };
    for (int y = 0; y + 1 < h; ++y) {
        for (int x = 0; x + 1 < w; ++x) {
            const int index = (inside(x, y) ? 1 : 0) | (inside(x + 1, y) ? 2 : 0) | (inside(x + 1, y + 1) ? 4 : 0) | (inside(x, y + 1) ? 8 : 0);
            if (index == 0 || index == 15) {
                continue;
            }
            const auto add = [&](int e0, int e1) { segments.push_back({edgeKey(e0, x, y), edgeKey(e1, x, y)}); };
            const bool centre = (at(x, y) + at(x + 1, y) + at(x + 1, y + 1) + at(x, y + 1)) * 0.25f >= threshold;
            switch (index) {
            case 1: add(3, 0); break;
            case 2: add(0, 1); break;
            case 3: add(3, 1); break;
            case 4: add(1, 2); break;
            case 5:
                if (centre) {
                    add(0, 1);
                    add(2, 3);
                } else {
                    add(3, 0);
                    add(1, 2);
                }
                break;
            case 6: add(0, 2); break;
            case 7: add(3, 2); break;
            case 8: add(2, 3); break;
            case 9: add(0, 2); break;
            case 10:
                if (centre) {
                    add(3, 0);
                    add(1, 2);
                } else {
                    add(0, 1);
                    add(2, 3);
                }
                break;
            case 11: add(1, 2); break;
            case 12: add(1, 3); break;
            case 13: add(0, 1); break;
            case 14: add(0, 3); break;
            default: break;
            }
        }
    }
    std::unordered_map<long long, std::vector<size_t>> touching;
    for (size_t i = 0; i < segments.size(); ++i) {
        touching[segments[i].a].push_back(i);
        touching[segments[i].b].push_back(i);
    }
    std::vector<bool> used(segments.size(), false);
    const auto nextSegment = [&](long long key) -> long long {
        for (size_t index : touching[key]) {
            if (!used[index]) {
                return static_cast<long long>(index);
            }
        }
        return -1;
    };
    for (size_t start = 0; start < segments.size(); ++start) {
        if (used[start]) {
            continue;
        }
        used[start] = true;
        std::vector<long long> chain = {segments[start].a, segments[start].b};
        for (;;) {
            const long long found = nextSegment(chain.back());
            if (found < 0) {
                break;
            }
            used[static_cast<size_t>(found)] = true;
            const Segment& s = segments[static_cast<size_t>(found)];
            chain.push_back(s.a == chain.back() ? s.b : s.a);
        }
        for (;;) {
            const long long found = nextSegment(chain.front());
            if (found < 0) {
                break;
            }
            used[static_cast<size_t>(found)] = true;
            const Segment& s = segments[static_cast<size_t>(found)];
            chain.insert(chain.begin(), s.a == chain.front() ? s.b : s.a);
        }
        Path path;
        path.closed = chain.size() > 3 && chain.front() == chain.back();
        if (path.closed) {
            chain.pop_back();
        }
        for (long long key : chain) {
            path.points.push_back(edgePoint[key]);
        }
        paths.push_back(std::move(path));
    }
    return paths;
}

Path simplifyPath(const Path& path, float tolerance) {
    if (path.points.size() < 3 || tolerance <= 0.0f) {
        return path;
    }
    std::vector<PathPoint> points = path.points;
    if (path.closed) {
        points.push_back(points.front());
    }
    std::vector<bool> keep(points.size(), false);
    keep.front() = true;
    keep.back() = true;
    simplifyRange(points, 0, points.size() - 1, tolerance, keep);
    Path result;
    result.closed = path.closed;
    for (size_t i = 0; i < points.size(); ++i) {
        if (keep[i]) {
            result.points.push_back(points[i]);
        }
    }
    if (result.closed && result.points.size() > 1) {
        result.points.pop_back();
    }
    if (result.closed && result.points.size() < 3) {
        result.closed = false;
    }
    return result;
}

std::vector<Path> picturePaths(const std::uint8_t* rgba, int width, int height, const Settings& settings) {
    const Settings s = sanitised(settings);
    std::vector<Path> traced = tracePicture(rgba, width, height, s.threshold, s.pictureColour);
    const float pixel = 2.0f / static_cast<float>(std::max(std::max(width, height) - 1, 1));
    std::vector<Path> kept;
    for (const Path& path : traced) {
        if (pathLength(path) < s.minLength * pixel) {
            continue;
        }
        Path simple = simplifyPath(path, s.simplify * pixel);
        if (!s.pictureColour) {
            for (PathPoint& p : simple.points) {
                p.r = s.colour[0];
                p.g = s.colour[1];
                p.b = s.colour[2];
            }
        }
        kept.push_back(std::move(simple));
    }
    return kept;
}

std::vector<Path> shapePaths(Shape shape, double time, const Settings& settings) {
    const Settings s = sanitised(settings);
    Path path;
    const auto add = [&](float x, float y) {
        PathPoint p;
        p.x = x;
        p.y = y;
        p.r = s.colour[0];
        p.g = s.colour[1];
        p.b = s.colour[2];
        path.points.push_back(p);
    };
    const float phase = static_cast<float>(std::fmod(time * s.speed, 1000.0)) * 2.0f * kPi;
    switch (shape) {
    case Shape::Square:
        add(-1, -1);
        add(1, -1);
        add(1, 1);
        add(-1, 1);
        path.closed = true;
        break;
    case Shape::Triangle:
        for (int i = 0; i < 3; ++i) {
            const float a = kPi * 0.5f + static_cast<float>(i) * 2.0f * kPi / 3.0f;
            add(std::cos(a), std::sin(a));
        }
        path.closed = true;
        break;
    case Shape::Star:
        for (int i = 0; i < 10; ++i) {
            const float a = kPi * 0.5f + static_cast<float>(i) * kPi / 5.0f;
            const float r = i % 2 == 0 ? 1.0f : 0.4f;
            add(std::cos(a) * r, std::sin(a) * r);
        }
        path.closed = true;
        break;
    case Shape::Line:
        add(-1, 0);
        add(1, 0);
        break;
    case Shape::Lissajous:
        for (int i = 0; i < 120; ++i) {
            const float t = static_cast<float>(i) / 120.0f * 2.0f * kPi;
            add(std::sin(3.0f * t + phase), std::sin(2.0f * t));
        }
        path.closed = true;
        break;
    case Shape::Spiral:
        for (int i = 0; i <= 160; ++i) {
            const float t = static_cast<float>(i) / 160.0f;
            const float a = t * 6.0f * kPi + phase;
            add(std::cos(a) * t, std::sin(a) * t);
        }
        break;
    default:
        for (int i = 0; i < 64; ++i) {
            const float a = static_cast<float>(i) / 64.0f * 2.0f * kPi;
            add(std::cos(a), std::sin(a));
        }
        path.closed = true;
        break;
    }
    return {path};
}

Frame scan(const std::vector<Path>& paths, const Settings& settings) {
    const Settings s = sanitised(settings);
    const int budget = framePointBudget(s);
    std::vector<Path> ordered = orderPaths(paths);
    float step = s.maxStep;
    for (int attempt = 0; attempt < 8; ++attempt) {
        Frame frame = scanOnce(ordered, s, step);
        if (static_cast<int>(frame.points.size()) <= budget) {
            return frame.points.empty() ? blankFrame(std::min(budget, 20)) : frame;
        }
        step *= 1.5f;
    }
    while (!ordered.empty()) {
        size_t shortest = 0;
        float least = 1e30f;
        for (size_t i = 0; i < ordered.size(); ++i) {
            const float length = pathLength(ordered[i]);
            if (length < least) {
                least = length;
                shortest = i;
            }
        }
        ordered.erase(ordered.begin() + static_cast<std::ptrdiff_t>(shortest));
        Frame frame = scanOnce(ordered, s, step);
        if (static_cast<int>(frame.points.size()) <= budget) {
            return frame.points.empty() ? blankFrame(std::min(budget, 20)) : frame;
        }
    }
    return blankFrame(std::min(budget, 20));
}

Frame place(const Frame& frame, const Settings& settings, bool blackout) {
    const Settings s = sanitised(settings);
    Frame out;
    out.points.reserve(frame.points.size());
    const float angle = s.rotation * kPi / 180.0f;
    const float c = std::cos(angle);
    const float sn = std::sin(angle);
    const float light = blackout ? 0.0f : s.brightness;
    for (const Point& p : frame.points) {
        float x = (s.flipX ? -p.x : p.x) * s.size;
        float y = (s.flipY ? -p.y : p.y) * s.size;
        const float rx = x * c - y * sn;
        const float ry = x * sn + y * c;
        Point q;
        q.x = std::clamp(rx + s.offsetX, -1.0f, 1.0f);
        q.y = std::clamp(ry + s.offsetY, -1.0f, 1.0f);
        q.r = clamp01(p.r) * light;
        q.g = clamp01(p.g) * light;
        q.b = clamp01(p.b) * light;
        out.points.push_back(q);
    }
    return out;
}

Frame blankFrame(int points) {
    Frame frame;
    frame.points.assign(static_cast<size_t>(std::max(points, 1)), Point{});
    return frame;
}

size_t litPoints(const Frame& frame) {
    size_t count = 0;
    for (const Point& p : frame.points) {
        count += p.lit() ? 1u : 0u;
    }
    return count;
}

std::vector<std::uint8_t> ildaFile(const std::vector<Frame>& frames, const std::string& name) {
    std::vector<std::uint8_t> out;
    const auto header = [&](size_t records, size_t number, size_t total) {
        const char magic[4] = {'I', 'L', 'D', 'A'};
        out.insert(out.end(), magic, magic + 4);
        out.push_back(0);
        out.push_back(0);
        out.push_back(0);
        out.push_back(5);
        for (size_t i = 0; i < 8; ++i) {
            out.push_back(i < name.size() ? static_cast<std::uint8_t>(name[i]) : 0);
        }
        const char company[8] = {'N', 'y', 'r', 'e', 'x', 'V', 'J', 0};
        out.insert(out.end(), company, company + 8);
        putBe16(out, static_cast<std::uint16_t>(records));
        putBe16(out, static_cast<std::uint16_t>(number));
        putBe16(out, static_cast<std::uint16_t>(total));
        out.push_back(0);
        out.push_back(0);
    };
    const size_t total = std::min<size_t>(frames.size(), 65535);
    for (size_t f = 0; f < total; ++f) {
        const Frame& frame = frames[f];
        const size_t count = std::min<size_t>(frame.points.size(), 65535);
        header(count, f, total);
        for (size_t i = 0; i < count; ++i) {
            const Point& p = frame.points[i];
            const auto coord = [](float v) { return static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 32767.0f))); };
            putBe16(out, coord(p.x));
            putBe16(out, coord(p.y));
            std::uint8_t status = 0;
            if (i + 1 == count) {
                status |= 0x80;
            }
            if (!p.lit()) {
                status |= 0x40;
            }
            out.push_back(status);
            out.push_back(static_cast<std::uint8_t>(std::lround(clamp01(p.b) * 255.0f)));
            out.push_back(static_cast<std::uint8_t>(std::lround(clamp01(p.g) * 255.0f)));
            out.push_back(static_cast<std::uint8_t>(std::lround(clamp01(p.r) * 255.0f)));
        }
    }
    header(0, total, total);
    return out;
}

bool readIlda(const std::vector<std::uint8_t>& data, std::vector<Frame>& frames, std::string& error) {
    frames.clear();
    size_t at = 0;
    while (at + 32 <= data.size()) {
        if (std::memcmp(data.data() + at, "ILDA", 4) != 0) {
            error = "Not an ILDA file";
            return false;
        }
        const int format = data[at + 7];
        const size_t records = be16(data.data() + at + 24);
        at += 32;
        if (records == 0) {
            return true;
        }
        if (format != 5) {
            error = "Only ILDA format 5 is read";
            return false;
        }
        if (at + records * 8 > data.size()) {
            error = "The ILDA file is cut short";
            return false;
        }
        Frame frame;
        for (size_t i = 0; i < records; ++i) {
            const std::uint8_t* r = data.data() + at + i * 8;
            Point p;
            p.x = static_cast<float>(static_cast<std::int16_t>(be16(r))) / 32767.0f;
            p.y = static_cast<float>(static_cast<std::int16_t>(be16(r + 2))) / 32767.0f;
            const bool blank = (r[4] & 0x40) != 0;
            p.b = blank ? 0.0f : r[5] / 255.0f;
            p.g = blank ? 0.0f : r[6] / 255.0f;
            p.r = blank ? 0.0f : r[7] / 255.0f;
            frame.points.push_back(p);
        }
        at += records * 8;
        frames.push_back(std::move(frame));
    }
    error = "The ILDA file has no end header";
    return false;
}

std::vector<std::uint8_t> heliosFrame(const Frame& frame, int pps, std::uint8_t flags) {
    std::vector<std::uint8_t> out;
    size_t count = std::min<size_t>(frame.points.size(), 0xFFF);
    int rate = std::clamp(pps, 7, 0xFFFF);
    if (count > 45 && ((static_cast<int>(count) - 45) % 64) == 0) {
        const size_t reduced = count - 1;
        rate = static_cast<int>(std::lround(static_cast<double>(rate) * static_cast<double>(reduced) / static_cast<double>(count)));
        count = reduced;
    }
    out.reserve(count * 7 + 5);
    for (size_t i = 0; i < count; ++i) {
        const Point& p = frame.points[i];
        const std::uint16_t x = static_cast<std::uint16_t>(std::lround((std::clamp(p.x, -1.0f, 1.0f) + 1.0f) * 0.5f * 4095.0f));
        const std::uint16_t y = static_cast<std::uint16_t>(std::lround((std::clamp(p.y, -1.0f, 1.0f) + 1.0f) * 0.5f * 4095.0f));
        const std::uint8_t r = static_cast<std::uint8_t>(std::lround(clamp01(p.r) * 255.0f));
        const std::uint8_t g = static_cast<std::uint8_t>(std::lround(clamp01(p.g) * 255.0f));
        const std::uint8_t b = static_cast<std::uint8_t>(std::lround(clamp01(p.b) * 255.0f));
        out.push_back(static_cast<std::uint8_t>(x >> 4));
        out.push_back(static_cast<std::uint8_t>(((x & 0x0F) << 4) | (y >> 8)));
        out.push_back(static_cast<std::uint8_t>(y & 0xFF));
        out.push_back(r);
        out.push_back(g);
        out.push_back(b);
        out.push_back(std::max({r, g, b}));
    }
    out.push_back(static_cast<std::uint8_t>(rate & 0xFF));
    out.push_back(static_cast<std::uint8_t>(rate >> 8));
    out.push_back(static_cast<std::uint8_t>(count & 0xFF));
    out.push_back(static_cast<std::uint8_t>(count >> 8));
    out.push_back(flags);
    return out;
}

DacStatus parseDacStatus(const std::uint8_t* data) {
    DacStatus s;
    s.protocol = data[0];
    s.lightEngine = data[1];
    s.playback = data[2];
    s.source = data[3];
    s.lightEngineFlags = le16(data + 4);
    s.playbackFlags = le16(data + 6);
    s.sourceFlags = le16(data + 8);
    s.bufferFullness = le16(data + 10);
    s.pointRate = le32(data + 12);
    s.pointCount = le32(data + 16);
    return s;
}

bool parseDacResponse(const std::uint8_t* data, size_t size, DacResponse& out) {
    if (data == nullptr || size < kEtherDreamResponseBytes) {
        return false;
    }
    out.response = static_cast<char>(data[0]);
    out.command = static_cast<char>(data[1]);
    out.status = parseDacStatus(data + 2);
    return out.response == 'a' || out.response == 'F' || out.response == 'I' || out.response == '!';
}

bool parseDacBroadcast(const std::uint8_t* data, size_t size, DacBroadcast& out) {
    if (data == nullptr || size < kEtherDreamBroadcastBytes) {
        return false;
    }
    std::memcpy(out.mac.data(), data, 6);
    out.hardware = le16(data + 6);
    out.software = le16(data + 8);
    out.bufferCapacity = le16(data + 10);
    out.maxPointRate = le32(data + 12);
    out.status = parseDacStatus(data + 16);
    return out.bufferCapacity > 0;
}

std::vector<std::uint8_t> etherDreamData(const Point* points, size_t count, bool rateChangeFirst) {
    std::vector<std::uint8_t> out;
    const size_t n = std::min<size_t>(count, 65535);
    out.reserve(3 + n * kEtherDreamPointBytes);
    out.push_back('d');
    putU16(out, static_cast<std::uint16_t>(n));
    for (size_t i = 0; i < n; ++i) {
        const Point& p = points[i];
        putU16(out, i == 0 && rateChangeFirst ? 0x8000 : 0);
        const auto coord = [](float v) { return static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 32767.0f))); };
        putU16(out, coord(p.x));
        putU16(out, coord(p.y));
        const std::uint16_t r = static_cast<std::uint16_t>(std::lround(clamp01(p.r) * 65535.0f));
        const std::uint16_t g = static_cast<std::uint16_t>(std::lround(clamp01(p.g) * 65535.0f));
        const std::uint16_t b = static_cast<std::uint16_t>(std::lround(clamp01(p.b) * 65535.0f));
        putU16(out, r);
        putU16(out, g);
        putU16(out, b);
        putU16(out, std::max({r, g, b}));
        putU16(out, 0);
        putU16(out, 0);
    }
    return out;
}

std::vector<std::uint8_t> etherDreamBegin(std::uint32_t rate) {
    std::vector<std::uint8_t> out = {'b'};
    putU16(out, 0);
    putU32(out, rate);
    return out;
}

std::vector<std::uint8_t> etherDreamRate(std::uint32_t rate) {
    std::vector<std::uint8_t> out = {'q'};
    putU32(out, rate);
    return out;
}

std::string macText(const std::array<std::uint8_t, 6>& mac) {
    static const char* hex = "0123456789abcdef";
    std::string text;
    for (size_t i = 0; i < mac.size(); ++i) {
        if (i > 0) {
            text += ':';
        }
        text += hex[mac[i] >> 4];
        text += hex[mac[i] & 15];
    }
    return text;
}

}
}
