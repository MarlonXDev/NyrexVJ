#pragma once

#include "control/control_targets.hpp"

#include <string>
#include <vector>

namespace nvj {

std::string targetLabel(const ControlTarget& target);
std::string targetLabelById(const std::string& id);
const std::string& targetName(int index);
const std::vector<int>& targetsMatching(const char* query);
void forgetTargetNames();
bool targetPickButton(const char* id, std::string& target, bool onlyValues = false);

}
