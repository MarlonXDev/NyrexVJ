#pragma once

#include "media/sdi_output.hpp"

#include <glad/gl.h>

#include <string>

namespace nvj {

class SdiOutput {
public:
    SdiOutput() = default;
    ~SdiOutput();
    SdiOutput(const SdiOutput&) = delete;
    SdiOutput& operator=(const SdiOutput&) = delete;

    bool start(const std::string& device, int modeIndex, std::string& error, const std::string& muxer = std::string());
    void stop();
    void send(unsigned int texture, int width, int height);
    bool active() const { return sender_.running(); }
    SdiOutputStatus status() const { return sender_.status(); }

private:
    void releaseBuffers();

    SdiOutputSender sender_;
    GLuint framebuffer_ = 0;
    GLuint buffers_[2] = {0, 0};
    int width_ = 0;
    int height_ = 0;
    int index_ = 0;
    bool primed_ = false;
};

}
