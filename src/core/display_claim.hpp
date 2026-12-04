#pragma once

#include "core/monitor_id.hpp"

#include <vector>

namespace nvj {

struct DisplayWish {
    bool active = false;
    int index = 0;
    MonitorId id;
};

struct DisplayClaims {
    std::vector<MonitorResolution> resolved;
    std::vector<bool> demoted;
    std::vector<bool> shared;
    int sharedPairs = 0;
};

DisplayClaims resolveDisplayClaims(const std::vector<DisplayWish>& wishes, const std::vector<MonitorInfo>& monitors);

}
