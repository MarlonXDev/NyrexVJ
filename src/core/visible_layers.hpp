#pragma once

#include "core/composition.hpp"

namespace nvj {

constexpr float kVisibleShare = 0.002f;

bool layerReachesOutput(const Composition& comp, int layer, float opacity);
bool masterReachesOutput(const Master& master);

}
