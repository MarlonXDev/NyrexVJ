#pragma once

#include "core/hardware_sync.hpp"

#include <string>

namespace nvj {

enum class GenlockReason { NotChecked, DetectionImpossible, ReadFailed, SoftwareRenderer, NoExtensions, ExtensionsNotUsed };

struct GenlockReport {
    GenlockReason reason = GenlockReason::NotChecked;
    std::string state;
    std::string because;
    std::string software;
    std::string extensions;
    bool warning = false;
};

GenlockReason genlockReason(const HardwareSyncStatus& status);
const char* genlockReasonName(GenlockReason reason);
GenlockReport describeGenlock(const HardwareSyncStatus& status, bool softwareFrameLock);

}
