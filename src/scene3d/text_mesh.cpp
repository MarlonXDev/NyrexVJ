#include "scene3d/text_mesh.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace nvj {

using text::OutlineContour;
using text::OutlinePoint;

namespace {

constexpr float kSamePoint = 1e-5f;
constexpr double kNoArea = 1e-7;
constexpr double kFlatCorner = 1e-10;
constexpr float kCurveSteps[] = {0.0005f, 0.002f, 0.006f};
constexpr size_t kFinestLetters = 24;
constexpr size_t kFineLetters = 80;
constexpr size_t kMostKeptLetters = 256;
constexpr float kHardCorner = 0.82f;
constexpr float kMiterLimit = 0.5f;
constexpr float kFreeShare = 0.45f;
constexpr int kBevelSteps = 3;
constexpr int kPushPasses = 12;
constexpr float kKeptEdge = 0.9f;
constexpr size_t kMaxRingPoints = 6000;

double turn(OutlinePoint a, OutlinePoint b, OutlinePoint c) {
    return (static_cast<double>(b.x) - a.x) * (static_cast<double>(c.y) - a.y) - (static_cast<double>(b.y) - a.y) * (static_cast<double>(c.x) - a.x);
}

bool same(OutlinePoint a, OutlinePoint b) {
    return std::fabs(a.x - b.x) < kSamePoint && std::fabs(a.y - b.y) < kSamePoint;
}

double areaOf(const OutlineContour& contour) {
    double sum = 0.0;
    for (size_t i = 0; i < contour.size(); ++i) {
        const OutlinePoint a = contour[i];
        const OutlinePoint b = contour[(i + 1) % contour.size()];
        sum += static_cast<double>(a.x) * b.y - static_cast<double>(b.x) * a.y;
    }
    return sum * 0.5;
}

bool contains(const OutlineContour& contour, OutlinePoint p) {
    bool inside = false;
    for (size_t i = 0, k = contour.size() - 1; i < contour.size(); k = i++) {
        const OutlinePoint a = contour[i];
        const OutlinePoint b = contour[k];
        if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) {
            inside = !inside;
        }
    }
    return inside;
}

bool mostlyInside(const OutlineContour& outer, const OutlineContour& inner) {
    int votes = 0;
    for (const size_t at : {static_cast<size_t>(0), inner.size() / 3, inner.size() * 2 / 3}) {
        votes += contains(outer, inner[at]) ? 1 : 0;
    }
    return votes >= 2;
}

struct Region {
    size_t outer = 0;
    std::vector<size_t> holes;
};

std::vector<Region> regionsOf(const std::vector<OutlineContour>& contours) {
    std::vector<Region> regions;
    std::vector<double> areas;
    areas.reserve(contours.size());
    for (const OutlineContour& contour : contours) {
        areas.push_back(areaOf(contour));
    }
    for (size_t i = 0; i < contours.size(); ++i) {
        if (areas[i] > 0.0) {
            regions.push_back({i, {}});
        }
    }
    for (size_t i = 0; i < contours.size(); ++i) {
        if (areas[i] > 0.0) {
            continue;
        }
        Region* best = nullptr;
        for (Region& region : regions) {
            if (areas[region.outer] > -areas[i] && mostlyInside(contours[region.outer], contours[i]) && (best == nullptr || areas[region.outer] < areas[best->outer])) {
                best = &region;
            }
        }
        if (best != nullptr) {
            best->holes.push_back(i);
        }
    }
    return regions;
}

bool insideTriangle(OutlinePoint p, OutlinePoint a, OutlinePoint b, OutlinePoint c) {
    return turn(a, b, p) >= 0.0 && turn(b, c, p) >= 0.0 && turn(c, a, p) >= 0.0;
}

class RingFill {
public:
    RingFill(const std::vector<OutlineContour>& contours, FlatShape& shape) : contours_(contours), shape_(shape) {}

    void fill(const Region& region) {
        ring_.clear();
        append(ring_, contours_[region.outer]);
        std::vector<size_t> holes = region.holes;
        const auto rightEdge = [this](size_t contour) {
            float right = std::numeric_limits<float>::lowest();
            for (const OutlinePoint& p : contours_[contour]) {
                right = std::max(right, p.x);
            }
            return right;
        };
        std::sort(holes.begin(), holes.end(), [&](size_t a, size_t b) { return rightEdge(a) > rightEdge(b); });
        for (const size_t hole : holes) {
            std::vector<uint32_t> inner;
            append(inner, contours_[hole]);
            join(inner);
        }
        clip();
    }

private:
    OutlinePoint at(size_t position) const { return shape_.points[ring_[position]]; }

    void append(std::vector<uint32_t>& ring, const OutlineContour& contour) {
        for (const OutlinePoint& p : contour) {
            ring.push_back(static_cast<uint32_t>(shape_.points.size()));
            shape_.points.push_back(p);
        }
    }

    bool opensTowards(size_t position, OutlinePoint p) const {
        const size_t count = ring_.size();
        const OutlinePoint before = at((position + count - 1) % count);
        const OutlinePoint here = at(position);
        const OutlinePoint after = at((position + 1) % count);
        const bool leftOfFirst = turn(before, here, p) >= 0.0;
        const bool leftOfSecond = turn(here, after, p) >= 0.0;
        return turn(before, here, after) >= 0.0 ? leftOfFirst && leftOfSecond : leftOfFirst || leftOfSecond;
    }

    void join(const std::vector<uint32_t>& hole) {
        size_t start = 0;
        for (size_t i = 1; i < hole.size(); ++i) {
            if (shape_.points[hole[i]].x > shape_.points[hole[start]].x) {
                start = i;
            }
        }
        const OutlinePoint m = shape_.points[hole[start]];
        const size_t count = ring_.size();
        float bestX = std::numeric_limits<float>::max();
        size_t bridge = count;
        for (size_t i = 0; i < count; ++i) {
            const OutlinePoint a = at(i);
            const OutlinePoint b = at((i + 1) % count);
            if (a.y > m.y || b.y < m.y || a.y == b.y) {
                continue;
            }
            const float x = a.x + (b.x - a.x) * (m.y - a.y) / (b.y - a.y);
            if (x >= m.x - kSamePoint && x < bestX) {
                bestX = x;
                bridge = a.x > b.x ? i : (i + 1) % count;
            }
        }
        if (bridge == count) {
            return;
        }
        const OutlinePoint corner = at(bridge);
        const OutlinePoint hit{bestX, m.y};
        float bestSlope = std::numeric_limits<float>::max();
        float bestReach = std::numeric_limits<float>::max();
        size_t chosen = opensTowards(bridge, m) ? bridge : count;
        for (size_t i = 0; i < count; ++i) {
            const OutlinePoint p = at(i);
            if (p.x < m.x || !opensTowards(i, m)) {
                continue;
            }
            const bool atCorner = same(p, corner);
            const bool within = corner.y > m.y ? insideTriangle(p, m, hit, corner) : insideTriangle(p, m, corner, hit);
            if (!atCorner && !within) {
                continue;
            }
            const float slope = std::fabs(p.y - m.y) / std::max(p.x - m.x, 1e-9f);
            const float reach = std::hypot(p.x - m.x, p.y - m.y);
            if (slope < bestSlope - 1e-6f || (slope < bestSlope + 1e-6f && reach < bestReach)) {
                bestSlope = slope;
                bestReach = reach;
                chosen = i;
            }
        }
        if (chosen == count) {
            chosen = bridge;
        }
        std::vector<uint32_t> joined;
        joined.reserve(count + hole.size() + 2);
        joined.insert(joined.end(), ring_.begin(), ring_.begin() + static_cast<std::ptrdiff_t>(chosen) + 1);
        joined.insert(joined.end(), hole.begin() + static_cast<std::ptrdiff_t>(start), hole.end());
        joined.insert(joined.end(), hole.begin(), hole.begin() + static_cast<std::ptrdiff_t>(start) + 1);
        joined.insert(joined.end(), ring_.begin() + static_cast<std::ptrdiff_t>(chosen), ring_.end());
        ring_ = std::move(joined);
    }

    bool blocked(size_t before, size_t here, size_t after) const {
        const OutlinePoint a = at(before);
        const OutlinePoint b = at(here);
        const OutlinePoint c = at(after);
        const size_t count = ring_.size();
        for (size_t i = 0; i < count; ++i) {
            const OutlinePoint p = at(i);
            if (i == before || i == here || i == after || same(p, a) || same(p, b) || same(p, c)) {
                continue;
            }
            if (insideTriangle(p, a, b, c)) {
                return true;
            }
        }
        return false;
    }

    void cut(size_t before, size_t here, size_t after) {
        shape_.triangles.insert(shape_.triangles.end(), {ring_[before], ring_[here], ring_[after]});
        ring_.erase(ring_.begin() + static_cast<std::ptrdiff_t>(here));
    }

    void drop(size_t here) {
        const size_t count = ring_.size();
        const size_t before = (here + count - 1) % count;
        const size_t after = (here + 1) % count;
        const bool nothing = same(at(before), at(here)) || same(at(here), at(after)) || same(at(after), at(before));
        if (nothing) {
            ring_.erase(ring_.begin() + static_cast<std::ptrdiff_t>(here));
        } else {
            cut(before, here, after);
        }
    }

    void clip() {
        if (ring_.size() > kMaxRingPoints) {
            return;
        }
        size_t from = 0;
        while (ring_.size() >= 3) {
            const size_t count = ring_.size();
            size_t flat = count;
            size_t least = count;
            size_t ear = count;
            double leastArea = std::numeric_limits<double>::max();
            for (size_t step = 0; step < count && ear == count; ++step) {
                const size_t here = (from + step) % count;
                const size_t before = (here + count - 1) % count;
                const size_t after = (here + 1) % count;
                const double corner = turn(at(before), at(here), at(after));
                if (std::fabs(corner) <= kFlatCorner) {
                    flat = here;
                } else if (corner > 0.0) {
                    if (!blocked(before, here, after)) {
                        ear = here;
                    } else if (corner < leastArea) {
                        leastArea = corner;
                        least = here;
                    }
                }
            }
            const size_t chosen = ear < count ? ear : (flat < count ? flat : least);
            if (chosen == count) {
                return;
            }
            drop(chosen);
            from = ring_.empty() ? 0 : (chosen + 1) % ring_.size();
        }
    }

    const std::vector<OutlineContour>& contours_;
    FlatShape& shape_;
    std::vector<uint32_t> ring_;
};

struct Wall {
    std::vector<OutlinePoint> before;
    std::vector<OutlinePoint> after;
    std::vector<OutlinePoint> push;
    std::vector<char> hard;
};

OutlinePoint outward(OutlinePoint a, OutlinePoint b) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float size = std::max(std::hypot(dx, dy), 1e-9f);
    return {dy / size, -dx / size};
}

float freeSpace(const std::vector<OutlineContour>& contours, OutlinePoint from, OutlinePoint direction, float reach) {
    float free = reach;
    for (const OutlineContour& contour : contours) {
        for (size_t i = 0; i < contour.size(); ++i) {
            const OutlinePoint a = contour[i];
            const OutlinePoint b = contour[(i + 1) % contour.size()];
            if (same(a, from) || same(b, from)) {
                continue;
            }
            const float ex = b.x - a.x;
            const float ey = b.y - a.y;
            const float side = direction.x * ey - direction.y * ex;
            if (std::fabs(side) < 1e-9f) {
                continue;
            }
            const float t = ((a.x - from.x) * ey - (a.y - from.y) * ex) / side;
            const float s = ((a.x - from.x) * direction.y - (a.y - from.y) * direction.x) / side;
            if (t > 0.0f && s >= 0.0f && s <= 1.0f) {
                free = std::min(free, t);
            }
        }
    }
    return free;
}

void keepDirections(const OutlineContour& contour, std::vector<OutlinePoint>& push) {
    const size_t count = contour.size();
    bool changed = true;
    for (int pass = 0; pass < kPushPasses && changed; ++pass) {
        changed = false;
        for (size_t i = 0; i < count; ++i) {
            const size_t next = (i + 1) % count;
            const float ex = contour[next].x - contour[i].x;
            const float ey = contour[next].y - contour[i].y;
            const float room = kKeptEdge * (ex * ex + ey * ey);
            const float closing = -(ex * (push[next].x - push[i].x) + ey * (push[next].y - push[i].y));
            if (closing > room) {
                const float share = room / closing;
                for (const size_t at : {i, next}) {
                    push[at] = {push[at].x * share, push[at].y * share};
                }
                changed = true;
            }
        }
    }
}

Wall wallOf(const std::vector<OutlineContour>& contours, const OutlineContour& contour, float bevel) {
    Wall wall;
    const size_t count = contour.size();
    wall.before.resize(count);
    wall.after.resize(count);
    wall.push.resize(count);
    wall.hard.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const OutlinePoint first = outward(contour[(i + count - 1) % count], contour[i]);
        const OutlinePoint second = outward(contour[i], contour[(i + 1) % count]);
        const float turnShare = first.x * second.x + first.y * second.y;
        OutlinePoint middle{first.x + second.x, first.y + second.y};
        const float size = std::hypot(middle.x, middle.y);
        middle = size > 1e-4f ? OutlinePoint{middle.x / size, middle.y / size} : second;
        wall.hard[i] = turnShare < kHardCorner ? 1 : 0;
        wall.before[i] = wall.hard[i] ? first : middle;
        wall.after[i] = wall.hard[i] ? second : middle;
        if (bevel > 0.0f) {
            const float length = bevel / std::max(middle.x * second.x + middle.y * second.y, kMiterLimit);
            const float reach = std::min(length, freeSpace(contours, contour[i], middle, length / kFreeShare) * kFreeShare);
            wall.push[i] = {middle.x * reach, middle.y * reach};
        }
    }
    if (bevel > 0.0f) {
        keepDirections(contour, wall.push);
    }
    return wall;
}

bool printable(char32_t c) {
    return c >= 0x20 && !(c >= 0x7F && c < 0xA0);
}

float within(float value, float low, float high, float fallback) {
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

}

const char* textAlignKey(TextAlign align) {
    static const char* const keys[kTextAlignCount] = {"left", "center", "right"};
    const int index = static_cast<int>(align);
    return index >= 0 && index < kTextAlignCount ? keys[index] : "center";
}

bool textAlignFromKey(const std::string& key, TextAlign& align) {
    for (int i = 0; i < kTextAlignCount; ++i) {
        if (key == textAlignKey(static_cast<TextAlign>(i))) {
            align = static_cast<TextAlign>(i);
            return true;
        }
    }
    return false;
}

void clampTextStyle(Text3dStyle& style) {
    const Text3dStyle defaults;
    style.depth = within(style.depth, 0.0f, kText3dMaxDepth, defaults.depth);
    style.bevel = within(style.bevel, 0.0f, kText3dMaxBevel, defaults.bevel);
    style.lineSpacing = within(style.lineSpacing, 0.5f, 4.0f, defaults.lineSpacing);
    style.spacing = within(style.spacing, -0.3f, 2.0f, defaults.spacing);
    style.align = static_cast<TextAlign>(std::clamp(static_cast<int>(style.align), 0, kTextAlignCount - 1));
}

std::vector<OutlineContour> cleanContours(const std::vector<OutlineContour>& contours) {
    std::vector<OutlineContour> clean;
    for (const OutlineContour& source : contours) {
        OutlineContour contour;
        for (const OutlinePoint& p : source) {
            if (contour.empty() || !same(contour.back(), p)) {
                contour.push_back(p);
            }
        }
        while (contour.size() > 1 && same(contour.front(), contour.back())) {
            contour.pop_back();
        }
        bool changed = true;
        while (changed && contour.size() > 3) {
            changed = false;
            for (size_t i = 0; i < contour.size() && contour.size() > 3; ++i) {
                const size_t count = contour.size();
                if (std::fabs(turn(contour[(i + count - 1) % count], contour[i], contour[(i + 1) % count])) <= kFlatCorner) {
                    contour.erase(contour.begin() + static_cast<std::ptrdiff_t>(i));
                    changed = true;
                    --i;
                }
            }
        }
        if (contour.size() >= 3 && std::fabs(areaOf(contour)) > kNoArea) {
            clean.push_back(std::move(contour));
        }
    }
    if (clean.empty()) {
        return clean;
    }
    double largest = 0.0;
    for (const OutlineContour& contour : clean) {
        const double area = areaOf(contour);
        largest = std::fabs(area) > std::fabs(largest) ? area : largest;
    }
    if (largest < 0.0) {
        for (OutlineContour& contour : clean) {
            std::reverse(contour.begin(), contour.end());
        }
    }
    for (size_t i = 0; i < clean.size(); ++i) {
        if (areaOf(clean[i]) > 0.0) {
            continue;
        }
        bool enclosed = false;
        for (size_t k = 0; k < clean.size(); ++k) {
            enclosed = enclosed || (k != i && areaOf(clean[k]) > 0.0 && mostlyInside(clean[k], clean[i]));
        }
        if (!enclosed) {
            std::reverse(clean[i].begin(), clean[i].end());
        }
    }
    return clean;
}

FlatShape fillContours(const std::vector<OutlineContour>& contours) {
    FlatShape shape;
    RingFill filler(contours, shape);
    for (const Region& region : regionsOf(contours)) {
        filler.fill(region);
    }
    return shape;
}

bool Text3dBuilder::openFile(const Text3dStyle& style, const std::filesystem::path& font, std::string& error) {
    style_ = style;
    clampTextStyle(style_);
    letters_.clear();
    fallback_ = text::FontFace();
    fallbackTried_ = false;
    otherFont_ = false;
    if (!text::loadFontFile(font, primary_, error)) {
        return false;
    }
    primary_.metrics(1.0f, ascent_, descent_, lineGap_);
    return true;
}

bool Text3dBuilder::open(const Text3dStyle& style, std::string& error) {
    text::FontEntry entry;
    const bool known = text::resolveFont(style.font, entry);
    if (!known && !text::resolveFont(std::string(), entry)) {
        error = "No font was found on this computer";
        return false;
    }
    if (!openFile(style, entry.path, error)) {
        return false;
    }
    otherFont_ = !known;
    return true;
}

Text3dBuilder::Letter Text3dBuilder::extrude(const text::GlyphOutline& outline) const {
    Letter letter;
    letter.present = true;
    letter.advance = outline.advance;
    const std::vector<OutlineContour> contours = cleanContours(outline.contours);
    const float half = style_.depth * 0.5f;
    const float bevel = std::min(style_.bevel, half);
    const int steps = bevel > 0.0f ? (detail_ > 1 ? kBevelSteps - 1 : kBevelSteps) : 0;
    const FlatShape face = fillContours(contours);
    for (const float side : {1.0f, -1.0f}) {
        const uint32_t base = static_cast<uint32_t>(letter.positions.size());
        for (const OutlinePoint& p : face.points) {
            letter.positions.push_back({p.x, p.y, half * side});
            letter.normals.push_back({0.0f, 0.0f, side});
        }
        for (size_t i = 0; i + 2 < face.triangles.size(); i += 3) {
            const uint32_t b = side > 0.0f ? face.triangles[i + 1] : face.triangles[i + 2];
            const uint32_t c = side > 0.0f ? face.triangles[i + 2] : face.triangles[i + 1];
            letter.indices.insert(letter.indices.end(), {base + face.triangles[i], base + b, base + c});
        }
    }
    if (half <= 0.0f) {
        return letter;
    }
    const int rings = 2 * (steps + 1);
    for (const OutlineContour& contour : contours) {
        const Wall wall = wallOf(contours, contour, bevel);
        const uint32_t base = static_cast<uint32_t>(letter.positions.size());
        std::vector<uint32_t> column(contour.size());
        uint32_t columns = 0;
        for (size_t i = 0; i < contour.size(); ++i) {
            column[i] = columns;
            columns += wall.hard[i] ? 2u : 1u;
        }
        for (int ring = 0; ring < rings; ++ring) {
            const bool front = ring <= steps;
            const int step = front ? ring : rings - 1 - ring;
            const float angle = steps > 0 ? static_cast<float>(step) / static_cast<float>(steps) * 1.5707963f : 1.5707963f;
            const float share = steps > 0 ? std::sin(angle) : 0.0f;
            const float lean = steps > 0 ? std::cos(angle) : 0.0f;
            const float z = (half - bevel * (1.0f - lean)) * (front ? 1.0f : -1.0f);
            const float up = lean * (front ? 1.0f : -1.0f);
            const float out = steps > 0 ? std::sin(angle) : 1.0f;
            for (size_t i = 0; i < contour.size(); ++i) {
                const Vec3 place{contour[i].x + wall.push[i].x * share, contour[i].y + wall.push[i].y * share, z};
                letter.positions.push_back(place);
                letter.normals.push_back(normalize(Vec3{wall.before[i].x * out, wall.before[i].y * out, up}));
                if (wall.hard[i]) {
                    letter.positions.push_back(place);
                    letter.normals.push_back(normalize(Vec3{wall.after[i].x * out, wall.after[i].y * out, up}));
                }
            }
        }
        for (int ring = 0; ring + 1 < rings; ++ring) {
            const uint32_t upper = base + static_cast<uint32_t>(ring) * columns;
            const uint32_t lower = upper + columns;
            for (size_t i = 0; i < contour.size(); ++i) {
                const size_t next = (i + 1) % contour.size();
                const uint32_t a = column[i] + (wall.hard[i] ? 1u : 0u);
                const uint32_t b = column[next];
                letter.indices.insert(letter.indices.end(), {upper + a, lower + a, upper + b, upper + b, lower + a, lower + b});
            }
        }
    }
    return letter;
}

bool Text3dBuilder::outline(const text::FontFace& face, char32_t codepoint, text::GlyphOutline& result) const {
    return face.outline(codepoint, kCurveSteps[detail_], result);
}

const Text3dBuilder::Letter& Text3dBuilder::letterFor(char32_t codepoint) {
    const auto known = letters_.find(codepoint);
    if (known != letters_.end()) {
        return known->second;
    }
    Letter letter;
    text::GlyphOutline shape;
    if (outline(primary_, codepoint, shape)) {
        letter = extrude(shape);
    } else {
        if (!fallbackTried_) {
            fallbackTried_ = true;
            const std::filesystem::path path = text::firstExisting(text::cjkFontCandidates());
            std::string ignored;
            if (!path.empty() && !text::loadFontFile(path, fallback_, ignored)) {
                fallback_ = text::FontFace();
            }
        }
        if (outline(fallback_, codepoint, shape)) {
            letter = extrude(shape);
        }
    }
    return letters_.emplace(codepoint, std::move(letter)).first->second;
}

Text3dMesh Text3dBuilder::build(const std::u32string& source, size_t triangleLimit) {
    struct Placed {
        const Letter* letter = nullptr;
        float x = 0.0f;
        int line = 0;
    };
    Text3dMesh out;
    if (!primary_.loaded()) {
        return out;
    }
    std::vector<Placed> placed;
    std::vector<float> widths(1, 0.0f);
    const int detail = source.size() <= kFinestLetters ? 0 : (source.size() <= kFineLetters ? 1 : 2);
    if (detail_ != detail || letters_.size() > kMostKeptLetters) {
        detail_ = detail;
        letters_.clear();
    }
    text::GlyphOutline blank;
    const float space = outline(primary_, U' ', blank) && blank.advance > 0.0f ? blank.advance : 0.3f;
    size_t triangles = 0;
    float x = 0.0f;
    char32_t previous = 0;
    for (const char32_t c : source) {
        if (c == U'\n') {
            if (static_cast<int>(widths.size()) >= kText3dMaxLines) {
                out.shortened = true;
                break;
            }
            widths.push_back(0.0f);
            x = 0.0f;
            previous = 0;
            continue;
        }
        if (c == U' ' || c == U'\t' || c == U'\u00A0' || c == U'\u3000') {
            x += (c == U'\t' ? 4.0f : (c == U'\u3000' ? 3.0f : 1.0f)) * space + style_.spacing;
            previous = 0;
            continue;
        }
        if (!printable(c)) {
            continue;
        }
        const Letter* letter = &letterFor(c);
        if (!letter->present) {
            out.missing = true;
            letter = &letterFor(U'?');
            if (!letter->present) {
                continue;
            }
        }
        const size_t added = letter->indices.size() / 3;
        if (out.letters >= kText3dMaxLetters || triangles + added > triangleLimit) {
            out.shortened = true;
            break;
        }
        if (previous != 0) {
            x += std::clamp(primary_.kerning(previous, c, 1.0f), -0.5f, 0.5f);
        }
        placed.push_back({letter, x, static_cast<int>(widths.size()) - 1});
        x += letter->advance + style_.spacing;
        widths.back() = std::max(x - style_.spacing, 0.0f);
        previous = c;
        triangles += added;
        ++out.letters;
    }
    out.lines = static_cast<int>(widths.size());
    const float widest = *std::max_element(widths.begin(), widths.end());
    const float lineHeight = (1.0f + lineGap_) * style_.lineSpacing;
    const float top = ascent_;
    const float bottom = descent_ - lineHeight * static_cast<float>(out.lines - 1);
    out.width = widest;
    out.height = top - bottom;
    const float shares[] = {0.0f, 0.5f, 1.0f};
    const float share = shares[std::clamp(static_cast<int>(style_.align), 0, 2)];
    const float left = -widest * share;
    SceneMesh& mesh = out.mesh;
    size_t vertices = 0;
    size_t indices = 0;
    for (const Placed& p : placed) {
        vertices += p.letter->positions.size();
        indices += p.letter->indices.size();
    }
    mesh.positions.reserve(vertices);
    mesh.normals.reserve(vertices);
    mesh.uvs.reserve(vertices * 2);
    mesh.indices.reserve(indices);
    const float middle = (top + bottom) * 0.5f;
    for (const Placed& p : placed) {
        const uint32_t base = static_cast<uint32_t>(mesh.positions.size());
        const float shiftX = p.x + (widest - widths[static_cast<size_t>(p.line)]) * share + left;
        const float shiftY = -lineHeight * static_cast<float>(p.line) - middle;
        for (const Vec3& position : p.letter->positions) {
            const Vec3 moved{position.x + shiftX, position.y + shiftY, position.z};
            mesh.positions.push_back(moved);
            mesh.uvs.push_back((moved.x - left) / std::max(widest, 1e-4f));
            mesh.uvs.push_back(moved.y / std::max(out.height, 1e-4f) + 0.5f);
        }
        mesh.normals.insert(mesh.normals.end(), p.letter->normals.begin(), p.letter->normals.end());
        for (const uint32_t index : p.letter->indices) {
            mesh.indices.push_back(base + index);
        }
    }
    return out;
}

}
