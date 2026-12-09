#pragma once

#include "core/composition.hpp"

#include <array>

namespace nvj {

struct CrossGains {
    float a = 1.0f;
    float b = 0.0f;
};

CrossGains crossfaderGains(float position, CrossfaderCurve curve);

const char* mixBusName(MixBus bus);
MixBus mixBusFromName(const char* name, MixBus fallback);
const char* crossfaderCurveName(CrossfaderCurve curve);
const char* crossfaderBehaviorName(CrossfaderBehavior behavior);
CrossfaderBehavior crossfaderBehaviorFromName(const std::string& name);
CrossfaderCurve crossfaderCurveFromName(const char* name, CrossfaderCurve fallback);

MixBus busOfLayer(const Layer& layer, const std::array<LayerGroup, kGroupCount>& groups);
bool layerInGroup(const Layer& layer);
bool mixIsActive(const std::array<Layer, kLayerCount>& layers);

struct MixUnit {
    int group = 0;
    std::array<int, kLayerCount> layers{};
    int count = 0;
};

int mixUnits(const std::array<Layer, kLayerCount>& layers, std::array<MixUnit, kLayerCount>& units);

LayerGroup clampedGroup(const LayerGroup& group);
Crossfader clampedCrossfader(const Crossfader& fader);

}
