#include "core/clip_transport.hpp"

#include "core/composition.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

const char* const kTriggerNames[kTriggerModeCount] = {"normal", "toggle", "piano"};
const char* const kStartNames[kStartModeCount] = {"restart", "continue", "pickup", "relative"};
const char* const kKindNames[kFollowKindCount] = {"inherit", "hold", "next", "previous", "random", "first", "last", "target", "bag"};
const char* const kTimeNames[kFollowTimeCount] = {"end", "beats", "frames"};

template <typename E>
E byName(const std::string& name, const char* const* names, int count, E fallback) {
    for (int i = 0; i < count; ++i) {
        if (name == names[i]) {
            return static_cast<E>(i);
        }
    }
    return fallback;
}

template <typename E>
const char* nameOf(E value, const char* const* names, int count) {
    const int index = static_cast<int>(value);
    return index >= 0 && index < count ? names[index] : names[0];
}

std::uint64_t mix(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

}

const char* triggerModeName(TriggerMode mode) {
    return nameOf(mode, kTriggerNames, kTriggerModeCount);
}

TriggerMode triggerModeFromName(const std::string& name) {
    return byName(name, kTriggerNames, kTriggerModeCount, TriggerMode::Normal);
}

const char* startModeName(StartMode mode) {
    return nameOf(mode, kStartNames, kStartModeCount);
}

StartMode startModeFromName(const std::string& name) {
    return byName(name, kStartNames, kStartModeCount, StartMode::Restart);
}

const char* followKindName(FollowKind kind) {
    return nameOf(kind, kKindNames, kFollowKindCount);
}

FollowKind followKindFromName(const std::string& name) {
    return byName(name, kKindNames, kFollowKindCount, FollowKind::Inherit);
}

const char* followTimeName(FollowTime time) {
    return nameOf(time, kTimeNames, kFollowTimeCount);
}

FollowTime followTimeFromName(const std::string& name) {
    return byName(name, kTimeNames, kFollowTimeCount, FollowTime::Beats);
}

FollowAction clampedFollow(const FollowAction& follow, int columns) {
    FollowAction result = follow;
    result.kind = static_cast<FollowKind>(std::clamp(static_cast<int>(result.kind), 0, kFollowKindCount - 1));
    result.time = static_cast<FollowTime>(std::clamp(static_cast<int>(result.time), 0, kFollowTimeCount - 1));
    result.amount = std::clamp(result.amount, 1, kMaxFollowAmount);
    result.repeats = std::clamp(result.repeats, 1, kMaxFollowRepeats);
    result.target = std::clamp(result.target, 0, std::max(columns - 1, 0));
    return result;
}

ClipTransport clampedTransport(const ClipTransport& transport, int columns) {
    ClipTransport result = transport;
    result.target = static_cast<int>(result.target) >= 0 && static_cast<int>(result.target) < kClipTargetCount ? result.target : ClipTarget::Own;
    result.mode = static_cast<TriggerMode>(std::clamp(static_cast<int>(result.mode), 0, kTriggerModeCount - 1));
    result.start = static_cast<StartMode>(std::clamp(static_cast<int>(result.start), 0, kStartModeCount - 1));
    result.quantize = std::clamp(result.quantize, kTransportGridInherit, kQuantizeGridCount - 1);
    result.follow = clampedFollow(result.follow, columns);
    if (result.blend < kClipInherit || result.blend >= BlendModeCount) {
        result.blend = kClipInherit;
    }
    if (result.transition < kClipInherit || result.transition >= TransitionTypeCount) {
        result.transition = kClipInherit;
    }
    if (!std::isfinite(result.transitionSeconds) || result.transitionSeconds < 0.0f) {
        result.transitionSeconds = kClipSecondsInherit;
    } else {
        result.transitionSeconds = std::min(result.transitionSeconds, kMaxLayerTransitionSeconds);
    }
    return result;
}

std::uint64_t followRandom(std::uint32_t seed, int layer, long long step) {
    const std::uint64_t key = (static_cast<std::uint64_t>(seed) << 32) ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(layer)) << 16) ^ static_cast<std::uint64_t>(step);
    return mix(mix(key));
}

int chooseFollowTarget(const int* cells, int columns, int from, const FollowAction& action, std::uint64_t random, std::uint32_t* bag) {
    if (cells == nullptr || columns <= 0) {
        return -1;
    }
    auto filled = [&](int column) { return column >= 0 && column < columns && cells[column] >= 0; };
    int count = 0;
    int first = -1;
    int last = -1;
    for (int c = 0; c < columns; ++c) {
        if (filled(c)) {
            ++count;
            first = first < 0 ? c : first;
            last = c;
        }
    }
    if (count == 0) {
        return -1;
    }
    auto step = [&](int start, int direction) {
        for (int i = 1; i <= columns; ++i) {
            const int column = ((start + direction * i) % columns + columns) % columns;
            if (filled(column)) {
                return column;
            }
        }
        return -1;
    };
    switch (action.kind) {
    case FollowKind::Next:
        return step(from, 1);
    case FollowKind::Previous:
        return step(from, -1);
    case FollowKind::First:
        return first;
    case FollowKind::Last:
        return last;
    case FollowKind::Target: {
        const int target = std::clamp(action.target, 0, columns - 1);
        return filled(target) ? target : step(target, 1);
    }
    case FollowKind::Random: {
        const bool others = count > 1 && filled(from);
        const int pool = others ? count - 1 : count;
        int pick = static_cast<int>(random % static_cast<std::uint64_t>(pool));
        for (int c = 0; c < columns; ++c) {
            if (!filled(c) || (others && c == from)) {
                continue;
            }
            if (pick == 0) {
                return c;
            }
            --pick;
        }
        return -1;
    }
    case FollowKind::Bag: {
        std::uint32_t used = bag != nullptr ? *bag : 0u;
        if (filled(from) && from < 32) {
            used |= 1u << from;
        }
        const auto candidate = [&](int c) { return filled(c) && c < 32 && (used & (1u << c)) == 0 && c != from; };
        int pool = 0;
        for (int c = 0; c < columns; ++c) {
            pool += candidate(c) ? 1 : 0;
        }
        if (pool == 0) {
            used = filled(from) && from < 32 ? 1u << from : 0u;
            for (int c = 0; c < columns; ++c) {
                pool += candidate(c) ? 1 : 0;
            }
        }
        if (pool == 0) {
            if (bag != nullptr) {
                *bag = used;
            }
            return filled(from) ? from : first;
        }
        int pick = static_cast<int>(random % static_cast<std::uint64_t>(pool));
        for (int c = 0; c < columns; ++c) {
            if (!candidate(c)) {
                continue;
            }
            if (pick == 0) {
                if (bag != nullptr) {
                    *bag = used | (1u << c);
                }
                return c;
            }
            --pick;
        }
        return -1;
    }
    default:
        break;
    }
    return -1;
}

int stepClipTarget(const int* cells, int columns, int active, int direction) {
    if (cells == nullptr || columns <= 0 || direction == 0) {
        return -1;
    }
    const bool forward = direction > 0;
    FollowAction action;
    if (active < 0 || active >= columns) {
        action.kind = forward ? FollowKind::First : FollowKind::Last;
    } else {
        action.kind = forward ? FollowKind::Next : FollowKind::Previous;
    }
    const int column = chooseFollowTarget(cells, columns, active, action, 0);
    return column == active ? -1 : column;
}

const char* clipTargetName(ClipTarget target) {
    switch (target) {
    case ClipTarget::Selected:
        return "selected";
    case ClipTarget::FirstFree:
        return "free";
    case ClipTarget::Own:
        break;
    }
    return "own";
}

ClipTarget clipTargetFromName(const std::string& name) {
    if (name == "selected") {
        return ClipTarget::Selected;
    }
    if (name == "free") {
        return ClipTarget::FirstFree;
    }
    return ClipTarget::Own;
}

int clipTargetLayer(ClipTarget target, int own, int selected, const bool* playing, int layers) {
    if (layers <= 0) {
        return own;
    }
    own = std::clamp(own, 0, layers - 1);
    switch (target) {
    case ClipTarget::Selected:
        return selected >= 0 && selected < layers ? selected : own;
    case ClipTarget::FirstFree:
        if (playing == nullptr) {
            return own;
        }
        for (int l = 0; l < layers; ++l) {
            if (!playing[l]) {
                return l;
            }
        }
        return own;
    case ClipTarget::Own:
        break;
    }
    return own;
}

int guestColumn(const int* cells, int columns, int wanted) {
    if (cells == nullptr || columns <= 0) {
        return -1;
    }
    if (wanted >= 0 && wanted < columns && cells[wanted] < 0) {
        return wanted;
    }
    for (int c = 0; c < columns; ++c) {
        if (cells[c] < 0) {
            return c;
        }
    }
    return -1;
}

}
