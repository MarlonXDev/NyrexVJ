#pragma once

#include <algorithm>

namespace nvj::uiscale {

constexpr float kSmallestUser = 0.7f;
constexpr float kLargestUser = 2.5f;
constexpr float kSmallestDisplay = 0.75f;
constexpr float kLargestDisplay = 4.0f;
constexpr float kLargestTotal = 4.0f;

struct Applied {
    float user = 1.0f;
    float display = 1.0f;
    float total = 1.0f;
    bool limited = false;
};

inline Applied apply(float user, float display) {
    Applied applied;
    applied.display = std::clamp(display, kSmallestDisplay, kLargestDisplay);
    const float wanted = std::clamp(user, kSmallestUser, kLargestUser);
    const float allowed = std::max(kLargestTotal / applied.display, kSmallestUser);
    applied.user = std::min(wanted, allowed);
    applied.limited = applied.user < wanted - 0.0001f;
    applied.total = applied.user * applied.display;
    return applied;
}

}
