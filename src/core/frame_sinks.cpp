#include "core/frame_sinks.hpp"

namespace nvj {

bool NdiFrameSink::open(std::string& error) {
    if (!sender_.start(name_)) {
        error = sender_.error();
        return false;
    }
    return true;
}

void NdiFrameSink::close() {
    sender_.stop();
}

int NdiFrameSink::receivers() {
    return sender_.connections();
}

bool NdiFrameSink::load(const FrameView& view) {
    if (view.deep) {
        return sender_.loadRgba16BottomUp(reinterpret_cast<const std::uint16_t*>(view.pixels), view.width, view.height, view.alpha);
    }
    return sender_.loadRgbaBottomUp(view.pixels, view.width, view.height, view.alpha);
}

void NdiFrameSink::transmit() {
    sender_.sendLoaded();
}

bool OmtFrameSink::open(std::string& error) {
    if (!sender_.start(name_, quality_)) {
        error = sender_.error();
        return false;
    }
    return true;
}

void OmtFrameSink::close() {
    sender_.stop();
}

int OmtFrameSink::receivers() {
    return sender_.connections();
}

std::string OmtFrameSink::address() {
    return sender_.address();
}

bool OmtFrameSink::load(const FrameView& view) {
    if (view.deep) {
        return sender_.loadRgba16BottomUp(reinterpret_cast<const std::uint16_t*>(view.pixels), view.width, view.height, view.alpha);
    }
    return sender_.loadRgbaBottomUp(view.pixels, view.width, view.height, view.alpha);
}

void OmtFrameSink::transmit() {
    sender_.sendLoaded();
}

}
