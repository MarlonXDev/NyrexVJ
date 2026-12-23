#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace nvj {

enum class GridUnit { Seconds = 0, Bars = 1, Beats = 2, HalfBeats = 3, QuarterBeats = 4 };

constexpr int kGridUnitCount = 5;
constexpr double kMinGridBpm = 20.0;
constexpr double kMaxGridBpm = 400.0;
constexpr int kMaxGridBeats = 16;

struct TimelineGrid {
    GridUnit unit = GridUnit::Seconds;
    double bpm = 128.0;
    int beatsPerBar = 4;
    double first = 0.0;
    bool operator==(const TimelineGrid&) const = default;
    bool musical() const { return unit != GridUnit::Seconds; }
    double beatSeconds() const { return 60.0 / bpm; }
};

struct GridScale {
    double line = 1.0;
    double label = 4.0;
};

struct GridLine {
    double seconds = 0.0;
    int rank = 0;
    std::string label;
};

const char* gridUnitName(GridUnit unit);
GridUnit gridUnitFromName(const std::string& name);
const char* gridUnitLabel(GridUnit unit);
TimelineGrid cleanGrid(TimelineGrid grid);

double secondsScale(double pixelsPerSecond);
GridScale gridScale(const TimelineGrid& grid, double pixelsPerSecond);
double gridStep(const TimelineGrid& grid, double pixelsPerSecond);
double snapToGrid(const TimelineGrid& grid, double seconds, double pixelsPerSecond);
double nextOnGrid(const TimelineGrid& grid, double seconds, int steps, double pixelsPerSecond);
double wholeBars(const TimelineGrid& grid, double seconds);
std::string gridLabel(const TimelineGrid& grid, double beat);
void gridLines(const TimelineGrid& grid, double start, double end, double pixelsPerSecond, std::vector<GridLine>& lines);

nlohmann::json gridToJson(const TimelineGrid& grid);
TimelineGrid gridFromJson(const nlohmann::json& node);

}
