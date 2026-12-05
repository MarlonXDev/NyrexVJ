#pragma once

#include <algorithm>
#include <vector>

namespace nvj::windowgeo {

constexpr int kDefaultWidth = 1600;
constexpr int kDefaultHeight = 900;
constexpr int kSmallestWidth = 640;
constexpr int kSmallestHeight = 360;
constexpr int kLargestSide = 16384;
constexpr int kPositionLimit = 30000;
constexpr double kSettleSeconds = 0.3;

struct Rect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

struct Margins {
    int left = 8;
    int top = 40;
    int right = 8;
    int bottom = 8;
};

struct State {
    int width = kDefaultWidth;
    int height = kDefaultHeight;
    bool hasPosition = false;
    int x = 0;
    int y = 0;
    bool maximized = false;
};

inline bool isDefault(const State& state) {
    return state.width == kDefaultWidth && state.height == kDefaultHeight && !state.hasPosition && !state.maximized;
}

inline bool sizeIsDefault(const State& state) {
    return state.width == kDefaultWidth && state.height == kDefaultHeight;
}

inline State scaleDefaultSize(State state, float displayScale) {
    if (!sizeIsDefault(state)) {
        return state;
    }
    const float scale = std::clamp(displayScale, 1.0f, 3.0f);
    state.width = static_cast<int>(static_cast<float>(state.width) * scale + 0.5f);
    state.height = static_cast<int>(static_cast<float>(state.height) * scale + 0.5f);
    return state;
}

inline bool validSize(int width, int height) {
    return width >= kSmallestWidth && width <= kLargestSide && height >= kSmallestHeight && height <= kLargestSide;
}

inline bool validPosition(int x, int y) {
    return x > -kPositionLimit && x < kPositionLimit && y > -kPositionLimit && y < kPositionLimit;
}

inline long long overlapArea(const Rect& a, const Rect& b) {
    const long long left = std::max(a.x, b.x);
    const long long top = std::max(a.y, b.y);
    const long long right = std::min(a.x + a.width, b.x + b.width);
    const long long bottom = std::min(a.y + a.height, b.y + b.height);
    if (right <= left || bottom <= top) {
        return 0;
    }
    return (right - left) * (bottom - top);
}

inline State fit(State state, const std::vector<Rect>& workAreas, const Margins& margins = Margins()) {
    state.width = std::clamp(state.width, 1, kLargestSide);
    state.height = std::clamp(state.height, 1, kLargestSide);
    if (state.hasPosition && !validPosition(state.x, state.y)) {
        state.hasPosition = false;
    }
    if (workAreas.empty()) {
        state.width = std::max(state.width, kSmallestWidth);
        state.height = std::max(state.height, kSmallestHeight);
        return state;
    }
    Rect target = workAreas.front();
    if (state.hasPosition) {
        const Rect window{state.x, state.y, state.width, state.height};
        long long best = 0;
        for (const Rect& area : workAreas) {
            const long long overlap = overlapArea(window, area);
            if (overlap > best) {
                best = overlap;
                target = area;
            }
        }
        if (best == 0) {
            state.hasPosition = false;
        }
    }
    const int usableWidth = std::max(target.width - margins.left - margins.right, 320);
    const int usableHeight = std::max(target.height - margins.top - margins.bottom, 240);
    state.width = std::clamp(state.width, std::min(kSmallestWidth, usableWidth), usableWidth);
    state.height = std::clamp(state.height, std::min(kSmallestHeight, usableHeight), usableHeight);
    if (state.hasPosition) {
        const int lowX = target.x + margins.left;
        const int highX = std::max(lowX, target.x + target.width - margins.right - state.width);
        const int lowY = target.y + margins.top;
        const int highY = std::max(lowY, target.y + target.height - margins.bottom - state.height);
        state.x = std::clamp(state.x, lowX, highX);
        state.y = std::clamp(state.y, lowY, highY);
    }
    return state;
}

class Tracker {
public:
    explicit Tracker(const State& initial) : stable_(initial), maximized_(initial.maximized) {}

    void onSize(int width, int height, double now) {
        if (maximized_ || iconified_ || width <= 0 || height <= 0) {
            return;
        }
        pendingSize_ = true;
        pendingWidth_ = width;
        pendingHeight_ = height;
        pendingSince_ = now;
    }

    void onPosition(int x, int y, double now) {
        if (maximized_ || iconified_ || !validPosition(x, y)) {
            return;
        }
        pendingPosition_ = true;
        pendingX_ = x;
        pendingY_ = y;
        pendingSince_ = now;
    }

    void onMaximize(bool maximized) {
        maximized_ = maximized;
        if (maximized) {
            pendingSize_ = false;
            pendingPosition_ = false;
        }
    }

    void onIconify(bool iconified) {
        iconified_ = iconified;
        if (iconified) {
            pendingSize_ = false;
            pendingPosition_ = false;
        }
    }

    void tick(double now) {
        if ((pendingSize_ || pendingPosition_) && !maximized_ && !iconified_ && now - pendingSince_ >= kSettleSeconds) {
            commit();
        }
    }

    State result() {
        if (!maximized_ && !iconified_) {
            commit();
        }
        State state = stable_;
        state.maximized = maximized_;
        return state;
    }

private:
    void commit() {
        if (pendingSize_ && validSize(pendingWidth_, pendingHeight_)) {
            stable_.width = pendingWidth_;
            stable_.height = pendingHeight_;
        }
        if (pendingPosition_) {
            stable_.hasPosition = true;
            stable_.x = pendingX_;
            stable_.y = pendingY_;
        }
        pendingSize_ = false;
        pendingPosition_ = false;
    }

    State stable_;
    bool maximized_ = false;
    bool iconified_ = false;
    bool pendingSize_ = false;
    bool pendingPosition_ = false;
    int pendingWidth_ = 0;
    int pendingHeight_ = 0;
    int pendingX_ = 0;
    int pendingY_ = 0;
    double pendingSince_ = 0.0;
};

}
