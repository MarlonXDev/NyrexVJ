#include "core/knob_runner.hpp"

#include "core/composition_shape.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace nvj {

namespace {

std::string macroId(int knob) {
    return "macro/" + std::to_string(knob + 1);
}

}

void KnobRunner::clear(Channel& channel) {
    channel.hasWritten = false;
    channel.overridden = false;
    channel.status = KnobStatus::Idle;
}

bool KnobRunner::drive(Channel& channel, const std::string& target, float wanted, bool toggle, KnobHost& host) {
    if (toggle) {
        wanted = wanted >= 0.5f ? 1.0f : 0.0f;
    }
    float current = 0.0f;
    const bool haveCurrent = host.read(target, current);
    if (channel.overridden) {
        channel.status = KnobStatus::Overridden;
        return false;
    }
    if (channel.hasWritten && haveCurrent && std::fabs(current - channel.lastRead) > kOverrideTolerance) {
        channel.overridden = true;
        channel.status = KnobStatus::Overridden;
        ++overrides_;
        return false;
    }
    channel.status = KnobStatus::Following;
    if (channel.hasWritten && std::fabs(wanted - channel.lastWanted) <= kWriteTolerance) {
        return false;
    }
    if (!host.write(target, wanted)) {
        return false;
    }
    float after = wanted;
    if (!host.read(target, after)) {
        after = wanted;
    }
    channel.hasWritten = true;
    channel.lastWanted = wanted;
    channel.lastRead = after;
    ++writes_;
    return true;
}

void KnobRunner::idle() {
    if (lastDeck_ < 0) {
        return;
    }
    for (Runtime& runtime : runtime_) {
        runtime = Runtime{};
    }
    lastKnobs_ = KnobSet{};
    lastDeck_ = -1;
}

void KnobRunner::follow(const KnobSet& knobs, const std::vector<int>& decks) {
    if (lastDeck_ < 0) {
        return;
    }
    lastDeck_ = movedIndex(decks, lastDeck_);
    for (size_t i = 0; i < runtime_.size(); ++i) {
        const std::vector<KnobBinding>& bindings = knobs[i].bindings;
        std::vector<Channel>& channels = runtime_[i].bindings;
        for (size_t b = 0; b < bindings.size() && b < channels.size(); ++b) {
            channels[b].target = bindings[b].target;
        }
    }
    lastKnobs_ = knobs;
    cached_ = false;
}

void KnobRunner::update(const KnobSet& knobs, int activeDeck, bool allowed, KnobHost& host) {
    if (!allowed) {
        for (Runtime& runtime : runtime_) {
            clear(runtime.source);
            runtime.source.status = KnobStatus::Paused;
            for (Channel& channel : runtime.bindings) {
                clear(channel);
                channel.status = KnobStatus::Paused;
            }
        }
        return;
    }
    if (lastDeck_ != activeDeck || !(knobs == lastKnobs_)) {
        releaseAll();
        lastKnobs_ = knobs;
        lastDeck_ = activeDeck;
        cached_ = false;
    }
    if (!cached_) {
        reach_ = knobReach(knobs);
        order_.clear();
        for (const int i : knobOrder(knobs, reach_)) {
            if (!knobIsDefault(knobs[static_cast<size_t>(i)])) {
                order_.push_back(i);
            }
        }
        cached_ = true;
    }
    const KnobReach& reach = reach_;
    const std::vector<int>& order = order_;

    std::unordered_map<std::string, int> claimed;
    std::array<std::vector<KnobStatus>, kKnobCount> blocked;
    std::array<std::vector<char>, kKnobCount> toggles;
    std::array<KnobStatus, kKnobCount> sourceBlocked{};
    for (int i = 0; i < kKnobCount; ++i) {
        const Knob& knob = knobs[static_cast<size_t>(i)];
        blocked[static_cast<size_t>(i)].assign(knob.bindings.size(), KnobStatus::Idle);
        toggles[static_cast<size_t>(i)].assign(knob.bindings.size(), 0);
        sourceBlocked[static_cast<size_t>(i)] = KnobStatus::Idle;
        if (!scopeActive(knob, activeDeck)) {
            continue;
        }
        if (knob.source != BandOff) {
            const int from = sourceMacroIndex(knob.source);
            if (from >= 0 && reachLoops(reach, from, i)) {
                sourceBlocked[static_cast<size_t>(i)] = KnobStatus::Loop;
            } else if (!claimed.emplace(macroId(i), i).second) {
                sourceBlocked[static_cast<size_t>(i)] = KnobStatus::Taken;
            }
        }
        for (size_t b = 0; b < knob.bindings.size(); ++b) {
            const KnobBinding& binding = knob.bindings[b];
            KnobStatus& status = blocked[static_cast<size_t>(i)][b];
            if (binding.target.empty()) {
                continue;
            }
            if (!scopeAllowsTarget(knob.scope, knob.scopeIndex, binding.target)) {
                status = KnobStatus::OutOfScope;
                continue;
            }
            const int to = macroIndexOfTarget(binding.target);
            if (to >= 0 && reachLoops(reach, i, to)) {
                status = KnobStatus::Loop;
                continue;
            }
            bool toggle = false;
            if (!host.usable(binding.target, toggle)) {
                status = KnobStatus::Unusable;
                continue;
            }
            toggles[static_cast<size_t>(i)][b] = toggle ? 1 : 0;
            if (!claimed.emplace(binding.target, i).second) {
                status = KnobStatus::Taken;
            }
        }
    }

    for (const int i : order) {
        const Knob& knob = knobs[static_cast<size_t>(i)];
        Runtime& runtime = runtime_[static_cast<size_t>(i)];
        const size_t count = knob.bindings.size();
        if (runtime.bindings.size() != count) {
            runtime.bindings.resize(count);
        }
        if (!scopeActive(knob, activeDeck)) {
            clear(runtime.source);
            runtime.source.status = KnobStatus::Inactive;
            for (Channel& channel : runtime.bindings) {
                clear(channel);
                channel.status = KnobStatus::Inactive;
            }
            continue;
        }
        const std::string id = macroId(i);
        if (knob.source != BandOff && sourceBlocked[static_cast<size_t>(i)] == KnobStatus::Idle) {
            if (runtime.source.target != id) {
                clear(runtime.source);
                runtime.source.target = id;
            }
            const float wanted = std::clamp(host.source(knob.source), 0.0f, 1.0f);
            drive(runtime.source, id, std::isfinite(wanted) ? wanted : 0.0f, false, host);
        } else {
            clear(runtime.source);
            runtime.source.target.clear();
            runtime.source.status = knob.source != BandOff ? sourceBlocked[static_cast<size_t>(i)] : KnobStatus::Idle;
        }
        float value = 0.0f;
        host.read(id, value);
        value = std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
        const float x = knobInput(knob, value);
        runtime.input = x;
        for (size_t b = 0; b < count; ++b) {
            const KnobBinding& binding = knob.bindings[b];
            Channel& channel = runtime.bindings[b];
            if (channel.target != binding.target) {
                clear(channel);
                channel.target = binding.target;
            }
            const KnobStatus block = blocked[static_cast<size_t>(i)][b];
            if (binding.target.empty()) {
                channel.status = KnobStatus::Idle;
                continue;
            }
            if (block != KnobStatus::Idle) {
                clear(channel);
                channel.status = block;
                continue;
            }
            if (host.heldElsewhere(binding.target)) {
                clear(channel);
                channel.status = KnobStatus::Held;
                continue;
            }
            drive(channel, binding.target, bindingValue(binding, x), toggles[static_cast<size_t>(i)][b] != 0, host);
        }
    }
}

KnobStatus KnobRunner::bindingStatus(int knob, size_t binding) const {
    if (knob < 0 || knob >= kKnobCount) {
        return KnobStatus::Idle;
    }
    const Runtime& runtime = runtime_[static_cast<size_t>(knob)];
    return binding < runtime.bindings.size() ? runtime.bindings[binding].status : KnobStatus::Idle;
}

KnobStatus KnobRunner::sourceStatus(int knob) const {
    if (knob < 0 || knob >= kKnobCount) {
        return KnobStatus::Idle;
    }
    return runtime_[static_cast<size_t>(knob)].source.status;
}

float KnobRunner::lastInput(int knob) const {
    if (knob < 0 || knob >= kKnobCount) {
        return 0.0f;
    }
    return runtime_[static_cast<size_t>(knob)].input;
}

bool KnobRunner::knobOverridden(int knob) const {
    if (knob < 0 || knob >= kKnobCount) {
        return false;
    }
    const Runtime& runtime = runtime_[static_cast<size_t>(knob)];
    if (runtime.source.overridden) {
        return true;
    }
    return std::any_of(runtime.bindings.begin(), runtime.bindings.end(), [](const Channel& channel) { return channel.overridden; });
}

size_t KnobRunner::overriddenCount() const {
    size_t total = 0;
    for (const Runtime& runtime : runtime_) {
        total += runtime.source.overridden ? 1 : 0;
        for (const Channel& channel : runtime.bindings) {
            total += channel.overridden ? 1 : 0;
        }
    }
    return total;
}

void KnobRunner::release(int knob) {
    if (knob < 0 || knob >= kKnobCount) {
        return;
    }
    Runtime& runtime = runtime_[static_cast<size_t>(knob)];
    clear(runtime.source);
    for (Channel& channel : runtime.bindings) {
        clear(channel);
    }
}

void KnobRunner::releaseAll() {
    for (int i = 0; i < kKnobCount; ++i) {
        release(i);
    }
}

}
