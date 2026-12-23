#include "core/ndi_sender.hpp"

#include "core/ndi_runtime.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cstring>
#include <mutex>

namespace nvj {

namespace {

std::mutex lifetimeMutex;

}

struct NdiSender::Impl {
    ndi::Api api;
    void* sender = nullptr;
    std::string name;
    std::string error;
    std::vector<uint8_t> frame;
    std::vector<uint16_t> frame16;
    ndi::VideoFrame loaded{};
    bool hasLoaded = false;
};

NdiSender::NdiSender() : impl_(std::make_unique<Impl>()) {}

NdiSender::~NdiSender() {
    stop();
}

bool NdiSender::available() {
    ndi::Api api;
    std::string error;
    return ndi::loadForSending(api, error);
}

void NdiSender::recheck() {
    ndi::recheck();
}

std::string NdiSender::loadedLibrary() {
    return ndi::loadedLibrary();
}

std::string NdiSender::loadError() {
    return ndi::loadError();
}

void NdiSender::setLibraryOverride(const std::string& path) {
    ndi::setLibraryOverride(path);
}

bool NdiSender::start(const std::string& name) {
    stop();
    impl_->error.clear();
    if (!ndi::loadForSending(impl_->api, impl_->error)) {
        return false;
    }
    impl_->name = name.empty() ? "NyrexVJ" : utf::cut(name, 60);
    ndi::SendCreate create{};
    create.name = impl_->name.c_str();
    create.groups = nullptr;
    create.clockVideo = false;
    create.clockAudio = false;
    std::lock_guard<std::mutex> lock(lifetimeMutex);
    impl_->sender = impl_->api.sendCreate(&create);
    if (!impl_->sender) {
        impl_->error = "NDI sender could not be created";
        return false;
    }
    return true;
}

void NdiSender::stop() {
    if (!impl_->sender) {
        return;
    }
    std::lock_guard<std::mutex> lock(lifetimeMutex);
    impl_->api.sendDestroy(impl_->sender);
    impl_->sender = nullptr;
    impl_->hasLoaded = false;
}

bool NdiSender::active() const {
    return impl_->sender != nullptr;
}

int NdiSender::connections() const {
    if (!impl_->sender) {
        return 0;
    }
    if (!impl_->api.sendConnections) {
        return 1;
    }
    const int count = impl_->api.sendConnections(impl_->sender, 0);
    return count > 0 ? count : 0;
}

bool NdiSender::sendRgbaBottomUp(const uint8_t* rgba, int width, int height, bool alpha) {
    if (!loadRgbaBottomUp(rgba, width, height, alpha)) {
        return false;
    }
    sendLoaded();
    return true;
}

bool NdiSender::sendRgba16BottomUp(const uint16_t* rgba, int width, int height, bool alpha) {
    if (!loadRgba16BottomUp(rgba, width, height, alpha)) {
        return false;
    }
    sendLoaded();
    return true;
}

void NdiSender::sendLoaded() {
    if (impl_->sender && impl_->hasLoaded) {
        impl_->api.sendVideo(impl_->sender, &impl_->loaded);
    }
}

bool NdiSender::loadRgbaBottomUp(const uint8_t* rgba, int width, int height, bool alpha) {
    if (!impl_->sender || !rgba || width <= 0 || height <= 0) {
        return false;
    }
    impl_->hasLoaded = false;
    const size_t stride = static_cast<size_t>(width) * 4u;
    impl_->frame.resize(stride * static_cast<size_t>(height));
    for (int y = 0; y < height; ++y) {
        std::memcpy(impl_->frame.data() + static_cast<size_t>(y) * stride, rgba + static_cast<size_t>(height - 1 - y) * stride, stride);
    }
    ndi::VideoFrame& frame = impl_->loaded;
    frame = ndi::VideoFrame{};
    frame.xres = width;
    frame.yres = height;
    frame.fourCC = alpha ? ndi::kFourCCRgba : ndi::kFourCCRgbx;
    frame.rateN = 60;
    frame.rateD = 1;
    frame.aspect = static_cast<float>(width) / static_cast<float>(height);
    frame.formatType = ndi::kFormatProgressive;
    frame.timecode = ndi::kTimecodeSynthesize;
    frame.data = impl_->frame.data();
    frame.stride = static_cast<int>(stride);
    frame.metadata = nullptr;
    frame.timestamp = ndi::kTimestampUndefined;
    impl_->hasLoaded = true;
    return true;
}

bool NdiSender::loadRgba16BottomUp(const uint16_t* rgba, int width, int height, bool alpha) {
    if (!impl_->sender || !rgba || width <= 1 || height <= 0) {
        return false;
    }
    impl_->hasLoaded = false;
    const int even = width & ~1;
    const size_t plane = static_cast<size_t>(even) * static_cast<size_t>(height);
    impl_->frame16.resize(plane * (alpha ? 3u : 2u));
    uint16_t* luma = impl_->frame16.data();
    uint16_t* chroma = luma + plane;
    uint16_t* alphaPlane = chroma + plane;
    const auto clamp16 = [](double v) {
        return static_cast<uint16_t>(std::clamp(v, 0.0, 65535.0) + 0.5);
    };
    for (int y = 0; y < height; ++y) {
        const uint16_t* row = rgba + static_cast<size_t>(height - 1 - y) * static_cast<size_t>(width) * 4u;
        uint16_t* yRow = luma + static_cast<size_t>(y) * static_cast<size_t>(even);
        uint16_t* cRow = chroma + static_cast<size_t>(y) * static_cast<size_t>(even);
        for (int x = 0; x < even; x += 2) {
            double cb = 0.0;
            double cr = 0.0;
            for (int k = 0; k < 2; ++k) {
                const uint16_t* px = row + static_cast<size_t>(x + k) * 4u;
                const double r = px[0] / 65535.0;
                const double g = px[1] / 65535.0;
                const double b = px[2] / 65535.0;
                const double yv = 0.2126 * r + 0.7152 * g + 0.0722 * b;
                yRow[x + k] = clamp16(4096.0 + yv * 56064.0);
                cb += (b - yv) / 1.8556;
                cr += (r - yv) / 1.5748;
                if (alpha) {
                    alphaPlane[static_cast<size_t>(y) * static_cast<size_t>(even) + static_cast<size_t>(x + k)] = px[3];
                }
            }
            cRow[x] = clamp16(32768.0 + cb * 0.5 * 57344.0);
            cRow[x + 1] = clamp16(32768.0 + cr * 0.5 * 57344.0);
        }
    }
    ndi::VideoFrame& frame = impl_->loaded;
    frame = ndi::VideoFrame{};
    frame.xres = even;
    frame.yres = height;
    frame.fourCC = alpha ? ndi::kFourCCPa16 : ndi::kFourCCP216;
    frame.rateN = 60;
    frame.rateD = 1;
    frame.aspect = static_cast<float>(even) / static_cast<float>(height);
    frame.formatType = ndi::kFormatProgressive;
    frame.timecode = ndi::kTimecodeSynthesize;
    frame.data = reinterpret_cast<uint8_t*>(impl_->frame16.data());
    frame.stride = even * 2;
    frame.metadata = nullptr;
    frame.timestamp = ndi::kTimestampUndefined;
    impl_->hasLoaded = true;
    return true;
}

const std::string& NdiSender::name() const {
    return impl_->name;
}

const std::string& NdiSender::error() const {
    return impl_->error;
}

}
