#include "core/omt_sender.hpp"

#include "core/omt_runtime.hpp"
#include "core/utf.hpp"
#include "nyrexvj_build_info.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <vector>

namespace nvj {

namespace {

std::mutex lifetimeMutex;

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
    omt::MediaFrame loaded{};
    bool hasLoaded = false;

    bool wrap(int width, int height, bool alpha) {
        loaded = omt::MediaFrame{};
        loaded.type = omt::kFrameVideo;
        loaded.timestamp = -1;
        loaded.codec = omt::kCodecBgra;
        loaded.width = width;
        loaded.height = height;
        loaded.stride = width * 4;
        loaded.flags = alpha ? omt::kFlagAlpha : omt::kFlagNone;
        loaded.frameRateN = 60;
        loaded.frameRateD = 1;
        loaded.aspectRatio = static_cast<float>(width) / static_cast<float>(height);
        loaded.colorSpace = omt::kColorSpaceBt709;
        loaded.data = frame.data();
        loaded.dataLength = static_cast<int>(frame.size());
        hasLoaded = true;
        return true;
    }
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
    impl_->name = name.empty() ? "NyrexVJ" : utf::cut(name, 60);
    const int level = quality == omt::kQualityLow || quality == omt::kQualityMedium || quality == omt::kQualityHigh ? quality : omt::kQualityDefault;
    std::lock_guard<std::mutex> lock(lifetimeMutex);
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
    std::lock_guard<std::mutex> lock(lifetimeMutex);
    impl_->api.sendDestroy(impl_->sender);
    impl_->sender = nullptr;
    impl_->hasLoaded = false;
}

bool OmtSender::active() const {
    return impl_->sender != nullptr;
}

int OmtSender::connections() const {
    if (!impl_->sender) {
        return 0;
    }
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
    const int length = impl_->api.sendAddress(impl_->sender, buffer, static_cast<int>(sizeof(buffer)));
    if (length <= 0) {
        return std::string();
    }
    buffer[sizeof(buffer) - 1] = '\0';
    return std::string(buffer);
}

bool OmtSender::sendRgbaBottomUp(const uint8_t* rgba, int width, int height, bool alpha) {
    if (!loadRgbaBottomUp(rgba, width, height, alpha)) {
        return false;
    }
    sendLoaded();
    return true;
}

void OmtSender::sendLoaded() {
    if (impl_->sender && impl_->hasLoaded) {
        impl_->api.send(impl_->sender, &impl_->loaded);
        ++impl_->sent;
    }
}

bool OmtSender::loadRgbaBottomUp(const uint8_t* rgba, int width, int height, bool alpha) {
    if (!impl_->sender || !rgba || width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        return false;
    }
    impl_->hasLoaded = false;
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
    return impl_->wrap(width, height, alpha);
}

bool OmtSender::loadRgba16BottomUp(const uint16_t* rgba, int width, int height, bool alpha) {
    if (!impl_->sender || !rgba || width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        return false;
    }
    impl_->hasLoaded = false;
    const size_t stride = static_cast<size_t>(width) * 4u;
    impl_->frame.resize(stride * static_cast<size_t>(height));
    for (int y = 0; y < height; ++y) {
        const uint16_t* source = rgba + static_cast<size_t>(height - 1 - y) * stride;
        uint8_t* target = impl_->frame.data() + static_cast<size_t>(y) * stride;
        for (int x = 0; x < width; ++x) {
            target[4 * x] = static_cast<uint8_t>(source[4 * x + 2] >> 8);
            target[4 * x + 1] = static_cast<uint8_t>(source[4 * x + 1] >> 8);
            target[4 * x + 2] = static_cast<uint8_t>(source[4 * x] >> 8);
            target[4 * x + 3] = alpha ? static_cast<uint8_t>(source[4 * x + 3] >> 8) : 255;
        }
    }
    return impl_->wrap(width, height, alpha);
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
