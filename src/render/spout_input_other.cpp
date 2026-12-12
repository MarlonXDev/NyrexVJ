#include "render/spout_input.hpp"

#include "core/log.hpp"
#include "render/spout_test_pattern.hpp"

#include <glad/gl.h>

#include <cmath>
#include <vector>

namespace nvj {

namespace {

bool gTestPattern = false;
constexpr int kPatternWidth = kSpoutPatternWidth;
constexpr int kPatternHeight = kSpoutPatternHeight;

}

struct SpoutInput::Impl {
    GLuint texture = 0;
    unsigned long long frame = 0;
    std::vector<unsigned char> pixels;
    SpoutReceiveStatus status;
};

SpoutInput::SpoutInput() : impl_(std::make_unique<Impl>()) {}

SpoutInput::~SpoutInput() {
    release();
}

bool SpoutInput::supported() {
    return false;
}

void SpoutInput::setTestPattern(bool enabled) {
    gTestPattern = enabled;
}

bool SpoutInput::testPattern() {
    return gTestPattern;
}

const char* SpoutInput::testSenderName() {
    return "Test Pattern";
}

std::vector<std::string> SpoutInput::senders() {
    if (gTestPattern) {
        return {testSenderName()};
    }
    return {};
}

void SpoutInput::release() {
    if (impl_->texture) {
        glDeleteTextures(1, &impl_->texture);
        impl_->texture = 0;
        logLine("Spout test receiver released");
    }
    impl_->frame = 0;
    impl_->status = SpoutReceiveStatus{};
}

bool SpoutInput::active() const {
    return impl_->texture != 0;
}

unsigned int SpoutInput::texture() const {
    return impl_->texture;
}

int SpoutInput::width() const {
    return impl_->texture ? kPatternWidth : 0;
}

int SpoutInput::height() const {
    return impl_->texture ? kPatternHeight : 0;
}

const SpoutReceiveStatus& SpoutInput::status() const {
    return impl_->status;
}

bool SpoutInput::receive(const std::string& preferred, const std::string& excluded) {
    const std::string name = testSenderName();
    const bool wanted = gTestPattern && (preferred.empty() ? excluded != name : preferred == name);
    if (!wanted) {
        release();
        return false;
    }
    if (!impl_->texture) {
        glGenTextures(1, &impl_->texture);
        glBindTexture(GL_TEXTURE_2D, impl_->texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kPatternWidth, kPatternHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        impl_->pixels.assign(static_cast<size_t>(kPatternWidth) * static_cast<size_t>(kPatternHeight) * 4u, 255);
        logLine("Spout test receiver connected, 640x360");
    }
    drawSpoutTestPattern(impl_->pixels, impl_->frame);
    glBindTexture(GL_TEXTURE_2D, impl_->texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kPatternWidth, kPatternHeight, GL_RGBA, GL_UNSIGNED_BYTE, impl_->pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    ++impl_->frame;
    impl_->status.connected = true;
    impl_->status.hasFrame = true;
    impl_->status.sender = name;
    impl_->status.width = kPatternWidth;
    impl_->status.height = kPatternHeight;
    impl_->status.fps = 60.0;
    return true;
}

}
