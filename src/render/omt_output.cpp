#include "render/omt_output.hpp"

#include "core/frame_sinks.hpp"
#include "core/utf.hpp"

namespace nvj {

OmtOutput::~OmtOutput() {
    stop();
}

bool OmtOutput::start(const std::string& name, int quality) {
    stop();
    name_ = name.empty() ? std::string("NyrexVJ") : utf::cut(name, 60);
    if (!OmtSender::available()) {
        error_ = OmtSender::loadError();
        return false;
    }
    error_.clear();
    return sender_.start(std::make_shared<OmtFrameSink>(name_, quality));
}

void OmtOutput::stop() {
    sender_.stop();
    readback_.release();
}

std::string OmtOutput::address() const {
    return sender_.status().address;
}

unsigned long long OmtOutput::framesSent() const {
    return sender_.status().sent;
}

bool OmtOutput::active() const {
    return sender_.active();
}

int OmtOutput::connections() const {
    return sender_.receivers();
}

const std::string& OmtOutput::name() const {
    return name_;
}

const std::string& OmtOutput::error() const {
    if (error_.empty()) {
        error_ = sender_.status().error;
    }
    return error_;
}

void OmtOutput::send(unsigned int texture, int width, int height) {
    if (!sender_.active() || texture == 0 || width <= 0 || height <= 0) {
        return;
    }
    if (sender_.receivers() <= 0) {
        readback_.release();
        return;
    }
    if (!readback_.prepare(width, height, false)) {
        return;
    }
    while (const std::shared_ptr<FrameLease> lease = readback_.next()) {
        sender_.offer(lease);
    }
    readback_.readTexture(texture, false);
}

}
