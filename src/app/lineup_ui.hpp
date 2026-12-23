#pragma once

#include "control/event_runner.hpp"
#include "core/composition.hpp"
#include "core/lineup.hpp"
#include "core/lineup_check.hpp"
#include "core/plan_clock.hpp"
#include "core/show_schedule.hpp"
#include "core/signal_guard.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

struct LineUpColorFade {
    using Pair = std::array<std::array<float, 3>, 2>;
    bool running = false;
    bool waiting = false;
    double seconds = 0.0;
    double done = 0.0;
    int deck = -1;
    Pair to{};
    std::array<Pair, kLayerCount> from{};
    std::array<Pair, kLayerCount> last{};
};

struct LineUpRun {
    std::uint32_t wanted = 0;
    int deck = -1;
    int column = -1;
    int fromDeck = -1;
    double since = -1.0;
    double changedAt = -10.0;
    double shownAt = -10.0;
    LineUpColorFade colors;
    PlanClock plan;
    std::string planMode;
    std::vector<PlannedStart> starts;
    double startsAt = -10.0;
    std::map<std::uint32_t, std::vector<LineUpIssue>> issues;
    size_t checkNext = 0;
    double checkedAt = -10.0;
};

struct LineUpWindow {
    bool open = false;
    bool focus = false;
    std::uint32_t selected = 0;
    bool pasteRequested = false;
    bool pasteReplaces = false;
    std::string pasteText;
    char time[8] = {};
    std::uint32_t timeFor = 0;
    char search[96] = {};
};

struct ScheduleRun {
    PlanClock plan;
    std::string planMode;
    std::vector<PlannedColumn> rows;
    std::vector<PlannedStart> starts;
    std::map<std::uint32_t, std::pair<std::int64_t, double>> started;
    double startsAt = -10.0;
};

void followRun(LineUpRun& run, const ShapeChange& change);
void followRun(ScheduleRun& run, const ShapeChange& change);

struct ShowChange {
    bool waiting = false;
    double since = 0.0;
    int transition = 0;
    double seconds = 1.0;
    int readyFrames = 0;
};

struct CoverRun {
    SignalGuard guard;
    AutoCover automatic;
    std::vector<GuardedInput> inputs;
    std::vector<EventSignal> signals;
    double silentSeconds = -1.0;
    bool wasRecording = false;
    bool wasStreaming = false;
};

struct PrepareUi {
    bool wholeDeck = true;
    int airLayer = 0;
    int airColumn = 0;
};

}
