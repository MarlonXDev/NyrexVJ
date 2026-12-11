#include "core/clip_autopilot.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kJumpEpsilon = 1.0e-6;

}

FollowAction resolveFollow(const Layer& layer, int column) {
    if (column < 0 || column >= kColumnCount) {
        return FollowAction{FollowKind::Hold};
    }
    const FollowAction& own = layer.transport[static_cast<size_t>(column)].follow;
    if (own.kind == FollowKind::Hold) {
        return own;
    }
    if (own.active()) {
        return own;
    }
    return layer.autopilot;
}

void AutopilotScheduler::arm(int layer, int column, std::uint32_t triggers, double beat, double clock, long long passes, bool automatic) {
    if (layer < 0 || layer >= kLayerCount) {
        return;
    }
    State& state = state_[static_cast<size_t>(layer)];
    state.armed = true;
    state.finished = false;
    state.waiting = false;
    state.column = column;
    state.triggers = triggers;
    state.startBeat = beat;
    state.startClock = clock;
    state.startPasses = passes;
    state.step = automatic ? state.step + 1 : 0;
    if (!automatic) {
        state.bag = column >= 0 && column < 32 ? 1u << column : 0u;
    }
}

void AutopilotScheduler::disarm(int layer) {
    if (layer < 0 || layer >= kLayerCount) {
        return;
    }
    State& state = state_[static_cast<size_t>(layer)];
    state.armed = false;
    state.finished = false;
    state.waiting = false;
    state.column = -1;
    state.step = 0;
}

void AutopilotScheduler::reset() {
    state_ = {};
}

void AutopilotScheduler::update(double beat, bool beatUsable, double now, const std::array<AutopilotLayer, kLayerCount>& layers, std::vector<AutopilotDue>& due) {
    for (int l = 0; l < kLayerCount; ++l) {
        const AutopilotLayer& view = layers[static_cast<size_t>(l)];
        State& state = state_[static_cast<size_t>(l)];
        if (!view.playing || view.column < 0 || !view.action.active()) {
            state.armed = false;
            state.finished = false;
            state.waiting = false;
            state.column = -1;
            if (!view.playing) {
                state.step = 0;
            }
            continue;
        }
        if (!state.armed || state.column != view.column || state.triggers != view.triggers) {
            arm(l, view.column, view.triggers, beat, view.clock, view.passes, false);
        }
        if (state.finished) {
            continue;
        }
        if (state.waiting) {
            if (now < state.retryAt) {
                continue;
            }
            state.waiting = false;
            state.startBeat = beat;
            state.startClock = view.clock;
            state.startPasses = view.passes;
            ++retried_;
        }
        const FollowAction& action = view.action;
        if (beat - state.startBeat < -kJumpEpsilon) {
            state.startBeat = beat;
            ++rebased_;
        }
        if (view.clock - state.startClock < -kJumpEpsilon) {
            state.startClock = view.clock;
            ++rebased_;
        }
        if (view.passes < state.startPasses) {
            state.startPasses = view.passes;
        }
        bool reached = false;
        switch (action.time) {
        case FollowTime::End:
            reached = view.hasEnd && view.passes - state.startPasses >= action.repeats;
            if (!reached && view.hasEnd && view.lead > 0.0 && view.secondsLeft >= 0.0 && view.passes - state.startPasses >= action.repeats - 1) {
                reached = view.secondsLeft <= view.lead;
            }
            break;
        case FollowTime::Beats:
            reached = beatUsable && std::isfinite(beat) && beat - state.startBeat >= static_cast<double>(action.amount) * static_cast<double>(action.repeats) - std::max(view.leadBeats, 0.0);
            break;
        case FollowTime::Frames:
            reached = view.clock - state.startClock >= static_cast<double>(action.amount) * static_cast<double>(action.repeats) * (view.framePeriod > 0.0 ? view.framePeriod : kDefaultFramePeriod) - std::max(view.lead, 0.0);
            break;
        }
        if (!reached) {
            continue;
        }
        const int target = chooseFollowTarget(view.cells, std::clamp(view.columns, 1, kColumnCount), view.column, action, followRandom(seed_, l, state.step), &state.bag);
        if (target < 0) {
            state.finished = true;
            continue;
        }
        due.push_back({l, target});
        state.waiting = true;
        state.retryAt = now + kAutopilotRetrySeconds;
        ++issued_;
    }
}

}
