#include "core/resoport_apply.hpp"

#include <algorithm>

namespace nvj::resoport {

std::vector<std::string> applyShortfalls(const nvj::Composition& wanted, const nvj::Composition& applied) {
    std::vector<std::string> out;
    const int wantedSize = std::clamp(wanted.resolution, 0, kResolutionCount - 1);
    const int appliedSize = std::clamp(applied.resolution, 0, kResolutionCount - 1);
    if (wantedSize != appliedSize) {
        out.push_back(std::string("the picture size ") + kResolutions[wantedSize].label + " could not be set, the size stays " + kResolutions[appliedSize].label);
    }
    return out;
}

}
