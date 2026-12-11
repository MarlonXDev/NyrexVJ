#include "core/column_pilot.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

const char* const kOrderNames[kPilotOrderCount] = {"next", "previous", "random", "random-other", "bag"};
const char* const kTimingNames[kPilotTimingCount] = {"seconds", "beats", "clip-longest", "clip-shortest", "clip-top", "clip-bottom", "clip-layer"};
const char* const kActionNames[kPilotActionCount] = {"default", "next", "previous", "first", "last", "random", "goto", "stay"};

float finiteClamp(float value, float low, float high, float fallback) {
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

}

const char* pilotOrderName(PilotOrder order) {
    const int index = static_cast<int>(order);
    return index >= 0 && index < kPilotOrderCount ? kOrderNames[index] : kOrderNames[0];
}

PilotOrder pilotOrderFromName(const std::string& name) {
    for (int i = 0; i < kPilotOrderCount; ++i) {
        if (name == kOrderNames[i]) {
            return static_cast<PilotOrder>(i);
        }
    }
    return PilotOrder::Next;
}

const char* pilotTimingName(PilotTiming timing) {
    const int index = static_cast<int>(timing);
    return index >= 0 && index < kPilotTimingCount ? kTimingNames[index] : kTimingNames[1];
}

PilotTiming pilotTimingFromName(const std::string& name) {
    for (int i = 0; i < kPilotTimingCount; ++i) {
        if (name == kTimingNames[i]) {
            return static_cast<PilotTiming>(i);
        }
    }
    return PilotTiming::Beats;
}

ColumnPilot clampedPilot(const ColumnPilot& pilot) {
    ColumnPilot result = pilot;
    result.order = static_cast<PilotOrder>(std::clamp(static_cast<int>(result.order), 0, kPilotOrderCount - 1));
    result.timing = static_cast<PilotTiming>(std::clamp(static_cast<int>(result.timing), 0, kPilotTimingCount - 1));
    result.seconds = finiteClamp(result.seconds, kMinPilotSeconds, kMaxPilotSeconds, 8.0f);
    result.beats = finiteClamp(result.beats, kMinPilotBeats, kMaxPilotBeats, 16.0f);
    result.masterLayer = std::clamp(result.masterLayer, 0, 63);
    for (int c = 0; c < kPilotColumns; ++c) {
        result.actions[static_cast<size_t>(c)] = static_cast<std::uint8_t>(std::min<int>(result.actions[static_cast<size_t>(c)], kPilotActionCount - 1));
        result.targets[static_cast<size_t>(c)] = static_cast<std::uint8_t>(std::min<int>(result.targets[static_cast<size_t>(c)], kPilotColumns - 1));
        const float beats = result.beatsAt[static_cast<size_t>(c)];
        result.beatsAt[static_cast<size_t>(c)] = std::isfinite(beats) && beats > 0.0f ? std::clamp(beats, kMinPilotBeats, kMaxPilotBeats) : 0.0f;
    }
    return result;
}

const char* pilotActionName(PilotAction action) {
    const int index = static_cast<int>(action);
    return index >= 0 && index < kPilotActionCount ? kActionNames[index] : kActionNames[0];
}

PilotAction pilotActionFromName(const std::string& name) {
    for (int i = 0; i < kPilotActionCount; ++i) {
        if (name == kActionNames[i]) {
            return static_cast<PilotAction>(i);
        }
    }
    return PilotAction::Default;
}

bool pilotHasColumnRules(const ColumnPilot& pilot) {
    for (int c = 0; c < kPilotColumns; ++c) {
        if (pilot.actions[static_cast<size_t>(c)] != 0 || pilot.beatsAt[static_cast<size_t>(c)] > 0.0f) {
            return true;
        }
    }
    return false;
}

int pilotNextColumn(const ColumnPilot& pilot, int current, const bool* filled, int columns, std::uint64_t random, std::uint32_t* bag) {
    if (filled == nullptr || columns <= 0 || columns > 32) {
        return -1;
    }
    int count = 0;
    for (int c = 0; c < columns; ++c) {
        count += filled[c] ? 1 : 0;
    }
    if (count == 0) {
        return -1;
    }
    const auto walk = [&](int direction) {
        for (int step = 1; step <= columns; ++step) {
            int c = current + direction * step;
            if (c < 0 || c >= columns) {
                if (!pilot.loop) {
                    return -1;
                }
                c = ((c % columns) + columns) % columns;
            }
            if (filled[c]) {
                return c;
            }
        }
        return -1;
    };
    if (current >= 0 && current < columns && current < kPilotColumns) {
        const PilotAction action = static_cast<PilotAction>(pilot.actions[static_cast<size_t>(current)]);
        switch (action) {
        case PilotAction::Next:
            return walk(1);
        case PilotAction::Previous:
            return walk(-1);
        case PilotAction::First:
            for (int c = 0; c < columns; ++c) {
                if (filled[c]) {
                    return c;
                }
            }
            return -1;
        case PilotAction::Last:
            for (int c = columns - 1; c >= 0; --c) {
                if (filled[c]) {
                    return c;
                }
            }
            return -1;
        case PilotAction::Random: {
            int pick = static_cast<int>(random % static_cast<std::uint64_t>(count));
            for (int c = 0; c < columns; ++c) {
                if (filled[c] && pick-- == 0) {
                    return c;
                }
            }
            return -1;
        }
        case PilotAction::Goto: {
            const int target = pilot.targets[static_cast<size_t>(current)];
            return target < columns && filled[target] ? target : walk(1);
        }
        case PilotAction::Stay:
            return current;
        case PilotAction::Default:
            break;
        }
    }
    switch (pilot.order) {
    case PilotOrder::Next:
        return walk(1);
    case PilotOrder::Previous:
        return walk(-1);
    case PilotOrder::Random: {
        int pick = static_cast<int>(random % static_cast<std::uint64_t>(count));
        for (int c = 0; c < columns; ++c) {
            if (filled[c] && pick-- == 0) {
                return c;
            }
        }
        return -1;
    }
    case PilotOrder::RandomOther: {
        const bool currentFilled = current >= 0 && current < columns && filled[current];
        const int others = count - (currentFilled ? 1 : 0);
        if (others <= 0) {
            return currentFilled ? current : -1;
        }
        int pick = static_cast<int>(random % static_cast<std::uint64_t>(others));
        for (int c = 0; c < columns; ++c) {
            if (filled[c] && c != current && pick-- == 0) {
                return c;
            }
        }
        return -1;
    }
    case PilotOrder::Bag: {
        std::uint32_t used = bag != nullptr ? *bag : 0u;
        std::uint32_t mask = 0u;
        for (int c = 0; c < columns; ++c) {
            mask |= filled[c] ? (1u << c) : 0u;
        }
        if ((used & mask) == mask) {
            used = current >= 0 && current < columns && count > 1 ? (1u << current) : 0u;
        }
        int left = 0;
        for (int c = 0; c < columns; ++c) {
            left += filled[c] && (used & (1u << c)) == 0u ? 1 : 0;
        }
        int pick = left > 0 ? static_cast<int>(random % static_cast<std::uint64_t>(left)) : 0;
        for (int c = 0; c < columns; ++c) {
            if (filled[c] && (used & (1u << c)) == 0u && pick-- == 0) {
                if (bag != nullptr) {
                    *bag = used | (1u << c);
                }
                return c;
            }
        }
        return -1;
    }
    }
    return -1;
}

double pilotDuration(const ColumnPilot& pilot, double bpm, const double* clipSeconds, int layers, int current) {
    const double beatSeconds = 60.0 / std::clamp(std::isfinite(bpm) ? bpm : 120.0, 1.0, 999.0);
    if (current >= 0 && current < kPilotColumns && pilot.beatsAt[static_cast<size_t>(current)] > 0.0f) {
        const double own = pilot.beatsAt[static_cast<size_t>(current)];
        return pilot.timing == PilotTiming::Seconds ? own : own * beatSeconds;
    }
    if (pilot.timing == PilotTiming::ClipLayer) {
        const int l = std::clamp(pilot.masterLayer, 0, std::max(layers - 1, 0));
        const double value = clipSeconds != nullptr && layers > 0 ? clipSeconds[l] : -1.0;
        return value > 0.0 && std::isfinite(value) ? value : pilot.beats * beatSeconds;
    }
    switch (pilot.timing) {
    case PilotTiming::Seconds:
        return pilot.seconds;
    case PilotTiming::Beats:
        return pilot.beats * beatSeconds;
    case PilotTiming::ClipLongest:
    case PilotTiming::ClipShortest:
    case PilotTiming::ClipTop:
    case PilotTiming::ClipLayer:
    case PilotTiming::ClipBottom: {
        double best = -1.0;
        for (int i = 0; clipSeconds != nullptr && i < layers; ++i) {
            const int l = pilot.timing == PilotTiming::ClipTop ? layers - 1 - i : i;
            const double value = clipSeconds[l];
            if (!(value > 0.0) || !std::isfinite(value)) {
                continue;
            }
            if (pilot.timing == PilotTiming::ClipTop || pilot.timing == PilotTiming::ClipBottom) {
                return value;
            }
            if (best < 0.0 || (pilot.timing == PilotTiming::ClipLongest ? value > best : value < best)) {
                best = value;
            }
        }
        return best > 0.0 ? best : pilot.beats * beatSeconds;
    }
    }
    return pilot.beats * beatSeconds;
}

}
