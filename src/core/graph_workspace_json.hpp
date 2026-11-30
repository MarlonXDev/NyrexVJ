#pragma once

#include "core/graph_workspace.hpp"

#include <nlohmann/json.hpp>

#include <vector>

namespace nvj {

nlohmann::json commentsToJson(const std::vector<GraphComment>& comments);
void commentsFromJson(const nlohmann::json& doc, std::vector<GraphComment>& out);
bool readCanvasPosition(const nlohmann::json& item, float& x, float& y);
void writeCanvasPosition(nlohmann::json& item, float x, float y);

}
