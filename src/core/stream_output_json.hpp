#pragma once

#include "core/stream_output.hpp"
#include "core/stream_secrets.hpp"

#include <nlohmann/json.hpp>

#include <map>
#include <string>

namespace nvj {
namespace streamout {

void collectSecrets(const Settings& clean, std::map<std::string, std::string>& addresses, std::map<int, std::string>& keys);
nlohmann::json settingsToJson(const Settings& clean, const std::map<std::string, std::string>& savedAddresses);
Settings settingsFromJson(const nlohmann::json& doc, const streamsecrets::Store& store);

}
}
