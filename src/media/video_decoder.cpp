#include "media/video_decoder.hpp"
#include "media/d3d11_frames.hpp"

#include "core/guarded.hpp"
#include "core/log.hpp"
#include "core/video_color.hpp"
#include "media/copy_ledger.hpp"
#include "media/ffmpeg_api.hpp"
#include "media/media_image.hpp"

#include <filesystem>

namespace nvj {

std::string ffmpegDirectory() {
    const std::u8string text = (std::filesystem::path(userDataDir()) / "ffmpeg").u8string();
    return std::string(text.begin(), text.end());
}

const char* decodePathName(DecodePath path) {
    switch (path) {
    case DecodePath::Software:
        return "software";
    case DecodePath::Hardware:
        return "hardware";
    case DecodePath::HapGpu:
        return "hap-gpu";
    case DecodePath::HapCpu:
        return "hap-cpu";
    case DecodePath::HardwareGpuFrame:
        return "hardware-gpu-frame";
    default:
        return "none";
    }
}

const char* videoTransferName(int code) {
    if (code == 16) {
        return "PQ";
    }
    if (code == 18) {
        return "HLG";
    }
    return "";
}

const char* videoDecodeModeName(VideoDecodeMode mode) {
    switch (mode) {
    case VideoDecodeMode::PreferHardware:
        return "hardware";
    case VideoDecodeMode::ForceSoftware:
        return "software";
    default:
        return "auto";
    }
}

VideoDecodeMode videoDecodeModeFromName(const std::string& name) {
    if (name == "hardware") {
        return VideoDecodeMode::PreferHardware;
    }
    if (name == "software") {
        return VideoDecodeMode::ForceSoftware;
    }
    return VideoDecodeMode::Auto;
}

}

#ifdef NYREXVJ_HAVE_FFMPEG

extern "C" {
#include <libavutil/mastering_display_metadata.h>
}

#include "media/frame_convert.hpp"
#include "media/hap.hpp"
#include "media/video_hardware.hpp"
#include "media/video_hardware_internal.hpp"
#include "media/video_path.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

namespace nvj {

namespace {

constexpr size_t kQueueLimit = 5;
constexpr double kSeekBehind = 0.35;
constexpr double kSeekAhead = 1.5;
constexpr int kMaxFailures = 200;
constexpr int kMaxHardwareFailures = 24;
constexpr int kEmptyPassWaitMs = 50;
constexpr int kProbePackets = 160;
constexpr int kOpenTimeoutSeconds = 20;
constexpr unsigned long long kReverseBudget = 96ull * 1024ull * 1024ull;
constexpr int kMinReverseFrames = 6;
constexpr int kMaxReverseFrames = 16;

using Buffer = std::vector<uint8_t>;

bool hasAlphaFormat(const FfmpegApi& api, int format) {
    const AVPixFmtDescriptor* descriptor = api.av_pix_fmt_desc_get(static_cast<AVPixelFormat>(format));
    return descriptor != nullptr && (descriptor->flags & AV_PIX_FMT_FLAG_ALPHA) != 0;
}

std::string streamSummary(const FfmpegApi& api, const AVCodecParameters* parameters, const std::string& codec, int width, int height) {
    std::string text = "Video: " + codec + " " + std::to_string(width) + "x" + std::to_string(height);
    const char* format = parameters != nullptr ? api.av_get_pix_fmt_name(static_cast<AVPixelFormat>(parameters->format)) : nullptr;
    if (format != nullptr) {
        text += " ";
        text += format;
    }
    return text;
}

int ceilShift(int value, int shift) {
    return -((-value) >> shift);
}

int decoderThreadCount(AVCodecID codec, int width, int height) {
    const int cores = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    int threads = std::clamp(cores / 4, 1, 4);
    if (static_cast<long long>(width) * static_cast<long long>(height) > 2600000ll) {
        threads = std::clamp(cores / 3, 2, 6);
    } else if (codec != AV_CODEC_ID_H264 && cores >= 4) {
        threads = std::max(threads, 2);
    }
    return std::min(threads, cores);
}

HdrRational toRational(const AVRational& value) {
    return {value.num, value.den};
}

HdrStreamInfo readHdrSideData(const FfmpegApi& api, const AVFrame& frame) {
    HdrRawMastering mastering;
    HdrRawLight light;
    bool haveMastering = false;
    bool haveLight = false;
    const AVFrameSideData* masteringData = api.av_frame_get_side_data(&frame, AV_FRAME_DATA_MASTERING_DISPLAY_METADATA);
    if (masteringData != nullptr && masteringData->data != nullptr && masteringData->size >= sizeof(AVMasteringDisplayMetadata)) {
        AVMasteringDisplayMetadata raw;
        std::memcpy(&raw, masteringData->data, sizeof(raw));
        for (size_t colour = 0; colour < 3; ++colour) {
            for (size_t axis = 0; axis < 2; ++axis) {
                mastering.primaries[colour][axis] = toRational(raw.display_primaries[colour][axis]);
            }
        }
        mastering.whitePoint = {toRational(raw.white_point[0]), toRational(raw.white_point[1])};
        mastering.minLuminance = toRational(raw.min_luminance);
        mastering.maxLuminance = toRational(raw.max_luminance);
        mastering.hasPrimaries = raw.has_primaries != 0;
        mastering.hasLuminance = raw.has_luminance != 0;
        haveMastering = true;
    }
    const AVFrameSideData* lightData = api.av_frame_get_side_data(&frame, AV_FRAME_DATA_CONTENT_LIGHT_LEVEL);
    if (lightData != nullptr && lightData->data != nullptr && lightData->size >= sizeof(AVContentLightMetadata)) {
        AVContentLightMetadata raw;
        std::memcpy(&raw, lightData->data, sizeof(raw));
        light.maxCll = raw.MaxCLL;
        light.maxFall = raw.MaxFALL;
        haveLight = true;
    }
    return hdrStreamInfo(haveMastering ? &mastering : nullptr, haveLight ? &light : nullptr);
}

int colorMatrix(const AVFrame& frame) {
    return resolveMatrixClass(rawCode(frame.colorspace), frame.height);
}

bool describeFrame(const FfmpegApi& api, const AVFrame& frame, VideoFrame& out) {
    if (frame.width <= 0 || frame.height <= 0) {
        return false;
    }
    const AVPixelFormat format = static_cast<AVPixelFormat>(frame.format);
    const AVPixFmtDescriptor* d = api.av_pix_fmt_desc_get(format);
    if (d == nullptr) {
        return false;
    }
    constexpr uint64_t kRejected = AV_PIX_FMT_FLAG_RGB | AV_PIX_FMT_FLAG_PAL | AV_PIX_FMT_FLAG_BITSTREAM | AV_PIX_FMT_FLAG_BE | AV_PIX_FMT_FLAG_HWACCEL | AV_PIX_FMT_FLAG_FLOAT;
    if ((d->flags & kRejected) != 0 || (d->flags & AV_PIX_FMT_FLAG_PLANAR) == 0) {
        return false;
    }
    const bool alpha = (d->flags & AV_PIX_FMT_FLAG_ALPHA) != 0;
    if (d->nb_components != (alpha ? 4 : 3)) {
        return false;
    }
    const int depth = d->comp[0].depth;
    if (depth < 8 || depth > 16) {
        return false;
    }
    for (int i = 1; i < d->nb_components; ++i) {
        if (d->comp[i].depth != depth) {
            return false;
        }
    }
    const int bytes = depth > 8 ? 2 : 1;
    const int shift = d->comp[0].shift;
    if (shift != 0 && shift != 16 - depth) {
        return false;
    }
    const bool semi = d->comp[1].plane == d->comp[2].plane;
    int planeCount = 0;
    if (semi) {
        if (alpha || d->comp[1].plane != 1 || d->comp[1].step != 2 * bytes || d->comp[2].step != 2 * bytes || d->comp[1].offset != 0 || d->comp[2].offset != bytes || d->comp[0].plane != 0 || d->comp[0].step != bytes) {
            return false;
        }
        planeCount = 2;
    } else {
        for (int i = 0; i < d->nb_components; ++i) {
            if (d->comp[i].plane != i || d->comp[i].step != bytes || d->comp[i].offset != 0) {
                return false;
            }
        }
        planeCount = d->nb_components;
    }
    for (int i = 0; i < planeCount; ++i) {
        if (frame.data[i] == nullptr || frame.linesize[i] <= 0) {
            return false;
        }
    }
    const int chromaWidth = ceilShift(frame.width, d->log2_chroma_w);
    const int chromaHeight = ceilShift(frame.height, d->log2_chroma_h);
    out.layout = semi ? VideoLayout::SemiPlanar : VideoLayout::Planar;
    out.compressed = CompressedFormat::None;
    out.planeCount = planeCount;
    out.planes = {};
    out.planes[0] = {frame.data[0], frame.width, frame.height, frame.linesize[0], 1, bytes};
    if (semi) {
        out.planes[1] = {frame.data[1], chromaWidth, chromaHeight, frame.linesize[1], 2, bytes};
    } else {
        out.planes[1] = {frame.data[1], chromaWidth, chromaHeight, frame.linesize[1], 1, bytes};
        out.planes[2] = {frame.data[2], chromaWidth, chromaHeight, frame.linesize[2], 1, bytes};
        if (alpha) {
            out.planes[3] = {frame.data[3], frame.width, frame.height, frame.linesize[3], 1, bytes};
        }
    }
    out.width = frame.width;
    out.height = frame.height;
    out.bitDepth = depth;
    out.msbAligned = shift != 0;
    const char* name = api.av_get_pix_fmt_name(format);
    out.matrix = colorMatrix(frame);
    out.transfer = rawCode(frame.color_trc);
    out.primaries = rawCode(frame.color_primaries);
    out.fullRange = resolveFullRange(out.matrix, rawCode(frame.color_range), name != nullptr && std::strncmp(name, "yuvj", 4) == 0);
    out.hasAlpha = alpha;
    return true;
}


}

struct VideoDecoder::Impl {
    const FfmpegApi* api = nullptr;
    VideoOptions options;
    AVFormatContext* format = nullptr;
    AVCodecContext* codec = nullptr;
    SwsContext* scaler = nullptr;
    AVPacket* packet = nullptr;
    AVFrame* frame = nullptr;
    HardwareSetup hardware;
    bool hardwareActive = false;
    bool hapDirect = false;
    CompressedFormat hapFormat = CompressedFormat::None;
    size_t hapBytes = 0;
    int stream = -1;
    double timeBase = 0.0;
    double startTime = 0.0;
    double duration = 0.0;
    double framePeriod = 1.0 / 30.0;
    int sourceWidth = 0;
    int sourceHeight = 0;
    int outWidth = 0;
    int outHeight = 0;
    VideoInfo info;
    VideoStatus status;
    bool opened = false;

    std::thread worker;
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::shared_ptr<VideoFrame>> queue;
    std::shared_ptr<VideoFrame> shown;
    std::vector<std::shared_ptr<Buffer>> pool;
    std::vector<uint8_t> ycocgScratch;
    std::atomic<double> want{0.0};
    std::atomic<bool> stop{false};
    std::atomic<bool> broken{false};
    std::atomic<double> decodeMs{0.0};
    std::atomic<double> firstPictureMs{0.0};
    std::atomic<int> transferCode{2};
    std::atomic<int> primariesCode{0};
    std::atomic<int> matrixCode{2};
    std::atomic<bool> colorSeen{false};
    std::atomic<bool> dolbyVisionSeen{false};
    std::atomic<bool> hdr10PlusSeen{false};
    HdrStreamInfo hdrLatest;
    HdrStreamInfo hdrShared;
    std::atomic<double> downloadMs{0.0};
    std::atomic<unsigned long long> downloads{0};
    D3D11FrameConverter gpuConverter;
    std::shared_ptr<std::atomic<bool>> gpuRefused = std::make_shared<std::atomic<bool>>(false);
    std::atomic<unsigned long long> gpuFrameCount{0};
    std::atomic<bool> gpuStopped{false};
    std::atomic<bool> gpuAllowed{true};
    bool gpuPlanned = false;
    std::string gpuNote;
    std::atomic<unsigned long long> downloadBytes{0};
    std::atomic<unsigned long long> cpuConversions{0};
    std::chrono::steady_clock::time_point openedAt = std::chrono::steady_clock::now();
    std::atomic<unsigned long long> decoded{0};
    std::atomic<unsigned long long> dropped{0};
    std::atomic<unsigned long long> underruns{0};
    std::string reason;
    std::string pixelFormat;
    unsigned long long nextId = 1;

    double rangeIn = 0.0;
    double rangeLen = 0.0;
    bool rangeCustom = false;
    double pendingIn = 0.0;
    double pendingLen = 0.0;
    bool pendingCustom = false;
    bool configDirty = false;
    bool jumpPending = false;
    bool seekPending = false;
    bool fallbackShown = false;
    bool reverseMode = false;
    bool collecting = false;
    bool segmentDone = false;
    double reverseLimit = 0.0;
    double skipTolerance = 0.5;
    int stepEpoch = 0;
    size_t frameBytes = 0;
    size_t poolLimit = kQueueLimit + 4;
    std::vector<std::shared_ptr<VideoFrame>> collected;
    std::atomic<int> epoch{0};
    std::atomic<bool> reverseWanted{false};
    std::atomic<bool> exact{false};
    std::atomic<bool> finished{false};
    std::atomic<unsigned long long> exactMisses{0};
    std::condition_variable ready;
    std::atomic<int> reverseWindow{8};
    std::atomic<unsigned long long> seeks{0};

    long long loops = 0;
    double windowStart = 0.0;
    double decodedUntil = 0.0;
    double skipUntil = -1.0;
    bool draining = false;
    bool ended = false;
    bool starving = false;
    int failures = 0;
    double workSeconds = 0.0;
    bool announcedFormat = false;
    std::string sourcePath;
    double streamLength = 0.0;
    unsigned long long passFrames = 0;
    unsigned long long totalFrames = 0;
    double passLast = -1.0;
    int emptyPasses = 0;
    std::string notice;
    std::string lastReadProblem;
    std::atomic<unsigned long long> readErrors{0};

    std::chrono::steady_clock::time_point openDeadline{};

    Impl() { noteHeld(Held::Decoder, true); }

    ~Impl() {
        shutdown();
        noteHeld(Held::Decoder, false);
    }

    static int interrupted(void* self) {
        const Impl* decoder = static_cast<const Impl*>(self);
        if (decoder->stop.load()) {
            return 1;
        }
        return !decoder->opened && decoder->openDeadline != std::chrono::steady_clock::time_point{} && std::chrono::steady_clock::now() > decoder->openDeadline ? 1 : 0;
    }

    int failureLimit() const {
        return hardwareActive ? kMaxHardwareFailures : kMaxFailures;
    }

    void fail(const std::string& text) {
        std::lock_guard<std::mutex> lock(mutex);
        if (!broken.load()) {
            reason = text;
            broken.store(true);
        }
        ready.notify_all();
    }

    void shutdown() {
        stop.store(true);
        wake.notify_all();
        if (worker.joinable()) {
            worker.join();
        }
        if (api != nullptr) {
            if (scaler != nullptr) {
                api->sws_freeContext(scaler);
                scaler = nullptr;
            }
            if (frame != nullptr) {
                api->av_frame_free(&frame);
            }
            if (packet != nullptr) {
                api->av_packet_free(&packet);
            }
            if (codec != nullptr) {
                api->avcodec_free_context(&codec);
            }
            releaseHardware(*api, hardware);
            if (format != nullptr) {
                api->avformat_close_input(&format);
            }
        }
        opened = false;
    }

    std::shared_ptr<Buffer> takeBuffer(size_t size) {
        for (const std::shared_ptr<Buffer>& candidate : pool) {
            if (candidate.use_count() == 1) {
                if (candidate->size() != size) {
                    candidate->assign(size, 0);
                }
                return candidate;
            }
        }
        if (pool.size() >= poolLimit) {
            return nullptr;
        }
        noteHeld(Held::PoolBuffer, true);
        std::shared_ptr<Buffer> created(new Buffer(size, 0), [](Buffer* released) {
            noteHeld(Held::PoolBuffer, false);
            delete released;
        });
        pool.push_back(created);
        return created;
    }

    void rewindTo(double inside) {
        const double target = (inside + rangeIn + startTime) / timeBase;
        api->av_seek_frame(format, stream, static_cast<int64_t>(target), AVSEEK_FLAG_BACKWARD);
        if (codec != nullptr) {
            api->avcodec_flush_buffers(codec);
        }
        draining = false;
        ended = false;
        finished.store(false);
        workSeconds = 0.0;
        passFrames = 0;
        passLast = -1.0;
        seeks.fetch_add(1);
    }

    void seekTo(long long wraps, double inside, bool keepQueue = false) {
        loops = wraps;
        const double absolute = static_cast<double>(wraps) * rangeLen + inside;
        rewindTo(inside);
        skipTolerance = keepQueue ? 0.5 : 1.001;
        skipUntil = absolute;
        std::lock_guard<std::mutex> lock(mutex);
        decodedUntil = absolute;
        if (!keepQueue) {
            queue.clear();
        }
        windowStart = queue.empty() ? absolute : std::min(absolute, queue.front()->time);
    }

    void seekAbsolute(double absolute) {
        absolute = std::max(absolute, 0.0);
        if (rangeLen <= 0.0) {
            seekTo(0, absolute);
            return;
        }
        const long long wraps = static_cast<long long>(std::floor(absolute / rangeLen));
        seekTo(wraps, std::clamp(absolute - static_cast<double>(wraps) * rangeLen, 0.0, rangeLen));
    }

    void measureFrame(const VideoFrame& out) {
        size_t total = 0;
        if (hapDirect) {
            total = hapBytes;
        } else {
            for (int i = 0; i < out.planeCount; ++i) {
                total += out.planes[static_cast<size_t>(i)].size();
            }
        }
        frameBytes = std::max<size_t>(total, 1);
        const unsigned long long fit = kReverseBudget / (static_cast<unsigned long long>(frameBytes) * 3ull);
        reverseWindow.store(static_cast<int>(std::clamp<unsigned long long>(fit, static_cast<unsigned long long>(kMinReverseFrames), static_cast<unsigned long long>(kMaxReverseFrames))));
        poolLimit = std::max<size_t>(kQueueLimit + 4, static_cast<size_t>(reverseWindow.load()) * 3 + 4);
    }

    void recordWork(double seconds) {
        workSeconds += seconds;
    }

    void push(std::shared_ptr<VideoFrame> out, double absolute) {
        out->time = absolute;
        out->outWidth = outWidth;
        out->outHeight = outHeight;
        if (frameBytes == 0) {
            measureFrame(*out);
        }
        if (collecting) {
            collected.push_back(std::move(out));
            if (collected.size() > static_cast<size_t>(reverseWindow.load())) {
                collected.erase(collected.begin());
            }
            return;
        }
        const double ms = workSeconds * 1000.0;
        workSeconds = 0.0;
        const double previous = decodeMs.load();
        decodeMs.store(previous <= 0.0 ? ms : previous * 0.9 + ms * 0.1);
        std::lock_guard<std::mutex> lock(mutex);
        if (epoch.load() != stepEpoch) {
            return;
        }
        if (decoded.fetch_add(1) == 0 && firstPictureMs.load() <= 0.0) {
            firstPictureMs.store(std::max(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - openedAt).count(), 0.001));
        }
        out->id = nextId++;
        queue.push_back(std::move(out));
        decodedUntil = absolute;
        ready.notify_all();
    }

    void announce(const std::string& text) {
        if (announcedFormat) {
            return;
        }
        announcedFormat = true;
        std::lock_guard<std::mutex> lock(mutex);
        pixelFormat = text;
    }

    void convertToRgba(const AVFrame& source, double absolute) {
        std::shared_ptr<Buffer> buffer;
        {
            std::lock_guard<std::mutex> lock(mutex);
            buffer = takeBuffer(static_cast<size_t>(outWidth) * static_cast<size_t>(outHeight) * 4);
        }
        if (!buffer) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            return;
        }
        const int matrix = rawCode(source.colorspace);
        const bool ycocg = matrix == AVCOL_SPC_YCGCO && convertYcocgToRgba(*api, source, ycocgScratch);
        const AVPixelFormat inputFormat = ycocg ? AV_PIX_FMT_RGBA : static_cast<AVPixelFormat>(source.format);
        scaler = api->sws_getCachedContext(scaler, source.width, source.height, inputFormat, outWidth, outHeight, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (scaler == nullptr) {
            fail("the picture format of this video cannot be converted");
            return;
        }
        uint8_t* destination[4] = {buffer->data(), nullptr, nullptr, nullptr};
        int stride[4] = {outWidth * 4, 0, 0, 0};
        if (ycocg) {
            const uint8_t* planes[4] = {ycocgScratch.data(), nullptr, nullptr, nullptr};
            const int planeStride[4] = {source.width * 4, 0, 0, 0};
            api->sws_scale(scaler, planes, planeStride, 0, source.height, destination, stride);
        } else {
            int space = SWS_CS_DEFAULT;
            if (matrix == AVCOL_SPC_BT709 || (matrix == AVCOL_SPC_UNSPECIFIED && source.height >= 720)) {
                space = SWS_CS_ITU709;
            } else if (matrix == AVCOL_SPC_BT2020_NCL || matrix == AVCOL_SPC_BT2020_CL) {
                space = SWS_CS_BT2020;
            }
            const int sourceRange = rawCode(source.color_range) == AVCOL_RANGE_JPEG ? 1 : 0;
            api->sws_setColorspaceDetails(scaler, api->sws_getCoefficients(space), sourceRange, api->sws_getCoefficients(SWS_CS_DEFAULT), 1, 0, 1 << 16, 1 << 16);
            api->sws_scale(scaler, source.data, source.linesize, 0, source.height, destination, stride);
        }
        cpuConversions.fetch_add(1);
        std::shared_ptr<VideoFrame> out = std::make_shared<VideoFrame>();
        out->width = outWidth;
        out->height = outHeight;
        out->layout = VideoLayout::Rgba;
        out->planeCount = 1;
        out->planes[0] = {buffer->data(), outWidth, outHeight, outWidth * 4, 4, 1};
        out->hasAlpha = hasAlphaFormat(*api, source.format);
        out->owner = buffer;
        const char* name = api->av_get_pix_fmt_name(static_cast<AVPixelFormat>(source.format));
        announce(std::string(name != nullptr ? name : "unknown") + " (processor conversion)");
        push(std::move(out), absolute);
    }

    void noteDownload(const AVFrame& picture, double ms) {
        size_t total = 0;
        for (int i = 0; i < 4; ++i) {
            if (picture.data[i] == nullptr || picture.linesize[i] <= 0) {
                break;
            }
            const int rows = i == 0 ? picture.height : (picture.height + 1) / 2;
            total += static_cast<size_t>(picture.linesize[i]) * static_cast<size_t>(rows);
        }
        downloads.fetch_add(1);
        downloadBytes.fetch_add(total);
        const double previous = downloadMs.load();
        downloadMs.store(previous <= 0.0 ? ms : previous * 0.9 + ms * 0.1);
    }

    void stopGpuFrames(const std::string& why) {
        if (gpuStopped.exchange(true)) {
            return;
        }
        std::lock_guard<std::mutex> lock(mutex);
        gpuNote = why;
    }

    bool produceGpuFrame(double absolute) {
        if (!hardwareActive || !gpuPlanned || !options.zeroCopy || !gpuAllowed.load() || collecting || gpuStopped.load() || frame->format != AV_PIX_FMT_D3D11) {
            return false;
        }
        if (gpuRefused->load()) {
            stopGpuFrames("OpenGL could not take the picture, the pictures are copied through memory again");
            return false;
        }
        std::shared_ptr<GpuSurface> surface;
        std::string why;
        if (!gpuConverter.convert(*frame, surface, why)) {
            if (why != "all picture textures are still in use") {
                stopGpuFrames(why);
            }
            return false;
        }
        surface->refused = gpuRefused;
        transferCode.store(rawCode(frame->color_trc));
        primariesCode.store(rawCode(frame->color_primaries));
        matrixCode.store(rawCode(frame->colorspace));
        colorSeen.store(true);
        auto out = std::make_shared<VideoFrame>();
        out->width = frame->width;
        out->height = frame->height;
        out->layout = VideoLayout::GpuSurface;
        out->planeCount = 0;
        out->owner = surface->slot;
        out->surface = std::move(surface);
        gpuFrameCount.fetch_add(1);
        announce("d3d11 (the picture stays on the graphics card)");
        push(std::move(out), absolute);
        return true;
    }

    void produce(double absolute) {
        if (produceGpuFrame(absolute)) {
            return;
        }
        AVFrame* source = frame;
        AVFrame* download = nullptr;
        if (hardwareActive && isHardwareFrame(frame->format, hardware.format)) {
            download = api->av_frame_alloc();
            if (download == nullptr) {
                return;
            }
            const auto transferStarted = std::chrono::steady_clock::now();
            const int moved = api->av_hwframe_transfer_data(download, frame, 0);
            if (moved < 0) {
                api->av_frame_free(&download);
                if (++failures > failureLimit()) {
                    fail("the picture could not be read back from the graphics card");
                }
                return;
            }
            api->av_frame_copy_props(download, frame);
            download->width = frame->width;
            download->height = frame->height;
            source = download;
            noteDownload(*download, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - transferStarted).count());
        }
        transferCode.store(rawCode(source->color_trc));
        primariesCode.store(rawCode(source->color_primaries));
        matrixCode.store(rawCode(source->colorspace));
        if (api->av_frame_get_side_data(source, AV_FRAME_DATA_DYNAMIC_HDR_PLUS) != nullptr) {
            hdr10PlusSeen.store(true);
        }
        if (api->av_frame_get_side_data(source, AV_FRAME_DATA_DOVI_RPU_BUFFER) != nullptr || api->av_frame_get_side_data(source, AV_FRAME_DATA_DOVI_METADATA) != nullptr) {
            dolbyVisionSeen.store(true);
        }
        colorSeen.store(true);
        if (*videoTransferName(rawCode(source->color_trc)) != '\0') {
            const HdrStreamInfo fresh = readHdrSideData(*api, *source);
            if (fresh.known() && !(fresh == hdrLatest)) {
                hdrLatest = fresh;
                std::lock_guard<std::mutex> lock(mutex);
                hdrShared = fresh;
            }
        }
        VideoFrame description;
        bool handled = false;
        if (options.gpuConversion && describeFrame(*api, *source, description)) {
            description.hdr = hdrLatest;
            AVFrame* keep = download;
            if (keep == nullptr) {
                keep = api->av_frame_alloc();
                if (keep != nullptr) {
                    api->av_frame_move_ref(keep, source);
                }
            }
            if (keep != nullptr) {
                std::shared_ptr<VideoFrame> out = std::make_shared<VideoFrame>(description);
                const FfmpegApi* shared = api;
                noteHeld(Held::PictureOwner, true);
                out->owner = std::shared_ptr<void>(keep, [shared](void* raw) {
                    AVFrame* released = static_cast<AVFrame*>(raw);
                    shared->av_frame_free(&released);
                    noteHeld(Held::PictureOwner, false);
                });
                const char* name = api->av_get_pix_fmt_name(static_cast<AVPixelFormat>(keep->format));
                announce(name != nullptr ? name : "unknown");
                push(std::move(out), absolute);
                handled = true;
                download = nullptr;
            }
        }
        if (!handled) {
            convertToRgba(*source, absolute);
        }
        if (download != nullptr) {
            api->av_frame_free(&download);
        }
    }

    void produceHap(const AVPacket& input, double absolute) {
        std::shared_ptr<Buffer> buffer;
        {
            std::lock_guard<std::mutex> lock(mutex);
            buffer = takeBuffer(hapBytes);
        }
        if (!buffer) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            return;
        }
        HapFrameInfo frameInfo;
        std::string problem;
        const HapResult result = hapDecode(input.data, static_cast<size_t>(input.size), sourceWidth, sourceHeight, buffer->data(), buffer->size(), frameInfo, &problem);
        if (result != HapResult::Ok || frameInfo.format != hapFormat) {
            if (++failures > failureLimit()) {
                if (!problem.empty()) {
                    logLine("Video '" + sourcePath + "': " + problem);
                }
                fail("the video could not be decoded");
            }
            return;
        }
        failures = 0;
        const int codedWidth = hapCodedSize(sourceWidth);
        const int codedHeight = hapCodedSize(sourceHeight);
        const int blockBytes = hapFormat == CompressedFormat::Dxt1 ? 8 : 16;
        std::shared_ptr<VideoFrame> out = std::make_shared<VideoFrame>();
        out->width = sourceWidth;
        out->height = sourceHeight;
        out->layout = VideoLayout::Compressed;
        out->compressed = hapFormat;
        out->planeCount = 1;
        out->planes[0] = {buffer->data(), codedWidth, codedHeight, codedWidth / 4 * blockBytes, 1, 1};
        out->hasAlpha = hapFormat == CompressedFormat::Dxt5;
        out->owner = buffer;
        announce(hapVariantName(hapFormat));
        push(std::move(out), absolute);
    }

    double timestampOf(int64_t stamp) const {
        const double inside = static_cast<double>(stamp) * timeBase - startTime - rangeIn;
        return static_cast<double>(loops) * rangeLen + (rangeIn > 0.0 ? inside : std::max(inside, 0.0));
    }

    bool admit(double absolute) {
        if (collecting && absolute >= reverseLimit) {
            segmentDone = true;
            return false;
        }
        if (rangeCustom && absolute - static_cast<double>(loops) * rangeLen >= rangeLen - framePeriod * 0.05) {
            onEnd();
            return false;
        }
        return absolute >= skipUntil - framePeriod * skipTolerance;
    }

    void step() {
        const auto begin = std::chrono::steady_clock::now();
        stepInner();
        recordWork(std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
    }

    void stepInner() {
        if (hapDirect) {
            stepHap();
            return;
        }
        int result = api->avcodec_receive_frame(codec, frame);
        if (result >= 0) {
            int64_t stamp = frame->best_effort_timestamp;
            if (stamp == AV_NOPTS_VALUE) {
                stamp = frame->pts;
            }
            noteFrame(stamp);
            const double absolute = stamp == AV_NOPTS_VALUE ? decodedUntil + framePeriod : timestampOf(stamp);
            if (admit(absolute)) {
                produce(absolute);
            }
            api->av_frame_unref(frame);
            failures = 0;
            return;
        }
        if (result == AVERROR_EOF) {
            onFileEnd();
            return;
        }
        if (result != AVERROR(EAGAIN)) {
            if (++failures > failureLimit()) {
                fail("the video could not be decoded");
            }
            return;
        }
        if (draining) {
            onFileEnd();
            return;
        }
        const int read = api->av_read_frame(format, packet);
        if (read < 0) {
            noteReadResult(read);
            api->avcodec_send_packet(codec, nullptr);
            draining = true;
            return;
        }
        if (packet->stream_index == stream) {
            const int sent = api->avcodec_send_packet(codec, packet);
            if (sent < 0 && sent != AVERROR(EAGAIN) && ++failures > failureLimit()) {
                fail("the video could not be decoded");
            }
        }
        api->av_packet_unref(packet);
    }

    void stepHap() {
        const int read = api->av_read_frame(format, packet);
        if (read < 0) {
            noteReadResult(read);
            onFileEnd();
            return;
        }
        if (packet->stream_index == stream && packet->size > 0) {
            int64_t stamp = packet->pts;
            if (stamp == AV_NOPTS_VALUE) {
                stamp = packet->dts;
            }
            noteFrame(stamp);
            const double absolute = stamp == AV_NOPTS_VALUE ? decodedUntil + framePeriod : timestampOf(stamp);
            if (admit(absolute)) {
                produceHap(*packet, absolute);
            }
        }
        api->av_packet_unref(packet);
    }

    void noteFrame(int64_t stamp) {
        const double inside = stamp == AV_NOPTS_VALUE ? std::max(passLast, 0.0) + framePeriod : static_cast<double>(stamp) * timeBase - startTime;
        passLast = std::max(passLast, inside);
        ++passFrames;
        ++totalFrames;
    }

    void noteReadResult(int code) {
        if (code == AVERROR_EOF) {
            return;
        }
        readErrors.fetch_add(1);
        char text[128] = {};
        if (api->av_strerror(code, text, sizeof(text)) < 0) {
            std::snprintf(text, sizeof(text), "error %d", code);
        }
        lastReadProblem = text;
    }

    void setNotice(const std::string& detail) {
        bool first = false;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (notice.empty()) {
                notice = "the file is cut short or damaged, only part of it can be read";
                first = true;
            }
        }
        if (first) {
            logLine("Video '" + sourcePath + "': the file is cut short or damaged, only part of it can be read (" + detail + ")");
        }
    }

    void onFileEnd() {
        if (collecting) {
            onEnd();
            return;
        }
        const std::string problem = lastReadProblem.empty() ? std::string() : ", last read error: " + lastReadProblem;
        if (passFrames == 0) {
            if (totalFrames == 0) {
                logLine("Video '" + sourcePath + "': no picture could be read from the file" + problem);
                fail("the file is cut short or damaged, no picture could be read");
                return;
            }
            ++emptyPasses;
            setNotice("a pass over the file gave no picture" + problem);
            std::unique_lock<std::mutex> lock(mutex);
            wake.wait_for(lock, std::chrono::milliseconds(kEmptyPassWaitMs));
        } else {
            emptyPasses = 0;
            const double tolerance = std::max({0.15, framePeriod * 3.0, streamLength * 0.05});
            if (streamLength > 0.0 && passLast + framePeriod < streamLength - tolerance) {
                char text[96];
                std::snprintf(text, sizeof(text), "pictures end at %.2f of %.2f seconds", passLast + framePeriod, streamLength);
                setNotice(text + problem);
            }
        }
        onEnd();
    }

    void onEnd() {
        if (collecting) {
            segmentDone = true;
        } else if (rangeLen > 0.0) {
            seekTo(loops + 1, 0.0, true);
        } else {
            ended = true;
            finished.store(true);
            ready.notify_all();
        }
    }

    bool syncConfig() {
        bool changed = false;
        std::lock_guard<std::mutex> lock(mutex);
        stepEpoch = epoch.load();
        if (configDirty) {
            configDirty = false;
            rangeIn = pendingIn;
            rangeLen = pendingLen;
            rangeCustom = pendingCustom;
            changed = true;
        }
        if (reverseWanted.load() != reverseMode) {
            reverseMode = reverseWanted.load();
            changed = true;
        }
        if (jumpPending) {
            jumpPending = false;
            changed = true;
        }
        return changed;
    }

    void pause() {
        std::unique_lock<std::mutex> lock(mutex);
        wake.wait_for(lock, std::chrono::milliseconds(4));
    }

    void decodeSegment(double limit) {
        const double lowest = std::max(limit - framePeriod * static_cast<double>(reverseWindow.load()), 0.0);
        const auto begin = std::chrono::steady_clock::now();
        loops = 0;
        reverseLimit = limit;
        segmentDone = false;
        collected.clear();
        collecting = true;
        rewindTo(lowest);
        skipTolerance = 1.001;
        skipUntil = lowest;
        while (!stop.load() && !broken.load() && !segmentDone && epoch.load() == stepEpoch) {
            step();
        }
        collecting = false;
        size_t inserted = 0;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (epoch.load() == stepEpoch) {
                for (auto it = collected.rbegin(); it != collected.rend(); ++it) {
                    if (!queue.empty() && (*it)->time >= queue.back()->time - 1.0e-9) {
                        continue;
                    }
                    (*it)->id = nextId++;
                    queue.push_back(*it);
                    ++inserted;
                }
            }
        }
        collected.clear();
        workSeconds = 0.0;
        if (inserted > 0) {
            decoded.fetch_add(inserted);
            const double ms = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count() * 1000.0 / static_cast<double>(inserted);
            const double previous = decodeMs.load();
            decodeMs.store(previous <= 0.0 ? ms : previous * 0.9 + ms * 0.1);
        } else {
            pause();
        }
    }

    void reverseStep() {
        if (rangeLen <= 0.0) {
            pause();
            return;
        }
        const double target = std::clamp(want.load(), 0.0, rangeLen);
        size_t count = 0;
        double high = 0.0;
        double low = 0.0;
        {
            std::lock_guard<std::mutex> lock(mutex);
            count = queue.size();
            if (count > 0) {
                high = queue.front()->time;
                low = queue.back()->time;
            }
        }
        const bool restart = count == 0 || target > high + framePeriod * 1.5 || low > target + framePeriod * 0.75;
        double limit = 0.0;
        if (restart) {
            limit = std::min(target + framePeriod * 0.5, rangeLen);
            std::lock_guard<std::mutex> lock(mutex);
            queue.clear();
        } else {
            const double lookahead = framePeriod * static_cast<double>(std::max(1, reverseWindow.load() / 2));
            if (low <= framePeriod * 0.5 || target - low >= lookahead) {
                pause();
                return;
            }
            limit = low - framePeriod * 0.5;
        }
        decodeSegment(limit);
    }

    void run() {
        platform::setCurrentThreadBackground(true);
        while (!stop.load() && !broken.load()) {
            if (syncConfig()) {
                if (!reverseMode) {
                    seekAbsolute(want.load());
                }
                continue;
            }
            if (reverseMode) {
                reverseStep();
                continue;
            }
            const double target = want.load();
            bool seek = false;
            bool full = false;
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (target < windowStart - kSeekBehind || target > decodedUntil + kSeekAhead) {
                    seek = true;
                }
                full = queue.size() >= kQueueLimit;
            }
            if (seek) {
                seekAbsolute(target);
                continue;
            }
            if (full || ended) {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait_for(lock, std::chrono::milliseconds(4));
                continue;
            }
            step();
        }
    }

    bool probeHardware(const HardwareSetup& setup, AVCodecContext* context, std::string& problem) {
        return probeHardwareStream(*api, format, stream, context, setup.format, true, kProbePackets, problem);
    }

    double dueTolerance() const {
        const double ticks = timeBase > 0.0 ? framePeriod / timeBase : 0.0;
        const double rounding = std::fabs(ticks - std::round(ticks)) > 1.0e-3 ? timeBase * 0.5 : 0.0;
        return std::min(framePeriod * 0.25, framePeriod * 0.001 + rounding);
    }

    std::shared_ptr<const VideoFrame> pickForward(double seconds, bool& wake) {
        const double tolerance = dueTolerance();
        if (shown && !seekPending && !fallbackShown && seconds < shown->time - tolerance) {
            seekPending = true;
            jumpPending = true;
            epoch.fetch_add(1);
            queue.clear();
            wake = true;
            return shown;
        }
        int popped = 0;
        while (!queue.empty() && queue.front()->time <= seconds + tolerance) {
            shown = queue.front();
            queue.pop_front();
            ++popped;
            fallbackShown = false;
        }
        const bool resumed = seekPending;
        if ((!shown || seekPending) && popped == 0 && !queue.empty()) {
            shown = queue.front();
            queue.pop_front();
            popped = 1;
            fallbackShown = true;
        }
        if (popped > 0) {
            seekPending = false;
        }
        if (popped > 1 && !resumed) {
            dropped.fetch_add(static_cast<unsigned long long>(popped - 1));
        }
        if (shown) {
            const bool late = queue.empty() && seconds - shown->time > framePeriod * 2.0;
            if (late && !starving) {
                underruns.fetch_add(1);
            }
            starving = late;
        }
        return shown;
    }

    std::shared_ptr<const VideoFrame> pickReverse(double seconds) {
        const double tolerance = dueTolerance();
        while (queue.size() > 1 && queue.front()->time > seconds + tolerance) {
            if (queue.front() != shown) {
                dropped.fetch_add(1);
            }
            queue.pop_front();
        }
        bool covered = false;
        if (!queue.empty()) {
            if (queue.front()->time <= seconds + tolerance) {
                shown = queue.front();
                covered = true;
            } else if (!shown) {
                shown = queue.front();
            }
        }
        if (!covered && !starving) {
            underruns.fetch_add(1);
        }
        starving = !covered;
        return shown;
    }

    void rewind() {
        api->av_seek_frame(format, stream, static_cast<int64_t>(startTime / timeBase), AVSEEK_FLAG_BACKWARD);
    }
};

VideoDecoder::VideoDecoder() : impl_(std::make_unique<Impl>()) {}

VideoDecoder::~VideoDecoder() = default;

bool VideoDecoder::open(const std::string& path, std::string& error, const VideoOptions& options) {
    close();
    impl_ = std::make_unique<Impl>();
    Impl& d = *impl_;
    d.options = options;
    std::string problem;
    d.api = ffmpegApi(problem);
    if (d.api == nullptr) {
        error = "FFmpeg is not available";
        return false;
    }
    platform::setCurrentThreadBackground(true);
    const FfmpegApi& api = *d.api;
    AVDictionary* openOptions = nullptr;
    if (isSequencePattern(path)) {
        api.av_dict_set(&openOptions, "start_number", std::to_string(sequenceStartFor(path)).c_str(), 0);
        api.av_dict_set(&openOptions, "framerate", "30", 0);
    }
    d.openDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(kOpenTimeoutSeconds);
    d.format = api.avformat_alloc_context();
    if (d.format == nullptr) {
        if (openOptions != nullptr) {
            api.av_dict_free(&openOptions);
        }
        error = "Out of memory";
        return false;
    }
    d.format->interrupt_callback.callback = &Impl::interrupted;
    d.format->interrupt_callback.opaque = &d;
    const int openResult = api.avformat_open_input(&d.format, path.c_str(), nullptr, openOptions != nullptr ? &openOptions : nullptr);
    if (openOptions != nullptr) {
        api.av_dict_free(&openOptions);
    }
    if (openResult < 0) {
        d.format = nullptr;
        error = "The video cannot be opened";
        return false;
    }
    if (api.avformat_find_stream_info(d.format, nullptr) < 0) {
        error = "The video contains no pictures";
        d.shutdown();
        return false;
    }
    d.stream = api.av_find_best_stream(d.format, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (d.stream < 0) {
        error = "The video contains no pictures";
        d.shutdown();
        return false;
    }
    AVStream* stream = d.format->streams[d.stream];
    const AVCodecID codecId = stream->codecpar->codec_id;
    const AVCodec* decoder = api.avcodec_find_decoder(codecId);
    if (decoder == nullptr) {
        error = std::string("No decoder for the video codec: ") + api.avcodec_get_name(codecId);
        d.shutdown();
        return false;
    }
    const int width = stream->codecpar->width;
    const int height = stream->codecpar->height;
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        error = "The picture size is not usable";
        d.shutdown();
        return false;
    }
    d.sourceWidth = width;
    d.sourceHeight = height;
    const int limit = std::clamp(options.maxDimension, 64, 4096);
    const double shrink = std::min(1.0, static_cast<double>(limit) / static_cast<double>(std::max(width, height)));
    d.outWidth = std::max(2, static_cast<int>(std::lround(width * shrink)) & ~1);
    d.outHeight = std::max(2, static_cast<int>(std::lround(height * shrink)) & ~1);
    d.timeBase = stream->time_base.den > 0 ? static_cast<double>(stream->time_base.num) / static_cast<double>(stream->time_base.den) : 0.0;
    if (d.timeBase <= 0.0) {
        error = "the video has no usable clock";
        d.shutdown();
        return false;
    }
    d.startTime = stream->start_time != AV_NOPTS_VALUE ? static_cast<double>(stream->start_time) * d.timeBase : 0.0;
    double fps = 0.0;
    if (stream->avg_frame_rate.den > 0 && stream->avg_frame_rate.num > 0) {
        fps = static_cast<double>(stream->avg_frame_rate.num) / static_cast<double>(stream->avg_frame_rate.den);
    } else if (stream->r_frame_rate.den > 0 && stream->r_frame_rate.num > 0) {
        fps = static_cast<double>(stream->r_frame_rate.num) / static_cast<double>(stream->r_frame_rate.den);
    }
    d.framePeriod = fps > 1.0 ? 1.0 / fps : 1.0 / 30.0;
    double length = 0.0;
    if (d.format->duration != AV_NOPTS_VALUE && d.format->duration > 0) {
        length = static_cast<double>(d.format->duration) / static_cast<double>(AV_TIME_BASE);
    } else if (stream->duration != AV_NOPTS_VALUE && stream->duration > 0) {
        length = static_cast<double>(stream->duration) * d.timeBase;
    }
    d.duration = length;
    if (stream->duration != AV_NOPTS_VALUE && stream->duration > 0) {
        d.streamLength = static_cast<double>(stream->duration) * d.timeBase;
    } else if (stream->nb_frames > 0 && fps > 1.0) {
        d.streamLength = static_cast<double>(stream->nb_frames) / fps;
    }
    d.sourcePath = path;
    d.rangeLen = length;
    d.pendingLen = length;
    d.info.width = width;
    d.info.height = height;
    d.info.decodedWidth = d.outWidth;
    d.info.decodedHeight = d.outHeight;
    d.info.fps = fps;
    d.info.duration = length;
    d.info.hasAlpha = hasAlphaFormat(api, stream->codecpar->format);
    d.info.codec = api.avcodec_get_name(codecId);
    d.status.codec = d.info.codec;
    d.packet = api.av_packet_alloc();
    d.frame = api.av_frame_alloc();
    if (d.packet == nullptr || d.frame == nullptr) {
        error = "Out of memory";
        d.shutdown();
        return false;
    }

    VideoPathQuery query;
    query.platform = currentPathPlatform();
    query.codec = d.info.codec;
    query.width = width;
    query.height = height;
    const char* pixelName = api.av_get_pix_fmt_name(static_cast<AVPixelFormat>(stream->codecpar->format));
    query.pixelFormat = pixelName != nullptr ? pixelName : "";
    query.streamHasAlpha = d.info.hasAlpha;
    query.mode = options.mode;
    query.gpu = options.gpu;
    query.gpuFrameBuilt = kGpuFrameBuilt && D3D11FrameConverter::built() && options.zeroCopy;
    CompressedFormat tagged = CompressedFormat::None;
    if (d.info.codec == "hap") {
        query.hap.optionOn = options.hapDirect;
        query.hap.compressedTextures = options.compressedTextures;
        query.hap.variantKnown = false;
        query.hap.framesDirect = false;
        if (query.hap.optionOn && query.hap.compressedTextures) {
            query.hap.variantKnown = hapFormatFromFourcc(stream->codecpar->codec_tag, tagged);
        }
        if (query.hap.variantKnown) {
            HapFrameInfo inspected;
            HapResult inspectResult = HapResult::Corrupt;
            for (int i = 0; i < kProbePackets; ++i) {
                if (api.av_read_frame(d.format, d.packet) < 0) {
                    break;
                }
                if (d.packet->stream_index == d.stream && d.packet->size > 0) {
                    inspectResult = hapInspect(d.packet->data, static_cast<size_t>(d.packet->size), inspected);
                    api.av_packet_unref(d.packet);
                    break;
                }
                api.av_packet_unref(d.packet);
            }
            d.rewind();
            query.hap.framesDirect = inspectResult == HapResult::Ok && inspected.format == tagged;
        }
    }
    const VideoPathChoice choice = chooseVideoPath(query);
    d.status.pathCode = choice.code;
    d.status.pathReason = choice.reason;
    d.gpuPlanned = choice.kind == PathKind::GpuFrame;

    if (d.info.codec == "hap") {
        if (choice.kind == PathKind::HapCompressed) {
            d.hapDirect = true;
            d.hapFormat = tagged;
            d.hapBytes = hapTextureBytes(tagged, width, height);
            d.info.hasAlpha = tagged == CompressedFormat::Dxt5;
            d.status.path = DecodePath::HapGpu;
            d.status.backend = "gpu";
            d.status.decoder = "HAP direct upload";
            d.status.variant = hapVariantName(tagged);
            d.status.threads = 1;
        } else {
            d.status.fallbackReason = choice.reason;
            d.status.variant = "HAP";
        }
    }

    if (!d.hapDirect) {
        const bool hapSoftware = d.info.codec == "hap";
        const bool softwareOnly = !softwareOnlyCodecLabel(d.info.codec).empty();
        const bool wantHardware = choice.tryHardware;
        d.status.hardwareWanted = wantHardware;
        std::string failures;
        if (wantHardware) {
            const HardwarePlan plan = planHardware(options.gpu);
            failures = plan.note;
            if (plan.attempts.empty() && failures.empty()) {
                failures = "no graphics card interface fits the chosen graphics card";
            }
            for (const HardwareAttempt& attempt : plan.attempts) {
                HardwareSetup setup;
                std::string why;
                const std::string label = hardwareAttemptLabel(attempt);
                if (!prepareHardware(api, codecId, attempt, setup, why)) {
                    failures += (failures.empty() ? "" : "; ") + label + ": " + why;
                    continue;
                }
                AVCodecContext* context = nullptr;
                if (!openHardwareContext(api, stream->codecpar, setup, context, why)) {
                    releaseHardware(api, setup);
                    failures += (failures.empty() ? "" : "; ") + label + ": " + why;
                    continue;
                }
                if (!d.probeHardware(setup, context, why)) {
                    api.avcodec_free_context(&context);
                    releaseHardware(api, setup);
                    d.rewind();
                    failures += (failures.empty() ? "" : "; ") + label + ": " + why;
                    continue;
                }
                d.codec = context;
                d.hardware = setup;
                d.hardwareActive = true;
                api.avcodec_flush_buffers(d.codec);
                d.seekTo(0, 0.0);
                d.status.path = DecodePath::Hardware;
                d.status.backend = attempt.backend;
                d.status.card = attempt.card;
                d.status.decoder = setup.decoder->name;
                d.status.threads = 1;
                break;
            }
        }
        if (!d.hardwareActive) {
            d.codec = api.avcodec_alloc_context3(decoder);
            if (d.codec == nullptr || api.avcodec_parameters_to_context(d.codec, stream->codecpar) < 0) {
                error = "the decoder could not be opened";
                d.shutdown();
                return false;
            }
            const int threads = decoderThreadCount(codecId, width, height);
            d.codec->thread_count = threads;
            if (api.avcodec_open2(d.codec, decoder, nullptr) < 0) {
                error = "the decoder could not be opened";
                d.shutdown();
                return false;
            }
            d.status.path = hapSoftware ? DecodePath::HapCpu : DecodePath::Software;
            d.status.backend = "software";
            d.status.decoder = decoder->name;
            d.status.threads = threads;
            if (softwareOnly) {
                d.status.softwareOnly = true;
                if (options.mode == VideoDecodeMode::PreferHardware) {
                    d.status.fallbackReason = softwareOnlyReason(d.info.codec);
                }
            } else if (!options.hardwareFailure.empty()) {
                d.status.fallbackReason = "the hardware decoder stopped working during playback";
                d.status.fallbackDetail = options.hardwareFailure;
                d.status.pathCode = "hardware-stopped";
                d.status.pathReason = d.status.fallbackReason;
            } else if (!failures.empty()) {
                d.status.fallbackReason = "no hardware decoder worked on this computer";
                d.status.fallbackDetail = streamSummary(api, stream->codecpar, d.info.codec, width, height) + "; " + failures;
                d.status.pathCode = "hardware-failed";
                d.status.pathReason = d.status.fallbackReason;
            } else if (options.mode == VideoDecodeMode::PreferHardware && choice.code == "alpha-plane") {
                d.status.fallbackReason = choice.reason;
            }
        }
    }
    if (!d.status.fallbackReason.empty()) {
        logLine("Video '" + path + "': " + d.status.fallbackReason + (d.status.fallbackDetail.empty() ? std::string() : " (" + d.status.fallbackDetail + ")"));
    }
    if (d.stop.load()) {
        error = "opening the video was cancelled";
        d.shutdown();
        return false;
    }
    d.openDeadline = {};
    d.opened = true;
    Impl* impl = &d;
    d.worker = std::thread([impl] {
        if (!runGuarded("Video decoder", [impl] { impl->run(); })) {
            impl->fail("the decoder stopped after an internal error");
        }
    });
    return true;
}

void VideoDecoder::requestStop() {
    if (impl_) {
        impl_->stop.store(true);
        impl_->wake.notify_all();
        impl_->ready.notify_all();
    }
}

void VideoDecoder::close() {
    if (impl_) {
        impl_->shutdown();
    }
    impl_ = std::make_unique<Impl>();
}

bool VideoDecoder::isOpen() const {
    return impl_ && impl_->opened;
}

bool VideoDecoder::failed() const {
    return impl_ && impl_->broken.load();
}

std::string VideoDecoder::failure() const {
    if (!impl_) {
        return std::string();
    }
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->reason;
}

const VideoInfo& VideoDecoder::info() const {
    return impl_->info;
}

VideoStatus VideoDecoder::status() const {
    VideoStatus result;
    if (!impl_) {
        return result;
    }
    Impl& d = *impl_;
    {
        std::lock_guard<std::mutex> lock(d.mutex);
        result = d.status;
        result.pixelFormat = d.pixelFormat;
        result.hdr = d.hdrShared;
        result.notice = d.notice;
    }
    result.readErrors = d.readErrors.load();
    result.decodeMs = d.decodeMs.load();
    result.hardwareDownloads = d.downloads.load();
    result.gpuFrames = d.gpuFrameCount.load();
    if (result.path == DecodePath::Hardware && result.gpuFrames > 0 && !d.gpuStopped.load()) {
        result.path = DecodePath::HardwareGpuFrame;
    }
    {
        std::lock_guard<std::mutex> lock(d.mutex);
        result.gpuFrameNote = d.gpuNote;
    }
    result.downloadMs = d.downloadMs.load();
    result.downloadBytes = d.downloadBytes.load();
    result.cpuConversions = d.cpuConversions.load();
    result.copyRoute = copyRouteFor(result.path);
    result.firstPictureMs = d.firstPictureMs.load();
    result.transfer = videoTransferName(d.transferCode.load());
    result.primariesCode = d.primariesCode.load();
    result.transferCode = d.transferCode.load();
    result.matrixCode = d.matrixCode.load();
    result.colorSeen = d.colorSeen.load();
    result.dolbyVision = d.dolbyVisionSeen.load();
    result.hdr10Plus = d.hdr10PlusSeen.load();
    result.decoded = d.decoded.load();
    result.dropped = d.dropped.load();
    result.underruns = d.underruns.load();
    result.seeks = d.seeks.load();
    result.reverse = d.reverseWanted.load();
    result.reverseFrames = d.reverseWindow.load();
    {
        std::lock_guard<std::mutex> lock(d.mutex);
        result.rangeIn = d.pendingIn;
        result.rangeOut = d.pendingIn + d.pendingLen;
    }
    return result;
}

std::shared_ptr<const VideoFrame> VideoDecoder::frameAt(double seconds) {
    if (!impl_ || !impl_->opened) {
        return nullptr;
    }
    Impl& d = *impl_;
    seconds = std::max(seconds, 0.0);
    d.want.store(seconds);
    const bool waiting = d.exact.load() && !d.reverseWanted.load();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kExactWaitMs);
    std::shared_ptr<const VideoFrame> result;
    for (;;) {
        bool wake = false;
        bool covered = true;
        {
            std::lock_guard<std::mutex> lock(d.mutex);
            if (d.reverseWanted.load()) {
                result = d.pickReverse(seconds);
            } else {
                result = d.pickForward(seconds, wake);
                const bool before = result && result->time > seconds + d.dueTolerance();
                covered = !d.seekPending && result && (before || !d.queue.empty() || d.finished.load());
            }
        }
        if (wake) {
            d.wake.notify_all();
        }
        if (!waiting || covered || d.broken.load() || d.stop.load()) {
            return result;
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            d.exactMisses.fetch_add(1);
            return result;
        }
        std::unique_lock<std::mutex> lock(d.mutex);
        d.ready.wait_for(lock, std::chrono::milliseconds(2));
    }
}

void VideoDecoder::setExact(bool exact) {
    if (impl_) {
        impl_->exact.store(exact);
    }
}

void VideoDecoder::setGpuFramesAllowed(bool allowed) {
    if (impl_) {
        impl_->gpuAllowed.store(allowed);
    }
}

unsigned long long VideoDecoder::exactMisses() const {
    return impl_ ? impl_->exactMisses.load() : 0ull;
}

std::vector<std::shared_ptr<const VideoFrame>> VideoDecoder::peekAhead(size_t count) const {
    std::vector<std::shared_ptr<const VideoFrame>> frames;
    if (!impl_ || !impl_->opened || count == 0) {
        return frames;
    }
    Impl& d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    if (d.reverseWanted.load() || d.seekPending || !d.shown) {
        return frames;
    }
    const size_t limit = std::min(count, d.queue.size());
    frames.reserve(limit);
    for (size_t i = 0; i < limit; ++i) {
        frames.push_back(d.queue[i]);
    }
    return frames;
}

void VideoDecoder::setRange(double in, double out) {
    if (!impl_ || !impl_->opened || impl_->duration <= 0.0) {
        return;
    }
    Impl& d = *impl_;
    double low = std::clamp(in, 0.0, d.duration);
    double high = out > 0.0 ? std::min(out, d.duration) : d.duration;
    if (high < low + d.framePeriod) {
        high = std::min(low + d.framePeriod, d.duration);
        low = std::max(high - d.framePeriod, 0.0);
    }
    bool custom = low > d.framePeriod * 0.01 || high < d.duration - d.framePeriod * 0.01;
    if (!custom) {
        low = 0.0;
        high = d.duration;
    }
    {
        std::lock_guard<std::mutex> lock(d.mutex);
        if (d.pendingIn == low && d.pendingLen == high - low && d.pendingCustom == custom) {
            return;
        }
        d.pendingIn = low;
        d.pendingLen = high - low;
        d.pendingCustom = custom;
        d.configDirty = true;
        d.epoch.fetch_add(1);
        d.queue.clear();
        d.shown.reset();
        d.seekPending = false;
        d.fallbackShown = false;
    }
    d.wake.notify_all();
}

void VideoDecoder::setDirection(bool reverse) {
    if (!impl_ || !impl_->opened) {
        return;
    }
    Impl& d = *impl_;
    if (d.reverseWanted.load() == reverse || (reverse && d.duration <= 0.0)) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(d.mutex);
        d.reverseWanted.store(reverse);
        d.epoch.fetch_add(1);
        d.queue.clear();
        d.shown.reset();
        d.seekPending = false;
        d.fallbackShown = false;
    }
    d.wake.notify_all();
}

bool VideoDecoder::reversing() const {
    return impl_ && impl_->reverseWanted.load();
}

double VideoDecoder::framePeriod() const {
    return impl_ ? impl_->framePeriod : 1.0 / 30.0;
}

}

#else

namespace nvj {

struct VideoDecoder::Impl {};

VideoSupport videoSupport() {
    VideoSupport support;
    support.folder = ffmpegDirectory();
    support.problem = "this build was made without the FFmpeg headers";
    return support;
}

void retryVideoSupport() {}

VideoDecoder::VideoDecoder() = default;

VideoDecoder::~VideoDecoder() = default;

bool VideoDecoder::open(const std::string&, std::string& error, const VideoOptions&) {
    error = "this build was made without video support";
    return false;
}

void VideoDecoder::requestStop() {}

void VideoDecoder::close() {}

bool VideoDecoder::isOpen() const {
    return false;
}

bool VideoDecoder::failed() const {
    return false;
}

std::string VideoDecoder::failure() const {
    return std::string();
}

const VideoInfo& VideoDecoder::info() const {
    static const VideoInfo none;
    return none;
}

VideoStatus VideoDecoder::status() const {
    return VideoStatus{};
}

std::shared_ptr<const VideoFrame> VideoDecoder::frameAt(double) {
    return nullptr;
}

void VideoDecoder::setExact(bool) {}

void VideoDecoder::setGpuFramesAllowed(bool) {}

unsigned long long VideoDecoder::exactMisses() const {
    return 0ull;
}

std::vector<std::shared_ptr<const VideoFrame>> VideoDecoder::peekAhead(size_t) const {
    return {};
}

void VideoDecoder::setRange(double, double) {}

void VideoDecoder::setDirection(bool) {}

bool VideoDecoder::reversing() const {
    return false;
}

double VideoDecoder::framePeriod() const {
    return 1.0 / 30.0;
}

}

#endif
