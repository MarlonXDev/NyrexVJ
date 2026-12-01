#pragma once

#include "core/composition.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <string>
#include <vector>

namespace nvj {

nlohmann::json compositionToJsonValue(const Composition& comp);
bool compositionFromJsonValue(const nlohmann::json& doc, Composition& comp, std::string& error, std::vector<std::string>* warnings = nullptr);
nlohmann::json presetMasterJson(const Master& master);
nlohmann::json presetLayersJson(const std::array<Layer, kLayerCount>& layers);
void presetLayersFromJson(const nlohmann::json& layers, std::array<Layer, kLayerCount>& result, std::vector<std::string>* warnings);
nlohmann::json presetLfosJson(const Modulators& modulators);
nlohmann::json presetDeckSettingsJson(const DeckSettings& settings);

}
