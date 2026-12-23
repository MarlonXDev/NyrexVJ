#include "media/stream_sender.hpp"

#ifdef NYREXVJ_HAVE_FFMPEG

#include "core/log.hpp"
#include "core/stream_secrets.hpp"
#include "media/ffmpeg_log.hpp"
#include "media/tls_trust.hpp"
#include "media/ffmpeg_error.hpp"

#include <algorithm>
#include <cerrno>
#include <exception>
#include <set>
#include <system_error>
#include <utility>
#include <vector>

namespace nvj {

namespace {

constexpr size_t kMaxQueuedBytes = 24u * 1024u * 1024u;
constexpr size_t kMaxQueuedPackets = 1200;
constexpr long long kConnectExtraMicros = 5000000;
constexpr long long kCloseMicros = 500000;
constexpr long long kInterleaveMicros = 400000;

int64_t steadyNanos() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

double steadyNow() {
    return static_cast<double>(steadyNanos()) * 1.0e-9;
}

std::string errorText(const FfmpegApi& api, int code) {
    char text[256] = {0};
    if (api.av_strerror(portableNetworkError(code), text, sizeof(text)) < 0) {
        return "error " + std::to_string(code);
    }
    return text;
}

constexpr const char* kUnreachableText = "The server cannot be reached. Check the address and the network";

bool closedByPeer(int code) {
    const int known = portableNetworkError(code);
    return known == AVERROR_EOF || known == AVERROR(EPIPE) || known == AVERROR(ECONNRESET) || known == AVERROR(ECONNABORTED);
}

bool unreachable(int code) {
    const int known = portableNetworkError(code);
    return known == AVERROR(EIO) || known == AVERROR_EXIT || known == AVERROR(ETIMEDOUT) || known == AVERROR(ECONNREFUSED) || known == AVERROR(EHOSTUNREACH) || known == AVERROR(ENETUNREACH);
}

bool refusedByServer(streamout::Role role, int code) {
    if (role == streamout::Role::RtmpPublisher) {
        return code == AVERROR(EPERM) || code == AVERROR_UNKNOWN;
    }
    if (role == streamout::Role::RtspPublisher) {
        return code == AVERROR_HTTP_UNAUTHORIZED || code == AVERROR_HTTP_FORBIDDEN || code == AVERROR_INVALIDDATA;
    }
    return false;
}

std::vector<std::string> secretsOf(const streamout::Target& target) {
    std::vector<std::string> values = streamsecrets::split(target.url).values;
    for (const auto& option : target.secretOptions) {
        values.push_back(option.second);
    }
    return values;
}

class LiveBefore {
public:
    static LiveBefore& list() {
        static LiveBefore& kept = *new LiveBefore();
        return kept;
    }

    void add(const streamout::Target& target) {
        std::lock_guard<std::mutex> lock(mutex_);
        marks_.insert(markOf(target));
    }

    bool has(const streamout::Target& target) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return marks_.count(markOf(target)) != 0;
    }

private:
    static size_t markOf(const streamout::Target& target) {
        std::string text = target.url;
        for (const auto& option : target.secretOptions) {
            text += "\n" + option.second;
        }
        return std::hash<std::string>{}(text);
    }

    mutable std::mutex mutex_;
    std::set<size_t> marks_;
};

}

StreamSender::StreamSender(const FfmpegApi& api, const streamout::Target& target, int sendDelayMs, int connectDelayMs)
    : api_(api), target_(target), sendDelayMs_(sendDelayMs), connectDelayMs_(connectDelayMs), plan_(streamout::retryRules(), target.login, LiveBefore::list().has(target)) {
    status_.slot = target.slot;
    status_.role = target.role;
    status_.name = target.name;
    status_.display = target.display;
    status_.link = LinkState::Connecting;
}

StreamSender::~StreamSender() {
    cancel();
    join();
    clearQueue();
    disconnect();
    if (videoParameters_ != nullptr) {
        api_.avcodec_parameters_free(&videoParameters_);
    }
    if (audioParameters_ != nullptr) {
        api_.avcodec_parameters_free(&audioParameters_);
    }
}

bool StreamSender::start(const StreamFormat& format, std::function<void()> onConnected) {
    if (worker_.joinable() || format.video == nullptr) {
        return false;
    }
    videoParameters_ = api_.avcodec_parameters_alloc();
    if (videoParameters_ == nullptr || api_.avcodec_parameters_copy(videoParameters_, format.video) < 0) {
        return false;
    }
    if (format.audio != nullptr) {
        audioParameters_ = api_.avcodec_parameters_alloc();
        if (audioParameters_ == nullptr || api_.avcodec_parameters_copy(audioParameters_, format.audio) < 0) {
            return false;
        }
    }
    videoTimeBase_ = format.videoTimeBase;
    frameRate_ = format.frameRate;
    audioTimeBase_ = format.audioTimeBase;
    onConnected_ = std::move(onConnected);
    nextAttempt_ = Clock::now();
    try {
        worker_ = std::thread([this]() {
            try {
                run();
            } catch (const std::exception&) {
                abandon();
            }
        });
    } catch (const std::system_error&) {
        return false;
    }
    return true;
}

void StreamSender::abandon() {
    connected_ = false;
    refused_ = true;
    try {
        setLink(LinkState::Refused);
        noteError("Out of memory");
    } catch (const std::exception&) {
        cancelRequested_ = true;
    }
    ended_ = true;
}

void StreamSender::finish() {
    int64_t none = 0;
    finishNanos_.compare_exchange_strong(none, steadyNanos() + target_.writeTimeoutMicros * 1000);
    finishRequested_ = true;
    wake_.notify_all();
}

void StreamSender::cancel() {
    cancelRequested_ = true;
    wake_.notify_all();
}

void StreamSender::join() {
    if (worker_.joinable()) {
        worker_.join();
    }
}

void StreamSender::leaveBehind(std::unique_ptr<StreamSender> sender) {
    static std::mutex& mutex = *new std::mutex();
    static std::vector<std::unique_ptr<StreamSender>>& left = *new std::vector<std::unique_ptr<StreamSender>>();
    sender->cancel();
    {
        std::lock_guard<std::mutex> lock(sender->mutex_);
        sender->onConnected_ = nullptr;
    }
    logLine("A target of the network output did not stop in time and was left behind: " + sender->target_.display);
    std::lock_guard<std::mutex> lock(mutex);
    std::erase_if(left, [](const std::unique_ptr<StreamSender>& old) { return old->ended(); });
    left.push_back(std::move(sender));
}

int StreamSender::interrupted(void* opaque) {
    StreamSender* self = static_cast<StreamSender*>(opaque);
    if (self->cancelRequested_.load()) {
        return 1;
    }
    const int64_t now = steadyNanos();
    if (!self->closing_.load() && self->finishRequested_.load() && (!self->connected_.load() || now >= self->finishNanos_.load())) {
        return 1;
    }
    const int64_t deadline = self->deadlineNanos_.load();
    if (deadline != 0 && now >= deadline) {
        self->deadlineHit_ = true;
        return 1;
    }
    return 0;
}

void StreamSender::armDeadline(long long micros) {
    deadlineHit_ = false;
    deadlineNanos_ = steadyNanos() + micros * 1000;
}

void StreamSender::clearDeadline() {
    deadlineNanos_ = 0;
}

void StreamSender::setLink(LinkState link) {
    std::lock_guard<std::mutex> lock(mutex_);
    status_.link = link;
}

void StreamSender::noteError(const std::string& text) {
    if (finishRequested_.load() || cancelRequested_.load()) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    status_.lastError = text;
}

double StreamSender::queuedSeconds() const {
    double first = -1.0;
    double last = -1.0;
    for (const Item& item : queue_) {
        if (!item.audio) {
            first = first < 0.0 ? item.seconds : first;
            last = item.seconds;
        }
    }
    return first < 0.0 ? 0.0 : last - first;
}

void StreamSender::dropVideo() {
    std::deque<Item> kept;
    for (Item& item : queue_) {
        if (item.audio) {
            kept.push_back(item);
            continue;
        }
        queuedBytes_ -= std::min(queuedBytes_, static_cast<size_t>(std::max(item.packet->size, 0)));
        api_.av_packet_free(&item.packet);
        ++status_.framesDropped;
    }
    queue_.swap(kept);
}

void StreamSender::clearQueue() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (Item& item : queue_) {
        api_.av_packet_free(&item.packet);
    }
    queue_.clear();
    queuedBytes_ = 0;
}

void StreamSender::offer(const AVPacket* packet, bool audio) {
    if (!connected_.load() || finishRequested_.load() || cancelRequested_.load()) {
        return;
    }
    const AVRational base = audio ? audioTimeBase_ : videoTimeBase_;
    const double seconds = static_cast<double>(packet->dts) * static_cast<double>(base.num) / static_cast<double>(base.den);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!audio) {
            const bool key = (packet->flags & AV_PKT_FLAG_KEY) != 0;
            if (!waitKey_ && (queuedSeconds() > target_.sendQueueSeconds || queuedBytes_ > kMaxQueuedBytes || queue_.size() > kMaxQueuedPackets)) {
                dropVideo();
                waitKey_ = true;
            }
            if (waitKey_ && !key) {
                if (everQueued_) {
                    ++status_.framesDropped;
                }
                return;
            }
            waitKey_ = false;
            everQueued_ = true;
        } else if (!everQueued_ || queue_.size() > kMaxQueuedPackets) {
            return;
        }
        Item item;
        item.packet = api_.av_packet_clone(packet);
        if (item.packet == nullptr) {
            return;
        }
        item.audio = audio;
        item.seconds = seconds;
        queue_.push_back(item);
        queuedBytes_ += static_cast<size_t>(std::max(packet->size, 0));
        status_.queueSeconds = queuedSeconds();
        status_.queueSecondsMax = std::max(status_.queueSecondsMax, status_.queueSeconds);
    }
    wake_.notify_one();
}

std::string StreamSender::openFailure(int code, double seconds, bool& refused) const {
    const std::string text = errorText(api_, code);
    refused = refusedByServer(target_.role, code) || (target_.role == streamout::Role::RtmpPublisher && closedByPeer(code));
    if (target_.role == streamout::Role::SrtCaller || target_.role == streamout::Role::SrtListener) {
        const bool early = seconds < static_cast<double>(target_.srt.connectTimeoutMillis) * 0.0005;
        refused = target_.srt.caller && target_.srt.encrypted && !target_.srt.hostIsName && code == AVERROR(EIO) && early;
        if (target_.srt.caller && !early && unreachable(code)) {
            return kUnreachableText;
        }
        return stream::explainSrtOpenFailure(target_.srt, text, code == AVERROR(EIO), seconds);
    }
    if (refused) {
        return streamout::refusalText(target_.role, target_.login);
    }
    if (unreachable(code)) {
        return kUnreachableText;
    }
    return text;
}

bool StreamSender::connect(bool& refused) {
    refused = false;
    disconnect();
    if (connectDelayMs_ > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(connectDelayMs_));
    }
    const auto began = Clock::now();
    const auto elapsed = [&]() { return std::chrono::duration<double>(Clock::now() - began).count(); };
    const int created = api_.avformat_alloc_output_context2(&format_, nullptr, target_.muxer.c_str(), target_.url.c_str());
    if (created < 0 || format_ == nullptr) {
        format_ = nullptr;
        noteError("This FFmpeg cannot send to this kind of address");
        return false;
    }
    format_->interrupt_callback.callback = &StreamSender::interrupted;
    format_->interrupt_callback.opaque = this;
    format_->max_interleave_delta = kInterleaveMicros;
    api_.av_opt_set(format_, "protocol_whitelist", target_.protocolWhitelist.c_str(), 0);
    videoStream_ = api_.avformat_new_stream(format_, nullptr);
    audioStream_ = videoStream_ != nullptr && audioParameters_ != nullptr ? api_.avformat_new_stream(format_, nullptr) : nullptr;
    if (videoStream_ == nullptr || (audioParameters_ != nullptr && audioStream_ == nullptr)) {
        noteError("Out of memory");
        disconnect();
        return false;
    }
    api_.avcodec_parameters_copy(videoStream_->codecpar, videoParameters_);
    videoStream_->codecpar->codec_tag = 0;
    videoStream_->time_base = videoTimeBase_;
    videoStream_->avg_frame_rate = frameRate_;
    if (audioStream_ != nullptr) {
        api_.avcodec_parameters_copy(audioStream_->codecpar, audioParameters_);
        audioStream_->codecpar->codec_tag = 0;
        audioStream_->time_base = audioTimeBase_;
    }
    const long long budget = target_.writeTimeoutMicros + kConnectExtraMicros;
    if (target_.role == streamout::Role::SrtListener) {
        clearDeadline();
    } else {
        armDeadline(budget);
    }
    if ((format_->oformat->flags & AVFMT_NOFILE) == 0) {
        AVDictionary* options = nullptr;
        for (const auto& option : target_.ioOptions) {
            api_.av_dict_set(&options, option.first.c_str(), option.second.c_str(), 0);
        }
        for (const auto& option : target_.secretOptions) {
            api_.av_dict_set(&options, option.first.c_str(), option.second.c_str(), 0);
        }
        if (target_.role == streamout::Role::RtmpPublisher) {
            api_.av_dict_set(&options, "protocol_whitelist", target_.protocolWhitelist.c_str(), 0);
        }
        const std::string trust = target_.tls ? tlsTrustFile() : std::string();
        if (!trust.empty()) {
            api_.av_dict_set(&options, "ca_file", trust.c_str(), 0);
        }
        const int opened = api_.avio_open2(&format_->pb, target_.url.c_str(), AVIO_FLAG_WRITE, &format_->interrupt_callback, &options);
        api_.av_dict_free(&options);
        if (opened < 0) {
            clearDeadline();
            noteError(openFailure(opened, elapsed(), refused));
            disconnect();
            return false;
        }
        ioOpened_ = true;
    }
    AVDictionary* options = nullptr;
    for (const auto& option : target_.headerOptions) {
        api_.av_dict_set(&options, option.first.c_str(), option.second.c_str(), 0);
    }
    armDeadline(budget);
    const int header = api_.avformat_write_header(format_, &options);
    api_.av_dict_free(&options);
    clearDeadline();
    if (header < 0) {
        noteError(openFailure(header, elapsed(), refused));
        disconnect();
        return false;
    }
    headerWritten_ = true;
    sessionStarted_ = false;
    return true;
}

void StreamSender::disconnect() {
    if (format_ == nullptr) {
        return;
    }
    closing_ = true;
    if (headerWritten_) {
        armDeadline(kCloseMicros);
        api_.av_write_trailer(format_);
        clearDeadline();
        headerWritten_ = false;
    }
    if (ioOpened_) {
        armDeadline(kCloseMicros);
        api_.avio_closep(&format_->pb);
        clearDeadline();
        ioOpened_ = false;
    }
    api_.avformat_free_context(format_);
    format_ = nullptr;
    videoStream_ = nullptr;
    audioStream_ = nullptr;
    closing_ = false;
}

StreamSender::Written StreamSender::write(Item& item, Trouble& trouble) {
    AVPacket* packet = item.packet;
    const AVRational base = item.audio ? audioTimeBase_ : videoTimeBase_;
    if (!sessionStarted_) {
        if (item.audio) {
            return Written::Skipped;
        }
        sessionStarted_ = true;
        videoBase_ = packet->dts;
        audioBase_ = api_.av_rescale_q(packet->dts, videoTimeBase_, audioTimeBase_);
    }
    const int64_t origin = item.audio ? audioBase_ : videoBase_;
    packet->pts -= origin;
    packet->dts -= origin;
    if (packet->pts < 0 || packet->dts < 0) {
        return Written::Skipped;
    }
    AVStream* stream = item.audio ? audioStream_ : videoStream_;
    packet->stream_index = stream->index;
    api_.av_packet_rescale_ts(packet, base, stream->time_base);
    const int size = packet->size;
    const auto began = Clock::now();
    if (sendDelayMs_ > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(sendDelayMs_));
    }
    armDeadline(target_.writeTimeoutMicros);
    const int written = target_.role == streamout::Role::RtspPublisher || audioStream_ == nullptr ? api_.av_write_frame(format_, packet) : api_.av_interleaved_write_frame(format_, packet);
    const bool timedOut = deadlineHit_.load();
    clearDeadline();
    const double elapsed = std::chrono::duration<double, std::milli>(Clock::now() - began).count();
    if (written < 0 || timedOut) {
        const bool stalled = timedOut || written == AVERROR_EXIT;
        const bool refused = !stalled && refusedByServer(target_.role, written);
        trouble.loss = stalled ? streamout::Loss::Stalled : (refused ? streamout::Loss::Refused : streamout::Loss::Closed);
        trouble.text = stalled ? std::string("The receiver does not take the stream (timeout)") : (refused ? streamout::refusalText(target_.role, target_.login) : (closedByPeer(written) ? std::string("The receiver closed the connection") : errorText(api_, written)));
        if (timedOut) {
            std::lock_guard<std::mutex> lock(mutex_);
            ++status_.sendTimeouts;
        }
        return Written::Lost;
    }
    ++sendCount_;
    sendAverage_ = sendCount_ == 1 ? elapsed : sendAverage_ * 0.95 + elapsed * 0.05;
    std::lock_guard<std::mutex> lock(mutex_);
    status_.bytes += static_cast<std::uint64_t>(std::max(size, 0));
    ++status_.packets;
    status_.sendMsAverage = sendAverage_;
    status_.sendMsMax = std::max(status_.sendMsMax, elapsed);
    rate_.add(steadyNow(), static_cast<std::uint64_t>(std::max(size, 0)));
    return Written::Sent;
}

void StreamSender::scheduleRetry(const streamout::RetryPlan::Step& step, bool refusalNoted) {
    if (step.refused && !refusalNoted) {
        noteError(streamout::refusalText(target_.role, target_.login));
    }
    nextAttempt_ = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(step.delay));
    refused_ = step.giveUp;
    setLink(step.refused ? LinkState::Refused : LinkState::Retrying);
}

void StreamSender::run() {
    const FfmpegLogSecrets hidden(secretsOf(target_));
    while (!cancelRequested_.load() && !refused_.load()) {
        if (!connected_.load()) {
            if (finishRequested_.load()) {
                break;
            }
            const auto now = Clock::now();
            if (now < nextAttempt_) {
                std::unique_lock<std::mutex> lock(mutex_);
                status_.retryInSeconds = std::chrono::duration<double>(nextAttempt_ - now).count();
                wake_.wait_for(lock, std::chrono::milliseconds(50));
                continue;
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                status_.retryInSeconds = 0.0;
                ++status_.connectAttempts;
                if (status_.link != LinkState::Refused) {
                    status_.link = target_.role == streamout::Role::SrtListener ? LinkState::Waiting : LinkState::Connecting;
                }
            }
            bool refused = false;
            const bool opened = connect(refused);
            if (cancelRequested_.load() || finishRequested_.load()) {
                continue;
            }
            if (!opened) {
                scheduleRetry(plan_.failed(steadyNow(), refused), refused);
                continue;
            }
            plan_.connected(steadyNow());
            {
                std::lock_guard<std::mutex> lock(mutex_);
                waitKey_ = true;
                everQueued_ = false;
                connectedAt_ = Clock::now();
                rate_.reset();
                if (everConnected_) {
                    ++status_.reconnects;
                }
                status_.lastError.clear();
                status_.link = LinkState::Connected;
            }
            everConnected_ = true;
            connected_ = true;
            std::lock_guard<std::mutex> lock(mutex_);
            if (onConnected_) {
                onConnected_();
            }
            continue;
        }
        Item item;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            if (queue_.empty() && !finishRequested_.load()) {
                wake_.wait_for(lock, std::chrono::milliseconds(20));
            }
            if (!queue_.empty()) {
                item = queue_.front();
                queue_.pop_front();
                queuedBytes_ -= std::min(queuedBytes_, static_cast<size_t>(std::max(item.packet->size, 0)));
                status_.queueSeconds = queuedSeconds();
            }
        }
        if (item.packet == nullptr) {
            if (finishRequested_.load()) {
                break;
            }
            continue;
        }
        Trouble trouble;
        const Written result = write(item, trouble);
        api_.av_packet_free(&item.packet);
        if (result == Written::Sent && plan_.sent(steadyNow())) {
            LiveBefore::list().add(target_);
        }
        if (result == Written::Lost) {
            const double now = steadyNow();
            connected_ = false;
            clearQueue();
            noteError(trouble.text);
            disconnect();
            scheduleRetry(plan_.lost(now, trouble.loss), trouble.loss == streamout::Loss::Refused);
        }
    }
    connected_ = false;
    clearQueue();
    disconnect();
    if (!refused_.load()) {
        setLink(LinkState::Off);
    }
    ended_ = true;
}

StreamTargetStatus StreamSender::status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    StreamTargetStatus copy = status_;
    copy.ending = finishRequested_.load() || cancelRequested_.load() || refused_.load();
    const bool live = status_.link == LinkState::Connected;
    copy.kilobits = live ? rate_.kilobitsPerSecond(steadyNow()) : 0.0;
    copy.connectedSeconds = live ? std::chrono::duration<double>(Clock::now() - connectedAt_).count() : 0.0;
    return copy;
}

}

#endif
