#pragma once

#include "link_backend.hpp"

#include <memory>

namespace linkbridge {

std::unique_ptr<LinkBackend> createAbletonBackend(double initialTempo, bool startStopSync);

const char* abletonSdkDescription();

}
