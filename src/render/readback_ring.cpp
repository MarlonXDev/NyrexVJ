#include "render/readback_ring.hpp"

namespace nvj {

ReadbackRing::~ReadbackRing() {
    release();
}

std::size_t ReadbackRing::slotBytes() const {
    return static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_) * (deep_ ? 8u : 4u);
}

std::size_t ReadbackRing::gpuBytes() const {
    return slotBytes() * static_cast<std::size_t>(kReadbackSlots);
}

bool ReadbackRing::fits(int width, int height, bool deep) const {
    return allocated() && width_ == width && height_ == height && deep_ == deep;
}

bool ReadbackRing::prepare(int width, int height, bool deep) {
    if (width <= 0 || height <= 0) {
        return false;
    }
    if (fits(width, height, deep)) {
        return true;
    }
    release();
    width_ = width;
    height_ = height;
    deep_ = deep;
    GLint previousPack = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    for (Slot& slot : slots_) {
        glGenBuffers(1, &slot.buffer);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
        glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(slotBytes()), nullptr, GL_STREAM_READ);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
    return true;
}

void ReadbackRing::release() {
    if (!allocated()) {
        return;
    }
    GLint previousPack = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    for (Slot& slot : slots_) {
        if (slot.fence != nullptr) {
            glDeleteSync(slot.fence);
        }
        if (slot.lease) {
            slot.lease->revoke();
            glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        }
        glDeleteBuffers(1, &slot.buffer);
        slot = Slot{};
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
    if (framebuffer_ != 0) {
        glDeleteFramebuffers(1, &framebuffer_);
        framebuffer_ = 0;
    }
    width_ = 0;
    height_ = 0;
    oldest_ = 0;
    next_ = 0;
    reading_ = 0;
}

void ReadbackRing::takeBack() {
    for (Slot& slot : slots_) {
        if (slot.phase == Phase::Lent && slot.lease->idle()) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            slot.lease.reset();
            slot.phase = Phase::Free;
        }
    }
}

ReadbackRing::Slot* ReadbackRing::arrived() {
    if (reading_ <= 0) {
        return nullptr;
    }
    Slot& slot = slots_[oldest_];
    const GLenum waited = glClientWaitSync(slot.fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
    if (waited == GL_TIMEOUT_EXPIRED) {
        return nullptr;
    }
    glDeleteSync(slot.fence);
    slot.fence = nullptr;
    slot.phase = Phase::Free;
    oldest_ = (oldest_ + 1) % slots_.size();
    --reading_;
    return waited != GL_WAIT_FAILED ? &slot : nullptr;
}

std::shared_ptr<FrameLease> ReadbackRing::next() {
    if (!allocated()) {
        return nullptr;
    }
    GLint previousPack = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    takeBack();
    std::shared_ptr<FrameLease> lease;
    if (Slot* slot = arrived()) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot->buffer);
        const void* mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(slotBytes()), GL_MAP_READ_BIT);
        if (mapped != nullptr) {
            slot->lease = std::make_shared<FrameLease>(FrameView{static_cast<const std::uint8_t*>(mapped), width_, height_, deep_, slot->alpha});
            slot->phase = Phase::Lent;
            lease = slot->lease;
        }
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
    return lease;
}

bool ReadbackRing::copyNext(std::vector<std::uint8_t>& pixels) {
    if (!allocated()) {
        return false;
    }
    GLint previousPack = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    bool copied = false;
    if (Slot* slot = arrived()) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot->buffer);
        const void* mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(slotBytes()), GL_MAP_READ_BIT);
        if (mapped != nullptr) {
            const std::uint8_t* from = static_cast<const std::uint8_t*>(mapped);
            pixels.assign(from, from + slotBytes());
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            copied = true;
        }
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
    return copied;
}

bool ReadbackRing::readBoundFramebuffer(bool alpha) {
    if (!allocated()) {
        return false;
    }
    Slot& slot = slots_[next_];
    if (slot.phase != Phase::Free) {
        ++skipped_;
        return false;
    }
    GLint previousPack = 0;
    GLint previousAlignment = 4;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    glGetIntegerv(GL_PACK_ALIGNMENT, &previousAlignment);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
    glReadPixels(0, 0, width_, height_, GL_RGBA, deep_ ? GL_UNSIGNED_SHORT : GL_UNSIGNED_BYTE, nullptr);
    slot.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, previousAlignment);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
    if (slot.fence == nullptr) {
        ++skipped_;
        return false;
    }
    slot.phase = Phase::Reading;
    slot.alpha = alpha;
    next_ = (next_ + 1) % slots_.size();
    ++reading_;
    return true;
}

bool ReadbackRing::readTexture(GLuint texture, bool alpha) {
    if (!allocated() || texture == 0) {
        return false;
    }
    GLint previousRead = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
    if (framebuffer_ == 0) {
        glGenFramebuffers(1, &framebuffer_);
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer_);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    const bool started = readBoundFramebuffer(alpha);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
    return started;
}

}
