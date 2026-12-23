#include "media/video_recorder.hpp"

#ifdef NYREXVJ_HAVE_FFMPEG

#include "core/guarded.hpp"
#include "media/ffmpeg_api.hpp"
#include "media/stream_sender.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cerrno>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <exception>
#include <filesystem>
#include <iterator>
#include <mutex>
#include <thread>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;

constexpr size_t kAudioChunkSamples = 4096;
constexpr uint32_t kAudioChunkCount = 128;
constexpr int kAudioBlock = 1024;
constexpr double kSoundLagSeconds = 0.25;
constexpr double kLongestFillSeconds = 5.0;
constexpr auto kLeaveAfter = std::chrono::seconds(2);
constexpr uint64_t kDefaultMinFreeBytes = 256ull * 1024ull * 1024ull;

struct Candidate {
    const char* encoder;
    AVPixelFormat pixelFormat;
};

struct AudioChunk {
    double wall = 0.0;
    uint32_t count = 0;
    float data[kAudioChunkSamples];
};

float usableSample(float sample, float loudest) {
    return std::isfinite(sample) ? std::clamp(sample, -loudest, loudest) : 0.0f;
}

std::string describeError(const FfmpegApi& api, int code) {
    char text[256] = {0};
    if (api.av_strerror(code, text, sizeof(text)) < 0) {
        return "error " + std::to_string(code);
    }
    return text;
}

int encoderThreads() {
    const unsigned cores = std::thread::hardware_concurrency();
    return static_cast<int>(std::clamp<unsigned>(cores / 2u, 1u, 4u));
}

std::vector<Candidate> videoCandidates(const RecordSettings& settings) {
    switch (settings.profile) {
    case RecordProfile::H264Software:
        return {{"libopenh264", AV_PIX_FMT_YUV420P}};
    case RecordProfile::H264Hardware:
        return {{"h264_nvenc", AV_PIX_FMT_YUV420P}, {"h264_qsv", AV_PIX_FMT_NV12}, {"h264_amf", AV_PIX_FMT_NV12}};
    case RecordProfile::HevcHardware:
        return {{"hevc_nvenc", AV_PIX_FMT_YUV420P}, {"hevc_qsv", AV_PIX_FMT_NV12}, {"hevc_amf", AV_PIX_FMT_NV12}};
    case RecordProfile::ProResHq:
        return {{"prores_ks", AV_PIX_FMT_YUV422P10LE}};
    case RecordProfile::ProRes4444:
        return {{"prores_ks", settings.alpha ? AV_PIX_FMT_YUVA444P10LE : AV_PIX_FMT_YUV444P10LE}};
    case RecordProfile::Hap:
    case RecordProfile::HapAlpha:
    case RecordProfile::HapQ:
        return {{"hap", AV_PIX_FMT_RGBA}};
    case RecordProfile::MotionJpeg:
        return {{"mjpeg", AV_PIX_FMT_YUVJ420P}};
    case RecordProfile::Ffv1:
        if (settings.alpha) {
            return {{"ffv1", AV_PIX_FMT_BGRA}};
        }
        return {{"ffv1", AV_PIX_FMT_BGR0}, {"ffv1", AV_PIX_FMT_BGRA}};
    case RecordProfile::Vp9:
        return {{"libvpx-vp9", settings.alpha ? AV_PIX_FMT_YUVA420P : AV_PIX_FMT_YUV420P}};
    }
    return {};
}

bool isRgbFormat(AVPixelFormat format) {
    return format == AV_PIX_FMT_RGBA || format == AV_PIX_FMT_BGRA || format == AV_PIX_FMT_BGR0;
}

void tagColor(AVCodecContext* context, AVFrame* frame, const RecordSettings& settings, AVPixelFormat format) {
    if (isRgbFormat(format)) {
        return;
    }
    const bool jfif = settings.profile == RecordProfile::MotionJpeg;
    const AVColorPrimaries primaries = jfif ? AVCOL_PRI_BT470BG : AVCOL_PRI_BT709;
    const AVColorTransferCharacteristic transfer = jfif ? AVCOL_TRC_SMPTE170M : AVCOL_TRC_BT709;
    const AVColorSpace space = jfif ? AVCOL_SPC_BT470BG : AVCOL_SPC_BT709;
    const AVColorRange range = format == AV_PIX_FMT_YUVJ420P || settings.fullRange ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
    if (context != nullptr) {
        context->color_primaries = primaries;
        context->color_trc = transfer;
        context->colorspace = space;
        context->color_range = range;
    }
    if (frame != nullptr) {
        frame->color_primaries = primaries;
        frame->color_trc = transfer;
        frame->colorspace = space;
        frame->color_range = range;
    }
}

int64_t targetBitrate(const RecordSettings& settings, double factor) {
    return recordTargetBitrate(settings, factor);
}

void setOption(const FfmpegApi& api, AVCodecContext* context, const char* name, const char* value) {
    if (context->priv_data != nullptr) {
        api.av_opt_set(context->priv_data, name, value, 0);
    }
}

void configureLiveHardware(const FfmpegApi& api, AVCodecContext* context, const RecordSettings& settings, const std::string& name, bool plain) {
    const bool constant = settings.constantBitrate > 0;
    const bool quality = settings.live == LiveTuning::Quality;
    const char* profile = settings.mainProfile ? "main" : "high";
    if (constant) {
        context->rc_max_rate = context->bit_rate;
        context->rc_buffer_size = static_cast<int>(context->bit_rate);
    }
    if (settings.profile == RecordProfile::H264Hardware) {
        setOption(api, context, "profile", profile);
    }
    if (name.find("nvenc") != std::string::npos) {
        setOption(api, context, "preset", quality && !plain ? "p5" : "p4");
        setOption(api, context, "tune", quality ? "hq" : "ll");
        setOption(api, context, "rc", constant ? "cbr" : "vbr");
        setOption(api, context, "forced-idr", "1");
        setOption(api, context, "delay", "0");
        if (quality && !plain) {
            setOption(api, context, "multipass", "qres");
        }
    } else if (name.find("amf") != std::string::npos) {
        setOption(api, context, "usage", quality && !plain ? "transcoding" : "lowlatency");
        setOption(api, context, "rc", constant ? "cbr" : "vbr_peak");
        setOption(api, context, "forced_idr", "1");
        if (quality && !plain) {
            setOption(api, context, "quality", "quality");
        }
    } else if (name.find("qsv") != std::string::npos) {
        setOption(api, context, "preset", quality && !plain ? "medium" : "veryfast");
        setOption(api, context, "async_depth", "1");
        setOption(api, context, "forced_idr", "1");
    }
}

void configureVideo(const FfmpegApi& api, AVCodecContext* context, const RecordSettings& settings, const Candidate& candidate, bool globalHeader, bool plain) {
    context->width = settings.width;
    context->height = settings.height;
    context->pix_fmt = candidate.pixelFormat;
    context->time_base = AVRational{1, settings.fps};
    context->framerate = AVRational{settings.fps, 1};
    context->sample_aspect_ratio = AVRational{1, 1};
    context->gop_size = settings.keyframeInterval > 0 ? settings.keyframeInterval : settings.fps * 2;
    context->max_b_frames = 0;
    context->thread_count = encoderThreads();
    if (globalHeader) {
        context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    tagColor(context, nullptr, settings, candidate.pixelFormat);
    const std::string name = candidate.encoder;
    switch (settings.profile) {
    case RecordProfile::H264Software:
        context->bit_rate = settings.constantBitrate > 0 ? static_cast<int64_t>(settings.constantBitrate) * 1000 : static_cast<int64_t>(targetBitrate(settings, 1.0));
        setOption(api, context, "rc_mode", "bitrate");
        setOption(api, context, "profile", settings.mainProfile ? "main" : "high");
        setOption(api, context, "allow_skip_frames", "0");
        context->qmax = settings.constantBitrate > 0 ? 51 : 51 - static_cast<int>(std::lround(12.0 * static_cast<double>(settings.quality) / 100.0));
        if (settings.constantBitrate > 0) {
            context->rc_max_rate = context->bit_rate;
        }
        break;
    case RecordProfile::H264Hardware:
    case RecordProfile::HevcHardware:
        context->bit_rate = settings.constantBitrate > 0 ? static_cast<int64_t>(settings.constantBitrate) * 1000 : static_cast<int64_t>(targetBitrate(settings, settings.profile == RecordProfile::HevcHardware ? 0.7 : 1.0));
        context->rc_max_rate = context->bit_rate + context->bit_rate / 2;
        context->rc_buffer_size = static_cast<int>(std::min<int64_t>(context->bit_rate, 2000000000));
        if (settings.live != LiveTuning::Off) {
            configureLiveHardware(api, context, settings, name, plain);
            break;
        }
        if (name.find("nvenc") != std::string::npos) {
            setOption(api, context, "preset", "p4");
            setOption(api, context, "tune", "ll");
            setOption(api, context, "rc", "vbr");
        } else if (name.find("amf") != std::string::npos) {
            setOption(api, context, "usage", "lowlatency");
            setOption(api, context, "rc", "vbr_peak");
        } else if (name.find("qsv") != std::string::npos) {
            setOption(api, context, "preset", "veryfast");
        }
        break;
    case RecordProfile::ProResHq:
        setOption(api, context, "profile", "hq");
        setOption(api, context, "vendor", "apl0");
        break;
    case RecordProfile::ProRes4444:
        setOption(api, context, "profile", "4444");
        setOption(api, context, "vendor", "apl0");
        break;
    case RecordProfile::Hap:
        setOption(api, context, "format", "hap");
        setOption(api, context, "chunks", "4");
        break;
    case RecordProfile::HapAlpha:
        setOption(api, context, "format", "hap_alpha");
        setOption(api, context, "chunks", "4");
        break;
    case RecordProfile::HapQ:
        setOption(api, context, "format", "hap_q");
        setOption(api, context, "chunks", "4");
        break;
    case RecordProfile::MotionJpeg: {
        const int scale = 31 - static_cast<int>(std::lround(29.0 * static_cast<double>(settings.quality) / 100.0));
        context->flags |= AV_CODEC_FLAG_QSCALE;
        context->global_quality = FF_QP2LAMBDA * std::clamp(scale, 2, 31);
        break;
    }
    case RecordProfile::Ffv1:
        setOption(api, context, "coder", "1");
        setOption(api, context, "context", "1");
        setOption(api, context, "slicecrc", "1");
        setOption(api, context, "slices", "4");
        break;
    case RecordProfile::Vp9:
        context->bit_rate = static_cast<int64_t>(targetBitrate(settings, 0.8));
        setOption(api, context, "deadline", "realtime");
        setOption(api, context, "cpu-used", "8");
        setOption(api, context, "row-mt", "1");
        setOption(api, context, "lag-in-frames", "0");
        setOption(api, context, "auto-alt-ref", "0");
        break;
    }
}

struct OpenedVideo {
    AVCodecContext* context = nullptr;
    std::string encoder;
    AVPixelFormat pixelFormat = AV_PIX_FMT_NONE;
    std::string detail;
};

OpenedVideo openVideoEncoder(const FfmpegApi& api, const RecordSettings& settings, bool globalHeader) {
    OpenedVideo opened;
    for (const Candidate& candidate : videoCandidates(settings)) {
        const AVCodec* codec = api.avcodec_find_encoder_by_name(candidate.encoder);
        if (codec == nullptr) {
            opened.detail = std::string(candidate.encoder) + ": " + "not part of this FFmpeg";
            continue;
        }
        AVCodecContext* context = nullptr;
        const int tries = settings.live == LiveTuning::Quality && recordProfileInfo(settings.profile).hardware ? 2 : 1;
        for (int attempt = 0; attempt < tries && context == nullptr; ++attempt) {
            context = api.avcodec_alloc_context3(codec);
            if (context == nullptr) {
                opened.detail = "Out of memory";
                break;
            }
            configureVideo(api, context, settings, candidate, globalHeader, attempt > 0);
            const int result = api.avcodec_open2(context, codec, nullptr);
            if (result < 0) {
                opened.detail = std::string(candidate.encoder) + ": " + describeError(api, result);
                api.avcodec_free_context(&context);
            }
        }
        if (context == nullptr) {
            continue;
        }
        opened.context = context;
        opened.encoder = candidate.encoder;
        opened.pixelFormat = candidate.pixelFormat;
        opened.detail.clear();
        return opened;
    }
    return opened;
}

}

namespace {

int linkRank(LinkState link) {
    switch (link) {
    case LinkState::Connected:
        return 5;
    case LinkState::Waiting:
        return 4;
    case LinkState::Connecting:
        return 3;
    case LinkState::Retrying:
        return 2;
    case LinkState::Refused:
        return 1;
    case LinkState::Off:
        break;
    }
    return 0;
}

void summarizeTargets(RecordStats& stats) {
    stats.link = LinkState::Off;
    double retry = -1.0;
    for (const StreamTargetStatus& target : stats.targets) {
        if (linkRank(target.link) > linkRank(stats.link)) {
            stats.link = target.link;
        }
        if (target.link == LinkState::Retrying || (target.link == LinkState::Refused && !target.ending)) {
            retry = retry < 0.0 ? target.retryInSeconds : std::min(retry, target.retryInSeconds);
        }
        if (stats.lastError.empty()) {
            stats.lastError = target.lastError;
        }
        stats.reconnects += target.reconnects;
        stats.connectAttempts += target.connectAttempts;
        stats.sendTimeouts += target.sendTimeouts;
        stats.connectedSeconds = std::max(stats.connectedSeconds, target.connectedSeconds);
        stats.sendMsAverage = std::max(stats.sendMsAverage, target.sendMsAverage);
        stats.sendMsMax = std::max(stats.sendMsMax, target.sendMsMax);
    }
    stats.retryInSeconds = std::max(retry, 0.0);
    stats.connected = stats.link == LinkState::Connected;
}

}

struct VideoRecorder::Impl {
    struct Job {
        uint8_t* data = nullptr;
        int64_t index = 0;
    };

    const FfmpegApi* api = nullptr;
    RecordSettings settings;
    RecordProfileInfo info{};
    RecorderTestHooks hooks;
    std::string path;
    int audioRate = 0;

    AVFormatContext* format = nullptr;
    AVCodecContext* videoContext = nullptr;
    AVStream* videoStream = nullptr;
    AVCodecContext* audioContext = nullptr;
    AVStream* audioStream = nullptr;
    AVFrame* videoFrame = nullptr;
    AVFrame* audioFrame = nullptr;
    AVPacket* packet = nullptr;
    SwsContext* scaler = nullptr;
    AVPixelFormat videoPixelFormat = AV_PIX_FMT_NONE;
    bool headerWritten = false;
    bool ioOpened = false;

    bool network = false;
    std::vector<streamout::Target> net;
    int queueFrames = 6;
    std::atomic<bool> connected{false};
    std::atomic<bool> keyWanted{false};
    std::atomic<double> soundOffset{0.0};
    AVCodecParameters* videoParameters = nullptr;
    AVCodecParameters* audioParameters = nullptr;
    mutable std::mutex senderMutex;
    std::vector<std::unique_ptr<StreamSender>> senders;
    std::vector<std::unique_ptr<StreamSender>> retired;
    bool needKey = true;
    bool resumeSound = true;
    double soundOrigin = 0.0;
    int64_t lastKeyIndex = -1;
    int64_t lastForcedIndex = -1;

    std::vector<std::unique_ptr<uint8_t[]>> pool;
    std::vector<uint8_t*> freeFrames;
    std::deque<Job> queue;
    std::unique_ptr<AudioChunk[]> audioRing;
    std::atomic<uint32_t> audioHead{0};
    std::atomic<uint32_t> audioTail{0};
    std::atomic<uint64_t> audioOverruns{0};

    mutable std::mutex mutex;
    std::condition_variable wake;
    RecordStats stats;
    std::atomic<bool> finishRequested{false};
    std::atomic<bool> cancelRequested{false};
    std::atomic<bool> working{false};
    double finishWall = 0.0;
    std::thread worker;
    bool opening = false;

    std::unique_ptr<AudioSync> sync;
    std::vector<float> audioBuffer;
    int64_t audioPts = 0;
    int packetsWritten = 0;
    double encodeAverage = 0.0;
    uint64_t encodeCount = 0;

    ~Impl() {
        release();
    }

    void dropSenders() {
        std::vector<std::unique_ptr<StreamSender>> gone;
        {
            std::lock_guard<std::mutex> lock(senderMutex);
            gone.swap(senders);
            std::move(retired.begin(), retired.end(), std::back_inserter(gone));
            retired.clear();
        }
        for (std::unique_ptr<StreamSender>& sender : gone) {
            if (!sender->ended()) {
                StreamSender::leaveBehind(std::move(sender));
            }
        }
    }

    void release() {
        dropSenders();
        if (videoParameters != nullptr) {
            api->avcodec_parameters_free(&videoParameters);
        }
        if (audioParameters != nullptr) {
            api->avcodec_parameters_free(&audioParameters);
        }
        if (scaler != nullptr) {
            api->sws_freeContext(scaler);
            scaler = nullptr;
        }
        if (videoFrame != nullptr) {
            api->av_frame_free(&videoFrame);
        }
        if (audioFrame != nullptr) {
            api->av_frame_free(&audioFrame);
        }
        if (packet != nullptr) {
            api->av_packet_free(&packet);
        }
        if (videoContext != nullptr) {
            api->avcodec_free_context(&videoContext);
        }
        if (audioContext != nullptr) {
            api->avcodec_free_context(&audioContext);
        }
        if (format != nullptr) {
            if (ioOpened) {
                api->avio_closep(&format->pb);
                ioOpened = false;
            }
            api->avformat_free_context(format);
            format = nullptr;
        }
    }

    void setState(RecordState state) {
        std::lock_guard<std::mutex> lock(mutex);
        stats.state = state;
    }

    void fail(const char* error, const std::string& detail) {
        std::lock_guard<std::mutex> lock(mutex);
        if (stats.state == RecordState::Failed) {
            return;
        }
        stats.state = RecordState::Failed;
        stats.stop = RecordStop::Error;
        stats.error = error;
        stats.detail = detail;
    }

    bool failed() const {
        std::lock_guard<std::mutex> lock(mutex);
        return stats.state == RecordState::Failed;
    }

    bool writePacket(AVCodecContext* context, AVStream* stream) {
        if (network) {
            dispatch(context == audioContext);
            return true;
        }
        packet->stream_index = stream->index;
        api->av_packet_rescale_ts(packet, context->time_base, stream->time_base);
        const int size = packet->size;
        int written = 0;
        if (hooks.failWritesAfter >= 0 && packetsWritten >= hooks.failWritesAfter) {
            api->av_packet_unref(packet);
            written = AVERROR(ENOSPC);
        } else {
            written = api->av_interleaved_write_frame(format, packet);
        }
        if (written < 0) {
            fail("The file cannot be written", describeError(*api, written));
            return false;
        }
        ++packetsWritten;
        std::lock_guard<std::mutex> lock(mutex);
        stats.bytes += static_cast<uint64_t>(std::max(size, 0));
        return true;
    }

    bool receivePackets(AVCodecContext* context, AVStream* stream, const char* failure) {
        for (;;) {
            const int received = api->avcodec_receive_packet(context, packet);
            if (received == AVERROR(EAGAIN) || received == AVERROR_EOF) {
                return true;
            }
            if (received < 0) {
                fail(failure, describeError(*api, received));
                return false;
            }
            if (!writePacket(context, stream)) {
                return false;
            }
        }
    }

    bool convertVideo(const uint8_t* source) {
        const int width = settings.width;
        const int height = settings.height;
        if (videoPixelFormat == AV_PIX_FMT_RGBA) {
            const size_t rowBytes = static_cast<size_t>(width) * 4u;
            for (int y = 0; y < height; ++y) {
                std::memcpy(videoFrame->data[0] + static_cast<size_t>(y) * static_cast<size_t>(videoFrame->linesize[0]), source + static_cast<size_t>(y) * rowBytes, rowBytes);
            }
            return true;
        }
        scaler = api->sws_getCachedContext(scaler, width, height, AV_PIX_FMT_RGBA, width, height, videoPixelFormat, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (scaler == nullptr) {
            fail("The picture cannot be converted", "swscale");
            return false;
        }
        const int* coefficients = api->sws_getCoefficients(settings.profile == RecordProfile::MotionJpeg ? SWS_CS_DEFAULT : SWS_CS_ITU709);
        const int destinationRange = videoPixelFormat == AV_PIX_FMT_YUVJ420P || settings.fullRange ? 1 : 0;
        api->sws_setColorspaceDetails(scaler, coefficients, 1, coefficients, destinationRange, 0, 1 << 16, 1 << 16);
        const uint8_t* planes[4] = {source, nullptr, nullptr, nullptr};
        const int strides[4] = {width * 4, 0, 0, 0};
        const int scaled = api->sws_scale(scaler, planes, strides, 0, height, videoFrame->data, videoFrame->linesize);
        if (scaled != height) {
            fail("The picture cannot be converted", "swscale returned " + std::to_string(scaled));
            return false;
        }
        return true;
    }

    bool encodeVideo(const Job& job) {
        const auto began = std::chrono::steady_clock::now();
        if (hooks.encodeDelayMs > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(hooks.encodeDelayMs));
        }
        if (hooks.frameTap != nullptr) {
            hooks.frameTap(hooks.tapUser, job.data, settings.width, settings.height, job.index);
        }
        int result = api->av_frame_make_writable(videoFrame);
        if (result < 0) {
            fail("The encoder failed", describeError(*api, result));
            return false;
        }
        if (!convertVideo(job.data)) {
            return false;
        }
        videoFrame->pts = job.index;
        if (network) {
            videoFrame->pict_type = forceKey(job.index) ? AV_PICTURE_TYPE_I : AV_PICTURE_TYPE_NONE;
        }
        result = api->avcodec_send_frame(videoContext, videoFrame);
        if (result < 0) {
            fail("The encoder failed", describeError(*api, result));
            return false;
        }
        if (!receivePackets(videoContext, videoStream, "The encoder failed")) {
            return false;
        }
        const double elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        ++encodeCount;
        encodeAverage = encodeCount == 1 ? elapsed : encodeAverage * 0.95 + elapsed * 0.05;
        std::lock_guard<std::mutex> lock(mutex);
        ++stats.framesEncoded;
        stats.videoSeconds = static_cast<double>(job.index + 1) / static_cast<double>(settings.fps);
        stats.encodeMsAverage = encodeAverage;
        stats.encodeMsMax = std::max(stats.encodeMsMax, elapsed);
        return true;
    }

    int channels() const {
        return audioContext != nullptr ? audioContext->ch_layout.nb_channels : 1;
    }

    bool encodeAudioBlock(const float* samples, int count) {
        int result = api->av_frame_make_writable(audioFrame);
        if (result < 0) {
            fail("The audio encoder failed", describeError(*api, result));
            return false;
        }
        audioFrame->nb_samples = count;
        const int width = channels();
        if (audioContext->sample_fmt == AV_SAMPLE_FMT_FLTP) {
            for (int c = 0; c < width; ++c) {
                float* target = reinterpret_cast<float*>(audioFrame->data[c]);
                for (int i = 0; i < count; ++i) {
                    target[i] = usableSample(samples[i * width + c], 8.0f);
                }
            }
        } else {
            int16_t* target = reinterpret_cast<int16_t*>(audioFrame->data[0]);
            for (int i = 0; i < count * width; ++i) {
                target[i] = static_cast<int16_t>(std::lround(usableSample(samples[i], 1.0f) * 32767.0f));
            }
        }
        audioFrame->pts = audioPts;
        audioPts += count;
        result = api->avcodec_send_frame(audioContext, audioFrame);
        if (result < 0) {
            fail("The audio encoder failed", describeError(*api, result));
            return false;
        }
        return receivePackets(audioContext, audioStream, "The audio encoder failed");
    }

    bool appendAudio(const float* samples, size_t frames) {
        const size_t width = static_cast<size_t>(channels());
        const size_t block = static_cast<size_t>(kAudioBlock) * width;
        audioBuffer.insert(audioBuffer.end(), samples, samples + frames * width);
        size_t offset = 0;
        while (audioBuffer.size() - offset >= block) {
            if (!encodeAudioBlock(audioBuffer.data() + offset, kAudioBlock)) {
                return false;
            }
            offset += block;
        }
        audioBuffer.erase(audioBuffer.begin(), audioBuffer.begin() + static_cast<std::ptrdiff_t>(offset));
        return true;
    }

    bool appendSilence(int64_t frames) {
        static const std::vector<float> zeros(8192, 0.0f);
        const int64_t most = static_cast<int64_t>(zeros.size()) / channels();
        while (frames > 0) {
            const int64_t step = std::min(frames, most);
            if (!appendAudio(zeros.data(), static_cast<size_t>(step))) {
                return false;
            }
            frames -= step;
        }
        return true;
    }

    void publishAudioStats() {
        std::lock_guard<std::mutex> lock(mutex);
        if (sync != nullptr) {
            const double rate = static_cast<double>(sync->sampleRate());
            stats.audioSeconds = static_cast<double>(sync->writtenSamples()) / rate;
            stats.audioInsertedSeconds = static_cast<double>(sync->insertedSamples()) / rate;
            stats.audioDroppedSeconds = static_cast<double>(sync->droppedSamples()) / rate;
        }
        stats.audioOverruns = audioOverruns.load();
    }

    bool soundFarBehind(double wall) const {
        return static_cast<double>(sync->finish(wall - soundOrigin + soundOffset.load())) > kLongestFillSeconds * static_cast<double>(audioRate);
    }

    void restartSound(double wall) {
        audioBuffer.clear();
        sync = std::make_unique<AudioSync>(audioRate);
        soundOrigin = wall;
        audioPts = std::llround(wall * static_cast<double>(audioRate));
    }

    bool drainAudio() {
        if (!audioRing) {
            return true;
        }
        for (;;) {
            const uint32_t tail = audioTail.load(std::memory_order_relaxed);
            if (tail == audioHead.load(std::memory_order_acquire)) {
                break;
            }
            const AudioChunk& chunk = audioRing[tail % kAudioChunkCount];
            if (network && soundFarBehind(chunk.wall)) {
                restartSound(chunk.wall - static_cast<double>(chunk.count) / static_cast<double>(audioRate));
            }
            const int64_t delta = sync->adjust(chunk.wall - soundOrigin + soundOffset.load(), chunk.count);
            bool ok = true;
            if (delta > 0) {
                ok = appendSilence(delta);
            }
            const size_t skip = delta < 0 ? static_cast<size_t>(-delta) : 0u;
            if (ok && chunk.count > skip) {
                ok = appendAudio(chunk.data + skip * static_cast<size_t>(channels()), chunk.count - skip);
            }
            audioTail.store(tail + 1, std::memory_order_release);
            if (!ok) {
                return false;
            }
        }
        publishAudioStats();
        return true;
    }

    bool closeAudio() {
        if (!audioRing) {
            return true;
        }
        if (!drainAudio()) {
            return false;
        }
        if (!network && !appendSilence(sync->finish(finishWall))) {
            return false;
        }
        if (!audioBuffer.empty()) {
            const size_t remaining = audioBuffer.size() / static_cast<size_t>(channels());
            const bool fixedBlock = audioContext->frame_size > 0;
            if (fixedBlock) {
                audioBuffer.resize(static_cast<size_t>(kAudioBlock) * static_cast<size_t>(channels()), 0.0f);
            }
            if (!encodeAudioBlock(audioBuffer.data(), fixedBlock ? kAudioBlock : static_cast<int>(remaining))) {
                return false;
            }
            audioBuffer.clear();
        }
        int result = api->avcodec_send_frame(audioContext, nullptr);
        if (result < 0 && result != AVERROR_EOF) {
            fail("The audio encoder failed", describeError(*api, result));
            return false;
        }
        publishAudioStats();
        return receivePackets(audioContext, audioStream, "The audio encoder failed");
    }

    bool closeVideo() {
        const int result = api->avcodec_send_frame(videoContext, nullptr);
        if (result < 0 && result != AVERROR_EOF) {
            fail("The encoder failed", describeError(*api, result));
            return false;
        }
        return receivePackets(videoContext, videoStream, "The encoder failed");
    }

    void finalizeFile() {
        bool ok = !failed();
        if (ok) {
            ok = closeVideo();
        }
        if (ok) {
            ok = closeAudio();
        }
        if (headerWritten) {
            const int trailer = api->av_write_trailer(format);
            if (trailer < 0 && ok) {
                fail("The file cannot be finished", describeError(*api, trailer));
            }
            headerWritten = false;
        }
        if (ioOpened) {
            api->avio_closep(&format->pb);
            ioOpened = false;
        }
        std::lock_guard<std::mutex> lock(mutex);
        if (stats.state != RecordState::Failed) {
            stats.state = RecordState::Finished;
            if (stats.stop == RecordStop::None) {
                stats.stop = RecordStop::User;
            }
        }
    }

    void discardFile() {
        if (headerWritten) {
            headerWritten = false;
        }
        if (ioOpened) {
            api->avio_closep(&format->pb);
            ioOpened = false;
        }
        std::error_code error;
        fs::remove(fs::path(std::u8string(path.begin(), path.end())), error);
        std::lock_guard<std::mutex> lock(mutex);
        stats.state = RecordState::Cancelled;
        stats.bytes = 0;
    }

    bool lowOnDisk(uint64_t minimum) {
        std::error_code error;
        const fs::path file(std::u8string(path.begin(), path.end()));
        const fs::space_info space = fs::space(file.parent_path(), error);
        if (error) {
            return false;
        }
        return static_cast<uint64_t>(space.available) < minimum;
    }


    void dispatch(bool audio) {
        if (!audio && (packet->flags & AV_PKT_FLAG_KEY) != 0) {
            lastKeyIndex = packet->pts;
        }
        const uint64_t size = static_cast<uint64_t>(std::max(packet->size, 0));
        {
            std::lock_guard<std::mutex> lock(senderMutex);
            for (const std::unique_ptr<StreamSender>& sender : senders) {
                sender->offer(packet, audio);
            }
        }
        api->av_packet_unref(packet);
        ++packetsWritten;
        std::lock_guard<std::mutex> lock(mutex);
        stats.bytes += size;
    }

    bool forceKey(int64_t index) {
        if (keyWanted.load() && (lastForcedIndex < 0 || index - lastForcedIndex >= std::max(settings.fps / 2, 1))) {
            keyWanted = false;
            needKey = true;
        }
        const int64_t last = std::max(lastKeyIndex, lastForcedIndex);
        const int interval = settings.keyframeInterval > 0 ? settings.keyframeInterval : settings.fps * 2;
        if (!needKey && index - last < interval) {
            return false;
        }
        needKey = false;
        lastForcedIndex = index;
        return true;
    }

    bool fillSound(int64_t index) {
        if (!audioRing) {
            return true;
        }
        const double wall = static_cast<double>(index) / static_cast<double>(settings.fps);
        if (resumeSound || soundFarBehind(wall - kSoundLagSeconds)) {
            resumeSound = false;
            audioTail.store(audioHead.load(std::memory_order_acquire), std::memory_order_release);
            restartSound(wall);
        }
        if (!drainAudio()) {
            return false;
        }
        return appendSilence(sync->fill(wall - soundOrigin + soundOffset.load() - kSoundLagSeconds));
    }

    StreamFormat streamFormat() const {
        StreamFormat format;
        format.video = videoParameters;
        format.videoTimeBase = AVRational{1, settings.fps};
        format.frameRate = AVRational{settings.fps, 1};
        format.audio = audioParameters;
        format.audioTimeBase = AVRational{1, std::max(audioRate, 1)};
        return format;
    }

    bool addSender(const streamout::Target& target) {
        auto sender = std::make_unique<StreamSender>(*api, target, hooks.sendDelayMs, hooks.connectDelayMs);
        const bool started = sender->start(streamFormat(), [this]() {
            keyWanted = true;
            wake.notify_all();
        });
        if (!started) {
            return false;
        }
        std::lock_guard<std::mutex> lock(senderMutex);
        for (std::unique_ptr<StreamSender>& existing : senders) {
            if (existing->slot() == target.slot) {
                existing->cancel();
                retired.push_back(std::move(existing));
                existing = std::move(sender);
                return true;
            }
        }
        senders.push_back(std::move(sender));
        return true;
    }

    struct SenderCount {
        int all = 0;
        int connected = 0;
        int refused = 0;
        int ended = 0;
    };

    SenderCount countSenders() const {
        SenderCount count;
        std::lock_guard<std::mutex> lock(senderMutex);
        for (const std::unique_ptr<StreamSender>& sender : senders) {
            ++count.all;
            count.connected += sender->connected() ? 1 : 0;
            count.refused += sender->refused() ? 1 : 0;
            count.ended += sender->ended() ? 1 : 0;
        }
        return count;
    }

    void reapSenders() {
        std::vector<std::unique_ptr<StreamSender>> gone;
        {
            std::lock_guard<std::mutex> lock(senderMutex);
            for (auto it = senders.begin(); it != senders.end();) {
                if ((*it)->ended() && !(*it)->refused()) {
                    gone.push_back(std::move(*it));
                    it = senders.erase(it);
                } else {
                    ++it;
                }
            }
            for (auto it = retired.begin(); it != retired.end();) {
                if ((*it)->ended()) {
                    gone.push_back(std::move(*it));
                    it = retired.erase(it);
                } else {
                    ++it;
                }
            }
        }
        gone.clear();
    }

    void discardQueued() {
        std::lock_guard<std::mutex> lock(mutex);
        while (!queue.empty()) {
            freeFrames.push_back(queue.front().data);
            queue.pop_front();
            ++stats.framesStale;
        }
        stats.queueDepth = 0;
    }

    void endSenders(bool atOnce) {
        {
            std::lock_guard<std::mutex> lock(senderMutex);
            for (const std::unique_ptr<StreamSender>& sender : senders) {
                if (atOnce) {
                    sender->cancel();
                } else {
                    sender->finish();
                }
            }
            for (const std::unique_ptr<StreamSender>& sender : retired) {
                sender->cancel();
            }
        }
        auto patience = std::chrono::steady_clock::now() + kLeaveAfter;
        for (;;) {
            bool busy = false;
            bool sending = false;
            {
                std::lock_guard<std::mutex> lock(senderMutex);
                for (const std::unique_ptr<StreamSender>& sender : senders) {
                    if (cancelRequested.load()) {
                        sender->cancel();
                    }
                    busy = busy || !sender->ended();
                    sending = sending || sender->connected();
                }
                for (const std::unique_ptr<StreamSender>& sender : retired) {
                    busy = busy || !sender->ended();
                }
            }
            const auto now = std::chrono::steady_clock::now();
            if (sending) {
                patience = now + kLeaveAfter;
            }
            if (!busy || now >= patience) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    void finalizeNetwork() {
        if (!failed() && connected.load() && closeVideo()) {
            closeAudio();
        }
        endSenders(failed());
        connected = false;
        std::lock_guard<std::mutex> lock(mutex);
        if (stats.state != RecordState::Failed) {
            stats.state = RecordState::Finished;
            if (stats.stop == RecordStop::None) {
                stats.stop = RecordStop::User;
            }
        }
    }

    void cancelNetwork() {
        endSenders(true);
        connected = false;
        setState(RecordState::Cancelled);
    }

    void abandon(const char* reason) {
        try {
            fail("The encoder failed", reason);
        } catch (const std::exception&) {
            cancelRequested = true;
        }
        if (network) {
            endSenders(true);
        }
    }

    std::string refusedReason() const {
        std::lock_guard<std::mutex> lock(senderMutex);
        for (const std::unique_ptr<StreamSender>& sender : senders) {
            if (sender->refused()) {
                return sender->status().lastError;
            }
        }
        return std::string();
    }

    void runNetwork() {
        platform::setCurrentThreadBackground(true);
        for (;;) {
            reapSenders();
            if (cancelRequested.load()) {
                cancelNetwork();
                return;
            }
            const SenderCount count = countSenders();
            if (count.connected == 0) {
                connected = false;
                discardQueued();
                if (finishRequested.load() || count.all == 0) {
                    finalizeNetwork();
                    return;
                }
                if (count.refused == count.all) {
                    const std::string reason = refusedReason();
                    fail(reason.c_str(), std::string());
                    finalizeNetwork();
                    return;
                }
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait_for(lock, std::chrono::milliseconds(20));
                continue;
            }
            if (!connected.load()) {
                needKey = true;
                resumeSound = true;
                connected = true;
            }
            Job job;
            bool haveJob = false;
            {
                std::unique_lock<std::mutex> lock(mutex);
                if (queue.empty() && !finishRequested.load()) {
                    wake.wait_for(lock, std::chrono::milliseconds(20));
                }
                if (!queue.empty()) {
                    job = queue.front();
                    queue.pop_front();
                    stats.queueDepth = static_cast<int>(queue.size());
                    haveJob = true;
                }
            }
            if (haveJob) {
                const bool ok = cancelRequested.load() || (encodeVideo(job) && fillSound(job.index));
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    freeFrames.push_back(job.data);
                }
                if (!ok) {
                    finalizeNetwork();
                    return;
                }
            }
            if (finishRequested.load()) {
                bool empty = false;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    empty = queue.empty();
                }
                if (empty) {
                    finalizeNetwork();
                    return;
                }
            }
        }
    }

    void guardedRun() {
        try {
            network ? runNetwork() : run();
        } catch (const std::exception& problem) {
            logLine(std::string("The encoder stopped after an error: ") + problem.what());
            abandon(problem.what());
        } catch (...) {
            logLine("The encoder stopped after an unknown error");
            abandon("unknown error");
        }
        working = false;
    }

    void run() {
        platform::setCurrentThreadBackground(true);
        const uint64_t minimumFree = hooks.minFreeBytes > 0 ? hooks.minFreeBytes : kDefaultMinFreeBytes;
        auto lastDiskCheck = std::chrono::steady_clock::now();
        for (;;) {
            if (cancelRequested.load()) {
                discardFile();
                return;
            }
            Job job;
            bool haveJob = false;
            {
                std::unique_lock<std::mutex> lock(mutex);
                if (queue.empty() && !finishRequested.load() && audioTail.load() == audioHead.load()) {
                    wake.wait_for(lock, std::chrono::milliseconds(20));
                }
                if (!queue.empty()) {
                    job = queue.front();
                    queue.pop_front();
                    stats.queueDepth = static_cast<int>(queue.size());
                    haveJob = true;
                }
            }
            if (cancelRequested.load()) {
                discardFile();
                return;
            }
            bool ok = true;
            if (haveJob) {
                ok = encodeVideo(job);
                std::lock_guard<std::mutex> lock(mutex);
                freeFrames.push_back(job.data);
            }
            if (ok) {
                ok = drainAudio();
            }
            if (!ok || failed()) {
                finalizeFile();
                return;
            }
            const auto now = std::chrono::steady_clock::now();
            if (now - lastDiskCheck >= std::chrono::seconds(1)) {
                lastDiskCheck = now;
                if (lowOnDisk(minimumFree)) {
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        stats.stop = RecordStop::DiskFull;
                        stats.error = "The disk is almost full, the recording was stopped";
                        stats.state = RecordState::Finishing;
                    }
                    finishRequested = true;
                }
            }
            if (finishRequested.load()) {
                bool empty = false;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    empty = queue.empty();
                }
                if (empty && audioTail.load() == audioHead.load()) {
                    finalizeFile();
                    return;
                }
            }
        }
    }

    bool openAudio(bool globalHeader, std::string& detail) {
        if (audioRate <= 0 || !settings.audio) {
            return true;
        }
        if (!recordAudioRateSupported(info.audio, audioRate)) {
            std::lock_guard<std::mutex> lock(mutex);
            stats.audioNote = "The sample rate of the audio source cannot be recorded in this format";
            return true;
        }
        const char* name = info.audio == RecordAudioCodec::Aac ? "aac" : "pcm_s16le";
        const AVCodec* codec = api->avcodec_find_encoder_by_name(name);
        if (codec == nullptr) {
            std::lock_guard<std::mutex> lock(mutex);
            stats.audioNote = "This FFmpeg has no audio encoder for this format";
            return true;
        }
        audioContext = api->avcodec_alloc_context3(codec);
        if (audioContext == nullptr) {
            detail = "Out of memory";
            return false;
        }
        audioContext->sample_fmt = info.audio == RecordAudioCodec::Aac ? AV_SAMPLE_FMT_FLTP : AV_SAMPLE_FMT_S16;
        audioContext->sample_rate = audioRate;
        audioContext->time_base = AVRational{1, audioRate};
        audioContext->ch_layout.order = AV_CHANNEL_ORDER_NATIVE;
        const bool stereo = settings.audioChannels >= 2;
        audioContext->ch_layout.nb_channels = stereo ? 2 : 1;
        audioContext->ch_layout.u.mask = stereo ? AV_CH_LAYOUT_STEREO : AV_CH_LAYOUT_MONO;
        if (info.audio == RecordAudioCodec::Aac) {
            audioContext->bit_rate = settings.audioBitrate > 0 ? static_cast<int64_t>(settings.audioBitrate) * 1000 : (stereo ? 192000 : 160000);
        }
        if (globalHeader) {
            audioContext->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        }
        const int opened = api->avcodec_open2(audioContext, codec, nullptr);
        if (opened < 0) {
            detail = describeError(*api, opened);
            api->avcodec_free_context(&audioContext);
            std::lock_guard<std::mutex> lock(mutex);
            stats.audioNote = "The audio encoder could not be opened";
            return true;
        }
        if (network) {
            audioParameters = api->avcodec_parameters_alloc();
            if (audioParameters == nullptr || api->avcodec_parameters_from_context(audioParameters, audioContext) < 0) {
                detail = "Out of memory";
                return false;
            }
        } else {
            audioStream = api->avformat_new_stream(format, nullptr);
            if (audioStream == nullptr) {
                detail = "Out of memory";
                return false;
            }
            audioStream->time_base = AVRational{1, audioRate};
            api->avcodec_parameters_from_context(audioStream->codecpar, audioContext);
        }
        audioFrame = api->av_frame_alloc();
        if (audioFrame == nullptr) {
            detail = "Out of memory";
            return false;
        }
        audioFrame->format = audioContext->sample_fmt;
        audioFrame->sample_rate = audioRate;
        audioFrame->nb_samples = kAudioBlock;
        audioFrame->ch_layout = audioContext->ch_layout;
        if (api->av_frame_get_buffer(audioFrame, 0) < 0) {
            detail = "Out of memory";
            return false;
        }
        audioRing.reset(new AudioChunk[kAudioChunkCount]);
        sync = std::make_unique<AudioSync>(audioRate);
        std::lock_guard<std::mutex> lock(mutex);
        stats.audioActive = true;
        return true;
    }
};

VideoRecorder::VideoRecorder() : impl_(std::make_unique<Impl>()) {}

VideoRecorder::~VideoRecorder() {
    if (impl_ == nullptr || !impl_->worker.joinable()) {
        return;
    }
    if (stats().state == RecordState::Starting) {
        impl_->cancelRequested = true;
    }
    impl_->finishRequested = true;
    impl_->wake.notify_all();
    impl_->worker.join();
}

void VideoRecorder::setTestHooks(const RecorderTestHooks& hooks) {
    impl_->hooks = hooks;
}

void VideoRecorder::setNetworkTargets(const std::vector<streamout::Target>& targets) {
    Impl& state = *impl_;
    if (state.worker.joinable()) {
        return;
    }
    state.net = targets;
    state.network = !targets.empty();
}

bool VideoRecorder::startTarget(const streamout::Target& target) {
    Impl& state = *impl_;
    if (!state.network || !state.worker.joinable() || state.finishRequested.load() || state.cancelRequested.load() || this->state() != RecordState::Recording) {
        return false;
    }
    return state.addSender(target);
}

void VideoRecorder::stopTarget(int slot) {
    Impl& state = *impl_;
    std::lock_guard<std::mutex> lock(state.senderMutex);
    for (auto it = state.senders.begin(); it != state.senders.end(); ++it) {
        if ((*it)->slot() == slot) {
            if ((*it)->refused()) {
                state.retired.push_back(std::move(*it));
                state.senders.erase(it);
            } else {
                (*it)->finish();
            }
            return;
        }
    }
}

void VideoRecorder::setSoundOffset(double seconds) {
    impl_->soundOffset = std::clamp(seconds, -10.0, 10.0);
}

bool VideoRecorder::hasSound() const {
    return impl_->audioRing != nullptr;
}

int VideoRecorder::soundChannels() const {
    return impl_->channels();
}

bool VideoRecorder::suspended() const {
    const Impl& state = *impl_;
    return state.network && !state.connected.load();
}

bool VideoRecorder::open(const RecordSettings& checked, const std::string& pathUtf8, int audioRate, std::string& error, std::string& detail) {
    Impl& state = *impl_;
    if ((!state.opening && state.worker.joinable()) || state.format != nullptr) {
        error = "A recording is already running";
        return false;
    }
    std::string problem;
    state.api = ffmpegApi(problem);
    if (state.api == nullptr) {
        error = "FFmpeg is not available";
        detail = problem;
        return false;
    }
    const FfmpegApi& api = *state.api;
    state.settings = checked;
    state.info = recordProfileInfo(checked.profile);
    state.path = pathUtf8;
    state.audioRate = audioRate;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        state.stats = RecordStats();
        state.stats.path = pathUtf8;
        state.stats.state = state.opening ? RecordState::Starting : RecordState::Idle;
    }
    if (!state.opening) {
        state.finishRequested = false;
        state.cancelRequested = false;
    }
    state.packetsWritten = 0;
    state.audioPts = 0;
    state.encodeAverage = 0.0;
    state.encodeCount = 0;
    state.audioHead = 0;
    state.audioTail = 0;
    state.audioOverruns = 0;
    state.audioBuffer.clear();

    const bool networkMode = state.network;
    state.connected = false;
    state.keyWanted = false;
    state.needKey = true;
    state.resumeSound = true;
    state.soundOrigin = 0.0;
    state.lastKeyIndex = -1;
    state.lastForcedIndex = -1;
    if (networkMode) {
        std::lock_guard<std::mutex> lock(state.mutex);
        state.stats.network = true;
        state.stats.link = LinkState::Connecting;
    }

    std::error_code directoryError;
    const fs::path file(std::u8string(pathUtf8.begin(), pathUtf8.end()));
    if (!networkMode && file.has_parent_path()) {
        fs::create_directories(file.parent_path(), directoryError);
    }

    if (!networkMode) {
        const int created = api.avformat_alloc_output_context2(&state.format, nullptr, state.info.container, pathUtf8.c_str());
        if (created < 0 || state.format == nullptr) {
            error = "The file format is not available in this FFmpeg";
            detail = describeError(api, created);
            state.release();
            return false;
        }
    }
    const bool globalHeader = networkMode || (state.format->oformat->flags & AVFMT_GLOBALHEADER) != 0;
    OpenedVideo video = openVideoEncoder(api, checked, globalHeader);
    if (video.context == nullptr) {
        error = "No encoder for this format works on this computer";
        detail = video.detail;
        state.release();
        return false;
    }
    state.videoContext = video.context;
    state.videoPixelFormat = video.pixelFormat;
    state.packet = api.av_packet_alloc();
    state.videoFrame = api.av_frame_alloc();
    if (!networkMode) {
        state.videoStream = api.avformat_new_stream(state.format, nullptr);
    }
    if ((!networkMode && state.videoStream == nullptr) || state.packet == nullptr || state.videoFrame == nullptr) {
        error = "Out of memory";
        state.release();
        return false;
    }
    if (!networkMode) {
        state.videoStream->time_base = state.videoContext->time_base;
        state.videoStream->avg_frame_rate = AVRational{checked.fps, 1};
        api.avcodec_parameters_from_context(state.videoStream->codecpar, state.videoContext);
        if (state.videoContext->codec_id == AV_CODEC_ID_HEVC && std::string(state.info.container) == "mp4") {
            state.videoStream->codecpar->codec_tag = MKTAG('h', 'v', 'c', '1');
        }
    }
    state.videoFrame->format = video.pixelFormat;
    state.videoFrame->width = checked.width;
    state.videoFrame->height = checked.height;
    if (api.av_frame_get_buffer(state.videoFrame, 0) < 0) {
        error = "Out of memory";
        state.release();
        return false;
    }
    tagColor(nullptr, state.videoFrame, checked, video.pixelFormat);
    if (checked.crashSafe && !networkMode) {
        state.format->flags |= AVFMT_FLAG_FLUSH_PACKETS;
    }
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        state.stats.encoder = video.encoder;
    }
    if (networkMode) {
        state.videoParameters = api.avcodec_parameters_alloc();
        if (state.videoParameters == nullptr || api.avcodec_parameters_from_context(state.videoParameters, state.videoContext) < 0) {
            error = "Out of memory";
            state.release();
            return false;
        }
    }
    std::string audioDetail;
    if (!state.openAudio(globalHeader, audioDetail)) {
        error = "The audio encoder could not be set up";
        detail = audioDetail;
        state.release();
        return false;
    }

    if (!networkMode) {
        const int io = api.avio_open(&state.format->pb, pathUtf8.c_str(), AVIO_FLAG_WRITE);
        if (io < 0) {
            error = "The file cannot be created";
            detail = describeError(api, io);
            state.release();
            return false;
        }
        state.ioOpened = true;
        AVDictionary* muxerOptions = nullptr;
        if (checked.crashSafe && state.info.fragmentable) {
            if (state.info.intraOnly) {
                api.av_dict_set(&muxerOptions, "movflags", "empty_moov", 0);
                api.av_dict_set(&muxerOptions, "frag_duration", "2000000", 0);
            } else {
                api.av_dict_set(&muxerOptions, "movflags", "frag_keyframe+empty_moov+default_base_moof", 0);
            }
        }
        const int header = api.avformat_write_header(state.format, &muxerOptions);
        api.av_dict_free(&muxerOptions);
        if (header < 0) {
            error = "The file header cannot be written";
            detail = describeError(api, header);
            state.release();
            std::error_code removeError;
            fs::remove(file, removeError);
            return false;
        }
        state.headerWritten = true;
    }

    const size_t bytes = recordFrameBytes(checked);
    int count = recordPoolSize(bytes);
    if (networkMode) {
        state.queueFrames = streamout::kMinQueueFrames;
        for (const streamout::Target& target : state.net) {
            state.queueFrames = std::max(state.queueFrames, target.queueFrames);
        }
        count = std::clamp(state.queueFrames + 3, 4, std::max(count, 4));
    }
    state.pool.clear();
    state.freeFrames.clear();
    state.queue.clear();
    for (int i = 0; i < count; ++i) {
        state.pool.emplace_back(new uint8_t[bytes]);
        state.freeFrames.push_back(state.pool.back().get());
    }
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        state.stats.poolSize = count;
        state.stats.state = RecordState::Recording;
    }
    state.working = true;
    if (networkMode) {
        for (const streamout::Target& target : state.net) {
            if (!state.addSender(target)) {
                error = "Out of memory";
                state.endSenders(true);
                state.release();
                if (!state.opening) {
                    state.working = false;
                    state.setState(RecordState::Idle);
                }
                return false;
            }
        }
    }
    if (state.opening) {
        return true;
    }
    state.worker = std::thread([this]() { impl_->guardedRun(); });
    return true;
}

bool VideoRecorder::openInBackground(const RecordSettings& checked, const std::string& pathUtf8, int audioRate) {
    Impl& state = *impl_;
    if (state.worker.joinable() || state.format != nullptr) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        state.stats = RecordStats();
        state.stats.path = pathUtf8;
        state.stats.network = state.network;
        state.stats.link = state.network ? LinkState::Connecting : LinkState::Off;
        state.stats.state = RecordState::Starting;
    }
    state.cancelRequested = false;
    state.finishRequested = false;
    state.opening = true;
    state.working = true;
    state.worker = std::thread([this, checked, pathUtf8, audioRate]() {
        platform::setCurrentThreadBackground(true);
        Impl& own = *impl_;
        std::string error;
        std::string detail;
        bool opened = false;
        try {
            opened = open(checked, pathUtf8, audioRate, error, detail);
        } catch (const std::exception& problem) {
            own.release();
            error = "Out of memory";
            detail = problem.what();
        }
        own.opening = false;
        if (!opened) {
            {
                std::lock_guard<std::mutex> lock(own.mutex);
                own.stats.error = error;
                own.stats.detail = detail;
                own.stats.stop = RecordStop::Error;
                own.stats.link = LinkState::Off;
                own.stats.state = own.cancelRequested.load() ? RecordState::Cancelled : RecordState::Failed;
            }
            own.working = false;
            return;
        }
        own.guardedRun();
    });
    return true;
}

uint8_t* VideoRecorder::acquireFrame() {
    Impl& state = *impl_;
    std::lock_guard<std::mutex> lock(state.mutex);
    if (state.stats.state != RecordState::Recording || state.freeFrames.empty()) {
        if (state.stats.state == RecordState::Recording) {
            ++state.stats.framesRejected;
        }
        return nullptr;
    }
    uint8_t* frame = state.freeFrames.back();
    state.freeFrames.pop_back();
    return frame;
}

void VideoRecorder::submitFrame(uint8_t* frame, int64_t index) {
    Impl& state = *impl_;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        if (state.stats.state != RecordState::Recording) {
            state.freeFrames.push_back(frame);
            return;
        }
        if (state.network) {
            if (!state.connected.load()) {
                state.freeFrames.push_back(frame);
                ++state.stats.framesAway;
                return;
            }
            while (static_cast<int>(state.queue.size()) >= state.queueFrames) {
                state.freeFrames.push_back(state.queue.front().data);
                state.queue.pop_front();
                ++state.stats.framesStale;
            }
        }
        Impl::Job job;
        job.data = frame;
        job.index = index;
        state.queue.push_back(job);
        ++state.stats.framesSubmitted;
        state.stats.queueDepth = static_cast<int>(state.queue.size());
        state.stats.queueDepthMax = std::max(state.stats.queueDepthMax, state.stats.queueDepth);
    }
    state.wake.notify_one();
}

void VideoRecorder::discardFrame(uint8_t* frame) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->freeFrames.push_back(frame);
}

void VideoRecorder::submitAudio(const float* samples, size_t count, double wallSeconds) {
    Impl& state = *impl_;
    if (!state.audioRing || samples == nullptr || count == 0 || state.finishRequested.load() || state.cancelRequested.load() || suspended()) {
        return;
    }
    const size_t width = static_cast<size_t>(state.channels());
    size_t offset = 0;
    while (offset < count) {
        const size_t step = std::min(count - offset, kAudioChunkSamples / width);
        const uint32_t head = state.audioHead.load(std::memory_order_relaxed);
        if (head - state.audioTail.load(std::memory_order_acquire) >= kAudioChunkCount) {
            state.audioOverruns.fetch_add(1);
            return;
        }
        AudioChunk& chunk = state.audioRing[head % kAudioChunkCount];
        chunk.wall = wallSeconds - static_cast<double>(count - offset - step) / static_cast<double>(std::max(state.audioRate, 1));
        chunk.count = static_cast<uint32_t>(step);
        std::memcpy(chunk.data, samples + offset * width, step * width * sizeof(float));
        state.audioHead.store(head + 1, std::memory_order_release);
        offset += step;
    }
    state.wake.notify_one();
}

bool VideoRecorder::submitAudioWaiting(const float* samples, size_t count, double wallSeconds, double timeoutSeconds) {
    Impl& state = *impl_;
    if (!state.audioRing || samples == nullptr || count == 0) {
        return true;
    }
    const auto began = std::chrono::steady_clock::now();
    const size_t width = static_cast<size_t>(state.channels());
    size_t offset = 0;
    while (offset < count) {
        if (state.finishRequested.load() || state.cancelRequested.load()) {
            return false;
        }
        const uint32_t head = state.audioHead.load(std::memory_order_relaxed);
        if (head - state.audioTail.load(std::memory_order_acquire) >= kAudioChunkCount) {
            state.wake.notify_one();
            if (std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() >= timeoutSeconds) {
                state.audioOverruns.fetch_add(1);
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        const size_t step = std::min(count - offset, kAudioChunkSamples / width);
        AudioChunk& chunk = state.audioRing[head % kAudioChunkCount];
        chunk.wall = wallSeconds - static_cast<double>(count - offset - step) / static_cast<double>(std::max(state.audioRate, 1));
        chunk.count = static_cast<uint32_t>(step);
        std::memcpy(chunk.data, samples + offset * width, step * width * sizeof(float));
        state.audioHead.store(head + 1, std::memory_order_release);
        offset += step;
    }
    state.wake.notify_one();
    return true;
}

void VideoRecorder::finish(double wallSeconds) {
    Impl& state = *impl_;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        if (state.stats.state == RecordState::Starting) {
            state.cancelRequested = true;
        }
        if (state.stats.state != RecordState::Recording) {
            return;
        }
        state.stats.state = RecordState::Finishing;
        state.finishWall = wallSeconds;
        if (state.stats.stop == RecordStop::None) {
            state.stats.stop = RecordStop::User;
        }
    }
    state.finishRequested = true;
    state.wake.notify_all();
}

void VideoRecorder::cancel() {
    Impl& state = *impl_;
    if (!state.worker.joinable()) {
        return;
    }
    state.cancelRequested = true;
    state.wake.notify_all();
}

void VideoRecorder::skipQueued() {
    impl_->discardQueued();
}

bool VideoRecorder::waitUntilDone(double timeoutSeconds) {
    const auto limit = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(timeoutSeconds));
    for (;;) {
        if (state() == RecordState::Idle) {
            return true;
        }
        if (settled()) {
            if (impl_->worker.joinable()) {
                impl_->worker.join();
            }
            return true;
        }
        if (std::chrono::steady_clock::now() >= limit) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

RecordState VideoRecorder::state() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->stats.state;
}

bool VideoRecorder::settled() const {
    const RecordState now = state();
    return (now == RecordState::Finished || now == RecordState::Failed || now == RecordState::Cancelled) && !impl_->working.load();
}

RecordStats VideoRecorder::stats() const {
    RecordStats result;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        result = impl_->stats;
    }
    if (!result.network) {
        return result;
    }
    {
        std::lock_guard<std::mutex> lock(impl_->senderMutex);
        for (const std::unique_ptr<StreamSender>& sender : impl_->senders) {
            result.targets.push_back(sender->status());
        }
    }
    std::sort(result.targets.begin(), result.targets.end(), [](const StreamTargetStatus& a, const StreamTargetStatus& b) { return a.slot < b.slot; });
    summarizeTargets(result);
    return result;
}

size_t VideoRecorder::frameBytes() const {
    return recordFrameBytes(impl_->settings);
}

RecordCapabilities probeRecordCapabilities() {
    RecordCapabilities caps;
    std::string problem;
    const FfmpegApi* api = ffmpegApi(problem);
    if (api == nullptr) {
        caps.problem = problem;
        return caps;
    }
    caps.ffmpegLoaded = true;
    for (int i = 0; i < kRecordProfileCount; ++i) {
        RecordSettings settings;
        settings.profile = static_cast<RecordProfile>(i);
        settings.width = 256;
        settings.height = 144;
        settings.fps = 30;
        settings.quality = 70;
        const RecordProfileInfo& info = recordProfileInfo(settings.profile);
        RecordProbe& probe = caps.profiles[static_cast<size_t>(i)];
        AVFormatContext* format = nullptr;
        if (api->avformat_alloc_output_context2(&format, nullptr, info.container, nullptr) < 0 || format == nullptr) {
            probe.detail = "The file format is not available in this FFmpeg";
            continue;
        }
        const bool globalHeader = (format->oformat->flags & AVFMT_GLOBALHEADER) != 0;
        api->avformat_free_context(format);
        OpenedVideo opened = openVideoEncoder(*api, settings, globalHeader);
        if (opened.context == nullptr) {
            probe.detail = opened.detail;
            continue;
        }
        AVFrame* frame = api->av_frame_alloc();
        AVPacket* packet = api->av_packet_alloc();
        bool ok = frame != nullptr && packet != nullptr;
        if (ok) {
            frame->format = opened.pixelFormat;
            frame->width = settings.width;
            frame->height = settings.height;
            ok = api->av_frame_get_buffer(frame, 0) >= 0;
        }
        if (ok) {
            for (int plane = 0; plane < AV_NUM_DATA_POINTERS && frame->buf[plane] != nullptr; ++plane) {
                std::memset(frame->data[plane], plane == 0 ? 90 : 128, frame->buf[plane]->size);
            }
            frame->pts = 0;
            const int sent = api->avcodec_send_frame(opened.context, frame);
            const int flushed = sent >= 0 ? api->avcodec_send_frame(opened.context, nullptr) : sent;
            ok = sent >= 0 && flushed >= 0;
            if (!ok) {
                probe.detail = opened.encoder + ": " + describeError(*api, sent < 0 ? sent : flushed);
            }
        }
        if (ok) {
            bool gotPacket = false;
            for (int attempt = 0; attempt < 8 && !gotPacket; ++attempt) {
                const int received = api->avcodec_receive_packet(opened.context, packet);
                if (received >= 0) {
                    gotPacket = true;
                } else if (received != AVERROR(EAGAIN)) {
                    break;
                }
            }
            ok = gotPacket;
            if (!ok) {
                probe.detail = opened.encoder + " produced no picture";
            }
        }
        if (frame != nullptr) {
            api->av_frame_free(&frame);
        }
        if (packet != nullptr) {
            api->av_packet_free(&packet);
        }
        api->avcodec_free_context(&opened.context);
        probe.works = ok;
        if (ok) {
            probe.encoder = opened.encoder;
            probe.detail.clear();
        }
    }
    return caps;
}

}

#else

namespace nvj {

struct VideoRecorder::Impl {
    RecordStats stats;
};

VideoRecorder::VideoRecorder() : impl_(std::make_unique<Impl>()) {}
VideoRecorder::~VideoRecorder() = default;
void VideoRecorder::setTestHooks(const RecorderTestHooks&) {}
void VideoRecorder::setNetworkTargets(const std::vector<streamout::Target>&) {}
void VideoRecorder::stopTarget(int) {}
void VideoRecorder::setSoundOffset(double) {}

bool VideoRecorder::startTarget(const streamout::Target&) {
    return false;
}

bool VideoRecorder::suspended() const {
    return false;
}

bool VideoRecorder::hasSound() const {
    return false;
}

int VideoRecorder::soundChannels() const {
    return 1;
}

bool VideoRecorder::open(const RecordSettings&, const std::string&, int, std::string& error, std::string& detail) {
    error = "FFmpeg is not available";
    detail = "This build of NyrexVJ was made without video support";
    return false;
}

bool VideoRecorder::openInBackground(const RecordSettings&, const std::string&, int) {
    impl_->stats.state = RecordState::Failed;
    impl_->stats.error = "FFmpeg is not available";
    impl_->stats.detail = "This build of NyrexVJ was made without video support";
    return true;
}

uint8_t* VideoRecorder::acquireFrame() {
    return nullptr;
}

void VideoRecorder::submitFrame(uint8_t*, int64_t) {}
void VideoRecorder::discardFrame(uint8_t*) {}
void VideoRecorder::submitAudio(const float*, size_t, double) {}
bool VideoRecorder::submitAudioWaiting(const float*, size_t, double, double) {
    return true;
}
void VideoRecorder::finish(double) {}
void VideoRecorder::cancel() {}
void VideoRecorder::skipQueued() {}

bool VideoRecorder::waitUntilDone(double) {
    return true;
}

RecordStats VideoRecorder::stats() const {
    return impl_->stats;
}

RecordState VideoRecorder::state() const {
    return impl_->stats.state;
}

bool VideoRecorder::settled() const {
    return true;
}

size_t VideoRecorder::frameBytes() const {
    return 0;
}

RecordCapabilities probeRecordCapabilities() {
    RecordCapabilities caps;
    caps.problem = "This build of NyrexVJ was made without video support";
    return caps;
}

}

#endif
