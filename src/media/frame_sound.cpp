#include "media/frame_sound.hpp"

#ifdef NYREXVJ_HAVE_FFMPEG

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nvj {

namespace {

template <class T, class F>
void gather(const AVFrame& frame, int channels, bool planar, F convert, std::vector<float>& channelsOut) {
    const int n = frame.nb_samples;
    for (int ch = 0; ch < channels; ++ch) {
        float* out = channelsOut.data() + static_cast<size_t>(ch) * static_cast<size_t>(n);
        if (planar) {
            const T* in = reinterpret_cast<const T*>(frame.extended_data[ch]);
            for (int i = 0; i < n; ++i) {
                out[i] = convert(in[i]);
            }
        } else {
            const T* in = reinterpret_cast<const T*>(frame.extended_data[0]);
            for (int i = 0; i < n; ++i) {
                out[i] = convert(in[static_cast<size_t>(i) * static_cast<size_t>(channels) + static_cast<size_t>(ch)]);
            }
        }
    }
}

}

bool stereoFromFrame(const AVFrame& frame, std::vector<float>& planes, std::vector<float>& stereo) {
    const int n = frame.nb_samples;
    const int channels = std::min(frame.ch_layout.nb_channels, 64);
    if (n <= 0 || channels < 1 || frame.extended_data == nullptr) {
        return false;
    }
    planes.assign(static_cast<size_t>(n) * static_cast<size_t>(channels), 0.0f);
    const int format = frame.format;
    switch (format) {
    case AV_SAMPLE_FMT_U8:
    case AV_SAMPLE_FMT_U8P:
        gather<uint8_t>(frame, channels, format == AV_SAMPLE_FMT_U8P, [](uint8_t v) { return (static_cast<float>(v) - 128.0f) / 128.0f; }, planes);
        break;
    case AV_SAMPLE_FMT_S16:
    case AV_SAMPLE_FMT_S16P:
        gather<int16_t>(frame, channels, format == AV_SAMPLE_FMT_S16P, [](int16_t v) { return static_cast<float>(v) / 32768.0f; }, planes);
        break;
    case AV_SAMPLE_FMT_S32:
    case AV_SAMPLE_FMT_S32P:
        gather<int32_t>(frame, channels, format == AV_SAMPLE_FMT_S32P, [](int32_t v) { return static_cast<float>(static_cast<double>(v) / 2147483648.0); }, planes);
        break;
    case AV_SAMPLE_FMT_S64:
    case AV_SAMPLE_FMT_S64P:
        gather<int64_t>(frame, channels, format == AV_SAMPLE_FMT_S64P, [](int64_t v) { return static_cast<float>(static_cast<double>(v) / 9223372036854775808.0); }, planes);
        break;
    case AV_SAMPLE_FMT_FLT:
    case AV_SAMPLE_FMT_FLTP:
        gather<float>(frame, channels, format == AV_SAMPLE_FMT_FLTP, [](float v) { return v; }, planes);
        break;
    case AV_SAMPLE_FMT_DBL:
    case AV_SAMPLE_FMT_DBLP:
        gather<double>(frame, channels, format == AV_SAMPLE_FMT_DBLP, [](double v) { return static_cast<float>(v); }, planes);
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

}

#endif
