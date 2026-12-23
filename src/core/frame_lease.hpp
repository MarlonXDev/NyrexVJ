#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace nvj {

constexpr int kReadbackSlots = 3;

struct FrameView {
    const std::uint8_t* pixels = nullptr;
    int width = 0;
    int height = 0;
    bool deep = false;
    bool alpha = false;
};

class FrameLease {
public:
    explicit FrameLease(const FrameView& view) : view_(view) {}

    const FrameView& view() const { return view_; }
    void offer();
    void drop();
    bool beginRead();
    void endRead();
    bool idle() const;
    void revoke();

private:
    FrameView view_;
    mutable std::mutex mutex_;
    std::condition_variable readersGone_;
    int offered_ = 0;
    int reading_ = 0;
    bool revoked_ = false;
};

}
