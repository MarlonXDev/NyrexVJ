#pragma once

#include "render/engine.hpp"

#include <filesystem>
#include <functional>
#include <string>

namespace nvj {

using NodeTestRecord = std::function<void(const std::string& name, bool passed, const std::string& detail)>;

void runNodeSelfTest(Engine& engine, const std::filesystem::path& root, const NodeTestRecord& record);

}
