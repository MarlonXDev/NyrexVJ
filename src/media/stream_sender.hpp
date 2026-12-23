#pragma once

#ifdef NYREXVJ_HAVE_FFMPEG

#include "core/stream_output.hpp"
#include "core/stream_retry.hpp"
#include "media/ffmpeg_api.hpp"
#include "media/stream_status.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace nvj {

struct StreamFormat {
    const AVCodecParameters* video = nullptr;
    AVRational videoTimeBase{1, 30};
    AVRational frameRate{30, 1};
    const AVCodecParameters* audio = nullptr;
    AVRational audioTimeBase{1, 48000};
};

class StreamSender {
public:
    StreamSender(const FfmpegApi& api, const streamout::Target& target, int sendDelayMs = 0, int connectDelayMs = 0);
    ~StreamSender();
    StreamSender(const StreamSender&) = delete;
    StreamSender& operator=(const StreamSender&) = delete;

    bool start(const StreamFormat& format, std::function<void()> onConnected);
    void offer(const AVPacket* packet, bool audio);
    void finish();
    void cancel();
    bool ended() const { return ended_.load(); }
    void join();
    static void leaveBehind(std::unique_ptr<StreamSender> sender);

    int slot() const { return target_.slot; }
    bool connected() const { return connected_.load(); }
    bool refused() const { return refused_.load(); }
    bool finishing() const { return finishRequested_.load(); }
    StreamTargetStatus status() const;

private:
    using Clock = std::chrono::steady_clock;

    struct Item {
        AVPacket* packet = nullptr;
        bool audio = false;
        double seconds = 0.0;
    };

    enum class Written { Sent, Skipped, Lost };

    struct Trouble {
        std::string text;
        streamout::Loss loss = streamout::Loss::Closed;
    };

    static int interrupted(void* opaque);
    void run();
    void abandon();
    bool connect(bool& refused);
    void disconnect();
    Written write(Item& item, Trouble& trouble);
    void scheduleRetry(const streamout::RetryPlan::Step& step, bool refusalNoted);
    void dropVideo();
    void clearQueue();
    double queuedSeconds() const;
    void setLink(LinkState link);
    void noteError(const std::string& text);
    void armDeadline(long long micros);
    void clearDeadline();
    std::string openFailure(int code, double seconds, bool& refused) const;

    const FfmpegApi& api_;
    streamout::Target target_;
    int sendDelayMs_ = 0;
    int connectDelayMs_ = 0;
    std::function<void()> onConnected_;

    AVCodecParameters* videoParameters_ = nullptr;
    AVCodecParameters* audioParameters_ = nullptr;
    AVRational videoTimeBase_{1, 30};
    AVRational frameRate_{30, 1};
    AVRational audioTimeBase_{1, 48000};

    AVFormatContext* format_ = nullptr;
    AVStream* videoStream_ = nullptr;
    AVStream* audioStream_ = nullptr;
    bool ioOpened_ = false;
    bool headerWritten_ = false;
    bool sessionStarted_ = false;
    int64_t videoBase_ = 0;
    int64_t audioBase_ = 0;

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Item> queue_;
    size_t queuedBytes_ = 0;
    bool waitKey_ = true;
    bool everQueued_ = false;
    StreamTargetStatus status_;
    streamout::RateMeter rate_;
    double sendAverage_ = 0.0;
    std::uint64_t sendCount_ = 0;
    bool everConnected_ = false;
    Clock::time_point connectedAt_;
    Clock::time_point nextAttempt_;

    streamout::RetryPlan plan_;
    std::atomic<bool> connected_{false};
    std::atomic<bool> refused_{false};
    std::atomic<bool> finishRequested_{false};
    std::atomic<bool> cancelRequested_{false};
    std::atomic<bool> closing_{false};
    std::atomic<bool> ended_{false};
    std::atomic<int64_t> deadlineNanos_{0};
    std::atomic<int64_t> finishNanos_{0};
    std::atomic<bool> deadlineHit_{false};
    std::thread worker_;
};

}

#endif
