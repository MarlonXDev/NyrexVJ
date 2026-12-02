#include "core/layer_fade.hpp"

#include "core/composition.hpp"

#include <algorithm>
#include <cmath>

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
        fade.type = std::clamp(type, 0, static_cast<int>(TransitionTypeCount) - 1);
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
