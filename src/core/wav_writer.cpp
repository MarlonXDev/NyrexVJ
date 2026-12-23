#include "core/wav_writer.hpp"

#include <filesystem>

#include <algorithm>
#include <cmath>
#include <vector>

namespace nvj {

namespace {

void put16(unsigned char* at, std::uint16_t value) {
    at[0] = static_cast<unsigned char>(value & 0xff);
    at[1] = static_cast<unsigned char>((value >> 8) & 0xff);
}

void put32(unsigned char* at, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        at[i] = static_cast<unsigned char>((value >> (8 * i)) & 0xff);
    }
}

}

WavWriter::~WavWriter() {
    stop();
}

bool WavWriter::start(const std::string& pathUtf8, std::string& error) {
    stop();
    std::lock_guard<std::mutex> lock(mutex_);
    file_.open(std::filesystem::u8path(pathUtf8), std::ios::in | std::ios::out | std::ios::binary | std::ios::trunc);
    if (!file_.is_open()) {
        error = "The sound file could not be created";
        return false;
    }
    path_ = pathUtf8;
    dataBytes_ = 0;
    rate_ = 0;
    writeHeader();
    recording_.store(true);
    return true;
}

void WavWriter::writeHeader() {
    if (!file_.is_open()) {
        return;
    }
    unsigned char header[44] = {};
    const std::uint32_t rate = static_cast<std::uint32_t>(rate_ > 0 ? rate_ : 48000);
    std::copy_n("RIFF", 4, header);
    put32(header + 4, static_cast<std::uint32_t>(36 + dataBytes_));
    std::copy_n("WAVEfmt ", 8, header + 8);
    put32(header + 16, 16);
    put16(header + 20, 1);
    put16(header + 22, 2);
    put32(header + 24, rate);
    put32(header + 28, rate * 4);
    put16(header + 32, 4);
    put16(header + 34, 16);
    std::copy_n("data", 4, header + 36);
    put32(header + 40, static_cast<std::uint32_t>(dataBytes_));
    file_.seekp(0, std::ios::beg);
    file_.write(reinterpret_cast<const char*>(header), sizeof(header));
    file_.seekp(0, std::ios::end);
}

void WavWriter::stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!file_.is_open()) {
        recording_.store(false);
        return;
    }
    writeHeader();
    file_.close();
    recording_.store(false);
}

double WavWriter::seconds() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return rate_ > 0 ? static_cast<double>(dataBytes_) / 4.0 / static_cast<double>(rate_) : 0.0;
}

void WavWriter::pushStereo(const float* stereo, size_t frames, int sampleRate) {
    if (!recording_.load() || stereo == nullptr || frames == 0 || sampleRate <= 0) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (!file_.is_open()) {
        return;
    }
    if (rate_ == 0) {
        rate_ = sampleRate;
        writeHeader();
    }
    if (sampleRate != rate_) {
        convertStereo(resampler_, stereo, frames, sampleRate, rate_, converted_);
        stereo = converted_.data();
        frames = converted_.size() / 2;
    }
    if (dataBytes_ + frames * 4 > kMaxSoundFileBytes) {
        return;
    }
    pcm_.resize(frames * 2);
    for (size_t i = 0; i < pcm_.size(); ++i) {
        const float value = std::isfinite(stereo[i]) ? std::clamp(stereo[i], -1.0f, 1.0f) : 0.0f;
        pcm_[i] = static_cast<std::int16_t>(std::lround(value * 32767.0f));
    }
    file_.write(reinterpret_cast<const char*>(pcm_.data()), static_cast<std::streamsize>(pcm_.size() * sizeof(std::int16_t)));
    if (file_) {
        dataBytes_ += pcm_.size() * sizeof(std::int16_t);
    }
}

}
