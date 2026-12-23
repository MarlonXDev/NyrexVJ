#include "media/sdi_output.hpp"

#include "core/guarded.hpp"
#include "core/log.hpp"
#include "core/record_plan.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>

#ifdef NYREXVJ_HAVE_FFMPEG
#include "media/ffmpeg_api.hpp"
extern "C" {
#include <libswscale/swscale.h>
}
#endif

namespace nvj {

const char* sdiStateName(SdiState state) {
    switch (state) {
    case SdiState::Opening:
        return "opening";
    case SdiState::Running:
        return "running";
    case SdiState::Lost:
        return "lost, trying again";
    case SdiState::Failed:
        return "failed";
    default:
        return "off";
    }
}

#ifdef NYREXVJ_HAVE_FFMPEG

namespace {

std::string ffmpegError(const FfmpegApi& api, int code) {
    char text[128] = {};
    api.av_strerror(code, text, sizeof(text));
    return text;
}

}

SdiDevices listSdiDevices() {
    SdiDevices result;
    std::string problem;
    const FfmpegApi* api = ffmpegApi(problem);
    if (api == nullptr) {
        result.problem = "FFmpeg is not loaded (" + problem + ")";
        return result;
    }
    const FfmpegDeviceApi* devices = ffmpegDeviceApi(problem);
    if (devices == nullptr) {
        result.problem = "The FFmpeg device library is not loaded (" + problem + ")";
        return result;
    }
    AVFormatContext* context = nullptr;
    if (api->avformat_alloc_output_context2(&context, nullptr, "decklink", "NyrexVJ") < 0 || context == nullptr) {
        result.problem = "This FFmpeg has no DeckLink output. It needs an FFmpeg built with --enable-decklink, which NyrexVJ does not ship";
        return result;
    }
    result.available = true;
    if (devices->listOutputSinks == nullptr) {
        result.problem = "This FFmpeg cannot list output devices";
        api->avformat_free_context(context);
        return result;
    }
    FfmpegDeviceInfoList* list = nullptr;
    const int listed = devices->listOutputSinks(context->oformat, nullptr, nullptr, &list);
    if (listed < 0 || list == nullptr) {
        result.problem = "No DeckLink device answered (" + ffmpegError(*api, listed) + ")";
    } else {
        for (int i = 0; i < list->count && i < 32; ++i) {
            const FfmpegDeviceInfo* info = list->devices[i];
            if (info == nullptr || info->name == nullptr) {
                continue;
            }
            SdiDevice device;
            device.name = info->name;
            device.description = info->description != nullptr ? info->description : info->name;
            result.devices.push_back(device);
        }
        if (result.devices.empty()) {
            result.problem = "No DeckLink device was found";
        }
    }
    if (list != nullptr) {
        devices->freeList(&list);
    }
    api->avformat_free_context(context);
    return result;
}

struct SdiOutputSender::Impl {
    const FfmpegApi* api = nullptr;
    std::string device;
    std::string muxer;
    int mode = 0;
    std::thread worker;
    std::atomic<bool> stopRequested{false};
    std::atomic<bool> active{false};
    mutable std::mutex mutex;
    std::condition_variable wake;
    std::vector<std::uint8_t> mailbox;
    int mailWidth = 0;
    int mailHeight = 0;
    unsigned long long mailSerial = 0;
    SdiOutputStatus stat;

    AVFormatContext* format = nullptr;
    AVCodecContext* codec = nullptr;
    AVStream* stream = nullptr;
    AVFrame* frame = nullptr;
    AVPacket* packet = nullptr;
    SwsContext* scaler = nullptr;
    std::vector<std::uint8_t> scaled;
    FitRect fitted;
    std::int64_t pts = 0;

    void setState(SdiState state, const std::string& error) {
        std::lock_guard<std::mutex> lock(mutex);
        stat.state = state;
        stat.error = error;
    }

    void closeDevice(bool trailer) {
        if (format != nullptr && trailer) {
            api->av_write_trailer(format);
        }
        if (codec != nullptr) {
            api->avcodec_free_context(&codec);
        }
        if (format != nullptr) {
            if (format->pb != nullptr && format->oformat != nullptr && (format->oformat->flags & AVFMT_NOFILE) == 0) {
                api->avio_closep(&format->pb);
            }
            api->avformat_free_context(format);
            format = nullptr;
        }
        if (frame != nullptr) {
            api->av_frame_free(&frame);
        }
        if (packet != nullptr) {
            api->av_packet_free(&packet);
        }
        if (scaler != nullptr) {
            api->sws_freeContext(scaler);
            scaler = nullptr;
        }
        stream = nullptr;
    }

    bool openDevice(std::string& error) {
        const sdi::Mode& m = sdi::modeAt(mode);
        const int created = api->avformat_alloc_output_context2(&format, nullptr, muxer.c_str(), device.c_str());
        if (created < 0 || format == nullptr) {
            error = "This FFmpeg has no " + muxer + " output";
            return false;
        }
        const bool raw = muxer == "v4l2" || muxer == "rawvideo";
        const AVCodec* encoder = api->avcodec_find_encoder_by_name(raw ? "rawvideo" : "wrapped_avframe");
        if (encoder == nullptr) {
            error = raw ? "This FFmpeg has no rawvideo encoder" : "This FFmpeg has no wrapped_avframe encoder";
            closeDevice(false);
            return false;
        }
        codec = api->avcodec_alloc_context3(encoder);
        stream = api->avformat_new_stream(format, nullptr);
        frame = api->av_frame_alloc();
        packet = api->av_packet_alloc();
        if (codec == nullptr || stream == nullptr || frame == nullptr || packet == nullptr) {
            error = "Out of memory";
            closeDevice(false);
            return false;
        }
        codec->width = m.width;
        codec->height = m.height;
        codec->pix_fmt = AV_PIX_FMT_UYVY422;
        codec->time_base = AVRational{m.rateDen, m.rateNum};
        codec->framerate = AVRational{m.rateNum, m.rateDen};
        codec->field_order = m.interlaced ? AV_FIELD_TT : AV_FIELD_PROGRESSIVE;
        codec->color_primaries = AVCOL_PRI_BT709;
        codec->color_trc = AVCOL_TRC_BT709;
        codec->colorspace = AVCOL_SPC_BT709;
        codec->color_range = AVCOL_RANGE_MPEG;
        int code = api->avcodec_open2(codec, encoder, nullptr);
        if (code < 0) {
            error = "The frame wrapper could not be opened: " + ffmpegError(*api, code);
            closeDevice(false);
            return false;
        }
        api->avcodec_parameters_from_context(stream->codecpar, codec);
        stream->codecpar->field_order = codec->field_order;
        stream->time_base = codec->time_base;
        stream->avg_frame_rate = codec->framerate;
        frame->format = AV_PIX_FMT_UYVY422;
        frame->width = m.width;
        frame->height = m.height;
        if (api->av_frame_get_buffer(frame, 0) < 0) {
            error = "Out of memory";
            closeDevice(false);
            return false;
        }
        if (format->oformat != nullptr && (format->oformat->flags & AVFMT_NOFILE) == 0) {
            code = api->avio_open(&format->pb, device.c_str(), AVIO_FLAG_WRITE);
            if (code < 0) {
                error = "Could not open " + device + ": " + ffmpegError(*api, code);
                closeDevice(false);
                return false;
            }
        }
        AVDictionary* options = nullptr;
        if (muxer == "decklink") {
            api->av_dict_set(&options, "preroll", "0.1", 0);
        }
        code = api->avformat_write_header(format, &options);
        api->av_dict_free(&options);
        if (code < 0) {
            error = std::string("The device did not take ") + m.label + ": " + ffmpegError(*api, code) + ". The card may not offer this mode, or it is in use";
            closeDevice(false);
            return false;
        }
        pts = 0;
        return true;
    }

    bool fill(const std::vector<std::uint8_t>& rgba, int width, int height) {
        const sdi::Mode& m = sdi::modeAt(mode);
        if (api->av_frame_make_writable(frame) < 0) {
            return false;
        }
        if (width == m.width && height == m.height) {
            sdi::rgbaToUyvy(rgba.data(), width, height, static_cast<std::ptrdiff_t>(width) * 4, true, frame->data[0], frame->linesize[0]);
            return true;
        }
        const FitRect fit = fitPicture(width, height, m.width, m.height);
        scaler = api->sws_getCachedContext(scaler, width, height, AV_PIX_FMT_RGBA, fit.width, fit.height, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (scaler == nullptr) {
            return false;
        }
        const size_t needed = static_cast<size_t>(m.width) * static_cast<size_t>(m.height) * 4u;
        if (scaled.size() != needed || fitted.width != fit.width || fitted.height != fit.height) {
            scaled.assign(needed, 0);
            fitted = fit;
        }
        const std::uint8_t* source[1] = {rgba.data() + static_cast<size_t>(height - 1) * static_cast<size_t>(width) * 4u};
        const int sourceStride[1] = {-width * 4};
        std::uint8_t* target[1] = {scaled.data() + (static_cast<size_t>(fit.y) * static_cast<size_t>(m.width) + static_cast<size_t>(fit.x)) * 4u};
        const int targetStride[1] = {m.width * 4};
        api->sws_scale(scaler, source, sourceStride, 0, height, target, targetStride);
        sdi::rgbaToUyvy(scaled.data(), m.width, m.height, static_cast<std::ptrdiff_t>(m.width) * 4, false, frame->data[0], frame->linesize[0]);
        {
            std::lock_guard<std::mutex> lock(mutex);
            stat.scaled = true;
        }
        return true;
    }

    bool writeFrame(std::string& error) {
        frame->pts = pts++;
        int code = api->avcodec_send_frame(codec, frame);
        if (code < 0) {
            error = "The frame could not be handed over: " + ffmpegError(*api, code);
            return false;
        }
        while ((code = api->avcodec_receive_packet(codec, packet)) >= 0) {
            packet->stream_index = stream->index;
            api->av_packet_rescale_ts(packet, codec->time_base, stream->time_base);
            const int written = api->av_interleaved_write_frame(format, packet);
            api->av_packet_unref(packet);
            if (written < 0) {
                error = "The device stopped taking pictures: " + ffmpegError(*api, written);
                return false;
            }
        }
        return true;
    }

    void run() {
        const sdi::Mode& m = sdi::modeAt(mode);
        const auto period = std::chrono::duration<double>(static_cast<double>(m.rateDen) / static_cast<double>(m.rateNum));
        std::vector<std::uint8_t> picture;
        int width = 0;
        int height = 0;
        unsigned long long seen = 0;
        bool open = false;
        auto start = std::chrono::steady_clock::now();
        std::int64_t sent = 0;
        while (!stopRequested.load()) {
            if (!open) {
                setState(SdiState::Opening, std::string());
                std::string error;
                if (openDevice(error)) {
                    open = true;
                    start = std::chrono::steady_clock::now();
                    sent = 0;
                    setState(SdiState::Running, std::string());
                    logLine("SDI output started on " + device + " with " + m.label);
                } else {
                    logLine("SDI output could not start on " + device + ": " + error);
                    setState(SdiState::Lost, error);
                    std::unique_lock<std::mutex> lock(mutex);
                    wake.wait_for(lock, std::chrono::seconds(2), [this]() { return stopRequested.load(); });
                    ++stat.reconnects;
                    continue;
                }
            }
            bool fresh = false;
            {
                std::unique_lock<std::mutex> lock(mutex);
                if (mailSerial != seen && !mailbox.empty()) {
                    fresh = true;
                    if (mailSerial > seen + 1 && seen != 0) {
                        stat.framesDropped += mailSerial - seen - 1;
                    }
                    seen = mailSerial;
                    picture.swap(mailbox);
                    width = mailWidth;
                    height = mailHeight;
                }
            }
            if (picture.empty()) {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait_for(lock, std::chrono::milliseconds(5), [this]() { return stopRequested.load(); });
                continue;
            }
            std::string error;
            if (!fill(picture, width, height) || !writeFrame(error)) {
                if (error.empty()) {
                    error = "The picture could not be converted";
                }
                logLine("SDI output on " + device + " lost: " + error);
                closeDevice(false);
                open = false;
                setState(SdiState::Lost, error);
                continue;
            }
            {
                std::lock_guard<std::mutex> lock(mutex);
                ++stat.framesWritten;
                if (!fresh) {
                    ++stat.framesRepeated;
                }
            }
            ++sent;
            const auto due = start + std::chrono::duration_cast<std::chrono::steady_clock::duration>(period * static_cast<double>(sent - 2));
            std::unique_lock<std::mutex> lock(mutex);
            wake.wait_until(lock, due, [this]() { return stopRequested.load(); });
        }
        if (open) {
            closeDevice(true);
        }
        setState(SdiState::Off, std::string());
    }
};

SdiOutputSender::SdiOutputSender() : impl_(std::make_unique<Impl>()) {}

SdiOutputSender::~SdiOutputSender() {
    stop();
}

bool SdiOutputSender::start(const std::string& device, int modeIndex, std::string& error, const std::string& muxerOverride) {
    stop();
    Impl& d = *impl_;
    std::string problem;
    d.api = ffmpegApi(problem);
    if (d.api == nullptr) {
        error = "FFmpeg is not loaded (" + problem + ")";
        return false;
    }
    ffmpegDeviceApi(problem);
    if (device.empty()) {
        error = "No SDI device is chosen";
        return false;
    }
    if (modeIndex < 0 || modeIndex >= sdi::kModeCount) {
        error = "The SDI mode is not known";
        return false;
    }
    d.device = device;
    d.mode = modeIndex;
    d.muxer = muxerOverride.empty() ? std::string("decklink") : muxerOverride;
    {
        std::lock_guard<std::mutex> lock(d.mutex);
        d.stat = SdiOutputStatus{};
        d.stat.device = device;
        d.stat.mode = sdi::modeAt(modeIndex).label;
        d.mailbox.clear();
        d.mailSerial = 0;
    }
    d.stopRequested = false;
    d.active = true;
    d.worker = std::thread(guarded("SDI output", [this]() { impl_->run(); }));
    return true;
}

void SdiOutputSender::stop() {
    Impl& d = *impl_;
    if (!d.active.exchange(false)) {
        return;
    }
    d.stopRequested = true;
    d.wake.notify_all();
    if (d.worker.joinable()) {
        d.worker.join();
    }
}

bool SdiOutputSender::running() const {
    return impl_->active.load();
}

void SdiOutputSender::submitRgbaBottomUp(const std::uint8_t* pixels, int width, int height) {
    Impl& d = *impl_;
    if (!d.active.load() || pixels == nullptr || width <= 0 || height <= 0) {
        return;
    }
    const size_t bytes = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
    {
        std::lock_guard<std::mutex> lock(d.mutex);
        d.mailbox.assign(pixels, pixels + bytes);
        d.mailWidth = width;
        d.mailHeight = height;
        ++d.mailSerial;
    }
    d.wake.notify_all();
}

SdiOutputStatus SdiOutputSender::status() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->stat;
}

#else

SdiDevices listSdiDevices() {
    SdiDevices result;
    result.problem = "This build of NyrexVJ was made without video support";
    return result;
}

struct SdiOutputSender::Impl {
    SdiOutputStatus stat;
};

SdiOutputSender::SdiOutputSender() : impl_(std::make_unique<Impl>()) {}

SdiOutputSender::~SdiOutputSender() = default;

bool SdiOutputSender::start(const std::string&, int, std::string& error, const std::string&) {
    error = "This build of NyrexVJ was made without video support";
    return false;
}

void SdiOutputSender::stop() {}

bool SdiOutputSender::running() const {
    return false;
}

void SdiOutputSender::submitRgbaBottomUp(const std::uint8_t*, int, int) {}

SdiOutputStatus SdiOutputSender::status() const {
    return impl_->stat;
}

#endif

}
