#include "core/signal_guard.hpp"

#include <algorithm>
#include <iterator>

namespace nvj {

void SignalGuard::update(const std::vector<GuardedInput>& inputs, double coverAfterSeconds, double dt) {
    lost_.clear();
    back_.clear();
    for (auto& [name, watch] : watches_) {
        watch.used = false;
    }
    const double step = std::clamp(dt, 0.0, 1.0);
    for (const GuardedInput& input : inputs) {
        Watch& watch = watches_[input.name];
        if (watch.used) {
            continue;
        }
        watch.used = true;
        watch.opening += input.picture ? 0.0 : step;
        if (!input.shown) {
            watch.everSeen = watch.everSeen || input.picture || input.hadPicture;
            watch.with = 0.0;
            watch.without = 0.0;
            watch.reported = false;
            watch.covered = false;
            continue;
        }
        if (input.picture) {
            watch.with += step;
            if (watch.with >= kSignalStableSeconds || !watch.everSeen) {
                watch.without = 0.0;
                watch.covered = false;
                if (watch.reported) {
                    watch.reported = false;
                    back_.push_back(input.name);
                }
                watch.everSeen = true;
            }
            continue;
        }
        watch.everSeen = watch.everSeen || input.hadPicture;
        watch.with = 0.0;
        watch.without += step;
        const bool missing = watch.everSeen || watch.opening >= kSignalOpeningSeconds;
        if (missing && !watch.reported && watch.without >= kSignalLostSeconds) {
            watch.reported = true;
            lost_.push_back(input.name);
        }
        if (missing && coverAfterSeconds >= 0.0 && watch.without >= coverAfterSeconds) {
            watch.covered = true;
        }
    }
    for (auto it = watches_.begin(); it != watches_.end();) {
        it = it->second.used ? std::next(it) : watches_.erase(it);
    }
}

bool SignalGuard::anyCovered() const {
    return std::any_of(watches_.begin(), watches_.end(), [](const auto& item) { return item.second.covered; });
}

std::string SignalGuard::coveredInput() const {
    const auto found = std::find_if(watches_.begin(), watches_.end(), [](const auto& item) { return item.second.covered; });
    return found != watches_.end() ? found->first : std::string();
}

double SignalGuard::secondsWithout(const std::string& name) const {
    const auto found = watches_.find(name);
    return found != watches_.end() ? found->second.without : 0.0;
}

AutoCoverStep AutoCover::update(bool enabled, bool lost, bool covered) {
    if (!lost || !enabled) {
        dismissed_ = false;
    }
    if (engaged_ && !covered) {
        engaged_ = false;
        dismissed_ = lost && enabled;
    }
    if (engaged_ && (!lost || !enabled)) {
        engaged_ = false;
        return AutoCoverStep::Release;
    }
    if (!engaged_ && enabled && lost && !covered && !dismissed_) {
        engaged_ = true;
        return AutoCoverStep::Cover;
    }
    return AutoCoverStep::None;
}

}
