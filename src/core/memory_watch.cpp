#include "core/memory_watch.hpp"

#include <algorithm>

namespace nvj {

unsigned long long memoryLowLimit(unsigned long long totalBytes, const MemoryWatchParams& params) {
    const unsigned long long share = static_cast<unsigned long long>(static_cast<double>(totalBytes) * params.fraction);
    return std::min(std::max(share, params.floorBytes), params.ceilingBytes);
}

void MemoryWatch::update(unsigned long long totalBytes, unsigned long long availableBytes) {
    if (totalBytes == 0 || availableBytes == 0 || availableBytes > totalBytes) {
        level_ = MemoryLevel::Unknown;
        return;
    }
    limit_ = memoryLowLimit(totalBytes, params_);
    available_ = availableBytes;
    if (minAvailable_ == 0 || availableBytes < minAvailable_) {
        minAvailable_ = availableBytes;
    }
    const unsigned long long recover = static_cast<unsigned long long>(static_cast<double>(limit_) * params_.recoverFactor);
    MemoryLevel next = level_;
    if (level_ != MemoryLevel::Low) {
        next = availableBytes < limit_ ? MemoryLevel::Low : MemoryLevel::Ok;
    } else if (availableBytes >= recover) {
        next = MemoryLevel::Ok;
    }
    if (next != level_) {
        if (next == MemoryLevel::Low) {
            ++lowEvents_;
        }
        if (level_ != MemoryLevel::Unknown || next == MemoryLevel::Low) {
            changed_ = true;
            changedTo_ = next;
        }
        level_ = next;
    }
}

bool MemoryWatch::takeChange(MemoryLevel& level) {
    if (!changed_) {
        return false;
    }
    changed_ = false;
    level = changedTo_;
    return true;
}

}
