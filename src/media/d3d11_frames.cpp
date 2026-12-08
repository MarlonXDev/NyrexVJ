#include "media/d3d11_frames.hpp"

#if defined(_WIN32) && defined(NYREXVJ_HAVE_FFMPEG)

#include <d3d11.h>

extern "C" {
#include <libavutil/frame.h>
#include <libavutil/hwcontext.h>
#include <libavutil/hwcontext_d3d11va.h>
#include <libavutil/pixfmt.h>
}

#include <array>
#include <atomic>
#include <cstdint>

namespace nvj {

namespace {

constexpr int kSlots = 8;

std::atomic<unsigned long long> g_generation{1};

template <typename T>
void releaseCom(T*& object) {
    if (object != nullptr) {
        object->Release();
        object = nullptr;
    }
}

struct Slot {
    ID3D11Texture2D* texture = nullptr;
    ID3D11VideoProcessorOutputView* view = nullptr;
    unsigned long long generation = 0;
    std::shared_ptr<std::atomic<bool>> busy = std::make_shared<std::atomic<bool>>(false);
};

}

struct D3D11FrameConverter::Impl {
    ID3D11Device* device = nullptr;
    ID3D11VideoDevice* videoDevice = nullptr;
    ID3D11VideoContext* videoContext = nullptr;
    ID3D11VideoProcessorEnumerator* enumerator = nullptr;
    ID3D11VideoProcessor* processor = nullptr;
    int width = 0;
    int height = 0;
    std::array<Slot, kSlots> slots{};

    void releaseAll() {
        for (Slot& slot : slots) {
            releaseCom(slot.view);
            releaseCom(slot.texture);
            slot.busy = std::make_shared<std::atomic<bool>>(false);
        }
        releaseCom(processor);
        releaseCom(enumerator);
        releaseCom(videoContext);
        releaseCom(videoDevice);
        releaseCom(device);
        width = 0;
        height = 0;
    }

    bool prepare(AVD3D11VADeviceContext& hw, int w, int h, std::string& error) {
        if (device == hw.device && width == w && height == h && processor != nullptr) {
            return true;
        }
        releaseAll();
        device = hw.device;
        device->AddRef();
        videoDevice = hw.video_device;
        videoDevice->AddRef();
        videoContext = hw.video_context;
        videoContext->AddRef();
        D3D11_VIDEO_PROCESSOR_CONTENT_DESC content = {};
        content.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
        content.InputWidth = static_cast<UINT>(w);
        content.InputHeight = static_cast<UINT>(h);
        content.OutputWidth = static_cast<UINT>(w);
        content.OutputHeight = static_cast<UINT>(h);
        content.Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
        if (FAILED(videoDevice->CreateVideoProcessorEnumerator(&content, &enumerator))) {
            error = "the graphics card offers no video processor for this size";
            releaseAll();
            return false;
        }
        UINT support = 0;
        if (FAILED(enumerator->CheckVideoProcessorFormat(DXGI_FORMAT_B8G8R8A8_UNORM, &support)) || (support & D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_OUTPUT) == 0) {
            error = "the video processor cannot write BGRA pictures";
            releaseAll();
            return false;
        }
        if (FAILED(videoDevice->CreateVideoProcessor(enumerator, 0, &processor))) {
            error = "the video processor could not be created";
            releaseAll();
            return false;
        }
        for (Slot& slot : slots) {
            D3D11_TEXTURE2D_DESC desc = {};
            desc.Width = static_cast<UINT>(w);
            desc.Height = static_cast<UINT>(h);
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(device->CreateTexture2D(&desc, nullptr, &slot.texture))) {
                error = "the picture textures could not be created";
                releaseAll();
                return false;
            }
            D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC viewDesc = {};
            viewDesc.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
            if (FAILED(videoDevice->CreateVideoProcessorOutputView(slot.texture, enumerator, &viewDesc, &slot.view))) {
                error = "the video processor cannot write into the picture textures";
                releaseAll();
                return false;
            }
            slot.generation = g_generation.fetch_add(1);
        }
        width = w;
        height = h;
        return true;
    }
};

D3D11FrameConverter::D3D11FrameConverter() : impl_(std::make_unique<Impl>()) {}

D3D11FrameConverter::~D3D11FrameConverter() {
    release();
}

bool D3D11FrameConverter::built() {
    return true;
}

void D3D11FrameConverter::release() {
    if (impl_) {
        impl_->releaseAll();
    }
}

bool D3D11FrameConverter::convert(const AVFrame& frame, std::shared_ptr<GpuSurface>& out, std::string& error) {
    out.reset();
    if (frame.format != AV_PIX_FMT_D3D11 || frame.hw_frames_ctx == nullptr || frame.data[0] == nullptr) {
        error = "the picture is not a Direct3D 11 surface";
        return false;
    }
    const AVHWFramesContext* frames = reinterpret_cast<const AVHWFramesContext*>(frame.hw_frames_ctx->data);
    if (frames->sw_format != AV_PIX_FMT_NV12) {
        error = "only 8 bit NV12 pictures are handed over";
        return false;
    }
    AVD3D11VADeviceContext* hw = static_cast<AVD3D11VADeviceContext*>(frames->device_ctx->hwctx);
    if (hw == nullptr || hw->device == nullptr || hw->video_device == nullptr || hw->video_context == nullptr || hw->device_context == nullptr) {
        error = "the decoder has no Direct3D 11 video device";
        return false;
    }
    const int w = frame.width;
    const int h = frame.height;
    if (w <= 0 || h <= 0) {
        error = "the picture has no size";
        return false;
    }
    hw->lock(hw->lock_ctx);
    bool ok = impl_->prepare(*hw, w, h, error);
    Slot* free = nullptr;
    if (ok) {
        for (Slot& slot : impl_->slots) {
            bool expected = false;
            if (slot.busy->compare_exchange_strong(expected, true)) {
                free = &slot;
                break;
            }
        }
        if (free == nullptr) {
            error = "all picture textures are still in use";
            ok = false;
        }
    }
    ID3D11VideoProcessorInputView* input = nullptr;
    if (ok) {
        D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC inputDesc = {};
        inputDesc.FourCC = 0;
        inputDesc.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
        inputDesc.Texture2D.MipSlice = 0;
        inputDesc.Texture2D.ArraySlice = static_cast<UINT>(reinterpret_cast<intptr_t>(frame.data[1]));
        ID3D11Texture2D* source = reinterpret_cast<ID3D11Texture2D*>(frame.data[0]);
        if (FAILED(impl_->videoDevice->CreateVideoProcessorInputView(source, impl_->enumerator, &inputDesc, &input))) {
            error = "the decoded picture cannot be read by the video processor";
            ok = false;
        }
    }
    if (ok) {
        D3D11_VIDEO_PROCESSOR_COLOR_SPACE in = {};
        const bool bt601 = frame.colorspace == AVCOL_SPC_BT470BG || frame.colorspace == AVCOL_SPC_SMPTE170M;
        in.YCbCr_Matrix = bt601 ? 0 : 1;
        in.Nominal_Range = frame.color_range == AVCOL_RANGE_JPEG ? D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_0_255 : D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_16_235;
        D3D11_VIDEO_PROCESSOR_COLOR_SPACE outSpace = {};
        outSpace.RGB_Range = 0;
        impl_->videoContext->VideoProcessorSetStreamColorSpace(impl_->processor, 0, &in);
        impl_->videoContext->VideoProcessorSetOutputColorSpace(impl_->processor, &outSpace);
        impl_->videoContext->VideoProcessorSetStreamFrameFormat(impl_->processor, 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);
        RECT rect = {0, 0, static_cast<LONG>(w), static_cast<LONG>(h)};
        impl_->videoContext->VideoProcessorSetStreamSourceRect(impl_->processor, 0, TRUE, &rect);
        impl_->videoContext->VideoProcessorSetStreamDestRect(impl_->processor, 0, TRUE, &rect);
        impl_->videoContext->VideoProcessorSetOutputTargetRect(impl_->processor, TRUE, &rect);
        D3D11_VIDEO_PROCESSOR_STREAM stream = {};
        stream.Enable = TRUE;
        stream.pInputSurface = input;
        if (FAILED(impl_->videoContext->VideoProcessorBlt(impl_->processor, free->view, 0, 1, &stream))) {
            error = "the video processor could not convert the picture";
            ok = false;
        } else {
            hw->device_context->Flush();
        }
    }
    releaseCom(input);
    hw->unlock(hw->lock_ctx);
    if (!ok) {
        if (free != nullptr) {
            free->busy->store(false);
        }
        return false;
    }
    auto surface = std::make_shared<GpuSurface>();
    surface->kind = GpuSurfaceKind::D3D11Bgra;
    surface->device = impl_->device;
    surface->texture = free->texture;
    surface->generation = free->generation;
    surface->width = w;
    surface->height = h;
    free->texture->AddRef();
    impl_->device->AddRef();
    ID3D11Texture2D* texture = free->texture;
    ID3D11Device* device = impl_->device;
    surface->textureRef = std::shared_ptr<void>(texture, [device](void* object) {
        static_cast<ID3D11Texture2D*>(object)->Release();
        device->Release();
    });
    std::shared_ptr<std::atomic<bool>> busy = free->busy;
    surface->slot = std::shared_ptr<void>(nullptr, [busy](void*) { busy->store(false); });
    out = std::move(surface);
    return true;
}

}

#else

namespace nvj {

struct D3D11FrameConverter::Impl {};

D3D11FrameConverter::D3D11FrameConverter() = default;
D3D11FrameConverter::~D3D11FrameConverter() = default;

bool D3D11FrameConverter::built() {
    return false;
}

bool D3D11FrameConverter::convert(const AVFrame&, std::shared_ptr<GpuSurface>& out, std::string& error) {
    out.reset();
    error = "the hand-over of decoded pictures to OpenGL is only built for Windows";
    return false;
}

void D3D11FrameConverter::release() {}

}

#endif
