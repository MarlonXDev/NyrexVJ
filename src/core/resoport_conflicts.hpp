#pragma once

#include "core/resoport.hpp"

#include <string>
#include <vector>

namespace nvj::resoport {

constexpr size_t kMaxConflictCells = 64;

std::vector<std::string> conflictLines(const Document& doc, const Report& report, bool localized = false);

}
