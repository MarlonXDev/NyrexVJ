#pragma once

#include "core/frame_sender.hpp"
#include "core/ndi_sender.hpp"
#include "render/readback_ring.hpp"

#include <string>

namespace nvj {

class NdiOutput {
public:
    NdiOutput() = default;
    ~NdiOutput();
    NdiOutput(const NdiOutput&) = delete;
    NdiOutput& operator=(const NdiOutput&) = delete;

    bool start(const std::string& name);
    void stop();
    void send(unsigned int texture, int width, int height);
    bool active() const;
    int connections() const;
    const std::string& name() const;
    const std::string& error() const;

private:
    FrameSender sender_;
    ReadbackRing readback_;
    std::string name_;
    mutable std::string error_;
};

}
