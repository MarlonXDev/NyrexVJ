#pragma once

#include "update/changelog.hpp"

#include <imgui.h>

#include <vector>

namespace nvj {

ImVec4 changeKindColor(ChangeKind kind);
void drawChangelogLegend(bool german);
void drawChangelogItems(const std::vector<ChangelogItem>& items, bool german);

}
