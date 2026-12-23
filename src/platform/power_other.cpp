#include "platform/power.hpp"

namespace nvj::platform {

void tuneProcessForLive() {}

void restoreProcessTuning() {}

bool keepAwake(bool) {
    return false;
}

}
