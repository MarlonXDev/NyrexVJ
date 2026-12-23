#include "audio/clip_audio_source.hpp"

#include "audio/offline_audio.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstring>

#ifdef NYREXVJ_HAVE_FFMPEG
#include "media/ffmpeg_api.hpp"
#endif

namespace nvj {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr size_t kReadBlock = 4096;
constexpr size_t kFlushPad = 256;

std::string lowerExtension(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
        return std::string();
    }
    std::string ext = path.substr(dot);
    for (char& c : ext) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return ext;
}

}

AudioFileSource::AudioFileSource(std::unique_ptr<NativeAudioReader> reader) : reader_(std::move(reader)) {
    scratch_.assign(kReadBlock * 2, 0.0f);
    if (reader_ && reader_->ok()) {
        resampler_.configure(reader_->info().sampleRate, kClipAudioRate);
    }
}

bool AudioFileSource::seek(double seconds) {
    if (!ok()) {
        return false;
    }
    if (!std::isfinite(seconds) || seconds < 0.0) {
        seconds = 0.0;
    }
    const int nativeRate = std::max(reader_->info().sampleRate, 1);
    const size_t history = resampler_.historyFrames();
    const double margin = history == 0 ? 0.0 : static_cast<double>(history + 2) / static_cast<double>(nativeRate);
    const double from = std::max(0.0, seconds - margin);
    if (!reader_->seek(from)) {
        return false;
    }
    startOffset_ = (seconds - from) * static_cast<double>(nativeRate);
    resampler_.reset(startOffset_);
    origin_ = seconds;
    delivered_ = 0;
    nativeRead_ = 0;
    limit_ = 0;
    drained_ = false;
    finished_ = false;
    return true;
}

bool AudioFileSource::refill(size_t) {
    const size_t got = reader_->read(scratch_.data(), kReadBlock);
    if (got > 0) {
        resampler_.push(scratch_.data(), got);
        nativeRead_ += got;
        return true;
    }
    const double usable = std::max(0.0, static_cast<double>(nativeRead_) - startOffset_);
    limit_ = static_cast<unsigned long long>(std::llround(usable * static_cast<double>(kClipAudioRate) / static_cast<double>(reader_->info().sampleRate)));
    std::fill(scratch_.begin(), scratch_.begin() + static_cast<std::ptrdiff_t>(kFlushPad * 2), 0.0f);
    resampler_.push(scratch_.data(), kFlushPad);
    drained_ = true;
    return false;
}

size_t AudioFileSource::read(float* stereo, size_t frames) {
    if (!ok() || finished_) {
        return 0;
    }
    size_t got = 0;
    while (got < frames) {
        const size_t n = resampler_.pull(stereo + got * 2, frames - got);
        got += n;
        if (got >= frames) {
            break;
        }
        if (drained_) {
            break;
        }
        refill(frames - got);
    }
    if (drained_ && delivered_ + got >= limit_) {
        got = limit_ > delivered_ ? static_cast<size_t>(limit_ - delivered_) : 0;
        finished_ = true;
    }
    delivered_ += got;
    if (got < frames && drained_) {
        finished_ = true;
    }
    return got;
}

ToneReader::ToneReader(int sampleRate, double frequency, double seconds, float amplitude) : frequency_(frequency), amplitude_(amplitude) {
    info_.sampleRate = std::clamp(sampleRate, kMinSourceRate, kMaxSourceRate);
    info_.channels = 2;
    info_.codec = "tone";
    info_.duration = std::max(seconds, 0.0);
    total_ = static_cast<unsigned long long>(std::llround(info_.duration * static_cast<double>(info_.sampleRate)));
}

bool ToneReader::seek(double seconds) {
    const double clamped = std::clamp(seconds, 0.0, info_.duration);
    cursor_ = static_cast<unsigned long long>(std::llround(clamped * static_cast<double>(info_.sampleRate)));
    return true;
}

size_t ToneReader::read(float* stereo, size_t frames) {
    const unsigned long long left = total_ > cursor_ ? total_ - cursor_ : 0;
    const size_t count = static_cast<size_t>(std::min<unsigned long long>(left, frames));
    const double w = 2.0 * kPi * frequency_ / static_cast<double>(info_.sampleRate);
    for (size_t i = 0; i < count; ++i) {
        const float v = amplitude_ * static_cast<float>(std::sin(w * static_cast<double>(cursor_ + i)));
        stereo[2 * i] = v;
        stereo[2 * i + 1] = v;
    }
    cursor_ += count;
    return count;
}

WavReader::WavReader(const std::string& pathUtf8) {
    WavData wav;
    if (!loadWav(pathUtf8, wav, error_)) {
        return;
    }
    if (wav.sampleRate < kMinSourceRate || wav.sampleRate > kMaxSourceRate || wav.mono.empty()) {
        error_ = "the sound file has an unsupported sample rate or no samples";
        return;
    }
    info_.sampleRate = wav.sampleRate;
    info_.channels = wav.side.empty() ? 1 : 2;
    info_.codec = "pcm";
    info_.duration = wav.seconds();
    samples_ = std::move(wav.mono);
    side_ = std::move(wav.side);
    ok_ = true;
}

bool WavReader::seek(double seconds) {
    const double clamped = std::clamp(seconds, 0.0, info_.duration);
    cursor_ = std::min(samples_.size(), static_cast<size_t>(std::llround(clamped * static_cast<double>(info_.sampleRate))));
    return true;
}

size_t WavReader::read(float* stereo, size_t frames) {
    const size_t count = std::min(frames, samples_.size() - cursor_);
    for (size_t i = 0; i < count; ++i) {
        const float v = samples_[cursor_ + i];
        const float side = side_.empty() ? 0.0f : side_[cursor_ + i];
        stereo[2 * i] = v + side;
        stereo[2 * i + 1] = v - side;
    }
    cursor_ += count;
    return count;
}

#ifdef NYREXVJ_HAVE_FFMPEG

namespace {

class FfmpegReader : public NativeAudioReader {
public:
    explicit FfmpegReader(const std::string& path) : path_(path) {
        open();
    }

    ~FfmpegReader() override {
        closeAll();
    }

    bool ok() const override { return ok_; }
    const std::string& error() const override { return error_; }
    const AudioFileInfo& info() const override { return info_; }

    bool seek(double seconds) override {
        if (!ok_) {
            return false;
        }
        seconds = std::max(seconds, 0.0);
        const int64_t target = static_cast<int64_t>((seconds + startTime_) / timeBase_);
        const int result = api_->av_seek_frame(format_, stream_, target, AVSEEK_FLAG_BACKWARD);
        if (result < 0) {
            closeAll();
            open();
            if (!ok_) {
                return false;
            }
        } else {
            api_->avcodec_flush_buffers(codec_);
        }
        pending_.clear();
        offset_ = 0;
        eof_ = false;
        flushed_ = false;
        skipUntil_ = seconds;
        cursorTime_ = seconds;
        return true;
    }

    size_t read(float* stereo, size_t frames) override {
        if (!ok_) {
            return 0;
        }
        while (available() < frames && decodeMore()) {
        }
        const size_t count = std::min(frames, available());
        std::memcpy(stereo, pending_.data() + offset_ * 2, count * 2 * sizeof(float));
        offset_ += count;
        if (offset_ > 65536) {
            pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(offset_ * 2));
            offset_ = 0;
        }
        return count;
    }

    bool atEnd() const override { return eof_ && available() == 0; }

private:
    size_t available() const { return pending_.size() / 2 - offset_; }

    void fail(const std::string& message) {
        error_ = message;
        closeAll();
        ok_ = false;
    }

    void closeAll() {
        if (api_ == nullptr) {
            return;
        }
        if (frame_ != nullptr) {
            api_->av_frame_free(&frame_);
        }
        if (packet_ != nullptr) {
            api_->av_packet_free(&packet_);
        }
        if (codec_ != nullptr) {
            api_->avcodec_free_context(&codec_);
        }
        if (format_ != nullptr) {
            api_->avformat_close_input(&format_);
        }
        stream_ = -1;
    }

    void open() {
        ok_ = false;
        error_.clear();
        std::string problem;
        api_ = ffmpegApi(problem);
        if (api_ == nullptr) {
            error_ = "FFmpeg is not available";
            return;
        }
        if (api_->avformat_open_input(&format_, path_.c_str(), nullptr, nullptr) < 0) {
            error_ = "the sound file cannot be opened";
            return;
        }
        if (api_->avformat_find_stream_info(format_, nullptr) < 0) {
            fail("the sound file has no readable streams");
            return;
        }
        stream_ = api_->av_find_best_stream(format_, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        if (stream_ < 0) {
            fail("the file contains no sound");
            return;
        }
        AVStream* stream = format_->streams[stream_];
        const AVCodec* decoder = api_->avcodec_find_decoder(stream->codecpar->codec_id);
        if (decoder == nullptr) {
            fail(std::string("this FFmpeg has no decoder for ") + api_->avcodec_get_name(stream->codecpar->codec_id));
            return;
        }
        codec_ = api_->avcodec_alloc_context3(decoder);
        if (codec_ == nullptr || api_->avcodec_parameters_to_context(codec_, stream->codecpar) < 0 || api_->avcodec_open2(codec_, decoder, nullptr) < 0) {
            fail("the sound decoder could not be started");
            return;
        }
        timeBase_ = stream->time_base.den > 0 ? static_cast<double>(stream->time_base.num) / static_cast<double>(stream->time_base.den) : 0.0;
        if (timeBase_ <= 0.0) {
            fail("the sound has no usable clock");
            return;
        }
        startTime_ = stream->start_time != AV_NOPTS_VALUE ? static_cast<double>(stream->start_time) * timeBase_ : 0.0;
        const int rate = codec_->sample_rate;
        const int channels = codec_->ch_layout.nb_channels;
        if (rate < kMinSourceRate || rate > kMaxSourceRate) {
            fail("the sample rate of this sound is not supported");
            return;
        }
        if (channels < 1 || channels > 64) {
            fail("the channel layout of this sound is not supported");
            return;
        }
        double length = 0.0;
        if (stream->duration != AV_NOPTS_VALUE && stream->duration > 0) {
            length = static_cast<double>(stream->duration) * timeBase_;
        } else if (format_->duration != AV_NOPTS_VALUE && format_->duration > 0) {
            length = static_cast<double>(format_->duration) / static_cast<double>(AV_TIME_BASE);
        }
        info_.duration = length;
        info_.sampleRate = rate;
        info_.channels = channels;
        info_.codec = api_->avcodec_get_name(stream->codecpar->codec_id);
        packet_ = api_->av_packet_alloc();
        frame_ = api_->av_frame_alloc();
        if (packet_ == nullptr || frame_ == nullptr) {
            fail("out of memory");
            return;
        }
        ok_ = true;
    }

    bool decodeMore() {
        if (eof_) {
            return false;
        }
        for (;;) {
            const int received = api_->avcodec_receive_frame(codec_, frame_);
            if (received == 0) {
                handleFrame();
                api_->av_frame_unref(frame_);
                return true;
            }
            if (received != AVERROR(EAGAIN)) {
                eof_ = true;
                return false;
            }
            const int read = api_->av_read_frame(format_, packet_);
            if (read < 0) {
                if (flushed_) {
                    eof_ = true;
                    return false;
                }
                api_->avcodec_send_packet(codec_, nullptr);
                flushed_ = true;
                continue;
            }
            if (packet_->stream_index == stream_) {
                api_->avcodec_send_packet(codec_, packet_);
            }
            api_->av_packet_unref(packet_);
        }
    }

    template <class T, class F>
    void gather(const AVFrame* f, int channels, bool planar, F convert, std::vector<float>& channelsOut) {
        const int n = f->nb_samples;
        for (int ch = 0; ch < channels; ++ch) {
            float* out = channelsOut.data() + static_cast<size_t>(ch) * static_cast<size_t>(n);
            if (planar) {
                const T* in = reinterpret_cast<const T*>(f->extended_data[ch]);
                for (int i = 0; i < n; ++i) {
                    out[i] = convert(in[i]);
                }
            } else {
                const T* in = reinterpret_cast<const T*>(f->extended_data[0]);
                for (int i = 0; i < n; ++i) {
                    out[i] = convert(in[static_cast<size_t>(i) * static_cast<size_t>(channels) + static_cast<size_t>(ch)]);
                }
            }
        }
    }

    bool convertFrame(const AVFrame* f, std::vector<float>& stereo) {
        const int n = f->nb_samples;
        const int channels = std::min(f->ch_layout.nb_channels, 64);
        if (n <= 0 || channels < 1 || f->extended_data == nullptr) {
            return false;
        }
        std::vector<float>& planes = planes_;
        planes.assign(static_cast<size_t>(n) * static_cast<size_t>(channels), 0.0f);
        const int format = f->format;
        switch (format) {
        case AV_SAMPLE_FMT_U8:
        case AV_SAMPLE_FMT_U8P:
            gather<uint8_t>(f, channels, format == AV_SAMPLE_FMT_U8P, [](uint8_t v) { return (static_cast<float>(v) - 128.0f) / 128.0f; }, planes);
            break;
        case AV_SAMPLE_FMT_S16:
        case AV_SAMPLE_FMT_S16P:
            gather<int16_t>(f, channels, format == AV_SAMPLE_FMT_S16P, [](int16_t v) { return static_cast<float>(v) / 32768.0f; }, planes);
            break;
        case AV_SAMPLE_FMT_S32:
        case AV_SAMPLE_FMT_S32P:
            gather<int32_t>(f, channels, format == AV_SAMPLE_FMT_S32P, [](int32_t v) { return static_cast<float>(static_cast<double>(v) / 2147483648.0); }, planes);
            break;
        case AV_SAMPLE_FMT_S64:
        case AV_SAMPLE_FMT_S64P:
            gather<int64_t>(f, channels, format == AV_SAMPLE_FMT_S64P, [](int64_t v) { return static_cast<float>(static_cast<double>(v) / 9223372036854775808.0); }, planes);
            break;
        case AV_SAMPLE_FMT_FLT:
        case AV_SAMPLE_FMT_FLTP:
            gather<float>(f, channels, format == AV_SAMPLE_FMT_FLTP, [](float v) { return v; }, planes);
            break;
        case AV_SAMPLE_FMT_DBL:
        case AV_SAMPLE_FMT_DBLP:
            gather<double>(f, channels, format == AV_SAMPLE_FMT_DBLP, [](double v) { return static_cast<float>(v); }, planes);
            break;
        default:
            return false;
        }
        stereo.assign(static_cast<size_t>(n) * 2, 0.0f);
        const auto plane = [&](int ch) { return planes.data() + static_cast<size_t>(ch) * static_cast<size_t>(n); };
        if (channels == 1) {
            const float* m = plane(0);
            for (int i = 0; i < n; ++i) {
                stereo[static_cast<size_t>(2 * i)] = m[i];
                stereo[static_cast<size_t>(2 * i + 1)] = m[i];
            }
        } else if (channels == 2) {
            const float* l = plane(0);
            const float* r = plane(1);
            for (int i = 0; i < n; ++i) {
                stereo[static_cast<size_t>(2 * i)] = l[i];
                stereo[static_cast<size_t>(2 * i + 1)] = r[i];
            }
        } else {
            const float side = 0.70710678f;
            float leftWeight = 1.0f;
            float rightWeight = 1.0f;
            const bool hasCentre = channels > 2;
            const bool hasBack = channels > 5;
            const bool hasSide = channels > 7;
            if (hasCentre) {
                leftWeight += side;
                rightWeight += side;
            }
            if (hasBack) {
                leftWeight += side;
                rightWeight += side;
            }
            if (hasSide) {
                leftWeight += side;
                rightWeight += side;
            }
            for (int i = 0; i < n; ++i) {
                float l = plane(0)[i];
                float r = plane(1)[i];
                if (hasCentre) {
                    l += side * plane(2)[i];
                    r += side * plane(2)[i];
                }
                if (hasBack) {
                    l += side * plane(4)[i];
                    r += side * plane(5)[i];
                }
                if (hasSide) {
                    l += side * plane(6)[i];
                    r += side * plane(7)[i];
                }
                stereo[static_cast<size_t>(2 * i)] = l / leftWeight;
                stereo[static_cast<size_t>(2 * i + 1)] = r / rightWeight;
            }
        }
        for (float& v : stereo) {
            if (!std::isfinite(v)) {
                v = 0.0f;
            }
        }
        return true;
    }

    void handleFrame() {
        int64_t pts = frame_->best_effort_timestamp;
        if (pts == AV_NOPTS_VALUE) {
            pts = frame_->pts;
        }
        const double rate = frame_->sample_rate > 0 ? static_cast<double>(frame_->sample_rate) : static_cast<double>(info_.sampleRate);
        const double start = pts != AV_NOPTS_VALUE ? static_cast<double>(pts) * timeBase_ - startTime_ : cursorTime_;
        const double span = static_cast<double>(frame_->nb_samples) / rate;
        cursorTime_ = start + span;
        if (!convertFrame(frame_, converted_)) {
            return;
        }
        size_t skip = 0;
        if (skipUntil_ >= 0.0) {
            if (start + span <= skipUntil_) {
                return;
            }
            if (start < skipUntil_) {
                skip = static_cast<size_t>(std::llround((skipUntil_ - start) * rate));
            }
            skipUntil_ = -1.0;
        }
        const size_t frames = converted_.size() / 2;
        if (skip >= frames) {
            return;
        }
        if (offset_ > 0) {
            pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(offset_ * 2));
            offset_ = 0;
        }
        pending_.insert(pending_.end(), converted_.begin() + static_cast<std::ptrdiff_t>(skip * 2), converted_.end());
    }

    std::string path_;
    const FfmpegApi* api_ = nullptr;
    AVFormatContext* format_ = nullptr;
    AVCodecContext* codec_ = nullptr;
    AVPacket* packet_ = nullptr;
    AVFrame* frame_ = nullptr;
    int stream_ = -1;
    double timeBase_ = 0.0;
    double startTime_ = 0.0;
    double skipUntil_ = -1.0;
    double cursorTime_ = 0.0;
    bool ok_ = false;
    bool eof_ = false;
    bool flushed_ = false;
    std::string error_;
    AudioFileInfo info_;
    std::vector<float> pending_;
    size_t offset_ = 0;
    std::vector<float> planes_;
    std::vector<float> converted_;
};

}

#endif

bool audioDecodingAvailable() {
#ifdef NYREXVJ_HAVE_FFMPEG
    std::string problem;
    return ffmpegApi(problem) != nullptr;
#else
    return false;
#endif
}

bool isAudioFileName(const std::string& pathUtf8) {
    const std::string ext = lowerExtension(pathUtf8);
    return ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".opus" || ext == ".m4a" || ext == ".aac";
}

std::unique_ptr<NativeAudioReader> openNativeAudio(const std::string& pathUtf8, std::string& error) {
#ifdef NYREXVJ_HAVE_FFMPEG
    if (audioDecodingAvailable()) {
        std::unique_ptr<NativeAudioReader> reader = std::make_unique<FfmpegReader>(pathUtf8);
        if (!reader->ok()) {
            error = reader->error();
            return nullptr;
        }
        return reader;
    }
#endif
    if (lowerExtension(pathUtf8) == ".wav") {
        std::unique_ptr<NativeAudioReader> reader = std::make_unique<WavReader>(pathUtf8);
        if (!reader->ok()) {
            error = reader->error();
            return nullptr;
        }
        return reader;
    }
    error = "this build cannot decode this sound format without FFmpeg";
    return nullptr;
}

std::unique_ptr<AudioFileSource> openAudioSource(const std::string& pathUtf8, std::string& error) {
    std::unique_ptr<NativeAudioReader> reader = openNativeAudio(pathUtf8, error);
    if (!reader) {
        return nullptr;
    }
    return std::make_unique<AudioFileSource>(std::move(reader));
}

bool probeAudioFile(const std::string& pathUtf8, AudioFileInfo& info, std::string& error) {
    std::unique_ptr<NativeAudioReader> reader = openNativeAudio(pathUtf8, error);
    if (!reader) {
        return false;
    }
    info = reader->info();
    return true;
}

}
