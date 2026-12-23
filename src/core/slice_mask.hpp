#pragma once

#include "core/output_map.hpp"

#include <cstdint>
#include <vector>

namespace nvj {

std::vector<const SliceMask*> usableMasks(const OutputMapping& map);
std::vector<std::uint8_t> maskOverInput(const OutputMapping& map, const std::vector<std::uint8_t>& outputMask, int maskWidth, int maskHeight, int width, int height, float sourceAspect);

}
