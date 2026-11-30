#include "core/linear_compose.hpp"

#include "core/composition.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nvj {

const char* linearToneName(LinearTone tone) {
    switch (tone) {
    case LinearTone::Shoulder:
        return "shoulder";
    case LinearTone::Filmic:
        return "filmic";
    default:
        return "clip";
    }
}

const char* linearToneLabel(LinearTone tone) {
    switch (tone) {
    case LinearTone::Shoulder:
        return "Soft shoulder";
    case LinearTone::Filmic:
        return "Filmic";
    default:
        return "Clip";
    }
}

LinearTone linearToneFromName(const std::string& name, LinearTone fallback) {
    for (LinearTone tone : {LinearTone::Clip, LinearTone::Shoulder, LinearTone::Filmic}) {
        if (name == linearToneName(tone)) {
            return tone;
        }
    }
    return fallback;
}

LinearCompose sanitized(LinearCompose settings) {
    if (!(settings.peak >= kLinearPeakMin)) {
        settings.peak = settings.peak != settings.peak ? kLinearPeakDefault : kLinearPeakMin;
    }
    settings.peak = std::min(settings.peak, kLinearPeakMax);
    return settings;
}

double decodeExtended(double encoded) {
    if (!(encoded > 0.0)) {
        return 0.0;
    }
    return encoded <= 0.04045 ? encoded / 12.92 : std::pow((encoded + 0.055) / 1.055, 2.4);
}

Color3 encodeForOutput(const Color3& linear, LinearTone tone, double peak) {
    Color3 mapped{std::max(linear[0], 0.0), std::max(linear[1], 0.0), std::max(linear[2], 0.0)};
    if (tone == LinearTone::Clip) {
        for (double& channel : mapped) {
            channel = std::min(channel, 1.0);
        }
    } else {
        const Color3 luma = lumaCoefficients(Primaries::Rec709);
        const double y = mapped[0] * luma[0] + mapped[1] * luma[1] + mapped[2] * luma[2];
        if (!(y > 0.0)) {
            return {0.0, 0.0, 0.0};
        }
        const double target = toneMap(tone == LinearTone::Filmic ? ToneMapper::Filmic : ToneMapper::Shoulder, y, peak);
        const double scale = target / y;
        for (double& channel : mapped) {
            channel *= scale;
        }
        const double highest = std::max(mapped[0], std::max(mapped[1], mapped[2]));
        if (highest > 1.0) {
            for (double& channel : mapped) {
                channel /= highest;
            }
        }
    }
    return {linearToSdr(Transfer::Srgb, mapped[0]), linearToSdr(Transfer::Srgb, mapped[1]), linearToSdr(Transfer::Srgb, mapped[2])};
}

Color3 compositeOnto(const Color3& backLinear, const Color3& sourceEncoded, double sourceAlpha, double opacity, int blendMode) {
    Color3 source{};
    for (size_t i = 0; i < 3; ++i) {
        source[i] = decodeExtended(sourceEncoded[i]) * sourceAlpha;
    }
    Color3 result{};
    for (size_t i = 0; i < 3; ++i) {
        const double back = backLinear[i];
        switch (blendMode) {
        case BlendAdd:
            result[i] = back + source[i] * opacity;
            break;
        case BlendScreen: {
            const double s = std::min(source[i] * opacity, 1.0);
            result[i] = s + back * (1.0 - s);
            break;
        }
        case BlendMultiply:
            result[i] = back * ((1.0 - sourceAlpha * opacity) + source[i] * opacity);
            break;
        default:
            result[i] = source[i] * opacity + back * (1.0 - sourceAlpha * opacity);
            break;
        }
    }
    return result;
}

std::uint64_t linearComposeBytes(int width, int height) {
    if (width <= 0 || height <= 0) {
        return 0;
    }
    return 2ull * static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * 8ull;
}

}
