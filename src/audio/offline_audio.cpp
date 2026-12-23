#include "audio/offline_audio.hpp"

#include "core/offline_render.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace nvj {

namespace {

uint32_t le32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

uint16_t le16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

float readSample(const uint8_t* p, int bits, bool isFloat) {
    if (isFloat) {
        if (bits == 32) {
            float value = 0.0f;
            std::memcpy(&value, p, 4);
            return std::isfinite(value) ? std::clamp(value, -1.0f, 1.0f) : 0.0f;
        }
        double value = 0.0;
        std::memcpy(&value, p, 8);
        return std::isfinite(value) ? static_cast<float>(std::clamp(value, -1.0, 1.0)) : 0.0f;
    }
    switch (bits) {
    case 8:
        return (static_cast<float>(p[0]) - 128.0f) / 128.0f;
    case 16:
        return static_cast<float>(static_cast<int16_t>(le16(p))) / 32768.0f;
    case 24: {
        int32_t value = static_cast<int32_t>(p[0]) | (static_cast<int32_t>(p[1]) << 8) | (static_cast<int32_t>(p[2]) << 16);
        if (value & 0x800000) {
            value |= static_cast<int32_t>(0xFF000000u);
        }
        return static_cast<float>(value) / 8388608.0f;
    }
    default:
        return static_cast<float>(static_cast<int32_t>(le32(p))) / 2147483648.0f;
    }
}

}

bool parseWav(const uint8_t* data, size_t size, WavData& out, std::string& error) {
    out = WavData{};
    if (data == nullptr || size < 44 || std::memcmp(data, "RIFF", 4) != 0 || std::memcmp(data + 8, "WAVE", 4) != 0) {
        error = "This is not a WAV file";
        return false;
    }
    size_t at = 12;
    bool haveFormat = false;
    bool isFloat = false;
    int channels = 0;
    int bits = 0;
    int rate = 0;
    const uint8_t* payload = nullptr;
    size_t payloadSize = 0;
    while (at + 8 <= size) {
        const uint8_t* header = data + at;
        const size_t length = le32(header + 4);
        const size_t body = at + 8;
        const size_t available = size - body;
        const size_t used = std::min(length, available);
        if (std::memcmp(header, "fmt ", 4) == 0) {
            if (used < 16) {
                error = "The WAV file has a damaged format block";
                return false;
            }
            unsigned format = le16(data + body);
            channels = le16(data + body + 2);
            rate = static_cast<int>(le32(data + body + 4));
            bits = le16(data + body + 14);
            if (format == 0xFFFE && used >= 26) {
                format = le16(data + body + 24);
            }
            if (format != 1 && format != 3) {
                error = "Only uncompressed PCM and float WAV files are supported";
                return false;
            }
            isFloat = format == 3;
            haveFormat = true;
        } else if (std::memcmp(header, "data", 4) == 0) {
            payload = data + body;
            payloadSize = used;
            break;
        }
        const size_t advance = length + (length & 1u);
        if (advance > available) {
            break;
        }
        at = body + advance;
    }
    if (!haveFormat || payload == nullptr) {
        error = "The WAV file has no format block or no sound";
        return false;
    }
    if (channels < 1 || channels > 16) {
        error = "The WAV file has an unsupported number of channels";
        return false;
    }
    if (rate < kMinWavRate || rate > kMaxWavRate) {
        error = "The WAV file has an unsupported sample rate";
        return false;
    }
    const bool bitsOk = isFloat ? (bits == 32 || bits == 64) : (bits == 8 || bits == 16 || bits == 24 || bits == 32);
    if (!bitsOk) {
        error = "The WAV file has an unsupported sample size";
        return false;
    }
    const size_t bytesPerSample = static_cast<size_t>(bits / 8);
    const size_t frameBytes = bytesPerSample * static_cast<size_t>(channels);
    const size_t frames = payloadSize / frameBytes;
    if (frames == 0) {
        error = "The WAV file has no sound";
        return false;
    }
    out.sampleRate = rate;
    out.channels = channels;
    out.bits = bits;
    out.mono.resize(frames);
    out.side.resize(channels > 1 ? frames : 0);
    for (size_t i = 0; i < frames; ++i) {
        float sum = 0.0f;
        const uint8_t* frame = payload + i * frameBytes;
        float first = 0.0f;
        float second = 0.0f;
        for (int c = 0; c < channels; ++c) {
            const float value = readSample(frame + static_cast<size_t>(c) * bytesPerSample, bits, isFloat);
            first = c == 0 ? value : first;
            second = c == 1 ? value : second;
            sum += value;
        }
        out.mono[i] = sum / static_cast<float>(channels);
        if (channels > 1) {
            out.side[i] = (first - second) * 0.5f;
        }
    }
    return true;
}

bool loadWav(const std::string& pathUtf8, WavData& out, std::string& error) {
    out = WavData{};
    std::error_code code;
    const std::filesystem::path path = std::filesystem::u8path(pathUtf8);
    const auto bytes = std::filesystem::file_size(path, code);
    if (code) {
        error = "The audio file cannot be opened";
        return false;
    }
    if (bytes > kMaxWavBytes) {
        error = "The audio file is larger than 400 MB";
        return false;
    }
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = "The audio file cannot be opened";
        return false;
    }
    std::vector<uint8_t> content(static_cast<size_t>(bytes));
    file.read(reinterpret_cast<char*>(content.data()), static_cast<std::streamsize>(content.size()));
    if (static_cast<size_t>(file.gcount()) != content.size()) {
        error = "The audio file could not be read to the end";
        return false;
    }
    return parseWav(content.data(), content.size(), out, error);
}

void OfflineAudio::begin(const WavData* source, int fps, double startSeconds) {
    source_ = source;
    fps_ = std::max(fps, 1);
    rate_ = source != nullptr && source->sampleRate > 0 ? source->sampleRate : 48000;
    origin_ = static_cast<int64_t>(std::llround(std::max(startSeconds, 0.0) * static_cast<double>(rate_)));
    exhausted_ = false;
    chunk_.clear();
    stereo_.clear();
    analyzer_ = AudioAnalyzer();
    analyzer_.configure(rate_);
    analyzer_.setActive(true);
}

void OfflineAudio::step(int64_t frame) {
    const int64_t from = offline::audioSamplesUpTo(frame, fps_, rate_);
    const int64_t to = offline::audioSamplesUpTo(frame + 1, fps_, rate_);
    const size_t count = static_cast<size_t>(std::max<int64_t>(to - from, 0));
    chunk_.assign(count, 0.0f);
    stereo_.assign(count * 2, 0.0f);
    if (source_ != nullptr) {
        const int64_t total = static_cast<int64_t>(source_->mono.size());
        for (size_t i = 0; i < count; ++i) {
            const int64_t position = origin_ + from + static_cast<int64_t>(i);
            if (position >= 0 && position < total) {
                const size_t at = static_cast<size_t>(position);
                const float side = at < source_->side.size() ? source_->side[at] : 0.0f;
                chunk_[i] = source_->mono[at];
                stereo_[2 * i] = chunk_[i] + side;
                stereo_[2 * i + 1] = chunk_[i] - side;
            }
        }
        exhausted_ = origin_ + to >= total;
    }
    analyzer_.push(chunk_.data(), chunk_.size());
    analyzer_.advance(offline::frameStep(fps_));
    analyzer_.setActive(true);
}

}
