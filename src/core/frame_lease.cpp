#include "core/frame_lease.hpp"

namespace nvj {

void FrameLease::offer() {
    std::lock_guard<std::mutex> lock(mutex_);
    ++offered_;
}

void FrameLease::drop() {
    std::lock_guard<std::mutex> lock(mutex_);
    --offered_;
}

bool FrameLease::beginRead() {
    std::lock_guard<std::mutex> lock(mutex_);
    --offered_;
    if (revoked_) {
        return false;
    }
    ++reading_;
    return true;
}

void FrameLease::endRead() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        --reading_;
    }
    readersGone_.notify_all();
}

bool FrameLease::idle() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return offered_ == 0 && reading_ == 0;
}

void FrameLease::revoke() {
    std::unique_lock<std::mutex> lock(mutex_);
    revoked_ = true;
    readersGone_.wait(lock, [this]() { return reading_ == 0; });
}

}
