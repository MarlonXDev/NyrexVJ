#pragma once

#include <nlohmann/json.hpp>

#include <functional>
#include <string>

namespace nvj {

class App;

using OfflineShowCheck = std::function<void(bool ok, const std::string& name, const std::string& detail)>;

void runOfflineShowTest(App& app, const std::string& directory, const OfflineShowCheck& check, nlohmann::json& out);

}
