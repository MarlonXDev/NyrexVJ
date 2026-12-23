#include "control/event_runner.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nvj {

namespace {

constexpr float kEqualTolerance = 0.001f;

bool compareValues(CompareOp op, float value, float constant) {
    switch (op) {
    case CompareOp::Greater:
        return value > constant;
    case CompareOp::GreaterEqual:
        return value >= constant;
    case CompareOp::Less:
        return value < constant;
    case CompareOp::LessEqual:
        return value <= constant;
    case CompareOp::Equal:
        return std::fabs(value - constant) <= kEqualTolerance;
    case CompareOp::NotEqual:
        return std::fabs(value - constant) > kEqualTolerance;
    }
    return false;
}

bool combineLevels(LogicOp op, bool a, bool b) {
    switch (op) {
    case LogicOp::And:
        return a && b;
    case LogicOp::Or:
        return a || b;
    case LogicOp::Xor:
        return a != b;
    case LogicOp::Not:
        return !a;
    }
    return false;
}

int positiveModulo(long long value, int modulus) {
    const long long result = value % modulus;
    return static_cast<int>(result < 0 ? result + modulus : result);
}

}

const char* eventModeName(EventMode mode) {
    switch (mode) {
    case EventMode::DryRun:
        return "dry";
    case EventMode::Live:
        return "live";
    default:
        return "off";
    }
}

EventMode eventModeFromName(const std::string& name) {
    if (name == "dry") {
        return EventMode::DryRun;
    }
    if (name == "live") {
        return EventMode::Live;
    }
    return EventMode::Off;
}

const EventNodeStats& EventRunner::stats(size_t node) const {
    static const EventNodeStats empty;
    return node < stats_.size() ? stats_[node] : empty;
}

EventState EventRunner::state() const {
    if (mode_ == EventMode::Off) {
        return EventState::Off;
    }
    if (!plan_.valid()) {
        return EventState::Invalid;
    }
    if (tripped_) {
        return EventState::Tripped;
    }
    if (paused_) {
        return EventState::Paused;
    }
    return mode_ == EventMode::DryRun ? EventState::DryRun : EventState::Live;
}

void EventRunner::resetRuntime() {
    for (NodeRuntime& runtime : runtime_) {
        runtime = NodeRuntime();
    }
    for (EventNodeStats& stats : stats_) {
        stats = EventNodeStats();
    }
    for (std::vector<Pulse>& pulses : out_) {
        pulses.clear();
    }
    queue_.clear();
    clearWrites();
    actions_.clear();
    lastWritten_.clear();
    overridden_.clear();
    tripped_ = false;
    paused_ = false;
    haveClock_ = false;
    lastDay_ = -1.0;
    stormTime_ = 0.0;
    stormFlag_ = false;
    bucket_ = kEventBucketBurst;
}

void EventRunner::setGraph(const EventGraph& graph) {
    const bool wasArmed = mode_ != EventMode::Off && plan_.valid() && haveClock_;
    graph_ = graph;
    plan_ = compileEventGraph(graph_);
    watchers_.assign(controlTargets().size(), std::vector<size_t>());
    slot_.assign(controlTargets().size() * 3, -1);
    writes_.clear();
    if (plan_.valid()) {
        for (size_t i = 0; i < graph_.nodes.size(); ++i) {
            const EventNode& node = graph_.nodes[i];
            if (node.type == EventNodeType::Event && node.kind == EventKind::Target && plan_.targets[i] >= 0) {
                watchers_[static_cast<size_t>(plan_.targets[i])].push_back(i);
            }
        }
    }
    runtime_.assign(graph_.nodes.size(), NodeRuntime());
    stats_.assign(graph_.nodes.size(), EventNodeStats());
    out_.assign(graph_.nodes.size(), std::vector<Pulse>());
    counters_ = EventCounters();
    resetRuntime();
    startPending_ = mode_ != EventMode::Off && plan_.valid() && !wasArmed;
}

void EventRunner::applyLayout(const EventGraph& graph) {
    if (!eventGraphLogicEqual(graph, graph_)) {
        return;
    }
    for (size_t i = 0; i < graph_.nodes.size(); ++i) {
        graph_.nodes[i].x = graph.nodes[i].x;
        graph_.nodes[i].y = graph.nodes[i].y;
        graph_.nodes[i].placed = graph.nodes[i].placed;
    }
    graph_.comments = graph.comments;
}

void EventRunner::setMode(EventMode mode) {
    if (mode == mode_) {
        return;
    }
    mode_ = mode;
    counters_ = EventCounters();
    resetRuntime();
    startPending_ = mode_ != EventMode::Off && plan_.valid();
    trace(mode_ == EventMode::Off ? TraceKind::Stopped : TraceKind::Armed, 0, mode_ == EventMode::Live ? 1.0f : 0.0f);
}

void EventRunner::rearm() {
    if (mode_ == EventMode::Off) {
        return;
    }
    resetRuntime();
    startPending_ = plan_.valid();
    trace(TraceKind::Armed, 0, mode_ == EventMode::Live ? 1.0f : 0.0f);
}

void EventRunner::release(int target) {
    overridden_.erase(target);
    lastWritten_.erase(target);
}

void EventRunner::releaseAll() {
    overridden_.clear();
    lastWritten_.clear();
}

void EventRunner::trace(TraceKind kind, int node, float value) {
    TraceEntry entry;
    entry.time = wall_;
    entry.kind = kind;
    entry.node = node;
    entry.value = value;
    trace_.push_back(entry);
    while (trace_.size() > kEventMaxTrace) {
        trace_.pop_front();
    }
}

void EventRunner::clearWrites() {
    for (const NotedWrite& write : writes_) {
        slot_[static_cast<size_t>(write.target) * 3 + static_cast<size_t>(write.source)] = -1;
    }
    writes_.clear();
    notesThisFrame_ = 0;
}

void EventRunner::discardInput() {
    clearWrites();
    actions_.clear();
    stormFlag_ = false;
}

void EventRunner::noteWrite(int target, float value, WriteSource source) {
    if (mode_ == EventMode::Off || tripped_ || paused_ || !plan_.valid() || !std::isfinite(value)) {
        return;
    }
    if (target < 0 || static_cast<size_t>(target) >= watchers_.size() || watchers_[static_cast<size_t>(target)].empty()) {
        return;
    }
    if (source == WriteSource::Script) {
        ++counters_.ownIgnored;
        return;
    }
    if (++notesThisFrame_ > kEventMaxNotedWrites) {
        ++counters_.droppedWrites;
        stormFlag_ = true;
    }
    int& slot = slot_[static_cast<size_t>(target) * 3 + static_cast<size_t>(source)];
    if (slot >= 0) {
        writes_[static_cast<size_t>(slot)].value = value;
        ++counters_.throttled;
        return;
    }
    slot = static_cast<int>(writes_.size());
    NotedWrite write;
    write.target = target;
    write.value = value;
    write.source = source;
    writes_.push_back(write);
}

bool EventRunner::takeToken() {
    if (bucket_ >= 1.0) {
        bucket_ -= 1.0;
        return true;
    }
    return false;
}

void EventRunner::bump(size_t node, float value) {
    EventNodeStats& stats = stats_[node];
    ++stats.pulses;
    stats.lastValue = value;
    stats.lastTime = wall_;
}

void EventRunner::push(size_t node, float value) {
    if (pulsesThisFrame_ >= kEventMaxPulsesPerFrame) {
        ++counters_.droppedBudget;
        stormFlag_ = true;
        return;
    }
    ++pulsesThisFrame_;
    ++counters_.pulses;
    out_[node].push_back(Pulse{value});
    bump(node, value);
}

void EventRunner::emitEvent(size_t node, float value) {
    if (graph_.nodes[node].bypass) {
        return;
    }
    if (!takeToken()) {
        ++counters_.droppedRate;
        stormFlag_ = true;
        return;
    }
    runtime_[node].lastEmit = wall_;
    runtime_[node].level = value >= 0.5f;
    ++counters_.eventPulses;
    trace(TraceKind::Pulse, graph_.nodes[node].id, value);
    push(node, value);
}

void EventRunner::fireKind(EventKind kind, float value) {
    for (size_t i = 0; i < graph_.nodes.size(); ++i) {
        const EventNode& node = graph_.nodes[i];
        if (node.type != EventNodeType::Event || node.kind != kind) {
            continue;
        }
        if (kind != EventKind::Start && wall_ - runtime_[i].lastEmit < static_cast<double>(node.interval)) {
            ++counters_.throttled;
            continue;
        }
        emitEvent(i, value);
    }
}

void EventRunner::clearQueue(TraceKind reason) {
    if (queue_.empty()) {
        return;
    }
    counters_.cancelledDelays += queue_.size();
    trace(reason, 0, static_cast<float>(queue_.size()));
    queue_.clear();
}

void EventRunner::detectClock(const EventFrame& frame) {
    if (!haveClock_) {
        haveClock_ = true;
        lastBeat_ = frame.beat;
        lastTimecode_ = frame.timecodeSeconds;
        lastTimecodeValid_ = frame.timecodeValid;
        lastJumps_ = frame.clockJumps;
        if (startPending_) {
            startPending_ = false;
            fireKind(EventKind::Start, 1.0f);
        }
        detectSound(frame);
        return;
    }
    bool seek = false;
    if (frame.clockJumps != lastJumps_) {
        lastJumps_ = frame.clockJumps;
        seek = true;
    }
    if (frame.timecodeValid && !lastTimecodeValid_) {
        fireKind(EventKind::TimecodeFound, 1.0f);
    }
    if (!frame.timecodeValid && lastTimecodeValid_) {
        fireKind(EventKind::TimecodeLost, 0.0f);
    }
    if (frame.timecodeValid && lastTimecodeValid_) {
        const double step = frame.timecodeSeconds - lastTimecode_;
        if (step < -0.001 || step > kEventSeekStep) {
            seek = true;
        }
    }
    lastTimecode_ = frame.timecodeSeconds;
    lastTimecodeValid_ = frame.timecodeValid;
    if (frame.running) {
        const double step = frame.beat - lastBeat_;
        if (step > 0.0 && step <= kEventMaxBeatStep) {
            const long long first = static_cast<long long>(std::floor(lastBeat_)) + 1;
            const long long last = static_cast<long long>(std::floor(frame.beat));
            for (long long index = first; index <= last; ++index) {
                fireKind(EventKind::Beat, 1.0f);
                if (positiveModulo(index, beatsPerBar_) == 0) {
                    fireKind(EventKind::Bar, 1.0f);
                }
            }
        } else if (step < 0.0 || step > kEventMaxBeatStep) {
            trace(TraceKind::Rebased, 0, static_cast<float>(step));
        }
    }
    lastBeat_ = frame.beat;
    if (seek) {
        ++counters_.seeks;
        trace(TraceKind::Seek, 0, 1.0f);
        clearQueue(TraceKind::QueueCleared);
        fireKind(EventKind::Seek, 1.0f);
    }
    detectSound(frame);
}

void EventRunner::detectSound(const EventFrame& frame) {
    if (frame.audioBeat) {
        fireKind(EventKind::AudioBeat, 1.0f);
    }
    if (frame.snare) {
        fireKind(EventKind::Snare, 1.0f);
    }
    if (frame.hiHat) {
        fireKind(EventKind::HiHat, 1.0f);
    }
    if (frame.buildUp) {
        fireKind(EventKind::BuildUp, 1.0f);
    }
    if (frame.breakdown) {
        fireKind(EventKind::Breakdown, 1.0f);
    }
    if (frame.drop) {
        fireKind(EventKind::Drop, 1.0f);
    }
}

void EventRunner::detectClockTime(const EventFrame& frame) {
    constexpr double kDay = 86400.0;
    const double before = std::exchange(lastDay_, frame.daySeconds);
    if (before < 0.0 || frame.daySeconds < 0.0) {
        return;
    }
    double step = frame.daySeconds - before;
    step += step < -kDay / 2.0 ? kDay : 0.0;
    if (step <= 0.0 || step > kEventClockGap) {
        return;
    }
    for (size_t i = 0; i < graph_.nodes.size(); ++i) {
        const EventNode& node = graph_.nodes[i];
        if (node.type != EventNodeType::Event || node.kind != EventKind::ClockTime) {
            continue;
        }
        double ahead = static_cast<double>(node.clock) * 60.0 - before;
        ahead += ahead <= 0.0 ? kDay : 0.0;
        if (ahead <= step && wall_ - runtime_[i].lastEmit >= kEventClockGap) {
            emitEvent(i, 1.0f);
        }
    }
}

void EventRunner::detectTimers(const EventFrame& frame) {
    for (size_t i = 0; i < graph_.nodes.size(); ++i) {
        const EventNode& node = graph_.nodes[i];
        NodeRuntime& runtime = runtime_[i];
        if (node.type != EventNodeType::Event || !eventKindHasSpan(node.kind)) {
            continue;
        }
        if (node.kind == EventKind::Interval) {
            runtime.since += std::clamp(frame.dt, 0.0, 60.0);
            const double period = static_cast<double>(std::max(node.span, kEventMinSpan)) * 60.0;
            if (runtime.since >= period) {
                runtime.since = std::fmod(runtime.since, period);
                emitEvent(i, 1.0f);
            }
            continue;
        }
        const bool quiet = frame.silentSeconds >= static_cast<double>(node.span);
        const bool changed = runtime.initialized && quiet != runtime.quiet;
        runtime.initialized = true;
        runtime.quiet = quiet;
        if (changed && quiet == (node.kind == EventKind::Silence)) {
            emitEvent(i, 1.0f);
        }
    }
}

void EventRunner::detectSignals(const EventFrame& frame) {
    for (const EventSignal& signal : frame.signals) {
        for (size_t i = 0; i < graph_.nodes.size(); ++i) {
            const EventNode& node = graph_.nodes[i];
            if (node.type == EventNodeType::Event && node.kind == signal.kind && (!eventKindHasInput(node.kind) || node.input.empty() || node.input == signal.input)) {
                emitEvent(i, 1.0f);
            }
        }
    }
}

void EventRunner::releaseDelays(const EventFrame& frame) {
    if (queue_.empty()) {
        return;
    }
    size_t keep = 0;
    for (size_t i = 0; i < queue_.size(); ++i) {
        const Queued entry = queue_[i];
        const EventNode& node = graph_.nodes[entry.node];
        const double now = node.unit == DelayUnit::Seconds ? frame.time : frame.beat;
        if (now >= entry.due) {
            push(entry.node, entry.value);
        } else {
            queue_[keep++] = entry;
        }
    }
    queue_.resize(keep);
}

void EventRunner::propagate(const EventFrame& frame) {
    for (const int order : plan_.order) {
        const size_t index = static_cast<size_t>(order);
        const EventNode& node = graph_.nodes[index];
        NodeRuntime& runtime = runtime_[index];
        const std::array<int, 2>& inputs = plan_.inputs[index];
        const auto pulsesOf = [&](int slot) -> const std::vector<Pulse>& {
            static const std::vector<Pulse> none;
            const int source = inputs[static_cast<size_t>(slot)];
            return source < 0 ? none : out_[static_cast<size_t>(source)];
        };
        const auto levelOf = [&](int slot) {
            const int source = inputs[static_cast<size_t>(slot)];
            return source >= 0 && runtime_[static_cast<size_t>(source)].level;
        };
        switch (node.type) {
        case EventNodeType::Event:
            break;
        case EventNodeType::Compare:
            for (const Pulse& pulse : pulsesOf(0)) {
                const bool result = compareValues(node.compare, pulse.value, node.constant);
                runtime.level = result;
                if (result) {
                    push(index, pulse.value);
                }
            }
            break;
        case EventNodeType::Condition: {
            const bool combined = combineLevels(node.logic, levelOf(0), node.logic == LogicOp::Not ? false : levelOf(1));
            if (!runtime.initialized) {
                runtime.initialized = true;
                runtime.level = combined;
            } else if (combined != runtime.level) {
                runtime.level = combined;
                push(index, combined ? 1.0f : 0.0f);
            }
            break;
        }
        case EventNodeType::Delay:
            for (const Pulse& pulse : pulsesOf(0)) {
                if (node.amount <= 0.0f) {
                    push(index, pulse.value);
                    continue;
                }
                if (queue_.size() >= kEventMaxQueue) {
                    ++counters_.droppedQueue;
                    stormFlag_ = true;
                    trace(TraceKind::QueueFull, node.id, pulse.value);
                    continue;
                }
                Queued entry;
                entry.node = index;
                entry.value = pulse.value;
                entry.due = (node.unit == DelayUnit::Seconds ? frame.time : frame.beat) + static_cast<double>(node.amount);
                queue_.push_back(entry);
            }
            break;
        case EventNodeType::Gate:
            for (const Pulse& pulse : pulsesOf(0)) {
                if (levelOf(1) != node.invert) {
                    push(index, pulse.value);
                } else {
                    ++counters_.gateBlocked;
                }
            }
            break;
        case EventNodeType::State: {
            for (size_t step = 0; step < pulsesOf(0).size(); ++step) {
                switch (node.mode) {
                case StateMode::Latch:
                    if (!runtime.level) {
                        runtime.level = true;
                        push(index, 1.0f);
                    }
                    break;
                case StateMode::Toggle:
                    runtime.level = !runtime.level;
                    push(index, runtime.level ? 1.0f : 0.0f);
                    break;
                case StateMode::Counter:
                    ++runtime.count;
                    if (runtime.count >= node.count) {
                        runtime.count = 0;
                        push(index, 1.0f);
                    }
                    runtime.level = runtime.count != 0;
                    break;
                }
            }
            for (size_t step = 0; step < pulsesOf(1).size(); ++step) {
                if (node.mode == StateMode::Counter) {
                    runtime.count = 0;
                    runtime.level = false;
                } else if (runtime.level) {
                    runtime.level = false;
                    push(index, 0.0f);
                }
            }
            stats_[index].count = runtime.count;
            break;
        }
        case EventNodeType::Action:
            if (node.bypass) {
                break;
            }
            for (const Pulse& pulse : pulsesOf(0)) {
                const bool on = pulse.value >= 0.5f;
                if ((node.when == ActionWhen::On && !on) || (node.when == ActionWhen::Off && on)) {
                    continue;
                }
                bump(index, pulse.value);
                ActionRequest request;
                request.node = index;
                request.value = pulse.value;
                actions_.push_back(request);
            }
            break;
        }
    }
    for (size_t i = 0; i < runtime_.size(); ++i) {
        stats_[i].level = runtime_[i].level;
    }
}

void EventRunner::apply(const ActionRequest& request, EventHost& host) {
    const EventNode& node = graph_.nodes[request.node];
    if (node.action == ActionMode::Url) {
        if (mode_ == EventMode::DryRun) {
            ++counters_.actionsDry;
            trace(TraceKind::ActionDry, node.id, 1.0f);
            return;
        }
        if (validActionUrl(node.target) && host.callUrl(node.target)) {
            ++counters_.actionsWritten;
            trace(TraceKind::ActionWritten, node.id, 1.0f);
        }
        return;
    }
    const int target = plan_.targets[request.node];
    if (target < 0) {
        return;
    }
    const ControlTarget& info = controlTargets()[static_cast<size_t>(target)];
    if (info.kind == ControlKind::Trigger) {
        if (mode_ == EventMode::DryRun) {
            ++counters_.actionsDry;
            trace(TraceKind::ActionDry, node.id, 1.0f);
            return;
        }
        host.write(target, 1.0f);
        ++counters_.actionsWritten;
        trace(TraceKind::ActionWritten, node.id, 1.0f);
        return;
    }
    float current = 0.0f;
    const bool haveCurrent = host.read(target, current);
    float wanted = 0.0f;
    switch (node.action) {
    case ActionMode::Value:
        wanted = node.value;
        break;
    case ActionMode::Pulse:
        wanted = std::clamp(request.value, 0.0f, 1.0f);
        break;
    case ActionMode::Toggle:
        wanted = current >= 0.5f ? 0.0f : 1.0f;
        break;
    case ActionMode::Url:
        return;
    }
    if (info.kind == ControlKind::Toggle) {
        wanted = wanted >= 0.5f ? 1.0f : 0.0f;
    }
    if (host.timelineHolds(target)) {
        ++counters_.blockedTimeline;
        trace(TraceKind::BlockedTimeline, node.id, wanted);
        return;
    }
    const float handTolerance = info.kind == ControlKind::Toggle ? 0.5f : kEventHandTolerance;
    if (mode_ == EventMode::Live) {
        const auto written = lastWritten_.find(target);
        if (overridden_.count(target) > 0) {
            ++counters_.blockedHand;
            trace(TraceKind::BlockedHand, node.id, wanted);
            return;
        }
        if (written != lastWritten_.end() && haveCurrent && std::fabs(current - written->second) > handTolerance) {
            overridden_.insert(target);
            ++counters_.blockedHand;
            trace(TraceKind::BlockedHand, node.id, wanted);
            return;
        }
    }
    if (haveCurrent && std::fabs(current - wanted) <= kEventWriteTolerance) {
        ++counters_.redundant;
        if (mode_ == EventMode::Live) {
            lastWritten_[target] = current;
        }
        trace(TraceKind::Redundant, node.id, wanted);
        return;
    }
    if (mode_ == EventMode::DryRun) {
        ++counters_.actionsDry;
        trace(TraceKind::ActionDry, node.id, wanted);
        return;
    }
    host.write(target, wanted);
    float after = wanted;
    if (!host.read(target, after)) {
        after = wanted;
    }
    lastWritten_[target] = after;
    ++counters_.actionsWritten;
    trace(TraceKind::ActionWritten, node.id, wanted);
}

void EventRunner::runActions(EventHost& host) {
    size_t written = 0;
    size_t processed = 0;
    bool limited = false;
    for (const ActionRequest& request : actions_) {
        if (written >= kEventMaxActionsPerFrame || processed >= kEventMaxActionRequests) {
            ++counters_.droppedActions;
            stormFlag_ = true;
            if (!limited) {
                limited = true;
                trace(TraceKind::ActionLimit, graph_.nodes[request.node].id, static_cast<float>(actions_.size()));
            }
            continue;
        }
        ++processed;
        const unsigned long long before = counters_.actionsWritten + counters_.actionsDry;
        apply(request, host);
        if (counters_.actionsWritten + counters_.actionsDry != before) {
            ++written;
        }
    }
    actions_.clear();
}

void EventRunner::update(const EventFrame& frame, EventHost& host) {
    ++counters_.frames;
    if (mode_ == EventMode::Off) {
        discardInput();
        return;
    }
    if (!frame.allowed) {
        discardInput();
        paused_ = true;
        haveClock_ = false;
        ++counters_.pausedFrames;
        clearQueue(TraceKind::QueueCleared);
        return;
    }
    if (paused_) {
        paused_ = false;
        haveClock_ = false;
    }
    if (!plan_.valid() || tripped_) {
        discardInput();
        return;
    }
    const double dt = std::clamp(frame.dt, 0.0, 0.5);
    wall_ += dt;
    bucket_ = std::min(kEventBucketBurst, bucket_ + kEventBucketRate * dt);
    pulsesThisFrame_ = 0;
    beatsPerBar_ = std::max(frame.beatsPerBar, 1);
    for (std::vector<Pulse>& pulses : out_) {
        pulses.clear();
    }
    actions_.clear();

    detectClock(frame);
    detectClockTime(frame);
    detectTimers(frame);
    detectSignals(frame);

    for (const NotedWrite& write : writes_) {
        for (const size_t watcher : watchers_[static_cast<size_t>(write.target)]) {
            const EventNode& node = graph_.nodes[watcher];
            if (node.source == EventSource::Hand && write.source != WriteSource::Hand) {
                continue;
            }
            if (node.source == EventSource::Timeline && write.source != WriteSource::Timeline) {
                continue;
            }
            NodeRuntime& runtime = runtime_[watcher];
            if (runtime.pendingValid) {
                ++counters_.throttled;
            }
            runtime.pendingValid = true;
            runtime.pendingValue = write.value;
        }
    }
    clearWrites();
    for (size_t i = 0; i < graph_.nodes.size(); ++i) {
        const EventNode& node = graph_.nodes[i];
        NodeRuntime& runtime = runtime_[i];
        if (node.type == EventNodeType::Event && node.kind == EventKind::Target && runtime.pendingValid && wall_ - runtime.lastEmit >= static_cast<double>(node.interval)) {
            runtime.pendingValid = false;
            emitEvent(i, runtime.pendingValue);
        }
    }

    releaseDelays(frame);
    propagate(frame);
    runActions(host);

    if (stormFlag_) {
        stormTime_ += dt;
        if (stormTime_ >= kEventStormSeconds) {
            tripped_ = true;
            ++counters_.trips;
            trace(TraceKind::Tripped, 0, static_cast<float>(stormTime_));
            clearQueue(TraceKind::QueueCleared);
            clearWrites();
            actions_.clear();
        }
    } else {
        stormTime_ = std::max(0.0, stormTime_ - dt * kEventStormDecay);
    }
    stormFlag_ = false;
}

}
