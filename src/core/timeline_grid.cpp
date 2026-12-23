#include "core/timeline_grid.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace nvj {

namespace {

constexpr std::array<const char*, kGridUnitCount> kNames{"seconds", "bars", "beats", "half", "quarter"};
constexpr double kLatestBeat = 86400.0;
constexpr double kSecondsPixels = 84.0;
constexpr double kFinePixels = 5.0;
constexpr double kLinePixels = 8.0;
constexpr double kLabelPixels = 52.0;
constexpr double kOnGrid = 0.0015;
constexpr size_t kMaxGridLines = 4096;

double readNumber(const nlohmann::json& node, const char* key, double fallback) {
    const auto it = node.find(key);
    return it != node.end() && it->is_number() ? it->get<double>() : fallback;
}

double unitBeats(const TimelineGrid& grid) {
    switch (grid.unit) {
    case GridUnit::Bars:
        return static_cast<double>(grid.beatsPerBar);
    case GridUnit::HalfBeats:
        return 0.5;
    case GridUnit::QuarterBeats:
        return 0.25;
    default:
        return 1.0;
    }
}

std::string secondsLabel(double seconds, double step) {
    const long long total = static_cast<long long>(std::llround(std::max(0.0, seconds) * 100.0));
    const long long centis = total % 100;
    const long long whole = total / 100;
    const long long secs = whole % 60;
    const long long mins = (whole / 60) % 60;
    const long long hours = whole / 3600;
    char buffer[48];
    if (step >= 1.0 && hours > 0) {
        std::snprintf(buffer, sizeof(buffer), "%lld:%02lld:%02lld", hours, mins, secs);
    } else if (step >= 1.0) {
        std::snprintf(buffer, sizeof(buffer), "%lld:%02lld", mins, secs);
    } else if (step >= 0.1) {
        std::snprintf(buffer, sizeof(buffer), "%lld:%02lld.%lld", hours * 60 + mins, secs, centis / 10);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%lld:%02lld.%02lld", hours * 60 + mins, secs, centis);
    }
    return buffer;
}

bool multipleOf(double beats, double step) {
    const double part = beats / step;
    return std::fabs(part - std::round(part)) < 1.0e-6;
}

double coarser(const TimelineGrid& grid, double beats) {
    const double bar = static_cast<double>(grid.beatsPerBar);
    if (beats < 1.0) {
        return beats * 2.0;
    }
    return beats < bar ? bar : beats * 2.0;
}

}

const char* gridUnitName(GridUnit unit) {
    return kNames[static_cast<size_t>(std::clamp(static_cast<int>(unit), 0, kGridUnitCount - 1))];
}

GridUnit gridUnitFromName(const std::string& name) {
    for (int i = 0; i < kGridUnitCount; ++i) {
        if (name == kNames[static_cast<size_t>(i)]) {
            return static_cast<GridUnit>(i);
        }
    }
    return GridUnit::Seconds;
}

const char* gridUnitLabel(GridUnit unit) {
    switch (unit) {
    case GridUnit::Bars:
        return "Bars";
    case GridUnit::Beats:
        return "Beats";
    case GridUnit::HalfBeats:
        return "1/2 beat";
    case GridUnit::QuarterBeats:
        return "1/4 beat";
    default:
        return "Seconds";
    }
}

TimelineGrid cleanGrid(TimelineGrid grid) {
    const TimelineGrid fallback;
    grid.unit = static_cast<GridUnit>(std::clamp(static_cast<int>(grid.unit), 0, kGridUnitCount - 1));
    grid.bpm = std::isfinite(grid.bpm) ? std::clamp(grid.bpm, kMinGridBpm, kMaxGridBpm) : fallback.bpm;
    grid.beatsPerBar = std::clamp(grid.beatsPerBar, 1, kMaxGridBeats);
    grid.first = std::isfinite(grid.first) ? std::clamp(grid.first, 0.0, kLatestBeat) : 0.0;
    return grid;
}

double secondsScale(double pixelsPerSecond) {
    constexpr double kSteps[] = {0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0, 600.0, 1800.0, 3600.0};
    for (double step : kSteps) {
        if (step * pixelsPerSecond >= kSecondsPixels) {
            return step;
        }
    }
    return 3600.0;
}

GridScale gridScale(const TimelineGrid& grid, double pixelsPerSecond) {
    const double beatPixels = std::max(pixelsPerSecond, 1.0e-6) * grid.beatSeconds();
    GridScale scale;
    scale.line = unitBeats(grid);
    for (int guard = 0; guard < 40 && scale.line * beatPixels < kLinePixels; ++guard) {
        scale.line = coarser(grid, scale.line);
    }
    scale.label = std::max(scale.line, 1.0);
    for (int guard = 0; guard < 40 && scale.label * beatPixels < kLabelPixels; ++guard) {
        scale.label = coarser(grid, scale.label);
    }
    return scale;
}

double gridStep(const TimelineGrid& grid, double pixelsPerSecond) {
    return grid.musical() ? gridScale(grid, pixelsPerSecond).line * grid.beatSeconds() : secondsScale(pixelsPerSecond) / 10.0;
}

double snapToGrid(const TimelineGrid& grid, double seconds, double pixelsPerSecond) {
    const double step = gridStep(grid, pixelsPerSecond);
    const double first = grid.musical() ? grid.first : 0.0;
    double index = std::round((seconds - first) / step);
    if (first + index * step < -1.0e-9) {
        index += 1.0;
    }
    return std::max(first + index * step, 0.0);
}

double nextOnGrid(const TimelineGrid& grid, double seconds, int steps, double pixelsPerSecond) {
    const double moved = seconds + static_cast<double>(steps) * gridStep(grid, pixelsPerSecond);
    if (std::fabs(snapToGrid(grid, seconds, pixelsPerSecond) - seconds) > kOnGrid) {
        return moved;
    }
    return moved <= 0.0 ? 0.0 : snapToGrid(grid, moved, pixelsPerSecond);
}

double wholeBars(const TimelineGrid& grid, double seconds) {
    if (!grid.musical()) {
        return seconds;
    }
    const double bar = static_cast<double>(grid.beatsPerBar) * grid.beatSeconds();
    return std::max(std::round(seconds / bar), 1.0) * bar;
}

std::string gridLabel(const TimelineGrid& grid, double beat) {
    const long long whole = static_cast<long long>(std::llround(beat));
    const long long perBar = grid.beatsPerBar;
    const long long bar = whole >= 0 ? whole / perBar : -((-whole + perBar - 1) / perBar);
    const long long inside = whole - bar * perBar;
    return std::to_string(bar + 1) + (inside == 0 ? std::string() : "." + std::to_string(inside + 1));
}

void gridLines(const TimelineGrid& grid, double start, double end, double pixelsPerSecond, std::vector<GridLine>& lines) {
    lines.clear();
    if (!(end > start) || !(pixelsPerSecond > 0.0)) {
        return;
    }
    const auto add = [&](double seconds, int rank, std::string label) {
        if (seconds >= 0.0 && lines.size() < kMaxGridLines) {
            lines.push_back(GridLine{seconds, rank, std::move(label)});
        }
    };
    if (!grid.musical()) {
        const double step = secondsScale(pixelsPerSecond);
        const double fine = step / 10.0;
        const int every = fine * pixelsPerSecond >= kFinePixels ? 1 : 10;
        for (long long n = static_cast<long long>(std::floor(start / fine)); static_cast<double>(n) * fine <= end && lines.size() < kMaxGridLines; ++n) {
            if (n % every == 0) {
                const double seconds = static_cast<double>(n) * fine;
                add(seconds, n % 10 == 0 ? 2 : (n % 5 == 0 ? 1 : 0), n % 10 == 0 ? secondsLabel(seconds, step) : std::string());
            }
        }
        return;
    }
    const GridScale scale = gridScale(grid, pixelsPerSecond);
    const double beat = grid.beatSeconds();
    const double bar = static_cast<double>(grid.beatsPerBar);
    for (long long n = static_cast<long long>(std::floor((start - grid.first) / (scale.line * beat))); lines.size() < kMaxGridLines; ++n) {
        const double beats = static_cast<double>(n) * scale.line;
        const double seconds = grid.first + beats * beat;
        if (seconds > end) {
            return;
        }
        const bool labelled = multipleOf(beats, scale.label);
        const int rank = multipleOf(beats, bar) ? 2 : (multipleOf(beats, 1.0) ? 1 : 0);
        add(seconds, scale.line >= bar && !labelled ? 1 : rank, labelled ? gridLabel(grid, beats) : std::string());
    }
}

nlohmann::json gridToJson(const TimelineGrid& grid) {
    return {{"unit", gridUnitName(grid.unit)}, {"bpm", grid.bpm}, {"beatsPerBar", grid.beatsPerBar}, {"first", grid.first}};
}

TimelineGrid gridFromJson(const nlohmann::json& node) {
    TimelineGrid grid;
    if (!node.is_object()) {
        return grid;
    }
    const auto unit = node.find("unit");
    if (unit != node.end() && unit->is_string()) {
        grid.unit = gridUnitFromName(unit->get<std::string>());
    }
    grid.bpm = readNumber(node, "bpm", grid.bpm);
    const double beats = readNumber(node, "beatsPerBar", grid.beatsPerBar);
    grid.beatsPerBar = std::isfinite(beats) ? static_cast<int>(std::clamp(beats, 1.0, static_cast<double>(kMaxGridBeats))) : 4;
    grid.first = readNumber(node, "first", grid.first);
    return cleanGrid(grid);
}

}
