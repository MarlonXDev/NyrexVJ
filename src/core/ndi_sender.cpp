#include "core/ndi_sender.hpp"

#include "core/ndi_runtime.hpp"
#include "core/utf.hpp"

#include <cstring>
#include <mutex>

namespace nvj {

namespace {

std::mutex lifetimeMutex;

constexpr int kFixedBits = 32;

constexpr int64_t fixedPoint(double value) {
    return static_cast<int64_t>(value * 4294967296.0 + (value < 0.0 ? -0.5 : 0.5));
}

struct FixedRow {
    int64_t red;
    int64_t green;
    int64_t blue;
    int64_t offset;

    uint16_t at(int64_t r, int64_t g, int64_t b) const {
        return static_cast<uint16_t>((r * red + g * green + b * blue + offset) >> kFixedBits);
    }
};

constexpr double kLumaScale = 56064.0 / 65535.0;
constexpr double kChromaScale = 28672.0 / 65535.0;
constexpr FixedRow kLuma{fixedPoint(0.2126 * kLumaScale), fixedPoint(0.7152 * kLumaScale), fixedPoint(0.0722 * kLumaScale), fixedPoint(4096.5)};
constexpr FixedRow kChromaBlue{fixedPoint(-0.2126 * kChromaScale / 1.8556), fixedPoint(-0.7152 * kChromaScale / 1.8556), fixedPoint(0.9278 * kChromaScale / 1.8556), fixedPoint(32768.5)};
constexpr FixedRow kChromaRed{fixedPoint(0.7874 * kChromaScale / 1.5748), fixedPoint(-0.7152 * kChromaScale / 1.5748), fixedPoint(-0.0722 * kChromaScale / 1.5748), fixedPoint(32768.5)};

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
    for (int y = 0; y < height; ++y) {
        const uint16_t* row = rgba + static_cast<size_t>(height - 1 - y) * static_cast<size_t>(width) * 4u;
        uint16_t* yRow = luma + static_cast<size_t>(y) * static_cast<size_t>(even);
        uint16_t* cRow = chroma + static_cast<size_t>(y) * static_cast<size_t>(even);
        const uint16_t* px = row;
        for (int x = 0; x < even; x += 2, px += 8) {
            yRow[x] = kLuma.at(px[0], px[1], px[2]);
            yRow[x + 1] = kLuma.at(px[4], px[5], px[6]);
            const int64_t r = static_cast<int64_t>(px[0]) + px[4];
            const int64_t g = static_cast<int64_t>(px[1]) + px[5];
            const int64_t b = static_cast<int64_t>(px[2]) + px[6];
            cRow[x] = kChromaBlue.at(r, g, b);
            cRow[x + 1] = kChromaRed.at(r, g, b);
        }
        if (alpha) {
            uint16_t* aRow = alphaPlane + static_cast<size_t>(y) * static_cast<size_t>(even);
            for (int x = 0; x < even; ++x) {
                aRow[x] = row[static_cast<size_t>(x) * 4u + 3u];
            }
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
