#pragma once

#include "core/pixel_map.hpp"

#include <vector>

namespace nvj {

constexpr float kPixelPointMin = 0.0f;
constexpr float kPixelPointMax = 1.0f;

enum class PointAlign { Left = 0, Right, Top, Bottom, MiddleX, MiddleY };

float snapToGrid(float value, float grid);
PixelPoint snapPoint(PixelPoint point, float grid);
bool validPixelGrid(float grid);

std::vector<int> cleanSelection(std::vector<int> selection, size_t count);
std::vector<int> toggleInSelection(std::vector<int> selection, int index, size_t count);
std::vector<int> pointsInRect(const std::vector<PixelPoint>& points, float x0, float y0, float x1, float y1);
int nearestPoint(const std::vector<PixelPoint>& points, float x, float y, float maxDistance);

bool selectionCentre(const std::vector<PixelPoint>& points, const std::vector<int>& selection, PixelPoint& centre);
void movePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float dx, float dy, float grid);
void snapSelectedPoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float grid);
void mirrorPoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, bool horizontal);
void rotatePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float degrees, float aspect);
void scalePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float factorX, float factorY);
void alignPoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, PointAlign edge);
void distributePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, bool horizontal);
std::vector<int> duplicatePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection, float dx, float dy, size_t limit);
std::vector<int> deletePoints(std::vector<PixelPoint>& points, const std::vector<int>& selection);
void reversePointOrder(std::vector<PixelPoint>& points);

struct PixelMultiEdit {
    bool setEnabled = false;
    bool enabled = true;
    bool setGroup = false;
    int group = 0;
    bool setBrightness = false;
    float brightness = 1.0f;
    bool setPersonality = false;
    std::string personality;
    bool setWrap = false;
    UniverseWrap wrap = UniverseWrap::WholePixels;
};

bool applyMultiEdit(PixelMapConfig& config, const std::vector<int>& fixtures, const PixelMultiEdit& edit);
int moveFixtures(PixelMapConfig& config, const std::vector<int>& fixtures, float dx, float dy, float grid);
int snapFixtures(PixelMapConfig& config, const std::vector<int>& fixtures, float grid);
int repatchFixtures(PixelMapConfig& config, const std::vector<int>& fixtures, int firstUniverse);
std::string personalityNameOf(const PixelFixture& fixture);
void assignPersonality(PixelFixture& fixture, const std::string& name);

}
