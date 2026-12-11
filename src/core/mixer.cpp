#include "core/mixer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

constexpr float kHalfPi = 1.57079632679489661923f;

float finiteOr(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

}

CrossGains crossfaderGains(float position, CrossfaderCurve curve) {
    const float x = std::clamp(finiteOr(position, 0.5f), 0.0f, 1.0f);
    CrossGains gains;
    switch (curve) {
    case CrossfaderCurve::ConstantPower:
        gains.a = std::cos(x * kHalfPi);
        gains.b = std::sin(x * kHalfPi);
        break;
    case CrossfaderCurve::BothInMiddle:
        gains.a = std::min(1.0f, 2.0f * (1.0f - x));
        gains.b = std::min(1.0f, 2.0f * x);
        break;
    case CrossfaderCurve::Cut:
        gains.a = x < 0.5f ? 1.0f : 0.0f;
        gains.b = x < 0.5f ? 0.0f : 1.0f;
        break;
    case CrossfaderCurve::Linear:
    default:
        gains.a = 1.0f - x;
        gains.b = x;
        break;
    }
    return gains;
}

const char* mixBusName(MixBus bus) {
    switch (bus) {
    case MixBus::A:
        return "a";
    case MixBus::B:
        return "b";
    case MixBus::Neutral:
    default:
        return "neutral";
    }
}

MixBus mixBusFromName(const char* name, MixBus fallback) {
    if (!name) {
        return fallback;
    }
    if (std::strcmp(name, "a") == 0) {
        return MixBus::A;
    }
    if (std::strcmp(name, "b") == 0) {
        return MixBus::B;
    }
    if (std::strcmp(name, "neutral") == 0) {
        return MixBus::Neutral;
    }
    return fallback;
}

const char* crossfaderCurveName(CrossfaderCurve curve) {
    switch (curve) {
    case CrossfaderCurve::ConstantPower:
        return "power";
    case CrossfaderCurve::BothInMiddle:
        return "both";
    case CrossfaderCurve::Cut:
        return "cut";
    case CrossfaderCurve::Linear:
    default:
        return "linear";
    }
}

CrossfaderCurve crossfaderCurveFromName(const char* name, CrossfaderCurve fallback) {
    if (!name) {
        return fallback;
    }
    if (std::strcmp(name, "linear") == 0) {
        return CrossfaderCurve::Linear;
    }
    if (std::strcmp(name, "power") == 0) {
        return CrossfaderCurve::ConstantPower;
    }
    if (std::strcmp(name, "both") == 0) {
        return CrossfaderCurve::BothInMiddle;
    }
    if (std::strcmp(name, "cut") == 0) {
        return CrossfaderCurve::Cut;
    }
    return fallback;
}

bool layerInGroup(const Layer& layer) {
    return layer.group >= 1 && layer.group <= kGroupCount;
}

MixBus busOfLayer(const Layer& layer, const std::array<LayerGroup, kGroupCount>& groups) {
    if (layerInGroup(layer)) {
        return groups[static_cast<size_t>(layer.group - 1)].bus;
    }
    return layer.bus;
}

bool mixIsActive(const std::array<Layer, kLayerCount>& layers) {
    for (const Layer& layer : layers) {
        if (layerInGroup(layer)) {
            return true;
        }
        if (layer.bus != MixBus::Neutral) {
            return true;
        }
    }
    return false;
}

int mixUnits(const std::array<Layer, kLayerCount>& layers, std::array<MixUnit, kLayerCount>& units) {
    int count = 0;
    std::array<int, kGroupCount> groupUnit{};
    groupUnit.fill(-1);
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = layers[static_cast<size_t>(l)];
        if (layerInGroup(layer)) {
            int& at = groupUnit[static_cast<size_t>(layer.group - 1)];
            if (at < 0) {
                at = count++;
                units[static_cast<size_t>(at)] = MixUnit{};
                units[static_cast<size_t>(at)].group = layer.group;
            }
            MixUnit& unit = units[static_cast<size_t>(at)];
            unit.layers[static_cast<size_t>(unit.count++)] = l;
        } else {
            MixUnit& unit = units[static_cast<size_t>(count++)];
            unit = MixUnit{};
            unit.group = 0;
            unit.layers[0] = l;
            unit.count = 1;
        }
    }
    return count;
}

LayerGroup clampedGroup(const LayerGroup& group) {
    LayerGroup result = group;
    result.opacity = std::clamp(finiteOr(result.opacity, 1.0f), 0.0f, 1.0f);
    result.blend = std::clamp(result.blend, 0, static_cast<int>(BlendModeCount) - 1);
    const int bus = static_cast<int>(result.bus);
    if (bus < 0 || bus >= kMixBusCount) {
        result.bus = MixBus::Neutral;
    }
    return result;
}

Crossfader clampedCrossfader(const Crossfader& fader) {
    Crossfader result = fader;
    result.position = std::clamp(finiteOr(result.position, 0.5f), 0.0f, 1.0f);
    const int curve = static_cast<int>(result.curve);
    if (curve < 0 || curve >= kCrossfaderCurveCount) {
        result.curve = CrossfaderCurve::Linear;
    }
    const int behavior = static_cast<int>(result.behavior);
    if (behavior < 0 || behavior >= kCrossfaderBehaviorCount) {
        result.behavior = CrossfaderBehavior::Jump;
    }
    result.fadeSeconds = std::clamp(finiteOr(result.fadeSeconds, 1.0f), 0.05f, 30.0f);
    if (result.blend < -1 || result.blend >= kEffectBlendModeCount || result.blend == BlendNormal) {
        result.blend = -1;
    }
    return result;
}

const char* crossfaderBehaviorName(CrossfaderBehavior behavior) {
    switch (behavior) {
    case CrossfaderBehavior::JumpReturn:
        return "jumpReturn";
    case CrossfaderBehavior::Fade:
        return "fade";
    case CrossfaderBehavior::JumpBack:
        return "jumpBack";
    default:
        return "jump";
    }
}

CrossfaderBehavior crossfaderBehaviorFromName(const std::string& name) {
    if (name == "jumpReturn") {
        return CrossfaderBehavior::JumpReturn;
    }
    if (name == "fade") {
        return CrossfaderBehavior::Fade;
    }
    if (name == "jumpBack") {
        return CrossfaderBehavior::JumpBack;
    }
    return CrossfaderBehavior::Jump;
}

}
