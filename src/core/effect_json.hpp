#pragma once

#include "core/composition.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <string>
#include <vector>

namespace nvj {

nlohmann::json effectsToJson(const EffectChain& slots);
void effectsFromJson(const nlohmann::json& node, EffectChain& slots, std::vector<std::string>* warnings);

}
