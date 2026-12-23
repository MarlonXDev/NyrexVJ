#pragma once

#include "audio/clip_audio_dsp.hpp"
#include "audio/clip_audio_types.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

struct AudioFileInfo {
    double duration = 0.0;
    int sampleRate = 0;
    int channels = 0;
    std::string codec;
};

constexpr int kMinSourceRate = 8000;
constexpr int kMaxSourceRate = 192000;

class NativeAudioReader {
public:
    virtual ~NativeAudioReader() = default;
    virtual bool ok() const = 0;
    virtual const std::string& error() const = 0;
    virtual const AudioFileInfo& info() const = 0;
    virtual bool seek(double seconds) = 0;
    virtual size_t read(float* stereo, size_t frames) = 0;
    virtual bool atEnd() const = 0;
};

class AudioFileSource {
public:
    explicit AudioFileSource(std::unique_ptr<NativeAudioReader> reader);

    bool ok() const { return reader_ && reader_->ok(); }
    const std::string& error() const { return reader_->error(); }
    const AudioFileInfo& info() const { return reader_->info(); }
    double duration() const { return reader_->info().duration; }
    bool seek(double seconds);
    size_t read(float* stereo, size_t frames);
    double position() const { return origin_ + static_cast<double>(delivered_) / static_cast<double>(kClipAudioRate); }
    bool atEnd() const { return finished_; }

private:
    bool refill(size_t wanted);

    std::unique_ptr<NativeAudioReader> reader_;
    StreamResampler resampler_;
    std::vector<float> scratch_;
    double origin_ = 0.0;
    unsigned long long delivered_ = 0;
    unsigned long long nativeRead_ = 0;
    double startOffset_ = 0.0;
    unsigned long long limit_ = 0;
    bool drained_ = false;
    bool finished_ = false;
};

class ToneReader : public NativeAudioReader {
public:
    ToneReader(int sampleRate, double frequency, double seconds, float amplitude = 0.5f);

    bool ok() const override { return true; }
    const std::string& error() const override { return error_; }
    const AudioFileInfo& info() const override { return info_; }
    bool seek(double seconds) override;
    size_t read(float* stereo, size_t frames) override;
    bool atEnd() const override { return cursor_ >= total_; }

private:
    AudioFileInfo info_;
    std::string error_;
    double frequency_ = 440.0;
    float amplitude_ = 0.5f;
    unsigned long long cursor_ = 0;
    unsigned long long total_ = 0;
};

class WavReader : public NativeAudioReader {
public:
    explicit WavReader(const std::string& pathUtf8);

    bool ok() const override { return ok_; }
    const std::string& error() const override { return error_; }
    const AudioFileInfo& info() const override { return info_; }
    bool seek(double seconds) override;
    size_t read(float* stereo, size_t frames) override;
    bool atEnd() const override { return cursor_ >= samples_.size(); }

private:
    AudioFileInfo info_;
    std::string error_;
    bool ok_ = false;
    std::vector<float> samples_;
    std::vector<float> side_;
    size_t cursor_ = 0;
};

std::unique_ptr<NativeAudioReader> openNativeAudio(const std::string& pathUtf8, std::string& error);
std::unique_ptr<AudioFileSource> openAudioSource(const std::string& pathUtf8, std::string& error);
bool probeAudioFile(const std::string& pathUtf8, AudioFileInfo& info, std::string& error);
bool audioDecodingAvailable();
bool isAudioFileName(const std::string& pathUtf8);

}
