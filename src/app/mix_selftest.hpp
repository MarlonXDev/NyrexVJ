#pragma once

#include "render/engine.hpp"

#include <string>

namespace nvj {

int runMixSelfTest(Engine& engine, int benchFrames, const std::string& outputPath);

}
