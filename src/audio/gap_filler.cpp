#include "audio/gap_filler.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kShortestWait = 0.12;
constexpr double kLongestWait = 0.4;
constexpr double kForget = 20.0;

}

void GapFiller::reset() {
    quiet_ = 0.0;
    longest_ = 0.0;
    carry_ = 0.0;
    filling_ = false;
}

size_t GapFiller::advance(double dt, size_t arrivedFrames, int sampleRate) {
    quiet_ += dt;
    longest_ *= std::exp(-dt / kForget);
    if (arrivedFrames > 0) {
        if (quiet_ < kLongestWait) {
            longest_ = std::max(longest_, quiet_);
        }
        quiet_ = 0.0;
        carry_ = 0.0;
        filling_ = false;
        return 0;
    }
    if (!filling_ && quiet_ < std::clamp(longest_ * 1.5, kShortestWait, kLongestWait)) {
        return 0;
    }
    carry_ += (filling_ ? dt : quiet_) * static_cast<double>(sampleRate);
    filling_ = true;
    const double whole = std::floor(carry_);
    carry_ -= whole;
    return static_cast<size_t>(std::min(whole, static_cast<double>(sampleRate)));
}

}
