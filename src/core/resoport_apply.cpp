#include "core/resoport_apply.hpp"

#include <algorithm>

namespace nvj::resoport {

std::vector<std::string> applyShortfalls(const nvj::Composition& wanted, const nvj::Composition& applied) {
    std::vector<std::string> out;
    if (!(pictureSizeOf(wanted.resolution) == pictureSizeOf(applied.resolution))) {
        out.push_back("the picture size " + pictureSizeLabel(wanted.resolution) + " could not be set, the size stays " + pictureSizeLabel(applied.resolution));
    }
    return out;
}

}
