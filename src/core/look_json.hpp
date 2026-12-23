#pragma once

#include "core/composition.hpp"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace nvj {

nlohmann::json looksToJson(const Composition& comp);
void looksFromJson(const nlohmann::json& node, Composition& comp, std::vector<std::string>* warnings);

}
