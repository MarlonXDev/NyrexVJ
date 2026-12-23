#pragma once

#include "core/frame_lease.hpp"

#include <glad/gl.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nvj {

class ReadbackRing {
public:
    ReadbackRing() = default;
    ~ReadbackRing();
    ReadbackRing(const ReadbackRing&) = delete;
    ReadbackRing& operator=(const ReadbackRing&) = delete;

    bool prepare(int width, int height, bool deep);
    bool fits(int width, int height, bool deep) const;
    bool allocated() const { return width_ > 0; }
    std::size_t waiting() const { return static_cast<std::size_t>(reading_); }
    void release();
    bool readBoundFramebuffer(bool alpha);
    bool readTexture(GLuint texture, bool alpha);
    std::shared_ptr<FrameLease> next();
    bool copyNext(std::vector<std::uint8_t>& pixels);
    std::size_t gpuBytes() const;
    unsigned long long skipped() const { return skipped_; }

private:
    enum class Phase { Free, Reading, Lent };
    struct Slot {
        GLuint buffer = 0;
        GLsync fence = nullptr;
        Phase phase = Phase::Free;
        bool alpha = false;
        std::shared_ptr<FrameLease> lease;
    };

    void takeBack();
    Slot* arrived();
    std::size_t slotBytes() const;

    std::array<Slot, kReadbackSlots> slots_;
    GLuint framebuffer_ = 0;
    int width_ = 0;
    int height_ = 0;
    bool deep_ = false;
    std::size_t oldest_ = 0;
    std::size_t next_ = 0;
    int reading_ = 0;
    unsigned long long skipped_ = 0;
};

}
