#pragma once

#include <string>
#include <vector>

namespace nvj {

constexpr int kMinutesPerDay = 1440;

int parsePlanTime(const std::string& text);
std::string planTimeText(int minutes);
double planOffsetSeconds(int planMinutes, double daySeconds);

struct PlannedColumn {
    int column = 0;
    int minutes = 0;
};

int nextPlannedIndex(const std::vector<PlannedColumn>& plan, double daySeconds);

}
