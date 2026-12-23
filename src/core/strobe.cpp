#include "core/strobe.hpp"

#include "core/strobe_budget.hpp"

#include <algorithm>
#include <cmath>

namespace nvj::strobe {

namespace {

constexpr float kSlowestPerBeat = 1.0f / 64.0f;
constexpr float kHitRise = 0.2f;
constexpr float kHitLevel = 0.5f;
constexpr double kWindowSeconds = 0.995;
constexpr double kSameFlashSeconds = 0.004;

float chance(long long slot, unsigned salt) {
    std::uint64_t z = static_cast<std::uint64_t>(slot) * 0x9E3779B97F4A7C15ull + static_cast<std::uint64_t>(salt) * 0xBF58476D1CE4E5B9ull;
    z ^= z >> 30;
    z *= 0xBF58476D1CE4E5B9ull;
    z ^= z >> 27;
    z *= 0x94D049BB133111EBull;
    z ^= z >> 31;
    return static_cast<float>(z >> 40) / static_cast<float>(1ull << 24);
}

bool hit(float now, float& before) {
    const bool rose = now >= kHitLevel && now > before + kHitRise;
    before = now;
    return rose;
}

bool limited(const Settings& settings) {
    return settings.limitPerSecond > 0.0f;
}

void begin(State& state, const Settings& settings, double at, FlashBudget* budget) {
    const std::uint64_t most = static_cast<std::uint64_t>(std::clamp(settings.limitPerSecond, 1.0f, kMaxPerSecond));
    if (limited(settings) && state.flashes >= most) {
        const double earlier = state.starts[(state.flashes - most) % state.starts.size()];
        if (at >= earlier && at - earlier < kWindowSeconds) {
            ++state.held;
            return;
        }
    }
    if (limited(settings) && budget && !budget->take(at, settings.limitPerSecond)) {
        ++state.held;
        return;
    }
    state.starts[state.flashes % state.starts.size()] = at;
    state.lit = true;
    state.flashAt = at;
    ++state.flashes;
}

}

float ratePerBeat(const Settings& settings, float bpm) {
    float rate = std::clamp(settings.perBeat, kSlowestPerBeat, 32.0f) * (settings.triplets ? 1.5f : 1.0f);
    if (settings.onKick || settings.onSnare) {
        return rate;
    }
    const bool restsBetween = settings.burst > 0 && static_cast<float>(settings.burst) <= settings.limitPerSecond;
    const float flashesPerSecond = std::max(bpm, 1.0f) / 60.0f * (restsBetween ? 0.5f : 1.0f);
    while (limited(settings) && rate * flashesPerSecond > settings.limitPerSecond * 1.0001f && rate > kSlowestPerBeat) {
        rate *= 0.5f;
    }
    return rate;
}

namespace {

float stepWith(State& state, const Settings& settings, const Input& input, FlashBudget* budget) {
    const float rate = ratePerBeat(settings, input.bpm);
    const double perSecond = static_cast<double>(rate) * static_cast<double>(std::max(input.bpm, 1.0f)) / 60.0;
    const double slotSeconds = 1.0 / perSecond;
    const double phase = input.beat * static_cast<double>(rate);
    const long long slot = static_cast<long long>(std::floor(phase));
    const bool kicked = hit(input.kick, state.kick);
    const bool snared = hit(input.snare, state.snare);
    if (!state.ready || input.seconds < state.flashAt - 1.0) {
        const State fresh;
        state.lit = false;
        state.waiting = false;
        state.left = 0;
        state.flashAt = fresh.flashAt;
        state.flashes = 0;
        state.slot = slot - 1;
        state.ready = true;
    }
    if (settings.onKick || settings.onSnare) {
        state.slot = slot;
        if ((settings.onKick && kicked) || (settings.onSnare && snared)) {
            state.left = std::max(settings.burst, 1);
            state.waitUntil = input.seconds;
        }
        if (state.left > 0 && input.seconds >= state.waitUntil) {
            state.slotSeconds = slotSeconds;
            begin(state, settings, input.seconds, budget);
            --state.left;
            state.waitUntil = input.seconds + slotSeconds;
        }
    } else {
        if (slot != state.slot) {
            state.slot = slot;
            const bool rest = settings.burst > 0 && ((slot % (2 * settings.burst)) + 2 * settings.burst) % (2 * settings.burst) >= settings.burst;
            const bool skipped = settings.random > 0.0f && chance(slot, 1) < settings.random * 0.6f;
            state.waiting = !rest && !skipped;
            const double late = settings.random > 0.0f ? static_cast<double>(chance(slot, 2) * settings.random * (1.0f - std::clamp(settings.hold, 0.0f, 1.0f))) : 0.0;
            state.waitUntil = input.seconds + (late - (phase - std::floor(phase))) * slotSeconds;
        }
        if (state.waiting && input.seconds >= state.waitUntil) {
            state.waiting = false;
            state.slotSeconds = slotSeconds;
            begin(state, settings, state.waitUntil, budget);
        }
    }
    if (!state.lit) {
        return 0.0f;
    }
    const double age = (input.seconds - state.flashAt) / std::max(state.slotSeconds, 1.0e-4);
    const double after = age - static_cast<double>(settings.hold);
    if (after <= 0.0) {
        return 1.0f;
    }
    if (settings.fade <= 0.0f || after > 16.0) {
        state.lit = false;
        return 0.0f;
    }
    return static_cast<float>(std::exp(-after * 2.0 / static_cast<double>(settings.fade)));
}

}

float step(State& state, const Settings& settings, const Input& input) {
    return stepWith(state, settings, input, nullptr);
}

float step(State& state, FlashBudget& budget, const Settings& settings, const Input& input) {
    budget.follow(input.seconds);
    return stepWith(state, settings, input, &budget);
}

void FlashBudget::follow(double seconds) {
    if (seconds < seconds_ - kWindowSeconds) {
        taken_ = 0;
    }
    seconds_ = seconds;
}

bool FlashBudget::take(double at, float limitPerSecond) {
    const int most = static_cast<int>(std::clamp(limitPerSecond, 1.0f, kMaxPerSecond));
    int highest = most;
    int near = 0;
    int all = 0;
    for (std::uint64_t back = 1; back <= std::min<std::uint64_t>(taken_, flashes_.size()); ++back) {
        const Flash& flash = flashes_[(taken_ - back) % flashes_.size()];
        const double apart = std::fabs(at - flash.at);
        if (apart <= kSameFlashSeconds) {
            return true;
        }
        if (apart < kWindowSeconds) {
            const int other = static_cast<int>(std::clamp(flash.limit, 1.0f, kMaxPerSecond));
            highest = std::max(highest, other);
            near += other <= most ? 1 : 0;
            ++all;
        }
    }
    if (near >= most || all >= highest) {
        return false;
    }
    flashes_[taken_ % flashes_.size()] = {at, limitPerSecond};
    ++taken_;
    return true;
}

FlashBudget& sharedFlashBudget() {
    static FlashBudget budget;
    return budget;
}

}
