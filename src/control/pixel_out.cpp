#include "control/pixel_out.hpp"

#include "core/stage.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace nvj {

namespace {

constexpr double kRefreshSeconds = 1.0;
constexpr int kPictureWidth = 128;
constexpr int kPictureHeight = 72;
constexpr int kBlackoutFrames = 2;

double steadySeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}

void PixelOutput::setMode(PixelMode mode) {
    if (mode == mode_) {
        return;
    }
    const PixelMode before = mode_;
    mode_ = mode;
    if (before == PixelMode::Live) {
        blackout();
        socket_.close();
        socketHost_.clear();
        socketPort_ = 0;
    }
    accumulator_ = 0.0;
    std::fill(last_.begin(), last_.end(), 0);
    std::fill(sentOnce_.begin(), sentOnce_.end(), false);
    if (mode_ == PixelMode::Off) {
        error_.clear();
        dots_.clear();
        channels_.assign(plan_.bufferSize(), 0);
    }
    ensureSocket();
}

void PixelOutput::setQuiet(bool quiet) {
    if (quiet == quiet_) {
        return;
    }
    quiet_ = quiet;
    waitForPicture_ = !quiet;
    everSent_ = false;
    std::fill(sentOnce_.begin(), sentOnce_.end(), false);
    clearSource();
    accumulator_ = 1e9;
}

void PixelOutput::setConfig(const PixelMapConfig& input) {
    PixelMapConfig config = input;
    normalizePixelMap(config);
    if (config == config_) {
        return;
    }
    const bool targetChanged = config.host != config_.host || config.port != config_.port;
    config_ = config;
    if (targetChanged && mode_ == PixelMode::Live) {
        blackout();
        socket_.close();
        socketHost_.clear();
        socketPort_ = 0;
    }
    rebuild();
    ensureSocket();
}

void PixelOutput::setAspect(float aspect) {
    if (!(aspect > 0.1f && aspect < 10.0f) || aspect == aspect_) {
        return;
    }
    aspect_ = aspect;
    rebuild();
}

void PixelOutput::setTest(PixelTest test) {
    if (test == test_) {
        return;
    }
    test_ = test;
    testClock_ = 0.0;
    accumulator_ = 1e9;
}

void PixelOutput::setSource(const PixelSource& source, double capturedAt) {
    source_ = source;
    haveSource_ = source.rgba != nullptr && source.width > 0 && source.height > 0;
    sourceTime_ = capturedAt;
    if (waitForPicture_ && haveSource_) {
        waitForPicture_ = false;
        accumulator_ = 1e9;
    }
}

void PixelOutput::clearSource() {
    haveSource_ = false;
    source_ = PixelSource{};
}

bool PixelOutput::wantsSource() const {
    const bool waiting = quiet_ && mode_ == PixelMode::Live;
    return mode_ != PixelMode::Off && !waiting && !plan_.pixels.empty() && test_ == PixelTest::Off;
}

void PixelOutput::resetStats() {
    PixelStats fresh;
    fresh.universes = stats_.universes;
    fresh.pixels = stats_.pixels;
    fresh.channels = stats_.channels;
    fresh.effectiveRate = stats_.effectiveRate;
    stats_ = fresh;
}

void PixelOutput::rebuild() {
    const std::vector<int> before = plan_.universes;
    plan_ = compilePixelMap(config_, aspect_);
    stats_.universes = static_cast<int>(plan_.universes.size());
    stats_.pixels = static_cast<int>(plan_.pixels.size());
    stats_.channels = plan_.channelCount;
    stats_.effectiveRate = pixelEffectiveRate(config_, stats_.universes);
    if (sending()) {
        std::vector<int> removed;
        std::set_difference(before.begin(), before.end(), plan_.universes.begin(), plan_.universes.end(), std::back_inserter(removed));
        if (!removed.empty()) {
            sendZeros(removed, kBlackoutFrames);
        }
    }
    channels_.assign(plan_.bufferSize(), 0);
    last_.assign(plan_.bufferSize(), 0);
    lastSend_.assign(plan_.universes.size(), 0.0);
    sentOnce_.assign(plan_.universes.size(), false);
    dots_.clear();
    accumulator_ = 1e9;
}

void PixelOutput::ensureSocket() {
    if (mode_ != PixelMode::Live) {
        return;
    }
    if (socket_.isOpen() && socketHost_ == config_.host && socketPort_ == config_.port) {
        return;
    }
    socket_.close();
    error_.clear();
    socketHost_ = config_.host;
    socketPort_ = config_.port;
    if (!validStageHost(config_.host)) {
        error_ = "The Art-Net address must be an IPv4 address or localhost";
        return;
    }
    std::string error;
    if (!socket_.connectTo(config_.host, config_.port, error)) {
        error_ = error;
    }
}

int PixelOutput::nextSequence(int universe) {
    std::uint8_t& value = sequence_[universe];
    value = static_cast<std::uint8_t>(value == 255 ? 1 : value + 1);
    return value;
}

void PixelOutput::sendZeros(const std::vector<int>& universes, int frames) {
    if (!socket_.isOpen() || universes.empty()) {
        return;
    }
    const std::vector<std::uint8_t> zeros(kPixelChannels, 0);
    for (int f = 0; f < frames; ++f) {
        for (const int universe : universes) {
            const std::vector<std::uint8_t> packet = artnetDmxPacket(universe, static_cast<std::uint8_t>(nextSequence(universe)), zeros.data(), kPixelChannels);
            if (socket_.send(packet.data(), static_cast<int>(packet.size()))) {
                ++stats_.packets;
                stats_.bytes += packet.size();
            }
        }
    }
    ++stats_.blackouts;
}

void PixelOutput::blackout() {
    if (!everSent_ || !socket_.isOpen()) {
        return;
    }
    sendZeros(plan_.universes, kBlackoutFrames);
    everSent_ = false;
}

void PixelOutput::compose() {
    const PixelSource* source = nullptr;
    PixelSource generated;
    if (pixelTestIsPicture(test_)) {
        if (test_ != pictureTest_ || test_ == PixelTest::MovingBar || picture_.empty()) {
            fillPixelTestPicture(test_, testClock_, kPictureWidth, kPictureHeight, picture_);
            pictureTest_ = test_;
        }
        generated.width = kPictureWidth;
        generated.height = kPictureHeight;
        generated.rgba = picture_.data();
        generated.bottomUp = false;
        source = &generated;
    } else if (test_ == PixelTest::Off && haveSource_) {
        source = &source_;
    }
    const double begin = steadySeconds();
    PixelFrameStats frame;
    composePixels(config_, plan_, source, test_, testClock_, channels_, &dots_, frame);
    const double micros = (steadySeconds() - begin) * 1e6;
    stats_.composeMicros = micros;
    stats_.composeMicrosMax = std::max(stats_.composeMicrosMax, micros);
    stats_.composeMicrosAverage = stats_.frames == 0 ? micros : stats_.composeMicrosAverage * 0.95 + micros * 0.05;
    stats_.powerScale = frame.powerScale;
    stats_.level = frame.level;
    stats_.peak = frame.peak;
    stats_.lit = frame.lit;
    ++stats_.frames;
}

void PixelOutput::sendFrame(double now) {
    if (test_ == PixelTest::Off && haveSource_ && sourceTime_ > 0.0) {
        stats_.latencyMs = std::max(0.0, (now - sourceTime_) * 1000.0);
        stats_.latencyMsMax = std::max(stats_.latencyMsMax, stats_.latencyMs);
    } else {
        stats_.latencyMs = 0.0;
    }
    for (size_t ui = 0; ui < plan_.universes.size(); ++ui) {
        const std::uint8_t* data = channels_.data() + ui * kPixelChannels;
        std::uint8_t* previous = last_.data() + ui * kPixelChannels;
        const bool changed = std::memcmp(previous, data, kPixelChannels) != 0;
        const bool due = now - lastSend_[ui] >= kRefreshSeconds;
        if (sentOnce_[ui] && !changed && !due) {
            ++stats_.skipped;
            continue;
        }
        const int universe = plan_.universes[ui];
        const std::vector<std::uint8_t> packet = artnetDmxPacket(universe, static_cast<std::uint8_t>(nextSequence(universe)), data, kPixelChannels);
        if (socket_.send(packet.data(), static_cast<int>(packet.size()))) {
            ++stats_.packets;
            stats_.bytes += packet.size();
            std::memcpy(previous, data, kPixelChannels);
            lastSend_[ui] = now;
            sentOnce_[ui] = true;
            everSent_ = true;
        } else {
            ++stats_.failedSends;
        }
    }
}

void PixelOutput::update(double dt, double now) {
    if (mode_ == PixelMode::Off || plan_.pixels.empty()) {
        return;
    }
    dt = std::clamp(dt, 0.0, 0.5);
    testClock_ += dt;
    accumulator_ += dt;
    const double interval = 1.0 / static_cast<double>(std::max(stats_.effectiveRate, 1));
    if (accumulator_ < interval) {
        return;
    }
    accumulator_ -= interval;
    if (accumulator_ >= interval) {
        accumulator_ = 0.0;
    }
    compose();
    if (mode_ == PixelMode::Live) {
        const bool picture = test_ != PixelTest::Off || !waitForPicture_;
        if (sending() && picture) {
            sendFrame(now);
        }
    } else {
        stats_.offlinePackets += static_cast<unsigned long long>(plan_.universes.size());
    }
}

void PixelOutput::stop() {
    if (mode_ == PixelMode::Live) {
        blackout();
    }
    socket_.close();
    socketHost_.clear();
    socketPort_ = 0;
}

}
