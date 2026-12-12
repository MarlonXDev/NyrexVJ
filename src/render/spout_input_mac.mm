#define GL_SILENCE_DEPRECATION

#include "render/spout_input.hpp"

#include "core/log.hpp"
#include "render/spout_test_pattern.hpp"

#import <Foundation/Foundation.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl3.h>
#import <Syphon/SyphonOpenGLClient.h>
#import <Syphon/SyphonOpenGLImage.h>
#import <Syphon/SyphonServerDirectory.h>

#include <chrono>
#include <string>
#include <vector>

namespace nvj {

namespace {

bool gTestPattern = false;

std::string text(id value) {
    if (![value isKindOfClass:[NSString class]]) {
        return std::string();
    }
    const char* utf8 = [(NSString*)value UTF8String];
    return utf8 != nullptr ? std::string(utf8) : std::string();
}

std::string serverLabel(NSDictionary* description) {
    const std::string app = text(description[SyphonServerDescriptionAppNameKey]);
    const std::string name = text(description[SyphonServerDescriptionNameKey]);
    if (app.empty()) {
        return name.empty() ? std::string("Syphon") : name;
    }
    if (name.empty()) {
        return app;
    }
    return app + " - " + name;
}

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}

struct SpoutInput::Impl {
    GLuint texture = 0;
    GLuint readFbo = 0;
    GLuint drawFbo = 0;
    int width = 0;
    int height = 0;
    unsigned long long frame = 0;
    std::vector<unsigned char> pixels;
    SyphonOpenGLClient* client = nil;
    std::string connectedTo;
    double fpsStart = 0.0;
    int fpsFrames = 0;
    SpoutReceiveStatus status;
};

SpoutInput::SpoutInput() : impl_(std::make_unique<Impl>()) {}

SpoutInput::~SpoutInput() {
    release();
}

bool SpoutInput::supported() {
    return true;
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
    std::vector<std::string> list;
    if (gTestPattern) {
        list.push_back(testSenderName());
    }
    @autoreleasepool {
        for (NSDictionary* description in [[SyphonServerDirectory sharedDirectory] servers]) {
            list.push_back(serverLabel(description));
        }
    }
    return list;
}

void SpoutInput::release() {
    if (impl_->client != nil) {
        [impl_->client stop];
        impl_->client = nil;
        logLine("Syphon receiver released: " + impl_->connectedTo);
    }
    if (impl_->readFbo != 0) {
        glDeleteFramebuffers(1, &impl_->readFbo);
        impl_->readFbo = 0;
    }
    if (impl_->drawFbo != 0) {
        glDeleteFramebuffers(1, &impl_->drawFbo);
        impl_->drawFbo = 0;
    }
    if (impl_->texture != 0) {
        glDeleteTextures(1, &impl_->texture);
        impl_->texture = 0;
    }
    impl_->width = 0;
    impl_->height = 0;
    impl_->frame = 0;
    impl_->connectedTo.clear();
    impl_->status = SpoutReceiveStatus{};
}

bool SpoutInput::active() const {
    return impl_->texture != 0;
}

unsigned int SpoutInput::texture() const {
    return impl_->texture;
}

int SpoutInput::width() const {
    return impl_->texture != 0 ? impl_->width : 0;
}

int SpoutInput::height() const {
    return impl_->texture != 0 ? impl_->height : 0;
}

const SpoutReceiveStatus& SpoutInput::status() const {
    return impl_->status;
}

namespace {

void ensureTexture(GLuint& texture, int& currentWidth, int& currentHeight, int width, int height) {
    if (texture != 0 && currentWidth == width && currentHeight == height) {
        return;
    }
    if (texture == 0) {
        glGenTextures(1, &texture);
    }
    GLint previous = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous));
    currentWidth = width;
    currentHeight = height;
}

}

bool SpoutInput::receive(const std::string& preferred, const std::string& excluded) {
    if (gTestPattern) {
        const std::string name = testSenderName();
        const bool wanted = preferred.empty() ? excluded != name : preferred == name;
        if (wanted) {
            if (impl_->client != nil) {
                release();
            }
            ensureTexture(impl_->texture, impl_->width, impl_->height, kSpoutPatternWidth, kSpoutPatternHeight);
            drawSpoutTestPattern(impl_->pixels, impl_->frame);
            GLint previous = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
            glBindTexture(GL_TEXTURE_2D, impl_->texture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kSpoutPatternWidth, kSpoutPatternHeight, GL_RGBA, GL_UNSIGNED_BYTE, impl_->pixels.data());
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous));
            ++impl_->frame;
            impl_->connectedTo = name;
            impl_->status.connected = true;
            impl_->status.hasFrame = true;
            impl_->status.sender = name;
            impl_->status.width = kSpoutPatternWidth;
            impl_->status.height = kSpoutPatternHeight;
            impl_->status.fps = 60.0;
            return true;
        }
    }
    @autoreleasepool {
        NSDictionary* chosen = nil;
        std::string chosenLabel;
        for (NSDictionary* description in [[SyphonServerDirectory sharedDirectory] servers]) {
            const std::string label = serverLabel(description);
            const std::string name = text(description[SyphonServerDescriptionNameKey]);
            const bool match = preferred.empty() ? (label != excluded && name != excluded) : (label == preferred || name == preferred);
            if (match) {
                chosen = description;
                chosenLabel = label;
                break;
            }
        }
        if (chosen == nil) {
            release();
            return false;
        }
        if (impl_->client == nil || impl_->connectedTo != chosenLabel || !impl_->client.isValid) {
            release();
            CGLContextObj context = CGLGetCurrentContext();
            if (context == nullptr) {
                return false;
            }
            impl_->client = [[SyphonOpenGLClient alloc] initWithServerDescription:chosen context:context options:nil newFrameHandler:nil];
            if (impl_->client == nil || !impl_->client.isValid) {
                impl_->client = nil;
                return false;
            }
            impl_->connectedTo = chosenLabel;
            impl_->fpsStart = nowSeconds();
            impl_->fpsFrames = 0;
            logLine("Syphon receiver connected: " + chosenLabel);
        }
        impl_->status.connected = true;
        impl_->status.sender = chosenLabel;
        if (!impl_->client.hasNewFrame && impl_->texture != 0) {
            return true;
        }
        SyphonOpenGLImage* image = [impl_->client newFrameImage];
        if (image == nil) {
            return impl_->texture != 0;
        }
        const int width = static_cast<int>(image.textureSize.width);
        const int height = static_cast<int>(image.textureSize.height);
        if (width <= 0 || height <= 0) {
            return impl_->texture != 0;
        }
        ensureTexture(impl_->texture, impl_->width, impl_->height, width, height);
        if (impl_->readFbo == 0) {
            glGenFramebuffers(1, &impl_->readFbo);
        }
        if (impl_->drawFbo == 0) {
            glGenFramebuffers(1, &impl_->drawFbo);
        }
        GLint previousRead = 0;
        GLint previousDraw = 0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDraw);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, impl_->readFbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_RECTANGLE, image.textureName, 0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, impl_->drawFbo);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, impl_->texture, 0);
        glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_RECTANGLE, 0, 0);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previousDraw));
        image = nil;
        ++impl_->frame;
        ++impl_->fpsFrames;
        const double now = nowSeconds();
        if (now - impl_->fpsStart >= 1.0) {
            impl_->status.fps = static_cast<double>(impl_->fpsFrames) / (now - impl_->fpsStart);
            impl_->fpsStart = now;
            impl_->fpsFrames = 0;
        }
        impl_->status.hasFrame = true;
        impl_->status.width = width;
        impl_->status.height = height;
        return true;
    }
}

}
