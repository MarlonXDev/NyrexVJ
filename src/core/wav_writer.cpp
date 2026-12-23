#include "core/wav_writer.hpp"

#include <algorithm>
#include <cmath>
#include <system_error>
#include <vector>

namespace nvj {

namespace {

constexpr std::uint64_t kHeaderBytes = 44;
constexpr std::uint64_t kFrameBytes = 4;
constexpr std::uint64_t kHeaderEverySeconds = 5;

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

bool WavWriter::start(const std::string& pathUtf8, std::string& error, std::uint64_t maxBytes) {
    stop();
    std::lock_guard<std::mutex> lock(mutex_);
    path_ = pathUtf8;
    maxBytes_ = std::min(maxBytes, kMaxSoundFileBytes);
    rate_ = 0;
    part_ = 1;
    finishedSeconds_ = 0.0;
    failed_.store(false);
    if (!openPart()) {
        error = "The sound file could not be created";
        return false;
    }
    recording_.store(true);
    return true;
}

std::filesystem::path WavWriter::partPath() const {
    std::filesystem::path file = std::filesystem::u8path(path_);
    if (part_ > 1) {
        const std::filesystem::path extension = file.extension();
        file.replace_extension();
        file += " (" + std::to_string(part_) + ")";
        file += extension;
    }
    return file;
}

bool WavWriter::openPart() {
    dataBytes_ = 0;
    file_.clear();
    file_.open(partPath(), std::ios::in | std::ios::out | std::ios::binary | std::ios::trunc);
    writeHeader();
    return file_.is_open();
}

void WavWriter::closePart() {
    if (file_) {
        writeHeader();
    }
    const bool whole = static_cast<bool>(file_);
    file_.close();
    if (!whole || !file_) {
        std::error_code problem;
        const std::uint64_t size = std::filesystem::file_size(partPath(), problem);
        if (!problem && size >= kHeaderBytes) {
            dataBytes_ = std::min(dataBytes_, (size - kHeaderBytes) / kFrameBytes * kFrameBytes);
            file_.clear();
            file_.open(partPath(), std::ios::in | std::ios::out | std::ios::binary);
            writeHeader();
            file_.close();
        }
    }
    file_.clear();
    finishedSeconds_ += partSeconds();
    dataBytes_ = 0;
}

void WavWriter::giveUp() {
    if (file_.is_open()) {
        closePart();
    }
    recording_.store(false);
    failed_.store(true);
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
    headerBytes_ = dataBytes_;
}

void WavWriter::stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_.is_open()) {
        closePart();
    }
    recording_.store(false);
}

double WavWriter::partSeconds() const {
    return rate_ > 0 ? static_cast<double>(dataBytes_ / kFrameBytes) / static_cast<double>(rate_) : 0.0;
}

double WavWriter::seconds() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return finishedSeconds_ + partSeconds();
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
    if (dataBytes_ > 0 && dataBytes_ + frames * kFrameBytes > maxBytes_) {
        closePart();
        ++part_;
        if (!openPart()) {
            giveUp();
            return;
        }
    }
    pcm_.resize(frames * 2);
    for (size_t i = 0; i < pcm_.size(); ++i) {
        const float value = std::isfinite(stereo[i]) ? std::clamp(stereo[i], -1.0f, 1.0f) : 0.0f;
        pcm_[i] = static_cast<std::int16_t>(std::lround(value * 32767.0f));
    }
    file_.write(reinterpret_cast<const char*>(pcm_.data()), static_cast<std::streamsize>(pcm_.size() * sizeof(std::int16_t)));
    if (!file_) {
        giveUp();
        return;
    }
    dataBytes_ += pcm_.size() * sizeof(std::int16_t);
    if (dataBytes_ - headerBytes_ >= static_cast<std::uint64_t>(rate_) * kFrameBytes * kHeaderEverySeconds) {
        writeHeader();
    }
}

}
