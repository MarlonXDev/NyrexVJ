#include "core/layer_fade.hpp"

#include "core/composition.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nvj {

LayerFadeStep stepLayerFade(LayerFade& fade, int clip, int column, float seconds, int type, double now) {
    LayerFadeStep step;
    if (clip < 0 || !std::isfinite(seconds) || seconds <= 0.0f || !std::isfinite(now)) {
        fade = LayerFade{};
        fade.clip = clip;
        fade.column = column;
        return step;
    }
    const bool changed = clip != fade.clip || column != fade.column;
    if (changed && fade.haveLast) {
        step.swapToFrom = true;
        fade.running = true;
        fade.start = now;
        fade.seconds = std::min(seconds, kMaxLayerTransitionSeconds);
        if (type < 0) {
            std::uint64_t z = static_cast<std::uint64_t>(std::fabs(now) * 1000.0) * 0x9E3779B97F4A7C15ull + static_cast<std::uint64_t>(clip + 1) * 0xBF58476D1CE4E5B9ull + static_cast<std::uint64_t>(column + 1);
            z ^= z >> 31;
            z *= 0x94D049BB133111EBull;
            z ^= z >> 29;
            fade.type = static_cast<int>(z % static_cast<std::uint64_t>(TransitionTypeCount));
        } else {
            fade.type = knownTransition(type) ? type : static_cast<int>(TransitionFade);
        }
    }
    fade.clip = clip;
    fade.column = column;
    if (fade.running) {
        const double progress = (now - fade.start) / static_cast<double>(fade.seconds);
        if (progress >= 1.0 || progress < 0.0) {
            fade.running = false;
        } else {
            step.blend = true;
            step.progress = static_cast<float>(progress);
            step.type = fade.type;
        }
    }
    step.capture = true;
    fade.haveLast = true;
    return step;
}

}
