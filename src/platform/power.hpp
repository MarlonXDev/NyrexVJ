#pragma once

#include <string>

namespace nvj::platform {

void tuneProcessForLive();
void restoreProcessTuning();
bool keepAwake(bool on);

}
