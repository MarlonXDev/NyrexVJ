#include "core/display_claim.hpp"

namespace nvj {

DisplayClaims resolveDisplayClaims(const std::vector<DisplayWish>& wishes, const std::vector<MonitorInfo>& monitors) {
    DisplayClaims claims;
    const size_t count = wishes.size();
    claims.resolved.assign(count, MonitorResolution{});
    claims.demoted.assign(count, false);
    claims.shared.assign(count, false);
    for (size_t i = 0; i < count; ++i) {
        if (wishes[i].active) {
            claims.resolved[i] = resolveMonitor(wishes[i].index, wishes[i].id, monitors);
        }
    }
    for (size_t i = 0; i < count; ++i) {
        if (!wishes[i].active || !claims.resolved[i].found() || claims.demoted[i]) {
            continue;
        }
        for (size_t j = i + 1; j < count; ++j) {
            if (!wishes[j].active || !claims.resolved[j].found() || claims.demoted[j]) {
                continue;
            }
            if (claims.resolved[i].index != claims.resolved[j].index) {
                continue;
            }
            if (!wishes[i].id.known() || !wishes[j].id.known() || wishes[i].id == wishes[j].id) {
                continue;
            }
            const bool exactI = claims.resolved[i].how == MonitorMatch::Exact;
            const bool exactJ = claims.resolved[j].how == MonitorMatch::Exact;
            if (exactI && !exactJ) {
                claims.resolved[j] = MonitorResolution{};
                claims.demoted[j] = true;
            } else if (exactJ && !exactI) {
                claims.resolved[i] = MonitorResolution{};
                claims.demoted[i] = true;
                break;
            } else {
                claims.shared[i] = true;
                claims.shared[j] = true;
                ++claims.sharedPairs;
            }
        }
    }
    return claims;
}

}
