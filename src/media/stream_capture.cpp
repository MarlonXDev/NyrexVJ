#include "media/stream_capture.hpp"

#include "audio/live_sound.hpp"
#include "core/log.hpp"
#include "core/stoppable_thread.hpp"
#include "core/stream_clock.hpp"
#include "core/stream_secrets.hpp"
#include "media/ffmpeg_api.hpp"
#include "media/ffmpeg_log.hpp"
#include "media/frame_sound.hpp"
#include "media/live_convert.hpp"
#include "media/tls_trust.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>

namespace nvj {

#ifdef NYREXVJ_HAVE_FFMPEG

namespace {

constexpr double kProbeSeconds = 6.0;
constexpr double kHttpOpenSeconds = 12.0;
constexpr double kHttpReadSeconds = 8.0;
constexpr double kListenSeconds = 3600.0;
constexpr double kKeyWaitSeconds = 2.0;
constexpr double kStopWaitSeconds = 3.0;

}

StreamSupport streamSupport() {
    StreamSupport support;
    support.compiled = true;
    std::string problem;
    support.ffmpeg = ffmpegApi(problem) != nullptr;
    support.problem = problem;
    return support;
}

struct StreamCapture::Impl {
    const FfmpegApi* api = nullptr;
    ReconnectPolicy policy;
    stream::Profile profile = stream::Profile::Balanced;
    stream::OpenPlan plan;
    std::string shown;
    std::string error;
    std::mutex wakeMutex;
    std::condition_variable wake;
    std::atomic<bool> stop{false};
    std::atomic<const char*> phase{"idle"};
    std::atomic<double> deadline{0.0};
    std::atomic<unsigned long long> skipped{0};
    LiveFrameBox box;
    std::shared_ptr<LiveSoundFeed> sound;
    mutable std::mutex statusMutex;
    LiveStatus status;

    struct Session {
        AVFormatContext* format = nullptr;
        AVCodecContext* codec = nullptr;
        AVPacket* packet = nullptr;
        AVFrame* frame = nullptr;
        SwsContext* sws = nullptr;
        int stream = -1;
        bool waitKey = false;
        double waitKeySince = 0.0;
        double fps = 0.0;
        double windowStart = 0.0;
        double windowFirst = 0.0;
        double windowLast = 0.0;
        bool windowStamped = true;
        unsigned long long windowFrames = 0;
        unsigned long long frames = 0;
        unsigned long long unsupported = 0;
        unsigned long long serial = 0;
        unsigned long long resyncs = 0;
        int width = 0;
        int height = 0;
        std::string codecName;
        bool paced = false;
        stream::LagTracker lag;
        stream::PlayoutClock playout;
        stream::JitterMeter jitter;
        AVCodecContext* soundCodec = nullptr;
        int soundStream = -1;
        unsigned searchedStreams = 0;
        bool askedForSound = false;
        bool hearing = false;
        std::vector<float> planes;
        std::vector<float> stereo;
    };

    static int interrupted(void* opaque) {
        const Impl* impl = static_cast<const Impl*>(opaque);
        if (impl->stop.load()) {
            return 1;
        }
        const double limit = impl->deadline.load();
        return limit > 0.0 && steadySeconds() > limit ? 1 : 0;
    }

    void close(Session& s) {
        if (s.sws != nullptr) {
            api->sws_freeContext(s.sws);
            s.sws = nullptr;
        }
        if (s.frame != nullptr) {
            api->av_frame_free(&s.frame);
        }
        if (s.packet != nullptr) {
            api->av_packet_free(&s.packet);
        }
        if (s.codec != nullptr) {
            api->avcodec_free_context(&s.codec);
        }
        if (s.soundCodec != nullptr) {
            api->avcodec_free_context(&s.soundCodec);
        }
        if (s.format != nullptr) {
            api->avformat_close_input(&s.format);
        }
        s.stream = -1;
        s.soundStream = -1;
        s.askedForSound = false;
        s.hearing = false;
        sound->report(this, LiveSoundState::Closed);
        s.waitKey = false;
        s.codecName.clear();
    }

    std::string openFailure(int result, double seconds) const {
        const std::string text = ffmpegErrorText(*api, result);
        const bool rtsp = plan.url.rfind("rtsp://", 0) == 0;
        if (plan.paced || rtsp) {
            return stream::explainServerOpenFailure(text, plan.paced && result == AVERROR_INVALIDDATA, result == AVERROR_EXIT);
        }
        return stream::explainSrtOpenFailure(plan.srt, text, result == AVERROR(EIO), seconds);
    }

    void findSound(Session& s) {
        s.searchedStreams = s.format->nb_streams;
        s.soundStream = -1;
        if (!s.askedForSound) {
            return;
        }
        const auto usable = [&](int index) { return index >= 0 && liveSoundCodecAllowed(api->avcodec_get_name(s.format->streams[index]->codecpar->codec_id)); };
        const int best = api->av_find_best_stream(s.format, AVMEDIA_TYPE_AUDIO, -1, s.stream, nullptr, 0);
        if (usable(best)) {
            s.soundStream = best;
            return;
        }
        for (int i = 0; i < static_cast<int>(s.searchedStreams); ++i) {
            if (s.format->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && usable(i)) {
                s.soundStream = i;
                return;
            }
        }
    }

    bool openSound(Session& s) {
        const AVCodecParameters* parameters = s.format->streams[s.soundStream]->codecpar;
        const AVCodec* decoder = api->avcodec_find_decoder(parameters->codec_id);
        s.soundCodec = decoder != nullptr ? api->avcodec_alloc_context3(decoder) : nullptr;
        if (s.soundCodec == nullptr || api->avcodec_parameters_to_context(s.soundCodec, parameters) < 0 || api->avcodec_open2(s.soundCodec, decoder, nullptr) < 0) {
            logLine("Stream input sound cannot be decoded: " + shown + " (" + std::string(api->avcodec_get_name(parameters->codec_id)) + ")");
            return false;
        }
        logLine("Stream input sound is used: " + shown + " (" + std::string(api->avcodec_get_name(parameters->codec_id)) + ")");
        return true;
    }

    void serveSound(Session& s) {
        if (s.soundStream < 0 && s.searchedStreams != s.format->nb_streams) {
            findSound(s);
        }
        const bool wanted = s.soundStream >= 0 && sound->wanted();
        if (wanted != s.hearing) {
            const int index = s.soundStream;
            if (s.soundCodec != nullptr) {
                api->avcodec_free_context(&s.soundCodec);
            }
            s.hearing = wanted && openSound(s);
            if (wanted && !s.hearing) {
                s.soundStream = -1;
            }
            if (s.stream >= 0) {
                s.format->streams[index]->discard = s.hearing ? AVDISCARD_DEFAULT : AVDISCARD_ALL;
            }
        }
        sound->report(this, s.soundStream >= 0 ? LiveSoundState::Playing : (s.askedForSound ? LiveSoundState::NoSound : LiveSoundState::Closed));
    }

    void hear(Session& s) {
        phase = "sound";
        if (api->avcodec_send_packet(s.soundCodec, s.packet) < 0) {
            return;
        }
        while (api->avcodec_receive_frame(s.soundCodec, s.frame) == 0) {
            if (stereoFromFrame(*s.frame, s.planes, s.stereo)) {
                sound->push(this, s.stereo.data(), s.stereo.size() / 2, s.frame->sample_rate);
            }
            api->av_frame_unref(s.frame);
        }
    }

    bool openPicture(Session& s, std::string& failure) {
        const AVCodecParameters* parameters = s.format->streams[s.stream]->codecpar;
        const std::string name = api->avcodec_get_name(parameters->codec_id);
        if (!stream::codecAllowed(name)) {
            failure = "The video codec is not allowed for network streams: " + name.substr(0, 24);
            return false;
        }
        if ((parameters->width != 0 || parameters->height != 0) && !stream::pictureSizeAllowed(parameters->width, parameters->height)) {
            failure = "The picture size is not allowed for network streams: " + std::to_string(parameters->width) + "x" + std::to_string(parameters->height);
            return false;
        }
        const AVCodec* decoder = api->avcodec_find_decoder(parameters->codec_id);
        if (decoder == nullptr) {
            failure = "No decoder for the video codec: " + name.substr(0, 24);
            return false;
        }
        s.codec = api->avcodec_alloc_context3(decoder);
        if (s.codec == nullptr || api->avcodec_parameters_to_context(s.codec, parameters) < 0) {
            failure = "The decoder could not be prepared";
            return false;
        }
        if (stream::profileSpec(profile).noBuffer) {
            s.codec->flags |= AV_CODEC_FLAG_LOW_DELAY;
        }
        s.codec->thread_count = 2;
        s.codec->thread_type = FF_THREAD_SLICE;
        const int opened = api->avcodec_open2(s.codec, decoder, nullptr);
        if (opened < 0) {
            failure = ffmpegErrorText(*api, opened);
            return false;
        }
        s.codecName = name;
        return true;
    }

    bool open(Session& s, std::string& failure) {
        const bool rtsp = plan.url.rfind("rtsp://", 0) == 0;
        s.askedForSound = !rtsp || sound->offered();
        AVDictionary* options = nullptr;
        for (const auto& option : plan.options) {
            const bool media = option.first == "allowed_media_types" && s.askedForSound;
            api->av_dict_set(&options, option.first.c_str(), media ? "video+audio" : option.second.c_str(), 0);
        }
        for (const auto& option : plan.secretOptions) {
            api->av_dict_set(&options, option.first.c_str(), option.second.c_str(), 0);
        }
        const std::string trust = plan.tls ? tlsTrustFile() : std::string();
        if (!trust.empty()) {
            api->av_dict_set(&options, "ca_file", trust.c_str(), 0);
        }
        AVFormatContext* context = api->avformat_alloc_context();
        if (context == nullptr) {
            api->av_dict_free(&options);
            failure = "Out of memory";
            return false;
        }
        context->interrupt_callback.callback = &Impl::interrupted;
        context->interrupt_callback.opaque = this;
        deadline = steadySeconds() + (plan.waitsForPeer ? kListenSeconds : std::max(policy.connectTimeout, plan.paced ? kHttpOpenSeconds : 4.0));
        phase = "open";
        const double openStarted = steadySeconds();
        int result = api->avformat_open_input(&context, plan.url.c_str(), nullptr, &options);
        api->av_dict_free(&options);
        if (result < 0) {
            deadline = 0.0;
            failure = stop.load() ? std::string("stopped") : openFailure(result, steadySeconds() - openStarted);
            return false;
        }
        s.format = context;
        s.paced = plan.paced && context->iformat != nullptr && std::string(context->iformat->name).find("hls") != std::string::npos;
        deadline = steadySeconds() + (plan.paced ? kHttpOpenSeconds : kProbeSeconds);
        phase = "probe";
        result = api->avformat_find_stream_info(s.format, nullptr);
        deadline = 0.0;
        if (result < 0) {
            failure = stop.load() ? std::string("stopped") : ffmpegErrorText(*api, result);
            close(s);
            return false;
        }
        if (s.format->nb_streams > static_cast<unsigned>(plan.maxStreams)) {
            failure = "The stream has too many parts";
            close(s);
            return false;
        }
        s.stream = api->av_find_best_stream(s.format, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        findSound(s);
        if (s.stream < 0 && (s.soundStream < 0 || !sound->offered())) {
            failure = "The stream has no video";
            close(s);
            return false;
        }
        for (int i = 0; i < static_cast<int>(s.format->nb_streams); ++i) {
            if (i != (s.stream >= 0 ? s.stream : s.soundStream)) {
                s.format->streams[i]->discard = AVDISCARD_ALL;
            }
        }
        if (s.stream < 0) {
            s.codecName = api->avcodec_get_name(s.format->streams[s.soundStream]->codecpar->codec_id);
        } else if (!openPicture(s, failure)) {
            close(s);
            return false;
        }
        s.packet = api->av_packet_alloc();
        s.frame = api->av_frame_alloc();
        if (s.packet == nullptr || s.frame == nullptr) {
            failure = "Out of memory";
            close(s);
            return false;
        }
        s.lag = stream::LagTracker(stream::profileSpec(profile).lagLimitSeconds);
        s.jitter.reset();
        s.playout.reset();
        s.fps = 0.0;
        s.windowStart = 0.0;
        s.windowFirst = 0.0;
        s.windowLast = 0.0;
        s.windowStamped = true;
        s.windowFrames = 0;
        return true;
    }

    void publish(const LiveStateMachine& machine, const std::string& problem, const Session& s) {
        std::lock_guard<std::mutex> lock(statusMutex);
        status.state = machine.state();
        status.source = shown;
        status.error = problem;
        status.width = s.width;
        status.height = s.height;
        status.connections = 0;
        status.fps = s.fps;
        status.frames = s.frames;
        status.dropped = box.dropped() + skipped.load();
        status.unsupported = s.unsupported;
        status.attempts = machine.attempts();
        status.jitterMs = s.jitter.jitterSeconds() * 1000.0;
        status.resyncs = s.resyncs;
        status.detail = s.codecName;
    }

    std::vector<std::string> secretsOfAddress() const {
        std::vector<std::string> values = streamsecrets::split(plan.url).values;
        for (const auto& option : plan.secretOptions) {
            values.push_back(option.second);
        }
        return values;
    }

    void run() {
        const FfmpegLogSecrets hidden(secretsOfAddress());
        LiveStateMachine machine(policy);
        machine.start(steadySeconds());
        Session session;
        std::string problem;
        LiveFrame frame;
        const double readLimit = std::max(plan.paced ? kHttpReadSeconds : 2.0, policy.lostAfter);
        while (!stop.load()) {
            const double now = steadySeconds();
            if (machine.update(now) == LiveStateMachine::Action::Reset) {
                close(session);
            }
            publish(machine, problem, session);
            if (session.format == nullptr) {
                if (machine.attemptDue(now)) {
                    machine.beginAttempt(now);
                    publish(machine, problem, session);
                    std::string failure;
                    if (open(session, failure)) {
                        problem.clear();
                        machine.attemptSucceeded(steadySeconds());
                        logLine("Stream input connected: " + shown + " (" + session.codecName + ")");
                    } else {
                        if (!stop.load()) {
                            problem = failure;
                            logLine("Stream input could not connect: " + shown + ": " + failure);
                        }
                        machine.attemptFailed(steadySeconds());
                    }
                } else {
                    std::unique_lock<std::mutex> lock(wakeMutex);
                    wake.wait_for(lock, std::chrono::milliseconds(20), [this]() { return stop.load(); });
                }
                continue;
            }
            if (!session.askedForSound && sound->offered()) {
                close(session);
                machine.start(steadySeconds());
                continue;
            }
            serveSound(session);
            deadline = steadySeconds() + readLimit;
            phase = "read";
            const int read = api->av_read_frame(session.format, session.packet);
            deadline = 0.0;
            if (read == AVERROR(EAGAIN)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }
            if (read == AVERROR_EXIT) {
                continue;
            }
            if (read < 0) {
                problem = ffmpegErrorText(*api, read);
                close(session);
                machine.connectionLost(steadySeconds());
                continue;
            }
            const bool isSound = session.soundStream >= 0 && session.packet->stream_index == session.soundStream;
            if ((session.packet->stream_index != session.stream && !isSound) || (session.packet->flags & AV_PKT_FLAG_CORRUPT) != 0) {
                api->av_packet_unref(session.packet);
                continue;
            }
            double arrived = steadySeconds();
            const AVStream* part = session.format->streams[session.packet->stream_index];
            const int64_t stamp = session.packet->dts != AV_NOPTS_VALUE ? session.packet->dts : session.packet->pts;
            const bool stamped = stamp != AV_NOPTS_VALUE && part->time_base.num > 0 && part->time_base.den > 0;
            const double seconds = stamped ? static_cast<double>(stamp) * static_cast<double>(part->time_base.num) / static_cast<double>(part->time_base.den) : 0.0;
            const bool leads = !isSound || session.stream < 0;
            if (stamped && leads && session.paced) {
                phase = "pace";
                const double wait = session.playout.waitSeconds(arrived, seconds);
                if (wait > 0.0) {
                    std::unique_lock<std::mutex> lock(wakeMutex);
                    wake.wait_for(lock, std::chrono::duration<double>(wait), [this]() { return stop.load(); });
                    arrived = steadySeconds();
                }
            }
            if (isSound) {
                if (leads) {
                    machine.frame(arrived);
                    problem.clear();
                }
                if (session.hearing) {
                    hear(session);
                }
                api->av_packet_unref(session.packet);
                continue;
            }
            if (stamped) {
                session.jitter.observe(arrived, seconds);
                if (!session.paced && session.lag.observe(arrived, seconds)) {
                    api->avcodec_flush_buffers(session.codec);
                    session.waitKey = true;
                    session.waitKeySince = arrived;
                    ++session.resyncs;
                }
            }
            if (session.waitKey) {
                if ((session.packet->flags & AV_PKT_FLAG_KEY) != 0 || arrived - session.waitKeySince > kKeyWaitSeconds) {
                    session.waitKey = false;
                } else {
                    skipped.fetch_add(1);
                    api->av_packet_unref(session.packet);
                    continue;
                }
            }
            phase = "decode";
            const int sent = api->avcodec_send_packet(session.codec, session.packet);
            api->av_packet_unref(session.packet);
            if (sent < 0 && sent != AVERROR(EAGAIN)) {
                continue;
            }
            while (api->avcodec_receive_frame(session.codec, session.frame) == 0) {
                phase = "convert";
                if (!stream::pictureSizeAllowed(session.frame->width, session.frame->height)) {
                    problem = "The picture size is not allowed for network streams: " + std::to_string(session.frame->width) + "x" + std::to_string(session.frame->height);
                    ++session.unsupported;
                } else if (convertToUyvy(*api, session.sws, *session.frame, arrived, stream::kMaxPictureSide, "stream", frame, problem)) {
                    frame.id = ++session.serial;
                    session.width = frame.width;
                    session.height = frame.height;
                    box.publish(frame);
                    ++session.frames;
                    if (session.windowStart <= 0.0) {
                        session.windowStart = arrived;
                        session.windowFrames = 0;
                        session.windowStamped = true;
                    }
                    const int64_t shown = session.frame->best_effort_timestamp;
                    if (shown != AV_NOPTS_VALUE && part->time_base.num > 0 && part->time_base.den > 0) {
                        const double at = static_cast<double>(shown) * static_cast<double>(part->time_base.num) / static_cast<double>(part->time_base.den);
                        if (session.windowFrames == 0) {
                            session.windowFirst = at;
                        }
                        session.windowLast = at;
                    } else {
                        session.windowStamped = false;
                    }
                    ++session.windowFrames;
                    if (arrived - session.windowStart >= 1.0) {
                        double measured = 0.0;
                        if (session.windowStamped && session.windowFrames >= 2 && session.windowLast > session.windowFirst) {
                            measured = static_cast<double>(session.windowFrames - 1) / (session.windowLast - session.windowFirst);
                        } else {
                            measured = static_cast<double>(session.windowFrames) / (arrived - session.windowStart);
                        }
                        session.fps = session.fps <= 0.0 ? measured : session.fps * 0.5 + measured * 0.5;
                        session.windowStart = arrived;
                        session.windowFrames = 0;
                    }
                    machine.frame(arrived);
                    problem.clear();
                } else {
                    ++session.unsupported;
                }
                api->av_frame_unref(session.frame);
            }
        }
        phase = "close";
        close(session);
        sound->release(this);
        phase = "ended";
        std::lock_guard<std::mutex> lock(statusMutex);
        status.state = LiveState::Idle;
    }
};

StreamCapture::StreamCapture() : impl_(std::make_shared<Impl>()) {}

StreamCapture::~StreamCapture() {
    stop();
}

bool StreamCapture::start(const std::string& url, stream::Profile profile, const ReconnectPolicy& policy, bool allowAnyAddress) {
    stop();
    impl_->error.clear();
    std::string problem;
    impl_->api = ffmpegApi(problem);
    if (impl_->api == nullptr) {
        impl_->error = "FFmpeg is not available: " + problem;
        return false;
    }
    const stream::ParseResult parsed = stream::parseUrl(url);
    if (!parsed.ok) {
        impl_->error = parsed.error;
        return false;
    }
    const std::string refusal = stream::listenRefusal(parsed.url, allowAnyAddress);
    if (!refusal.empty()) {
        impl_->error = refusal;
        return false;
    }
    impl_->plan = stream::makeOpenPlan(parsed.url, profile);
    impl_->profile = profile;
    impl_->policy = policy;
    impl_->shown = stream::maskUrl(url);
    impl_->sound = liveSound().feedFor(url);
    impl_->sound->takeOver(impl_.get());
    impl_->stop = false;
    impl_->deadline = 0.0;
    impl_->skipped = 0;
    impl_->box.reset();
    {
        std::lock_guard<std::mutex> lock(impl_->statusMutex);
        impl_->status = LiveStatus{};
        impl_->status.state = LiveState::Searching;
        impl_->status.source = impl_->shown;
    }
    impl_->phase = "start";
    worker_.start([keep = impl_]() { keep->run(); });
    return true;
}

void StreamCapture::stop() {
    if (worker_.running()) {
        impl_->stop = true;
        impl_->wake.notify_all();
        if (!worker_.stop(kStopWaitSeconds)) {
            logLine("Stream input did not stop within " + std::to_string(static_cast<int>(kStopWaitSeconds)) + " s and was left behind (last step: " + std::string(impl_->phase.load()) + "): " + impl_->shown);
            impl_ = std::make_shared<Impl>();
        }
    }
    std::lock_guard<std::mutex> lock(impl_->statusMutex);
    impl_->status.state = LiveState::Idle;
}

bool StreamCapture::running() const {
    return worker_.running();
}

bool StreamCapture::take(LiveFrame& out) {
    return impl_->box.take(out);
}

LiveStatus StreamCapture::status() const {
    std::lock_guard<std::mutex> lock(impl_->statusMutex);
    return impl_->status;
}

const std::string& StreamCapture::error() const {
    return impl_->error;
}

#else

StreamSupport streamSupport() {
    StreamSupport support;
    support.problem = "This build has no FFmpeg support";
    return support;
}

struct StreamCapture::Impl {
    std::string error = "This build has no FFmpeg support, network streams are not available";
};

StreamCapture::StreamCapture() : impl_(std::make_shared<Impl>()) {}

StreamCapture::~StreamCapture() = default;

bool StreamCapture::start(const std::string&, stream::Profile, const ReconnectPolicy&, bool) {
    return false;
}

void StreamCapture::stop() {}

bool StreamCapture::running() const {
    return false;
}

bool StreamCapture::take(LiveFrame&) {
    return false;
}

LiveStatus StreamCapture::status() const {
    return LiveStatus{};
}

const std::string& StreamCapture::error() const {
    return impl_->error;
}

#endif

}
