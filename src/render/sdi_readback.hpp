#pragma once

#include "core/frame_sender.hpp"
#include "media/sdi_output.hpp"
#include "render/readback_ring.hpp"

#include <memory>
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
    bool active() const { return card_ != nullptr && card_->running(); }
    SdiOutputStatus status() const { return card_ ? card_->status() : SdiOutputStatus{}; }

private:
    std::shared_ptr<SdiOutputSender> card_;
    FrameSender sender_;
    ReadbackRing readback_;
};

}
