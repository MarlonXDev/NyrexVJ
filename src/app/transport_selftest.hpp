#pragma once

#include <string>

namespace nvj {

class Engine;

int runTransportSelfTest(Engine& engine, const std::string& outputPath);

}
