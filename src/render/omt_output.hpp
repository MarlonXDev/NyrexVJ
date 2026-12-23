#pragma once

#include "core/frame_sender.hpp"
#include "core/omt_sender.hpp"
#include "render/readback_ring.hpp"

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
    FrameSender sender_;
    ReadbackRing readback_;
    std::string name_;
    mutable std::string error_;
};

}
