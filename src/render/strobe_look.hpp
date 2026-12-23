#pragma once

#include "core/composition.hpp"
#include "core/strobe.hpp"
#include "render/effect_library.hpp"
#include "render/shader_source.hpp"

#include <array>
#include <cstddef>

namespace nvj {

constexpr const char* kStrobeName = "Strobe";
constexpr size_t kStrobeLimitParam = 12;
constexpr size_t kStrobeLightParam = 15;

EffectDef strobeEffect();
strobe::Settings strobeEffectSettings(const std::array<float, kParamCount>& params);
void settleOldStrobe(size_t storedParams, std::array<float, kParamCount>& params);

const char* strobeClipText();
strobe::Settings strobeClipSettings(const ShaderValues& values);

}
