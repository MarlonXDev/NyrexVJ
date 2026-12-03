#pragma once

#include "core/composition.hpp"

#include <string>
#include <vector>

namespace nvj::resoport {

std::vector<std::string> applyShortfalls(const nvj::Composition& wanted, const nvj::Composition& applied);

}
