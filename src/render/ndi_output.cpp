#include "render/ndi_output.hpp"

#include "core/frame_sinks.hpp"
#include "core/utf.hpp"

namespace nvj {

NdiOutput::~NdiOutput() {
    stop();
}

bool NdiOutput::start(const std::string& name) {
    stop();
    name_ = name.empty() ? std::string("NyrexVJ") : utf::cut(name, 60);
    if (!NdiSender::available()) {
        error_ = NdiSender::loadError();
        return false;
    }
    error_.clear();
    return sender_.start(std::make_shared<NdiFrameSink>(name_));
}

void NdiOutput::stop() {
    sender_.stop();
    readback_.release();
}

bool NdiOutput::active() const {
    return sender_.active();
}

int NdiOutput::connections() const {
    return sender_.receivers();
}

const std::string& NdiOutput::name() const {
    return name_;
}

const std::string& NdiOutput::error() const {
    if (error_.empty()) {
        error_ = sender_.status().error;
    }
    return error_;
}

void NdiOutput::send(unsigned int texture, int width, int height) {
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
