#pragma once

#include "core/output_map.hpp"

#include <array>
#include <vector>

namespace nvj::sliceedit {

using Rect = std::array<float, 4>;

constexpr float kSmallestSide = kMinSliceSide;

enum class Align { Left, CenterX, Right, Top, CenterY, Bottom };
enum class Grip { None = -1, TopLeft = 0, Top, TopRight, Right, BottomRight, Bottom, BottomLeft, Left, Move };

struct Snap {
    bool hit = false;
    float shift = 0.0f;
    float line = 0.0f;
};

struct PixelRect {
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;
};

PixelRect toPixels(const Rect& rect, int width, int height);
Rect fromPixels(const PixelRect& pixels, int width, int height);

Rect fitted(Rect rect);
void place(OutputMapping& map, const Rect& rect);
Rect boundsOf(const std::vector<Rect>& rects);
std::vector<Rect> moved(const std::vector<Rect>& rects, float dx, float dy);
std::vector<Rect> stretched(const std::vector<Rect>& rects, const Rect& from, const Rect& to);
Rect dragged(const Rect& start, Grip grip, float dx, float dy, bool keepShape);
void align(std::vector<Rect>& rects, Align how);
void distribute(std::vector<Rect>& rects, bool across);

std::vector<float> snapLines(const std::vector<Rect>& others, bool across);
Snap snapEdges(const std::vector<float>& lines, const std::vector<float>& edges, float reach);
std::vector<float> movingEdges(const Rect& rect, Grip grip, bool across);

int pick(const std::vector<Rect>& rects, const std::vector<bool>& shown, float x, float y);
Grip gripAt(const Rect& rect, float x, float y, float reachX, float reachY);

Rect viewArea(const OutputMapping& first, int pictureWidth, int pictureHeight, int windowWidth, int windowHeight);
Rect areaToWindow(const Rect& rect, const Rect& area);
Rect windowToArea(const Rect& rect, const Rect& area);

bool uprightRectangle(const OutputMapping& map, Rect& rect);
void setCornersFrom(OutputMapping& map, const Rect& rect);

}
