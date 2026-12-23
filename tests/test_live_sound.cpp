#include "audio/audio_system.hpp"
#include "audio/live_sound.hpp"
#include "check.hpp"
#include "core/live_source.hpp"
#include "media/stream_capture.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#ifdef NYREXVJ_HAVE_FFMPEG
#include "media/ffmpeg_api.hpp"
#endif

namespace {

using namespace nvj;

constexpr double kPi = 3.14159265358979323846;
constexpr size_t kFrame = 800;

std::vector<float> tone(size_t frames, double rate, double hertz, size_t offset, float left = 0.5f, float right = 0.25f) {
    std::vector<float> out(frames * 2);
    for (size_t i = 0; i < frames; ++i) {
        const float value = static_cast<float>(std::sin(2.0 * kPi * hertz * static_cast<double>(offset + i) / rate));
        out[2 * i] = left * value;
        out[2 * i + 1] = right * value;
    }
    return out;
}

double loudness(const std::vector<float>& stereo, size_t side, size_t from, size_t to) {
    double sum = 0.0;
    to = std::min(to, stereo.size() / 2);
    for (size_t i = from; i < to; ++i) {
        sum += static_cast<double>(stereo[2 * i + side]) * static_cast<double>(stereo[2 * i + side]);
    }
    return to > from ? std::sqrt(sum / static_cast<double>(to - from)) : 0.0;
}

double quietest(const std::vector<float>& stereo, size_t from, size_t to) {
    constexpr size_t kWindow = 480;
    double lowest = 1.0e9;
    for (size_t i = from; i + kWindow <= std::min(to, stereo.size() / 2); i += kWindow) {
        lowest = std::min(lowest, loudness(stereo, 0, i, i + kWindow));
    }
    return lowest;
}

double largestStep(const std::vector<float>& stereo) {
    double largest = 0.0;
    for (size_t i = 2; i < stereo.size(); ++i) {
        largest = std::max(largest, std::fabs(static_cast<double>(stereo[i]) - static_cast<double>(stereo[i - 2])));
    }
    return largest;
}

double hertzOf(const std::vector<float>& stereo, size_t from, size_t to) {
    size_t crossings = 0;
    to = std::min(to, stereo.size() / 2);
    for (size_t i = from + 1; i < to; ++i) {
        crossings += stereo[2 * (i - 1)] < 0.0f && stereo[2 * i] >= 0.0f ? 1 : 0;
    }
    return static_cast<double>(crossings) * kLiveSoundRate / static_cast<double>(std::max<size_t>(to - from, 1));
}

struct Delivery {
    int rate = 48000;
    size_t packet = 1024;
    double speed = 1.0;
    double jitter = 0.0;
    double stallAt = -1.0;
    double stallSeconds = 0.0;
    bool stallLoses = false;
};

std::vector<float> through(SoundCushion& cushion, const Delivery& delivery, double seconds) {
    std::vector<float> heard;
    std::vector<float> piece;
    std::mt19937 random(7);
    std::uniform_real_distribution<double> late(0.0, delivery.jitter);
    size_t made = 0;
    double due = 0.0;
    const double period = static_cast<double>(delivery.packet) / (delivery.rate * delivery.speed);
    double arrival = late(random);
    for (double time = 0.0; time < seconds; time += static_cast<double>(kFrame) / kLiveSoundRate) {
        while (arrival <= time) {
            const bool stalled = delivery.stallAt >= 0.0 && time >= delivery.stallAt && time < delivery.stallAt + delivery.stallSeconds;
            if (stalled && !delivery.stallLoses) {
                break;
            }
            if (!stalled) {
                cushion.push(tone(delivery.packet, delivery.rate, 440.0, made).data(), delivery.packet, delivery.rate);
            }
            made += delivery.packet;
            due += period;
            arrival = std::max(arrival, due + late(random));
        }
        cushion.pull(kFrame, piece);
        CHECK(piece.size() == kFrame * 2);
        heard.insert(heard.end(), piece.begin(), piece.end());
    }
    return heard;
}

void testIds() {
    CHECK(liveSoundFromId("live:1") == 0 && liveSoundFromId("live:4") == 3 && liveSoundFromId("live:dj") == kLiveSoundDj);
    CHECK(liveSoundFromId("live:0") == -1 && liveSoundFromId("live:5") == -1 && liveSoundFromId("live:") == -1 && liveSoundFromId("live:11") == -1);
    CHECK(liveSoundFromId("") == -1 && liveSoundFromId("demo") == -1 && liveSoundFromId("app:live:1") == -1);
    for (int source = 0; source <= kLiveSoundDj; ++source) {
        CHECK(liveSoundFromId(liveSoundId(source)) == source);
    }
    CHECK(liveSoundId(-1).empty() && liveSoundId(kLiveSoundDj + 1).empty());
    CHECK(liveSoundCodecAllowed("aac") && liveSoundCodecAllowed("opus") && !liveSoundCodecAllowed("wmav2") && !liveSoundCodecAllowed(""));
}

void testSteadyStream() {
    for (const int rate : {48000, 44100, 8000}) {
        SoundCushion cushion;
        Delivery delivery;
        delivery.rate = rate;
        delivery.packet = rate == 8000 ? 160 : 1024;
        delivery.jitter = 0.03;
        const std::vector<float> heard = through(cushion, delivery, 40.0);
        const size_t end = heard.size() / 2;
        CHECK(loudness(heard, 0, 0, 4800) < 0.001);
        CHECK(quietest(heard, 24000, end) > 0.30);
        CHECK(std::fabs(loudness(heard, 0, 48000, end) - 0.3535) < 0.01 && std::fabs(loudness(heard, 1, 48000, end) - 0.1768) < 0.005);
        CHECK(std::fabs(hertzOf(heard, 48000, end) - 440.0) < 2.0);
        CHECK(largestStep(heard) < 0.04);
        CHECK(cushion.stats().dryRuns == 0 && cushion.stats().skippedFrames == 0);
        CHECK(cushion.stats().heldSeconds < 0.25);
    }
}

void testSoundInLumps() {
    SoundCushion cushion;
    Delivery delivery;
    delivery.packet = 9216;
    delivery.jitter = 0.04;
    const std::vector<float> heard = through(cushion, delivery, 60.0);
    CHECK(cushion.stats().dryRuns <= 1);
    CHECK(quietest(heard, 5 * 48000, heard.size() / 2) > 0.30);
    CHECK(largestStep(heard) < 0.04);
    CHECK(cushion.stats().heldSeconds < 0.5);
}

void testClocksThatDiffer() {
    for (const double speed : {1.003, 0.997}) {
        SoundCushion cushion;
        Delivery delivery;
        delivery.speed = speed;
        delivery.rate = 44100;
        const std::vector<float> heard = through(cushion, delivery, 240.0);
        CHECK(cushion.stats().dryRuns == 0 && cushion.stats().skippedFrames == 0);
        CHECK(cushion.stats().heldSeconds > 0.08 && cushion.stats().heldSeconds < 0.35);
        CHECK(quietest(heard, 24000, heard.size() / 2) > 0.30);
        CHECK(largestStep(heard) < 0.04);
    }
}

void testStalls() {
    for (const bool lost : {false, true}) {
        SoundCushion cushion;
        Delivery delivery;
        delivery.stallAt = 5.0;
        delivery.stallSeconds = 2.0;
        delivery.stallLoses = lost;
        const std::vector<float> heard = through(cushion, delivery, 20.0);
        CHECK(quietest(heard, 48000, 48000 * 5) > 0.30);
        CHECK(loudness(heard, 0, 48000 * 6, 48000 * 7 - 2400) < 0.0001);
        CHECK(quietest(heard, 48000 * 8, heard.size() / 2) > 0.30);
        CHECK(cushion.stats().dryRuns == 1);
        CHECK(cushion.stats().heldSeconds < 0.65);
        CHECK(largestStep(heard) < 0.04);
    }
}

void testRareStallsWidenTheCushion() {
    SoundCushion cushion;
    std::vector<float> piece;
    size_t made = 0;
    size_t waiting = 0;
    size_t lateGaps = 0;
    for (int step = 0; step < 60 * 90; ++step) {
        waiting += kFrame;
        const bool stalled = step % 120 < 24;
        if (!stalled) {
            cushion.push(tone(waiting, 48000.0, 440.0, made).data(), waiting, 48000);
            made += waiting;
            waiting = 0;
        }
        const size_t before = cushion.stats().dryRuns;
        cushion.pull(kFrame, piece);
        lateGaps += step > 60 * 45 && cushion.stats().dryRuns != before ? 1 : 0;
    }
    CHECK(cushion.stats().dryRuns >= 1 && cushion.stats().dryRuns <= 6);
    CHECK(lateGaps == 0);
    CHECK(cushion.stats().reserveSeconds <= SoundCushion::kMaxReserveSeconds);
}

void testTooMuchAtOnce() {
    SoundCushion cushion;
    cushion.push(tone(48000 * 5, 48000.0, 440.0, 0).data(), 48000 * 5, 48000);
    std::vector<float> piece;
    CHECK(cushion.ready());
    cushion.pull(kFrame, piece);
    CHECK(cushion.stats().heldSeconds <= SoundCushion::kMaxStoredSeconds + 0.001);
    Delivery delivery;
    const std::vector<float> heard = through(cushion, delivery, 5.0);
    CHECK(cushion.stats().heldSeconds < 0.6 && cushion.stats().dryRuns == 0);
    cushion.push(tone(48000 * 2, 48000.0, 440.0, 0).data(), 48000 * 2, 48000);
    const std::vector<float> after = through(cushion, delivery, 6.0);
    CHECK(cushion.stats().heldSeconds < 0.6 && cushion.stats().dryRuns == 0);
    CHECK(quietest(after, 0, after.size() / 2) > 0.15);
    CHECK(loudness(heard, 0, 4800, heard.size() / 2) > 0.3);
    cushion.pull(0, piece);
    CHECK(piece.empty());
    cushion.push(nullptr, 100, 48000);
    cushion.push(piece.data(), 0, 48000);
    cushion.push(after.data(), 100, 0);
    cushion.restart();
    CHECK(!cushion.ready());
    cushion.pull(kFrame, piece);
    cushion.pull(kFrame, piece);
    CHECK(loudness(piece, 0, 0, kFrame) == 0.0);
}

void testLongPull() {
    SoundCushion cushion;
    std::vector<float> piece;
    cushion.push(tone(24000, 48000.0, 440.0, 0).data(), 24000, 48000);
    cushion.pull(kFrame, piece);
    cushion.push(tone(48000, 48000.0, 440.0, 24000).data(), 48000, 48000);
    cushion.pull(48000, piece);
    CHECK(piece.size() == 96000 && quietest(piece, 0, 48000) > 0.30 && largestStep(piece) < 0.04);
    CHECK(cushion.stats().dryRuns == 0);
}

void testBoard() {
    LiveSoundBoard board;
    board.setAddresses({"srt://a:1", "srt://b:1", "", "srt://a:1"});
    const std::shared_ptr<LiveSoundFeed> a = board.feedOf(0);
    const std::shared_ptr<LiveSoundFeed> b = board.feedOf(1);
    CHECK(a && b && a != b && board.feedOf(3) == a && !board.feedOf(2) && !board.feedOf(kLiveSoundDj) && !board.feedOf(9));
    CHECK(board.feedFor("srt://a:1") == a && board.feedFor("srt://c:1") != a);
    CHECK(!a->offered() && !a->wanted() && !board.wanted(0));

    const std::unique_ptr<AudioInput> input = createLiveSoundInput(board);
    std::string error;
    CHECK(!input->start("live:9", error) && !error.empty() && !input->running());
    CHECK(input->start("live:1", error) && input->running() && input->waiting() && input->sampleRate() == kLiveSoundRate);
    CHECK(a->offered() && a->wanted() && board.wanted(0) && board.wanted(3) && !board.wanted(1) && !b->offered());
    input->stop();
    CHECK(!input->running() && !a->offered() && !a->wanted());

    CHECK(input->start("live:dj", error) && input->waiting());
    CHECK(!a->offered() && !b->offered());
    board.setDjs(-1, {false, true, false, false});
    CHECK(b->offered() && !b->wanted() && !a->offered() && board.playingDj() == -1);
    board.setDjs(0, {true, true, false, false});
    std::vector<float> stereo;
    input->drain(stereo);
    CHECK(a->offered() && a->wanted() && b->offered() && !b->wanted() && board.playingDj() == 0);
    board.setAddresses({"srt://d:1", "srt://b:1", "", ""});
    input->drain(stereo);
    CHECK(!a->offered() && !a->wanted() && board.feedOf(0)->wanted() && board.feedOf(0)->offered());
    board.setAddresses({"", "", "", ""});
    input->drain(stereo);
    CHECK(!board.wanted(0) && input->waiting() && input->running() && stereo.empty());
    input->stop();
}

void testTwoCapturesOfOneAddress() {
    LiveSoundFeed feed;
    const std::shared_ptr<SoundCushion> cushion = std::make_shared<SoundCushion>();
    feed.attach(cushion);
    const int first = 0;
    const int second = 0;
    const std::vector<float> sound = tone(12000, 48000.0, 440.0, 0);
    feed.takeOver(&first);
    feed.report(&first, LiveSoundState::Playing);
    feed.push(&first, sound.data(), 12000, 48000);
    std::vector<float> piece;
    cushion->pull(kFrame, piece);
    CHECK(cushion->stats().heldSeconds > 0.2 && feed.state() == LiveSoundState::Playing);
    feed.takeOver(&second);
    CHECK(feed.state() == LiveSoundState::Closed);
    feed.report(&first, LiveSoundState::Playing);
    feed.push(&first, sound.data(), 12000, 48000);
    CHECK(feed.state() == LiveSoundState::Closed && !cushion->ready());
    feed.report(&second, LiveSoundState::NoSound);
    CHECK(feed.state() == LiveSoundState::NoSound);
    feed.release(&first);
    CHECK(feed.state() == LiveSoundState::NoSound);
    feed.release(&second);
    CHECK(feed.state() == LiveSoundState::Closed);
    feed.report(&first, LiveSoundState::Playing);
    CHECK(feed.state() == LiveSoundState::Playing);
    feed.detach(cushion);
    CHECK(!feed.wanted());
}

double fakeTime = 0.0;

void testDjChange() {
    LiveSoundBoard board;
    board.setAddresses({"srt://a:1", "srt://b:1", "", ""});
    board.setDjs(0, {true, true, false, false});
    const std::shared_ptr<LiveSoundFeed> feeds[] = {board.feedOf(0), board.feedOf(1)};
    const int captures[] = {1, 2};
    for (int i = 0; i < 2; ++i) {
        feeds[i]->takeOver(&captures[i]);
        feeds[i]->report(&captures[i], LiveSoundState::Playing);
    }
    fakeTime = 100.0;
    const std::unique_ptr<AudioInput> input = createLiveSoundInput(board, []() { return fakeTime; });
    std::string error;
    CHECK(input->start(liveSoundId(kLiveSoundDj), error));
    std::vector<float> heard;
    std::vector<float> piece;
    size_t made = 0;
    size_t delivered = 0;
    const auto run = [&](int steps, bool firstSends) {
        for (int step = 0; step < steps; ++step) {
            fakeTime += 1.0 / 60.0;
            if (firstSends) {
                feeds[0]->push(&captures[0], tone(kFrame, 48000.0, 440.0, made).data(), kFrame, 48000);
            }
            feeds[1]->push(&captures[1], tone(kFrame, 48000.0, 880.0, made).data(), kFrame, 48000);
            made += kFrame;
            input->drain(piece);
            delivered += piece.size() / 2;
            heard.insert(heard.end(), piece.begin(), piece.end());
        }
        return heard.size() / 2;
    };
    const size_t changeAt = run(120, true);
    CHECK(std::fabs(static_cast<double>(delivered) - 96000.0) < 4.0);
    CHECK(std::fabs(hertzOf(heard, 48000, changeAt) - 440.0) < 3.0);
    board.setDjs(1, {true, true, false, false});
    const size_t end = run(120, true);
    CHECK(quietest(heard, 24000, end) > 0.25);
    CHECK(std::fabs(hertzOf(heard, changeAt + 48000, end) - 880.0) < 5.0);
    CHECK(!feeds[0]->wanted() && feeds[1]->wanted());

    board.setDjs(0, {true, true, false, false});
    const size_t silentFrom = run(120, false);
    CHECK(loudness(heard, 0, silentFrom - 12000, silentFrom) < 0.0001);
    CHECK(!input->waiting());
    feeds[0]->release(&captures[0]);
    CHECK(input->waiting());
    run(2, false);
    CHECK(piece.empty());
    board.setDjs(1, {true, true, false, false});
    run(60, false);
    CHECK(!input->waiting() && loudness(piece, 0, 0, kFrame) > 0.3);
    fakeTime += 30.0;
    input->drain(piece);
    CHECK(piece.size() / 2 == static_cast<size_t>(kLiveSoundRate));
    fakeTime -= 5.0;
    input->drain(piece);
    CHECK(piece.empty());
}

struct Collected final : AudioSink {
    std::vector<float> samples;
    int rate = 0;

    void pushStereo(const float* stereo, size_t frames, int sampleRate) override {
        samples.insert(samples.end(), stereo, stereo + frames * 2);
        rate = sampleRate;
    }
};

struct Listener {
    std::atomic<int> devicesOpened{0};
    AudioSystem system{[this]() {
        ++devicesOpened;
        return createAudioInput();
    }};
    Collected sink;
    double last = steadySeconds();

    Listener() { system.setSink(&sink); }

    void update() {
        const double now = steadySeconds();
        system.update(now - last, 128.0f);
        last = now;
    }

    bool until(const std::function<bool()>& reached, double seconds, const std::function<void()>& meanwhile = nullptr) {
        const double began = steadySeconds();
        while (!reached() && steadySeconds() - began < seconds) {
            if (meanwhile) {
                meanwhile();
            }
            update();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return reached();
    }
};

void testAudioSystemHearsAFeed() {
    liveSound().setAddresses({"srt://one:1", "", "", ""});
    const std::shared_ptr<LiveSoundFeed> feed = liveSound().feedOf(0);
    const int capture = 0;
    Listener listener;
    listener.system.choose(liveSoundId(0));
    CHECK(listener.until([&]() { return listener.system.deviceActive(); }, 5.0));
    CHECK(listener.system.selected() == "live:1" && listener.system.waiting() && !listener.system.features().active && !listener.system.lost());
    CHECK(listener.system.sampleRate() == kLiveSoundRate && liveSound().wanted(0));

    const double began = steadySeconds();
    size_t made = 0;
    const auto send = [&]() {
        const size_t due = static_cast<size_t>((steadySeconds() - began) * 48000.0);
        if (due > made + 1024) {
            feed->push(&capture, tone(due - made, 48000.0, 440.0, made).data(), due - made, 48000);
            made = due;
        }
    };
    feed->takeOver(&capture);
    feed->report(&capture, LiveSoundState::Playing);
    CHECK(listener.until([&]() { return listener.system.features().active && listener.system.features().level > 0.05f; }, 5.0, send));
    const size_t before = listener.sink.samples.size() / 2;
    const double since = steadySeconds();
    listener.until([]() { return false; }, 1.0, send);
    const double seconds = steadySeconds() - since;
    const size_t got = listener.sink.samples.size() / 2 - before;
    CHECK(listener.sink.rate == kLiveSoundRate && std::fabs(static_cast<double>(got) - seconds * 48000.0) < 9600.0);
    CHECK(loudness(listener.sink.samples, 0, before, before + got) > 0.25 && loudness(listener.sink.samples, 1, before, before + got) < 0.2);

    feed->release(&capture);
    CHECK(listener.until([&]() { return listener.system.waiting() && !listener.system.features().active; }, 5.0));
    CHECK(listener.system.attempts() == 0 && !listener.system.lost());
    feed->report(&capture, LiveSoundState::Playing);
    CHECK(listener.until([&]() { return listener.system.features().active; }, 5.0, send));
    CHECK(listener.system.reconnects() == 0 && listener.devicesOpened.load() == 0);

    listener.system.choose("");
    CHECK(listener.until([]() { return !liveSound().wanted(0); }, 5.0));
    CHECK(listener.system.select("live:dj") && !listener.system.select("live:7") && listener.system.select(""));
    liveSound().setAddresses({"", "", "", ""});
}

#ifdef NYREXVJ_HAVE_FFMPEG

struct Parts {
    bool picture = true;
    bool sound = true;
};

class Sender {
public:
    Sender(const FfmpegApi& api, std::string url, Parts parts) : api_(api), url_(std::move(url)), parts_(parts), thread_([this]() { run(); }) {}
    ~Sender() {
        stop_ = true;
        thread_.join();
        CHECK(working_);
    }

private:
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 180;
    static constexpr int kSoundRate = 44100;

    struct Track {
        AVStream* stream = nullptr;
        AVCodecContext* codec = nullptr;
        AVFrame* frame = nullptr;
        int64_t next = 0;
    };

    Track track(AVFormatContext* format, const char* name, const std::function<void(AVCodecContext&, AVFrame&)>& prepare) {
        Track made;
        const AVCodec* encoder = api_.avcodec_find_encoder_by_name(name);
        made.codec = api_.avcodec_alloc_context3(encoder);
        made.frame = api_.av_frame_alloc();
        prepare(*made.codec, *made.frame);
        working_ = api_.avcodec_open2(made.codec, encoder, nullptr) == 0 && working_;
        if (made.codec->codec_type == AVMEDIA_TYPE_AUDIO) {
            made.frame->nb_samples = made.codec->frame_size;
        }
        working_ = api_.av_frame_get_buffer(made.frame, 0) == 0 && working_;
        made.stream = api_.avformat_new_stream(format, nullptr);
        made.stream->time_base = made.codec->time_base;
        working_ = api_.avcodec_parameters_from_context(made.stream->codecpar, made.codec) >= 0 && working_;
        return made;
    }

    void send(AVFormatContext* format, Track& from, AVPacket* packet, int64_t duration) {
        from.frame->pts = from.next;
        from.next += duration;
        api_.avcodec_send_frame(from.codec, from.frame);
        while (api_.avcodec_receive_packet(from.codec, packet) == 0) {
            packet->stream_index = from.stream->index;
            api_.av_packet_rescale_ts(packet, from.codec->time_base, from.stream->time_base);
            api_.av_interleaved_write_frame(format, packet);
        }
    }

    void run() {
        AVFormatContext* format = nullptr;
        api_.avformat_alloc_output_context2(&format, nullptr, "mpegts", url_.c_str());
        Track picture;
        Track sound;
        if (parts_.picture) {
            picture = track(format, "mpeg2video", [](AVCodecContext& codec, AVFrame& frame) {
                codec.width = frame.width = kWidth;
                codec.height = frame.height = kHeight;
                codec.pix_fmt = AV_PIX_FMT_YUV420P;
                frame.format = AV_PIX_FMT_YUV420P;
                codec.time_base = AVRational{1, 25};
                codec.framerate = AVRational{25, 1};
                codec.bit_rate = 800000;
                codec.gop_size = 5;
            });
        }
        if (parts_.sound) {
            sound = track(format, "aac", [](AVCodecContext& codec, AVFrame& frame) {
                codec.sample_fmt = AV_SAMPLE_FMT_FLTP;
                frame.format = AV_SAMPLE_FMT_FLTP;
                codec.sample_rate = frame.sample_rate = kSoundRate;
                codec.ch_layout.order = AV_CHANNEL_ORDER_NATIVE;
                codec.ch_layout.nb_channels = 2;
                codec.ch_layout.u.mask = AV_CH_LAYOUT_STEREO;
                frame.ch_layout = codec.ch_layout;
                codec.time_base = AVRational{1, kSoundRate};
                codec.bit_rate = 160000;
            });
        }
        working_ = api_.avio_open2(&format->pb, url_.c_str(), AVIO_FLAG_WRITE, nullptr, nullptr) >= 0 && api_.avformat_write_header(format, nullptr) >= 0 && working_;
        AVPacket* packet = api_.av_packet_alloc();
        const double began = steadySeconds();
        while (!stop_.load()) {
            const double now = steadySeconds() - began;
            while (parts_.picture && static_cast<double>(picture.next) / 25.0 < now) {
                api_.av_frame_make_writable(picture.frame);
                for (int plane = 0; plane < 3; ++plane) {
                    const int lines = plane == 0 ? kHeight : kHeight / 2;
                    std::fill_n(picture.frame->data[plane], picture.frame->linesize[plane] * lines, static_cast<uint8_t>(plane == 0 ? 60 + picture.next % 100 : 128));
                }
                send(format, picture, packet, 1);
            }
            while (parts_.sound && static_cast<double>(sound.next) / kSoundRate < now) {
                api_.av_frame_make_writable(sound.frame);
                const std::vector<float> samples = tone(static_cast<size_t>(sound.frame->nb_samples), kSoundRate, 440.0, static_cast<size_t>(sound.next));
                for (int side = 0; side < 2; ++side) {
                    float* out = reinterpret_cast<float*>(sound.frame->data[side]);
                    for (int i = 0; i < sound.frame->nb_samples; ++i) {
                        out[i] = samples[static_cast<size_t>(2 * i + side)];
                    }
                }
                send(format, sound, packet, sound.frame->nb_samples);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
        api_.av_write_trailer(format);
        api_.avio_closep(&format->pb);
        for (Track* used : {&picture, &sound}) {
            api_.av_frame_free(&used->frame);
            api_.avcodec_free_context(&used->codec);
        }
        api_.av_packet_free(&packet);
        api_.avformat_free_context(format);
    }

    const FfmpegApi& api_;
    std::string url_;
    Parts parts_;
    bool working_ = true;
    std::atomic<bool> stop_{false};
    std::thread thread_;
};

ReconnectPolicy quickPolicy() {
    ReconnectPolicy policy;
    policy.firstDelay = 0.1;
    policy.maxDelay = 0.5;
    policy.lostAfter = 0.7;
    policy.reconnectAfter = 0.3;
    return policy;
}

void testRealStream() {
    std::string problem;
    const FfmpegApi* api = ffmpegApi(problem);
    if (api == nullptr) {
        const char* needed = std::getenv("NYREXVJ_REQUIRE_VIDEO");
        CHECK(needed == nullptr || *needed == '\0');
        std::printf("real streams skipped: %s\n", problem.c_str());
        return;
    }
    const int port = static_cast<int>(21000 + std::chrono::steady_clock::now().time_since_epoch().count() / 1000 % 20000);
    const std::string receive = "udp://@127.0.0.1:" + std::to_string(port);
    const std::string target = "udp://127.0.0.1:" + std::to_string(port) + "?pkt_size=1316";
    liveSound().setAddresses({receive, "", "", ""});
    Listener listener;
    StreamCapture capture;
    CHECK(capture.start(receive, stream::Profile::LowLatency, quickPolicy()));
    LiveFrame frame;
    size_t pictures = 0;
    const auto look = [&]() { pictures += capture.take(frame) ? 1 : 0; };
    const auto state = []() { return liveSound().state(0); };
    {
        const Sender sender(*api, target, Parts{});
        CHECK(listener.until([&]() { return pictures > 10; }, 20.0, look));
        CHECK(state() == LiveSoundState::Playing && !liveSound().wanted(0) && listener.sink.samples.empty());

        listener.system.choose(liveSoundId(0));
        CHECK(listener.until([&]() { return listener.system.features().active && listener.system.features().level > 0.05f; }, 10.0, look));
        listener.until([]() { return false; }, 1.0, look);
        listener.sink.samples.clear();
        const size_t seen = pictures;
        listener.until([]() { return false; }, 3.0, look);
        const size_t end = listener.sink.samples.size() / 2;
        const double left = loudness(listener.sink.samples, 0, 0, end);
        const double right = loudness(listener.sink.samples, 1, 0, end);
        const double hertz = hertzOf(listener.sink.samples, 0, end);
        std::printf("  stream with picture and sound: %.2f s, left %.3f right %.3f, %.0f Hz, %zu pictures\n", static_cast<double>(end) / 48000.0, left, right, hertz, pictures - seen);
        CHECK(end > 48000 * 2 && end < 48000 * 4);
        CHECK(left > 0.28 && left < 0.38 && right > 0.14 && right < 0.19);
        CHECK(std::fabs(hertz - 440.0) < 25.0);
        CHECK(pictures - seen > 30);
    }
    CHECK(listener.until([&]() { return state() == LiveSoundState::Closed && listener.system.waiting() && !listener.system.features().active; }, 10.0, look));
    {
        const Sender sender(*api, target, Parts{true, false});
        CHECK(listener.until([&]() { return state() == LiveSoundState::NoSound; }, 20.0, look));
        CHECK(listener.system.waiting() && listener.system.deviceActive());
    }
    CHECK(listener.until([&]() { return state() == LiveSoundState::Closed; }, 10.0, look));
    {
        const Sender sender(*api, target, Parts{false, true});
        CHECK(listener.until([&]() { return listener.system.features().active && listener.system.features().level > 0.05f; }, 20.0, look));
        CHECK(capture.status().state == LiveState::Live && capture.status().detail == "aac" && capture.status().width >= 0);
        CHECK(listener.system.attempts() == 0 && listener.devicesOpened.load() == 0);
    }
    capture.stop();
    CHECK(state() == LiveSoundState::Closed);
    listener.system.choose("");
    listener.until([]() { return !liveSound().wanted(0); }, 5.0);
    liveSound().setAddresses({"", "", "", ""});
}

int listenTo(const std::string& url, double seconds, double chooseAfter) {
    liveSound().setAddresses({url, "", "", ""});
    Listener listener;
    StreamCapture capture;
    if (!capture.start(url, stream::Profile::Balanced)) {
        std::printf("%s\n", capture.error().c_str());
        return 1;
    }
    LiveFrame frame;
    size_t pictures = 0;
    for (double done = 0.0; done < seconds; done += 1.0) {
        if (done >= chooseAfter && listener.system.selected().empty()) {
            listener.system.choose(liveSoundId(0));
        }
        listener.sink.samples.clear();
        listener.until([]() { return false; }, 1.0, [&]() { pictures += capture.take(frame) ? 1 : 0; });
        const size_t end = listener.sink.samples.size() / 2;
        const LiveStatus status = capture.status();
        std::printf("%4.0f s  %-12s %-6s %4dx%-4d %5zu pictures  sound %d  %5.2f s  left %.3f right %.3f  %.0f Hz  %s\n", done + 1.0, liveStateName(status.state), status.detail.c_str(), status.width, status.height, pictures, static_cast<int>(liveSound().state(0)), static_cast<double>(end) / 48000.0, loudness(listener.sink.samples, 0, 0, end), loudness(listener.sink.samples, 1, 0, end), hertzOf(listener.sink.samples, 0, end), status.error.c_str());
        std::fflush(stdout);
    }
    return 0;
}

#endif

}

int main(int argc, char** argv) {
#ifdef NYREXVJ_HAVE_FFMPEG
    if (argc >= 4 && std::string(argv[1]) == "--listen") {
        return listenTo(argv[2], std::atof(argv[3]), argc > 4 ? std::atof(argv[4]) : 0.0);
    }
#else
    static_cast<void>(argc);
    static_cast<void>(argv);
#endif
    testIds();
    testSteadyStream();
    testSoundInLumps();
    testClocksThatDiffer();
    testStalls();
    testRareStallsWidenTheCushion();
    testTooMuchAtOnce();
    testLongPull();
    testBoard();
    testTwoCapturesOfOneAddress();
    testDjChange();
    testAudioSystemHearsAFeed();
#ifdef NYREXVJ_HAVE_FFMPEG
    testRealStream();
#endif
    return testing::finish();
}
