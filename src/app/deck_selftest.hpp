#pragma once

#include <functional>
#include <string>

namespace nvj {

class Engine;

using DeckCheck = std::function<void(bool ok, const std::string& name, const std::string& detail)>;

void runDeckChecks(Engine& engine, const DeckCheck& check);

}
