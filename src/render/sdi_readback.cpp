#include "render/sdi_readback.hpp"

namespace nvj {

namespace {

class SdiFrameSink : public FrameSink {
public:
    explicit SdiFrameSink(std::shared_ptr<SdiOutputSender> card) : card_(std::move(card)) {}
    bool open(std::string&) override { return true; }
    void close() override { card_->stop(); }
    int receivers() override { return card_->running() ? 1 : 0; }
    bool load(const FrameView& view) override {
        card_->submitRgbaBottomUp(view.pixels, view.width, view.height);
        return true;
    }
    void transmit() override {}

private:
    std::shared_ptr<SdiOutputSender> card_;
};

}

SdiOutput::~SdiOutput() {
    stop();
}

bool SdiOutput::start(const std::string& device, int modeIndex, std::string& error, const std::string& muxer) {
    stop();
    const std::shared_ptr<SdiOutputSender> card = std::make_shared<SdiOutputSender>();
    if (!card->start(device, modeIndex, error, muxer)) {
        return false;
    }
    card_ = card;
    return sender_.start(std::make_shared<SdiFrameSink>(card_));
}

void SdiOutput::stop() {
    sender_.stop();
    readback_.release();
    card_.reset();
}

void SdiOutput::send(unsigned int texture, int width, int height) {
    if (!active() || texture == 0 || width <= 0 || height <= 0) {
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
