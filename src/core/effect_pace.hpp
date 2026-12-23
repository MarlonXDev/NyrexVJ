#pragma once

#include "core/render_policy.hpp"

#include <algorithm>

namespace nvj {

class EffectPace {
public:
    bool update(QualityController& effects, const QualityController& layers, bool layersAdapt, int lowest, double gpuMs, double budgetMs, unsigned long long frame) {
        average_ = average_ > 0.0 && gpuMs > 0.0 ? average_ * 0.9 + gpuMs * 0.1 : std::max(average_, gpuMs);
        if (layersAdapt && layers.steps() > 0 && average_ <= budgetMs * kTooSlow) {
            return false;
        }
        const int before = effects.steps();
        const bool resting = frame < restUntil_ && before == restStep_ && average_ > restLoad_ * kSameLoad;
        effects.update(resting ? std::max(gpuMs, budgetMs * kSteady) : gpuMs, budgetMs);
        if (effects.steps() < before) {
            raised_ = true;
            raisedAt_ = frame;
            raisedLoad_ = average_;
        } else if (effects.steps() > before) {
            const bool inVain = raised_ && frame - raisedAt_ <= kTrialFrames;
            rest_ = inVain ? std::min(rest_ * 2, kLongestRest) : kShortestRest;
            restUntil_ = inVain ? frame + rest_ : 0;
            restStep_ = effects.steps();
            restLoad_ = raisedLoad_;
            raised_ = false;
        }
        return effects.steps() < lowest;
    }

private:
    static constexpr double kTooSlow = 0.92;
    static constexpr double kSteady = 0.7;
    static constexpr double kSameLoad = 0.8;
    static constexpr unsigned long long kTrialFrames = 600;
    static constexpr unsigned long long kShortestRest = 900;
    static constexpr unsigned long long kLongestRest = 18000;
    double average_ = 0.0;
    bool raised_ = false;
    unsigned long long raisedAt_ = 0;
    double raisedLoad_ = 0.0;
    unsigned long long rest_ = kShortestRest;
    unsigned long long restUntil_ = 0;
    int restStep_ = 0;
    double restLoad_ = 0.0;
};

}
