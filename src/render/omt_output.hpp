#pragma once

#include "core/omt_sender.hpp"

#include <glad/gl.h>

#include <string>

namespace nvj {

class OmtOutput {
public:
    OmtOutput() = default;
    ~OmtOutput();
    OmtOutput(const OmtOutput&) = delete;
    OmtOutput& operator=(const OmtOutput&) = delete;

    bool start(const std::string& name, int quality = 0);
    void stop();
    void send(unsigned int texture, int width, int height);
    bool active() const;
    int connections() const;
    const std::string& name() const;
    const std::string& error() const;
    std::string address() const;
    unsigned long long framesSent() const;

private:
    void releaseBuffers();

    OmtSender sender_;
    GLuint framebuffer_ = 0;
    GLuint buffers_[2] = {0, 0};
    int width_ = 0;
    int height_ = 0;
    int index_ = 0;
    bool primed_ = false;
    int receivers_ = 0;
};

}
