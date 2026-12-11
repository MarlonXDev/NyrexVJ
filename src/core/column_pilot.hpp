#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace nvj {

enum class PilotOrder { Next = 0, Previous, Random, RandomOther, Bag };
enum class PilotTiming { Seconds = 0, Beats, ClipLongest, ClipShortest, ClipTop, ClipBottom, ClipLayer };
enum class PilotAction { Default = 0, Next, Previous, First, Last, Random, Goto, Stay };

constexpr int kPilotOrderCount = 5;
constexpr int kPilotTimingCount = 7;
constexpr int kPilotActionCount = 8;
constexpr int kPilotColumns = 32;
constexpr float kMinPilotSeconds = 0.25f;
constexpr float kMaxPilotSeconds = 3600.0f;
constexpr float kMinPilotBeats = 0.25f;
constexpr float kMaxPilotBeats = 1024.0f;

struct ColumnPilot {
    bool on = false;
    PilotOrder order = PilotOrder::Next;
    PilotTiming timing = PilotTiming::Beats;
    float seconds = 8.0f;
    float beats = 16.0f;
    bool loop = true;
    int masterLayer = 0;
    std::array<std::uint8_t, kPilotColumns> actions{};
    std::array<std::uint8_t, kPilotColumns> targets{};
    std::array<float, kPilotColumns> beatsAt{};
    bool operator==(const ColumnPilot&) const = default;
};

const char* pilotOrderName(PilotOrder order);
PilotOrder pilotOrderFromName(const std::string& name);
const char* pilotTimingName(PilotTiming timing);
PilotTiming pilotTimingFromName(const std::string& name);
ColumnPilot clampedPilot(const ColumnPilot& pilot);

int pilotNextColumn(const ColumnPilot& pilot, int current, const bool* filled, int columns, std::uint64_t random, std::uint32_t* bag);
double pilotDuration(const ColumnPilot& pilot, double bpm, const double* clipSeconds, int layers, int current = -1);
const char* pilotActionName(PilotAction action);
PilotAction pilotActionFromName(const std::string& name);
bool pilotHasColumnRules(const ColumnPilot& pilot);

}
