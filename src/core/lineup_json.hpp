#pragma once

#include "core/lineup.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <functional>
#include <string>

namespace nvj {

constexpr const char* kLineUpFormat = "nyrexvj-lineup";
constexpr const char* kLineUpExtension = ".nyxlineup";
constexpr int kLineUpVersion = 1;
constexpr size_t kLineUpFileMax = 512u * 1024u;

nlohmann::json lineUpToJson(const LineUp& lineup, const LineUpProgress& progress);
void lineUpFromJson(const nlohmann::json& doc, LineUp& lineup, LineUpProgress& progress, int deckCount, int columnCount);

std::string lineUpFileText(const LineUp& lineup, const std::function<std::string(int deck)>& deckName);
bool lineUpFromFileText(const std::string& text, const std::function<int(const std::string& name)>& deckByName, int deckCount, int columnCount, LineUp& lineup, std::string& error);

}
