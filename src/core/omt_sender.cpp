#include "core/omt_sender.hpp"

#include "core/omt_runtime.hpp"
#include "nyrexvj_build_info.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <vector>

namespace nvj {

namespace {

std::mutex sendMutex;

void copyText(char* out, const std::string& text) {
    const size_t n = std::min(text.size(), static_cast<size_t>(omt::kMaxString - 1));
    std::memcpy(out, text.data(), n);
    out[n] = '\0';
}

}

struct OmtSender::Impl {
    omt::Api api;
    long long* sender = nullptr;
    std::string name;
    std::string error;
    std::vector<uint8_t> frame;
    unsigned long long sent = 0;
};

OmtSender::OmtSender() : impl_(std::make_unique<Impl>()) {}

OmtSender::~OmtSender() {
    stop();
}

bool OmtSender::available() {
    omt::Api api;
    std::string error;
    return omt::load(api, error) && api.canSend();
}

std::string OmtSender::loadError() {
    return omt::loadError();
}

bool OmtSender::start(const std::string& name, int quality) {
    stop();
    impl_->error.clear();
    if (!omt::load(impl_->api, impl_->error)) {
        return false;
    }
    if (!impl_->api.canSend()) {
        impl_->error = "This OMT library cannot send";
        return false;
    }
    impl_->name = name.empty() ? "NyrexVJ" : name.substr(0, 60);
    const int level = quality == omt::kQualityLow || quality == omt::kQualityMedium || quality == omt::kQualityHigh ? quality : omt::kQualityDefault;
    std::lock_guard<std::mutex> lock(sendMutex);
    impl_->sender = impl_->api.sendCreate(impl_->name.c_str(), level);
    if (!impl_->sender) {
        impl_->error = "OMT sender could not be created";
        return false;
    }
    if (impl_->api.sendInfo) {
        omt::SenderInfo info{};
        copyText(info.productName, "NyrexVJ");
        copyText(info.manufacturer, "NyrexFur");
        copyText(info.version, NYREXVJ_VERSION);
        impl_->api.sendInfo(impl_->sender, &info);
    }
    impl_->sent = 0;
    return true;
}

void OmtSender::stop() {
    if (!impl_->sender) {
        return;
    }
    std::lock_guard<std::mutex> lock(sendMutex);
    impl_->api.sendDestroy(impl_->sender);
    impl_->sender = nullptr;
}

bool OmtSender::active() const {
    return impl_->sender != nullptr;
}

int OmtSender::connections() const {
    if (!impl_->sender) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(sendMutex);
    if (!impl_->api.sendConnections) {
        return 1;
    }
    const int count = impl_->api.sendConnections(impl_->sender);
    return count > 0 ? count : 0;
}

std::string OmtSender::address() const {
    if (!impl_->sender || !impl_->api.sendAddress) {
        return std::string();
    }
    char buffer[omt::kMaxString] = {};
    std::lock_guard<std::mutex> lock(sendMutex);
    const int length = impl_->api.sendAddress(impl_->sender, buffer, static_cast<int>(sizeof(buffer)));
    if (length <= 0) {
        return std::string();
    }
    buffer[sizeof(buffer) - 1] = '\0';
    return std::string(buffer);
}

bool OmtSender::sendRgbaBottomUp(const uint8_t* rgba, int width, int height, bool alpha) {
    if (!impl_->sender || !rgba || width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        return false;
    }
    const size_t stride = static_cast<size_t>(width) * 4u;
    impl_->frame.resize(stride * static_cast<size_t>(height));
    for (int y = 0; y < height; ++y) {
        const uint8_t* source = rgba + static_cast<size_t>(height - 1 - y) * stride;
        uint8_t* target = impl_->frame.data() + static_cast<size_t>(y) * stride;
        for (int x = 0; x < width; ++x) {
            target[4 * x] = source[4 * x + 2];
            target[4 * x + 1] = source[4 * x + 1];
            target[4 * x + 2] = source[4 * x];
            target[4 * x + 3] = alpha ? source[4 * x + 3] : 255;
        }
    }
    omt::MediaFrame frame{};
    frame.type = omt::kFrameVideo;
    frame.timestamp = -1;
    frame.codec = omt::kCodecBgra;
    frame.width = width;
    frame.height = height;
    frame.stride = static_cast<int>(stride);
    frame.flags = alpha ? omt::kFlagAlpha : omt::kFlagNone;
    frame.frameRateN = 60;
    frame.frameRateD = 1;
    frame.aspectRatio = static_cast<float>(width) / static_cast<float>(height);
    frame.colorSpace = omt::kColorSpaceBt709;
    frame.data = impl_->frame.data();
    frame.dataLength = static_cast<int>(impl_->frame.size());
    std::lock_guard<std::mutex> lock(sendMutex);
    impl_->api.send(impl_->sender, &frame);
    ++impl_->sent;
    return true;
}

unsigned long long OmtSender::framesSent() const {
    return impl_->sent;
}

const std::string& OmtSender::name() const {
    return impl_->name;
}

const std::string& OmtSender::error() const {
    return impl_->error;
}

}
