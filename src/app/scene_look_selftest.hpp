#pragma once

#include "render/engine.hpp"

#include <nlohmann/json.hpp>

#include <string>

namespace nvj {

bool runSceneLookChecks(Engine& engine, nlohmann::json& items, nlohmann::json& report, const std::string& pictureFolder);
int runSceneLookSelfTest(Engine& engine, const std::string& pictureFolder, const std::string& outputPath);

}
