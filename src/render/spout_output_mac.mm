#define GL_SILENCE_DEPRECATION

#include "render/spout_output.hpp"

#include "core/log.hpp"

#import <Foundation/Foundation.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl3.h>
#import <Syphon/SyphonOpenGLServer.h>

namespace nvj {

struct SpoutOutput::Impl {
    std::string name;
    SyphonOpenGLServer* server = nil;
};

SpoutOutput::SpoutOutput() : impl_(std::make_unique<Impl>()) {}

SpoutOutput::~SpoutOutput() {
    stop();
}

bool SpoutOutput::supported() {
    return true;
}

bool SpoutOutput::start(const std::string& name) {
    stop();
    CGLContextObj context = CGLGetCurrentContext();
    if (context == nullptr) {
        logLine("Syphon output could not start: no OpenGL context");
        return false;
    }
    @autoreleasepool {
        NSString* serverName = [NSString stringWithUTF8String:name.c_str()];
        impl_->server = [[SyphonOpenGLServer alloc] initWithName:serverName != nil ? serverName : @"NyrexVJ" context:context options:nil];
    }
    if (impl_->server == nil) {
        logLine("Syphon output could not start");
        return false;
    }
    impl_->name = name;
    logLine("Syphon output started: " + name);
    return true;
}

void SpoutOutput::stop() {
    if (impl_->server != nil) {
        [impl_->server stop];
        impl_->server = nil;
        logLine("Syphon output stopped: " + impl_->name);
    }
}

void SpoutOutput::send(unsigned int texture, int width, int height) {
    if (impl_->server == nil || texture == 0 || width <= 0 || height <= 0) {
        return;
    }
    @autoreleasepool {
        [impl_->server publishFrameTexture:texture textureTarget:GL_TEXTURE_2D imageRegion:NSMakeRect(0, 0, width, height) textureDimensions:NSMakeSize(width, height) flipped:NO];
    }
}

bool SpoutOutput::active() const {
    return impl_->server != nil;
}

bool SpoutOutput::connected() const {
    return impl_->server != nil && impl_->server.hasClients;
}

const std::string& SpoutOutput::name() const {
    return impl_->name;
}

}
