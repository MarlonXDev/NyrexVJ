#pragma once

#include "control/api_hub.hpp"
#include "control/control_targets.hpp"

#include <nlohmann/json.hpp>

#include <string>

namespace nvj::api {

using json = nlohmann::json;

constexpr int kMaxJsonDepth = 12;
constexpr size_t kMaxTitleBytes = 200;
constexpr size_t kMaxLayerTextBytes = 2000;

double num(float value);
bool jsonDepthOk(const std::string& text);
const char* kindName(ControlKind kind);
json nameOrNull(const Snapshot& snapshot, int clip);
json slotJson(const Snapshot& snapshot, const SlotInfo& slot, int number);
json layerJson(const Snapshot& snapshot, int index);
json deckJson(const Snapshot& snapshot, int deck);
json outputJson(const OutputInfo& output, int number);
json statusJson(const Snapshot& snapshot);
bool titleFromJson(const json& body, std::string& title, std::string& error);

}
