#pragma once

#include "core/composition.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

struct ShapeChange;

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
std::uint32_t plannedNumber(int deck, int column);
std::uint32_t movedPlannedNumber(std::uint32_t number, const ShapeChange& change);

}
