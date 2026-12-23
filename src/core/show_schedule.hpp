#pragma once

#include "core/composition.hpp"

#include <string>
#include <vector>

namespace nvj {

constexpr int kMinutesPerDay = 1440;

int parsePlanTime(const std::string& text);
std::string planTimeText(int minutes);
double planOffsetSeconds(int planMinutes, double daySeconds);
double localDaySeconds();

struct PlannedColumn {
    int column = 0;
    int minutes = 0;
    int deck = 0;
};

std::vector<PlannedColumn> plannedColumns(const Composition& comp);

int nextPlannedIndex(const std::vector<PlannedColumn>& plan, double daySeconds);

}
