#include "audio/audio_channels.hpp"
#include "audio/audio_hub.hpp"
#include "audio/gap_filler.hpp"
#include "audio/rate_matcher.hpp"
#include "audio/sound_delay.hpp"
#include "audio/stereo_tap.hpp"
#include "audio/stream_blend.hpp"
#include "check.hpp"
#include "core/delay_line.hpp"
#include "core/exit_guard.hpp"
#include "media/stream_sound.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

constexpr double kPi = 3.14159265358979323846;

std::vector<float> stereoTone(size_t frames, double rate, double left, double right, size_t offset = 0, float level = 0.5f) {
    std::vector<float> out(frames * 2);
    for (size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(offset + i) / rate;
        out[2 * i] = static_cast<float>(level * std::sin(2.0 * kPi * left * t));
        out[2 * i + 1] = static_cast<float>(level * std::sin(2.0 * kPi * right * t));
    }
    return out;
}

double strengthOf(const std::vector<float>& stereo, size_t channel, double rate, double hertz, size_t from = 0) {
    double c = 0.0;
    double s = 0.0;
    const size_t frames = stereo.size() / 2;
    for (size_t i = from; i < frames; ++i) {
        const double angle = 2.0 * kPi * hertz * static_cast<double>(i) / rate;
        c += stereo[2 * i + channel] * std::cos(angle);
        s += stereo[2 * i + channel] * std::sin(angle);
    }
    return 2.0 * std::sqrt(c * c + s * s) / static_cast<double>(frames - from);
}

struct Strength {
    double weakest = 1e9;
    double strongest = 0.0;
};

Strength strengthInWindows(const std::vector<float>& stereo, size_t channel, double rate, double hertz) {
    constexpr size_t kWindow = 480;
    Strength result;
    for (size_t from = 0; from + kWindow <= stereo.size() / 2; from += kWindow) {
        const std::vector<float> window(stereo.begin() + static_cast<std::ptrdiff_t>(from * 2), stereo.begin() + static_cast<std::ptrdiff_t>((from + kWindow) * 2));
        const double strength = strengthOf(window, channel, rate, hertz);
        result.weakest = std::min(result.weakest, strength);
        result.strongest = std::max(result.strongest, strength);
    }
    return result;
}

struct StereoSink final : nvj::AudioSink {
    std::vector<float> samples;
    int rate = 0;
    std::vector<int> rates;

    void pushStereo(const float* stereo, size_t frames, int sampleRate) override {
        samples.insert(samples.end(), stereo, stereo + frames * 2);
        rate = sampleRate;
        if (rates.empty() || rates.back() != sampleRate) {
            rates.push_back(sampleRate);
        }
    }
};

struct Wire {
    std::atomic<int> rate{48000};
    std::atomic<bool> alive{true};
    std::atomic<bool> hold{false};
    std::atomic<bool> hangOnStop{false};
    std::atomic<bool> letGo{false};
    std::atomic<int> epoch{0};
    std::atomic<int> refusals{0};
    std::atomic<int> asked{0};
    std::atomic<int> opened{0};
    std::atomic<int> closed{0};
    std::atomic<int> listed{0};
    std::vector<float> queue;
    std::vector<nvj::AudioDevice> devices;
};

class WireInput final : public nvj::AudioInput {
public:
    explicit WireInput(std::shared_ptr<Wire> wire) : wire_(std::move(wire)) {}

    std::vector<nvj::AudioDevice> listDevices() override {
        ++wire_->listed;
        return wire_->devices;
    }
    nvj::ProgramSoundSupport programSupport() override { return nvj::ProgramSoundSupport::Available; }
    bool start(const std::string& id, std::string& error) override {
        ++wire_->asked;
        std::this_thread::sleep_for(std::chrono::milliseconds(id == "slow" ? 200 : 0));
        if (id == "missing") {
            error = "Audio device not found";
            return false;
        }
        if (wire_->refusals.load() > 0) {
            --wire_->refusals;
            error = "Could not listen to this program";
            return false;
        }
        while (id == "hanging" && !wire_->letGo.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        epoch_ = wire_->epoch.load();
        running_ = true;
        ++wire_->opened;
        return true;
    }
    void stop() override {
        if (running_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
            while (wire_->hangOnStop.load() && !wire_->letGo.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            ++wire_->closed;
        }
        running_ = false;
    }
    bool running() const override { return running_ && wire_->alive.load() && epoch_ == wire_->epoch.load(); }
    bool waiting() const override { return wire_->hold.load(); }
    int sampleRate() const override { return wire_->rate.load(); }
    void drain(std::vector<float>& stereo) override {
        stereo.clear();
        stereo.swap(wire_->queue);
    }

private:
    std::shared_ptr<Wire> wire_;
    int epoch_ = 0;
    bool running_ = false;
};

nvj::AudioSystem::InputFactory factoryFor(const std::shared_ptr<Wire>& wire) {
    return [wire]() { return std::unique_ptr<nvj::AudioInput>(new WireInput(wire)); };
}

void testFolding() {
    std::vector<float> out;
    const float mono[] = {0.5f, -0.25f};
    nvj::appendStereo(mono, 2, 1, true, out);
    CHECK((out == std::vector<float>{0.5f, 0.5f, -0.25f, -0.25f}));
    out.clear();
    const float stereo[] = {0.1f, 0.2f, 0.3f, 0.4f};
    nvj::appendStereo(stereo, 2, 2, true, out);
    CHECK((out == std::vector<float>{0.1f, 0.2f, 0.3f, 0.4f}));
    out.clear();
    const float surround[] = {0.1f, 0.2f, 1.0f, 0.0f, 0.5f, 0.0f};
    nvj::appendStereo(surround, 1, 6, true, out);
    CHECK(out.size() == 2 && std::fabs(out[0] - (0.1f + 0.7071f * 1.5f)) < 1e-4f && std::fabs(out[1] - (0.2f + 0.7071f)) < 1e-4f);
    out.clear();
    const float quad[] = {0.1f, 0.2f, 1.0f, 0.5f};
    nvj::appendStereo(quad, 1, 4, true, out);
    CHECK(out.size() == 2 && std::fabs(out[0] - (0.1f + 0.7071f)) < 1e-4f && std::fabs(out[1] - (0.2f + 0.7071f * 0.5f)) < 1e-4f);
    out.clear();
    const float desk[] = {0.1f, 0.2f, 0.3f, 0.4f};
    nvj::appendStereo(desk, 1, 4, false, out);
    CHECK(out.size() == 2 && std::fabs(out[0] - 0.4f) < 1e-6f && std::fabs(out[1] - 0.6f) < 1e-6f);
    std::vector<float> down;
    nvj::stereoToMono(stereo, 2, nvj::AudioChannel::Right, down);
    CHECK((down == std::vector<float>{0.2f, 0.4f}));
}

void testMatcherKeepsChannels() {
    for (const int source : {44100, 48000, 96000}) {
        nvj::RateMatcher matcher;
        matcher.configure(source, 48000, 2);
        std::vector<float> all;
        std::vector<float> piece;
        size_t offset = 0;
        for (int tick = 0; tick < 240; ++tick) {
            const size_t frames = static_cast<size_t>(source / 60);
            const std::vector<float> block = stereoTone(frames, source, 1000.0, 12000.0, offset);
            offset += frames;
            matcher.push(block.data(), frames);
            matcher.pull(800, piece);
            if (tick >= 60) {
                all.insert(all.end(), piece.begin(), piece.end());
            }
        }
        double power[2] = {0.0, 0.0};
        for (size_t i = 0; i < all.size(); ++i) {
            power[i % 2] += static_cast<double>(all[i]) * all[i];
        }
        const double left = std::sqrt(2.0 * power[0] / (all.size() / 2.0));
        const double right = std::sqrt(2.0 * power[1] / (all.size() / 2.0));
        std::printf("rate matcher %d to 48000: 1 kHz left %.3f, 12 kHz right %.3f of 0.500\n", source, left, right);
        CHECK(std::fabs(left - 0.5) < 0.005 && std::fabs(right - 0.5) < 0.02);
    }
}

void testResampler() {
    nvj::StreamResampler resampler;
    std::vector<float> all;
    std::vector<float> piece;
    size_t offset = 0;
    for (int i = 0; i < 200; ++i) {
        const size_t frames = 300 + static_cast<size_t>(i % 7) * 41;
        const std::vector<float> block = stereoTone(frames, 44100, 440.0, 3000.0, offset);
        offset += frames;
        nvj::convertStereo(resampler, block.data(), frames, 44100, 48000, piece);
        all.insert(all.end(), piece.begin(), piece.end());
    }
    const double expected = static_cast<double>(offset) * 48000.0 / 44100.0;
    CHECK(std::fabs(static_cast<double>(all.size() / 2) - expected) < 40.0);
    CHECK(std::fabs(strengthOf(all, 0, 48000, 440.0, 400) - 0.5) < 0.01 && strengthOf(all, 1, 48000, 440.0, 400) < 0.01);
    CHECK(std::fabs(strengthOf(all, 1, 48000, 3000.0, 400) - 0.5) < 0.01);
}

void testDelay() {
    nvj::SoundDelay delay;
    delay.configure(1000, 0.0);
    std::vector<float> block{1.0f, -1.0f};
    delay.process(block);
    CHECK(!delay.active() && block[0] == 1.0f && block[1] == -1.0f);
    delay.configure(8000, 0.05);
    std::vector<float> heard;
    int sent = 0;
    const auto send = [&](int frames) {
        std::vector<float> chunk(static_cast<size_t>(frames) * 2);
        for (int i = 0; i < frames; ++i) {
            ++sent;
            chunk[static_cast<size_t>(2 * i)] = static_cast<float>(sent);
            chunk[static_cast<size_t>(2 * i + 1)] = static_cast<float>(-sent);
        }
        delay.process(chunk);
        heard.insert(heard.end(), chunk.begin(), chunk.end());
    };
    for (const int frames : {100, 37, 400, 1, 162, 300}) {
        send(frames);
    }
    bool exact = true;
    for (size_t i = 0; i < heard.size() / 2; ++i) {
        const float expected = i < 400 ? 0.0f : static_cast<float>(i - 400 + 1);
        exact = exact && heard[2 * i] == expected && heard[2 * i + 1] == -expected;
    }
    CHECK(exact && heard.size() == 2000);
    delay.configure(8000, 0.1);
    heard.clear();
    send(800);
    CHECK(heard[0] == 0.0f && heard[2 * 399] == 0.0f && heard[2 * 400] == 601.0f && heard[2 * 799] == 1000.0f);
    delay.configure(8000, 0.02);
    heard.clear();
    send(160);
    CHECK(heard[0] == static_cast<float>(sent - 160 - 160 + 1));
    delay.configure(48000, 500.0);
    CHECK(delay.seconds() == nvj::SoundDelay::kMaxSeconds && delay.memoryBytes() <= 48000u * 30u * 2u * sizeof(float));
    delay.configure(48000, 0.0);
    CHECK(delay.memoryBytes() == 0);
}

void testDelayLine() {
    nvj::DelayLine<int> line(4);
    line.setDelay(2.0);
    for (int i = 0; i < 6; ++i) {
        line.push(i, i);
    }
    CHECK(line.size() == 4);
    int value = -1;
    double late = -1.0;
    CHECK(!line.pop(3.9, value, late));
    CHECK(line.pop(4.25, value, late) && value == 2 && std::fabs(late - 0.25) < 1e-9);
    CHECK(!line.pop(4.25, value, late));
    line.push(1.0, 9);
    CHECK(line.size() == 1);
    line.setDelay(0.0);
    CHECK(!line.active() && line.size() == 0);
    line.setDelay(900.0);
    CHECK(line.delay() == 30.0);
}

void testGaps() {
    nvj::GapFiller gaps;
    size_t filled = 0;
    for (int i = 0; i < 1000; ++i) {
        filled += gaps.advance(1.0 / 500.0, i % 5 == 0 ? 480 : 0, 48000);
    }
    CHECK(filled == 0);
    for (int i = 0; i < 500; ++i) {
        filled += gaps.advance(1.0 / 500.0, 0, 48000);
    }
    CHECK(std::fabs(static_cast<double>(filled) - 48000.0) < 500.0);
    CHECK(gaps.advance(1.0 / 500.0, 480, 48000) == 0 && !gaps.filling());
}

void testTap() {
    nvj::StereoTap tap;
    std::vector<float> block(1024 * 2, 9.0f);
    CHECK(tap.read(block.data(), 1024, 48000) == 0);
    CHECK(std::all_of(block.begin(), block.end(), [](float value) { return value == 0.0f; }));
    std::vector<float> all;
    size_t offset = 0;
    double carry = 0.0;
    for (int tick = 0; tick < 300; ++tick) {
        const std::vector<float> sound = stereoTone(735, 44100, 500.0, 2000.0, offset);
        offset += 735;
        tap.pushStereo(sound.data(), 735, 44100);
        carry += 48000.0 / 60.0;
        const size_t frames = static_cast<size_t>(carry);
        carry -= static_cast<double>(frames);
        std::vector<float> out(frames * 2);
        tap.read(out.data(), frames, 48000);
        if (tick > 60) {
            all.insert(all.end(), out.begin(), out.end());
        }
    }
    const Strength low = strengthInWindows(all, 0, 48000, 500.0);
    const Strength high = strengthInWindows(all, 1, 48000, 2000.0);
    std::printf("stream tap 44100 to 48000: weakest 10 ms at 500 Hz left %.3f, at 2 kHz right %.3f of 0.500\n", low.weakest, high.weakest);
    CHECK(low.weakest > 0.48 && strengthInWindows(all, 0, 48000, 2000.0).strongest < 0.01);
    CHECK(high.weakest > 0.48 && strengthInWindows(all, 1, 48000, 500.0).strongest < 0.01);
    const nvj::StereoTapLevel level = tap.takeLevel();
    CHECK(level.left > 0.45f && level.right > 0.45f && tap.takeLevel().left == 0.0f);
    CHECK(tap.stats().sourceRate == 44100 && tap.stats().bufferedSeconds > 0.02);
    for (int i = 0; i < 60; ++i) {
        tap.read(block.data(), 1024, 48000);
    }
    CHECK(tap.read(block.data(), 1024, 48000) == 0);

    std::atomic<bool> stop{false};
    std::thread writer([&]() {
        const std::vector<float> sound(480 * 2, 0.5f);
        while (!stop.load()) {
            tap.pushStereo(sound.data(), 480, 48000);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });
    bool bounded = true;
    for (int i = 0; i < 200; ++i) {
        tap.read(block.data(), 256, i % 2 == 0 ? 48000 : 44100);
        bounded = bounded && std::all_of(block.begin(), block.begin() + 512, [](float value) { return std::fabs(value) <= 1.0f; }) && tap.stats().bufferedSeconds < 0.6;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    stop.store(true);
    writer.join();
    CHECK(bounded);
}

void testBlend() {
    nvj::StreamBlend blend(1000);
    std::vector<float> out;
    blend.take(0.0, out);
    CHECK(out.empty());
    const std::vector<float> one(20, 0.25f);
    const std::vector<float> two(20, 0.5f);
    blend.add(1);
    blend.feed(1, one.data(), 10, 0.0);
    blend.feed(7, two.data(), 10, 0.0);
    blend.take(0.0, out);
    CHECK((out == one));
    blend.add(2);
    float lowest = 1.0f;
    for (int step = 1; step < 60; ++step) {
        const double now = step * 0.01;
        blend.feed(1, one.data(), 10, now);
        out.clear();
        blend.take(now, out);
        blend.feed(2, two.data(), 10, now + 0.005);
        CHECK(out.size() == 20);
        if (step > 2) {
            lowest = std::min(lowest, *std::min_element(out.begin(), out.end()));
        }
    }
    CHECK(std::fabs(lowest - 0.75f) < 1e-6f);
    out.clear();
    blend.feed(2, two.data(), 10, 0.61);
    blend.take(0.61, out);
    CHECK(out.empty());
    blend.take(0.75, out);
    CHECK(!out.empty() && out.back() == 0.5f);
    blend.remove(2);
    CHECK(blend.count() == 1 && !blend.contains(2));
}

void testProgramIds() {
    CHECK(nvj::programSourceId("Chrome.EXE", false) == "app:chrome.exe");
    const nvj::ProgramSource only = nvj::programSourceFromId("app:chrome.exe");
    CHECK(only.valid() && only.program == "chrome.exe" && !only.everythingElse);
    const nvj::ProgramSource rest = nvj::programSourceFromId("except:vrchat.exe");
    CHECK(rest.valid() && rest.program == "vrchat.exe" && rest.everythingElse);
    CHECK(!nvj::programSourceFromId("out:{0.0.0.1}").valid() && !nvj::programSourceFromId("app:").valid() && !nvj::programSourceFromId("app:" + std::string(400, 'x')).valid());
    CHECK(nvj::sameProgram("Spotify.exe", "spotify.EXE") && !nvj::sameProgram("a", "b"));
    CHECK(std::string(nvj::programSoundNote(nvj::ProgramSoundSupport::Available)).empty() && !std::string(nvj::programSoundNote(nvj::ProgramSoundSupport::OldWindows)).empty());
}

void feed(const std::shared_ptr<Wire>& wire, size_t frames, size_t& offset, double left = 300.0, double right = 3000.0) {
    const std::vector<float> block = stereoTone(frames, wire->rate.load(), left, right, offset);
    offset += frames;
    wire->queue.insert(wire->queue.end(), block.begin(), block.end());
}

void testFeedsKeepSides() {
    auto wire = std::make_shared<Wire>();
    nvj::AudioHub hub(factoryFor(wire));
    StereoSink recorder;
    nvj::StereoTap stream;
    hub.setRecorder(&recorder);
    hub.setFeed(nvj::SoundFeed::Stream, &stream);
    hub.setFeedRoute(nvj::SoundFeed::Stream, nvj::kAudioRouteMix);
    CHECK(hub.input(0).select("wire"));
    size_t offset = 0;
    std::vector<float> streamed;
    std::vector<float> piece(800 * 2);
    for (int i = 0; i < 180; ++i) {
        feed(wire, 800, offset);
        hub.update(1.0 / 60.0, 120.0f);
        stream.read(piece.data(), 800, 48000);
        if (i > 60) {
            streamed.insert(streamed.end(), piece.begin(), piece.end());
        }
    }
    CHECK(recorder.rate == 48000 && recorder.samples.size() == 180u * 800u * 2u);
    CHECK(strengthOf(recorder.samples, 0, 48000, 300.0) > 0.49 && strengthOf(recorder.samples, 1, 48000, 300.0) < 0.01);
    CHECK(strengthOf(recorder.samples, 1, 48000, 3000.0) > 0.49 && strengthOf(recorder.samples, 0, 48000, 3000.0) < 0.01);
    CHECK(strengthInWindows(streamed, 0, 48000, 300.0).weakest > 0.48 && strengthInWindows(streamed, 1, 48000, 300.0).strongest < 0.01);

    hub.setChannel(nvj::AudioChannel::Left);
    recorder.samples.clear();
    for (int i = 0; i < 60; ++i) {
        feed(wire, 800, offset);
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK(strengthOf(recorder.samples, 1, 48000, 3000.0) > 0.45);
    CHECK(hub.input(0).features().high < 0.4f && hub.input(0).features().mid > 0.5f);

    hub.lockRecorderRoute(true);
    recorder.rates.clear();
    recorder.samples.clear();
    wire->rate = 44100;
    offset = 0;
    for (int i = 0; i < 120; ++i) {
        feed(wire, 735, offset);
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK(recorder.rates.size() == 1 && recorder.rates[0] == 48000);
    CHECK(std::fabs(static_cast<double>(recorder.samples.size() / 2) - 96000.0) < 100.0);
    CHECK(std::fabs(strengthOf(recorder.samples, 1, 48000, 3000.0, 200) - 0.5) < 0.02);
    hub.lockRecorderRoute(false);
    CHECK(hub.recorderRate() == 44100);
}

void testBrokenSamplesStayOutside() {
    auto wire = std::make_shared<Wire>();
    nvj::AudioHub hub(factoryFor(wire));
    StereoSink recorder;
    StereoSink stream;
    hub.setRecorder(&recorder);
    hub.setFeed(nvj::SoundFeed::Stream, &stream);
    hub.setFeedRoute(nvj::SoundFeed::Stream, nvj::kAudioRouteMix);
    CHECK(hub.input(0).select("wire"));
    size_t offset = 0;
    for (int i = 0; i < 120; ++i) {
        feed(wire, 800, offset);
        if (i % 10 == 5) {
            wire->queue[200] = std::numeric_limits<float>::quiet_NaN();
            wire->queue[301] = std::numeric_limits<float>::infinity();
            wire->queue[402] = -std::numeric_limits<float>::infinity();
            wire->queue[503] = 1.0e30f;
        }
        hub.update(1.0 / 60.0, 120.0f);
    }
    const auto usable = [](const std::vector<float>& samples) { return !samples.empty() && std::all_of(samples.begin(), samples.end(), [](float sample) { return std::isfinite(sample) && std::fabs(sample) <= 8.0f; }); };
    CHECK(usable(recorder.samples) && usable(stream.samples));
    CHECK(strengthOf(recorder.samples, 0, 48000, 300.0) > 0.45);
}

void testSoundTrackBeforeTheDeviceIsOpen() {
    auto wire = std::make_shared<Wire>();
    wire->rate = 44100;
    nvj::AudioHub hub(factoryFor(wire));
    StereoSink recorder;
    hub.setRecorder(&recorder);
    CHECK(hub.recorderRate() == 0);
    hub.input(0).choose(nvj::AudioSystem::demoId());
    CHECK(hub.recorderRate() == 0);
    hub.input(0).choose("slow");
    CHECK(hub.input(0).opening() && hub.recorderRate() == 48000);
    hub.setRecorderRoute(nvj::kAudioRouteMix);
    CHECK(hub.recorderRate() == 48000);
    hub.setRecorderRoute(0);
    hub.lockRecorderRoute(true);
    for (int i = 0; i < 1000 && !hub.input(0).deviceActive(); ++i) {
        hub.update(0.002, 120.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(hub.input(0).deviceActive());
    size_t offset = 0;
    for (int i = 0; i < 60; ++i) {
        feed(wire, 735, offset);
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK((recorder.rates == std::vector<int>{48000}));
    CHECK(strengthOf(recorder.samples, 1, 48000, 3000.0, 2000) > 0.3);
    hub.lockRecorderRoute(false);
    CHECK(hub.recorderRate() == 44100);

    ++wire->epoch;
    wire->refusals = 1000;
    CHECK(hub.input(0).lost() && hub.recorderRate() == 48000);
    hub.setRecorderRoute(nvj::kAudioRouteMix);
    for (int i = 0; i < 120; ++i) {
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK(hub.recorderRate() == 48000);
    hub.setInMix(0, false);
    hub.update(1.0 / 60.0, 120.0f);
    CHECK(hub.recorderRate() == 0);
    hub.setRecorderRoute(0);
    hub.setReconnect(false);
    CHECK(hub.input(0).lost() && hub.recorderRate() == 0);
}

void testStudioRatesFitTheFile() {
    auto wire = std::make_shared<Wire>();
    wire->rate = 192000;
    nvj::AudioHub hub(factoryFor(wire));
    StereoSink recorder;
    hub.setRecorder(&recorder);
    CHECK(hub.input(0).select("wire"));
    CHECK(hub.recorderRate() == 48000);
    hub.lockRecorderRoute(true);
    size_t offset = 0;
    for (int i = 0; i < 60; ++i) {
        feed(wire, 3200, offset);
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK((recorder.rates == std::vector<int>{48000}));
    CHECK(std::fabs(static_cast<double>(recorder.samples.size() / 2) - 48000.0) < 200.0);
    hub.lockRecorderRoute(false);
    wire->rate = 96000;
    CHECK(hub.recorderRate() == 96000);
}

void testStreamHearsInput() {
    auto wire = std::make_shared<Wire>();
    wire->rate = 44100;
    nvj::AudioHub hub(factoryFor(wire));
    nvj::StereoTap tap;
    nvj::SoundPump pump;
    hub.setFeed(nvj::SoundFeed::Stream, &tap);
    hub.setFeedRoute(nvj::SoundFeed::Stream, nvj::audioRouteFromName("1"));
    CHECK(hub.input(0).select("wire"));
    size_t offset = 0;
    std::vector<float> sent;
    for (int i = 0; i <= 240; ++i) {
        feed(wire, 735, offset);
        hub.update(1.0 / 60.0, 120.0f);
        const std::vector<float>& chunk = pump.pull(&tap, i / 60.0, 48000);
        if (i > 60) {
            sent.insert(sent.end(), chunk.begin(), chunk.end());
        }
    }
    CHECK(sent.size() == 180u * 800u * 2u);
    CHECK(strengthInWindows(sent, 0, 48000, 300.0).weakest > 0.48 && strengthInWindows(sent, 1, 48000, 300.0).strongest < 0.01);
    CHECK(strengthInWindows(sent, 1, 48000, 3000.0).weakest > 0.45 && strengthInWindows(sent, 0, 48000, 3000.0).strongest < 0.01);
    CHECK(pump.takePeaks().right > 0.45f);
    hub.setFeed(nvj::SoundFeed::Stream, nullptr);
    for (int i = 241; i <= 300; ++i) {
        feed(wire, 735, offset);
        hub.update(1.0 / 60.0, 120.0f);
        pump.pull(&tap, i / 60.0, 48000);
    }
    pump.takePeaks();
    pump.pull(&tap, 301 / 60.0, 48000);
    CHECK(pump.takePeaks().left == 0.0f);
}

void testClipSoundRoute() {
    auto wire = std::make_shared<Wire>();
    nvj::AudioHub hub(factoryFor(wire));
    StereoSink recorder;
    hub.setRecorder(&recorder);
    CHECK(!hub.wantsClipSound());
    hub.setRecorderRoute(nvj::kAudioRouteClips);
    CHECK(hub.wantsClipSound() && hub.recorderRate() == 0);
    hub.setClipSound(true, 44100);
    CHECK(hub.recorderRate() == 44100);
    const std::vector<float> block = stereoTone(735, 44100, 100.0, 5000.0);
    hub.pushClipSound(block.data(), 735, 44100);
    hub.update(1.0 / 60.0, 120.0f);
    CHECK(recorder.samples == block && recorder.rate == 44100);
    hub.setClipSound(false, 44100);
    CHECK(hub.recorderRate() == 0);
    hub.setRecorderRoute(0);
    CHECK(!hub.wantsClipSound());
    hub.setMainRoute(nvj::kAudioRouteClips);
    CHECK(hub.wantsClipSound() && !hub.mainFeatures().active);
    hub.setClipSound(true, 48000);
    size_t offset = 0;
    for (int i = 0; i < 90; ++i) {
        const std::vector<float> tone = stereoTone(800, 48000, 80.0, 80.0, offset);
        offset += 800;
        hub.pushClipSound(tone.data(), 800, 48000);
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK(hub.mainFeatures().active && hub.mainFeatures().bass > 0.5f);
    for (int i = 0; i < 60; ++i) {
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK(!hub.mainFeatures().active);
    CHECK(nvj::audioRouteFromName("clips") == nvj::kAudioRouteClips && std::string(nvj::audioRouteName(nvj::kAudioRouteClips)) == "clips");
}

void testAnalysisDelay() {
    auto wire = std::make_shared<Wire>();
    nvj::AudioSystem system(factoryFor(wire));
    system.setDelay(1.0);
    CHECK(system.select("wire"));
    size_t offset = 0;
    double heardAt = -1.0;
    for (int i = 0; i < 240; ++i) {
        const double time = i / 60.0;
        if (time < 1.0) {
            wire->queue.assign(800 * 2, 0.0f);
        } else if (time < 1.5) {
            feed(wire, 800, offset, 80.0, 80.0);
        }
        system.update(1.0 / 60.0, 120.0f);
        if (heardAt < 0.0 && system.features().bass > 0.3f) {
            heardAt = time;
        }
    }
    std::printf("a tone that starts at 1.0 s is analysed at %.2f s with a delay of 1.0 s\n", heardAt);
    CHECK(heardAt > 1.95 && heardAt < 2.1);
    CHECK(system.features().bass < 0.1f);
    CHECK(system.delaySeconds() == 1.0);
}

class Stopwatch {
public:
    template <class Work>
    void time(const Work& work) {
        const auto start = std::chrono::steady_clock::now();
        work();
        worst_ = std::max(worst_, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    template <class Done>
    bool settle(nvj::AudioSystem& system, double step, const Done& done) {
        for (int i = 0; i < 1500 && !done(); ++i) {
            time([&] { system.update(step, 120.0f); });
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return done();
    }
    double worst() const { return worst_; }

private:
    double worst_ = 0.0;
};

void testChooseNeverBlocks() {
    auto wire = std::make_shared<Wire>();
    nvj::AudioSystem system(factoryFor(wire));
    Stopwatch watch;
    const auto timed = [&](const auto& work) { watch.time(work); };
    const auto settle = [&](const auto& done) { return watch.settle(system, 0.01, done); };
    timed([&] { system.choose("slow"); });
    CHECK(system.opening() && system.selected() == "slow" && !system.lost());
    CHECK(settle([&] { return system.deviceActive(); }));
    CHECK(!system.opening() && system.features().active && system.reconnects() == 0);
    timed([&] { system.choose("other"); });
    CHECK(settle([&] { return system.deviceActive(); }));
    CHECK(wire->closed.load() == 1 && wire->opened.load() == 2);
    timed([&] { system.choose("missing"); });
    CHECK(settle([&] { return !system.opening(); }));
    CHECK(system.lost() && system.error() == "Audio device not found" && system.selected() == "missing");
    timed([&] { system.choose("slow"); });
    timed([&] { system.choose("wire"); });
    CHECK(settle([&] { return system.deviceActive(); }));
    CHECK(system.selected() == "wire" && system.error().empty());
    timed([&] { system.choose(""); });
    CHECK(settle([&] { return wire->closed.load() == wire->opened.load(); }));
    CHECK(!system.active() && !system.features().active);
    std::printf("slowest call while devices opened and closed: %.2f ms\n", watch.worst());
    CHECK(watch.worst() < 40.0);
}

void testHangingDevicesStepAside() {
    auto wire = std::make_shared<Wire>();
    nvj::AudioSystem system(factoryFor(wire));
    Stopwatch watch;
    watch.time([&] { system.choose("hanging"); });
    for (int i = 0; i < 300; ++i) {
        watch.time([&] { system.update(0.01, 120.0f); });
    }
    CHECK(system.opening() && system.stuckDevices() == 0);
    watch.time([&] { system.choose("app:player.exe"); });
    CHECK(watch.settle(system, 0.01, [&] { return system.deviceActive(); }));
    CHECK(system.selected() == "app:player.exe" && system.stuckDevices() == 1);

    wire->hangOnStop = true;
    ++wire->epoch;
    CHECK(system.lost());
    CHECK(watch.settle(system, 0.05, [&] { return system.deviceActive(); }));
    CHECK(system.reconnects() == 1 && wire->opened.load() == 2);
    for (int i = 0; i < 100; ++i) {
        watch.time([&] { system.update(0.05, 120.0f); });
    }
    CHECK(system.deviceActive() && !system.reconnecting());

    watch.time([&] { system.choose("wire"); });
    CHECK(watch.settle(system, 0.05, [&] { return system.deviceActive(); }));
    CHECK(system.selected() == "wire" && system.stuckDevices() == 3 && wire->closed.load() == 0);

    wire->letGo = true;
    CHECK(watch.settle(system, 0.01, [&] { return system.stuckDevices() == 0 && wire->closed.load() + 1 == wire->opened.load(); }));
    CHECK(system.deviceActive() && system.selected() == "wire");
    std::printf("slowest call while three devices hung: %.2f ms\n", watch.worst());
    CHECK(watch.worst() < 100.0);
}

void testHangingDeviceCannotKeepTheProgram() {
#ifndef _WIN32
    const pid_t child = fork();
    if (child == 0) {
        {
            auto wire = std::make_shared<Wire>();
            nvj::AudioSystem system(factoryFor(wire));
            system.choose("hanging");
            while (wire->asked.load() == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            nvj::endProcessAfter(0.3, 7);
        }
        std::_Exit(1);
    }
    int status = 0;
    pid_t ended = 0;
    for (int i = 0; child > 0 && i < 800 && ended == 0; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        ended = waitpid(child, &status, WNOHANG);
    }
    if (child > 0 && ended == 0) {
        kill(child, SIGKILL);
        waitpid(child, &status, 0);
    }
    CHECK(child > 0 && ended == child && WIFEXITED(status) && WEXITSTATUS(status) == 7);
#endif
}

void testProgramThatRefusesIsTriedAgain() {
    auto wire = std::make_shared<Wire>();
    wire->refusals = 6;
    nvj::AudioSystem system(factoryFor(wire));
    system.choose("app:browser.exe");
    double sinceAttempt = 0.0;
    double longest = 0.0;
    int attempts = 0;
    double seconds = 0.0;
    while (!system.deviceActive() && seconds < 300.0) {
        system.update(0.05, 120.0f);
        seconds += 0.05;
        sinceAttempt += 0.05;
        if (system.attempts() != attempts) {
            attempts = system.attempts();
            longest = std::max(longest, sinceAttempt);
            sinceAttempt = 0.0;
        }
        std::this_thread::sleep_for(std::chrono::microseconds(300));
        if (attempts == 2) {
            CHECK(system.lost() && system.error() == "Could not listen to this program" && system.selected() == "app:browser.exe");
        }
    }
    CHECK(system.deviceActive() && system.error().empty() && system.reconnects() == 1);
    CHECK(longest > 10.0 && longest < 16.0);
    std::printf("a program that refused six times is heard after %.0f s, longest pause %.0f s\n", seconds, longest);
}

void testWaitingProgram() {
    auto wire = std::make_shared<Wire>();
    wire->hold = true;
    nvj::AudioSystem system(factoryFor(wire));
    CHECK(system.select("app:chrome.exe"));
    system.update(1.0 / 60.0, 120.0f);
    CHECK(system.waiting() && !system.features().active && !system.lost() && !system.noSignal());
    wire->hold = false;
    size_t offset = 0;
    for (int i = 0; i < 60; ++i) {
        feed(wire, 800, offset, 80.0, 80.0);
        system.update(1.0 / 60.0, 120.0f);
    }
    CHECK(!system.waiting() && system.features().active && system.features().bass > 0.5f);
    wire->hold = true;
    system.update(1.0 / 60.0, 120.0f);
    CHECK(system.waiting() && !system.features().active);
}

void testScanner() {
    auto wire = std::make_shared<Wire>();
    nvj::AudioDevice device;
    device.id = "app:firefox";
    device.kind = nvj::AudioDeviceKind::Program;
    wire->devices.push_back(device);
    nvj::AudioHub hub(factoryFor(wire));
    CHECK(!hub.devicesKnown());
    hub.requestDevices();
    for (int i = 0; i < 500 && !hub.devicesKnown(); ++i) {
        hub.update(0.001, 120.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(hub.devicesKnown() && hub.programSupport() == nvj::ProgramSoundSupport::Available);
    CHECK(hub.input(3).devices().size() == 1 && hub.input(3).devices()[0].kind == nvj::AudioDeviceKind::Program);
}

}

int main() {
    testHangingDeviceCannotKeepTheProgram();
    testFolding();
    testMatcherKeepsChannels();
    testResampler();
    testDelay();
    testDelayLine();
    testGaps();
    testTap();
    testBlend();
    testProgramIds();
    testFeedsKeepSides();
    testBrokenSamplesStayOutside();
    testSoundTrackBeforeTheDeviceIsOpen();
    testStudioRatesFitTheFile();
    testStreamHearsInput();
    testClipSoundRoute();
    testAnalysisDelay();
    testChooseNeverBlocks();
    testHangingDevicesStepAside();
    testProgramThatRefusesIsTriedAgain();
    testWaitingProgram();
    testScanner();
    return testing::finish();
}
