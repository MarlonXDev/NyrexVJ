#include "core/hdr_metadata.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace nvj {

namespace {

constexpr double kMaxLightLevel = 10000.0;
constexpr double kGamutTolerance = 0.01;

std::optional<double> ratio(const HdrRational& value) {
    if (value.den == 0) {
        return std::nullopt;
    }
    const double result = static_cast<double>(value.num) / static_cast<double>(value.den);
    if (!std::isfinite(result)) {
        return std::nullopt;
    }
    return result;
}

bool validCoordinate(double value) {
    return std::isfinite(value) && value > 0.0 && value < 1.0;
}

std::array<double, 8> primariesChromaticity(Primaries primaries) {
    const Matrix3 m = rgbToXyz(primaries);
    std::array<double, 8> result{};
    for (size_t column = 0; column < 3; ++column) {
        const double x = m[column];
        const double y = m[3 + column];
        const double z = m[6 + column];
        const double sum = x + y + z;
        result[column * 2] = x / sum;
        result[column * 2 + 1] = y / sum;
    }
    double sx = 0.0;
    double sy = 0.0;
    double sz = 0.0;
    for (size_t column = 0; column < 3; ++column) {
        sx += m[column];
        sy += m[3 + column];
        sz += m[6 + column];
    }
    const double sum = sx + sy + sz;
    result[6] = sx / sum;
    result[7] = sy / sum;
    return result;
}

const char* primariesCodeName(int code) {
    switch (code) {
    case kAvColPriBt709:
        return "BT.709";
    case kAvColPriBt2020:
        return "BT.2020";
    case kAvColPriSmpte432:
        return "Display P3";
    default:
        return "";
    }
}

double declaredPeak(const HdrStreamInfo& info) {
    if (info.hasContentLight) {
        return static_cast<double>(info.maxCll);
    }
    if (info.hasMasteringLuminance) {
        return info.masteringMaxNits;
    }
    return 0.0;
}

}

HdrStreamInfo hdrStreamInfo(const HdrRawMastering* mastering, const HdrRawLight* light) {
    HdrStreamInfo info;
    if (light != nullptr && light->maxCll >= 1 && static_cast<double>(light->maxCll) <= kMaxLightLevel) {
        info.hasContentLight = true;
        info.maxCll = static_cast<int>(light->maxCll);
        if (light->maxFall >= 1 && light->maxFall <= light->maxCll) {
            info.maxFall = static_cast<int>(light->maxFall);
        }
    }
    if (mastering != nullptr) {
        if (mastering->hasLuminance) {
            const std::optional<double> maximum = ratio(mastering->maxLuminance);
            const std::optional<double> minimum = ratio(mastering->minLuminance);
            if (maximum && minimum && *maximum >= 1.0 && *maximum <= kMaxLightLevel && *minimum >= 0.0 && *minimum < *maximum) {
                info.hasMasteringLuminance = true;
                info.masteringMaxNits = *maximum;
                info.masteringMinNits = *minimum;
            }
        }
        if (mastering->hasPrimaries) {
            std::array<double, 8> values{};
            bool valid = true;
            for (size_t colour = 0; colour < 3; ++colour) {
                for (size_t axis = 0; axis < 2; ++axis) {
                    const std::optional<double> value = ratio(mastering->primaries[colour][axis]);
                    valid = valid && value && validCoordinate(*value);
                    values[colour * 2 + axis] = value ? *value : 0.0;
                }
            }
            for (size_t axis = 0; axis < 2; ++axis) {
                const std::optional<double> value = ratio(mastering->whitePoint[axis]);
                valid = valid && value && validCoordinate(*value);
                values[6 + axis] = value ? *value : 0.0;
            }
            if (valid) {
                info.hasMasteringPrimaries = true;
                info.masteringChromaticity = values;
            }
        }
    }
    return info;
}

double hdrDeclaredPeakNits(const HdrStreamInfo& info) {
    return declaredPeak(info);
}

double hdrContentPeakNits(const HdrStreamInfo& info) {
    const double declared = declaredPeak(info);
    if (!(declared > 0.0)) {
        return 0.0;
    }
    return std::clamp(declared, kHdrPeakMinNits, kHdrPeakMaxNits);
}

std::optional<Primaries> hdrPrimariesFromCode(int code) {
    switch (code) {
    case kAvColPriBt709:
        return Primaries::Rec709;
    case kAvColPriBt2020:
        return Primaries::Rec2020;
    case kAvColPriSmpte432:
        return Primaries::DisplayP3;
    default:
        return std::nullopt;
    }
}

std::optional<Primaries> hdrMasteringGamut(const HdrStreamInfo& info) {
    if (!info.hasMasteringPrimaries) {
        return std::nullopt;
    }
    for (Primaries candidate : {Primaries::Rec709, Primaries::DisplayP3, Primaries::Rec2020}) {
        const std::array<double, 8> reference = primariesChromaticity(candidate);
        bool same = true;
        for (size_t i = 0; i < 8; ++i) {
            same = same && std::fabs(reference[i] - info.masteringChromaticity[i]) <= kGamutTolerance;
        }
        if (same) {
            return candidate;
        }
    }
    return std::nullopt;
}

HdrToSdr applyHdrMetadata(HdrToSdr params, int primariesCode, const HdrStreamInfo& info) {
    if (const std::optional<Primaries> primaries = hdrPrimariesFromCode(primariesCode)) {
        params.primaries = *primaries;
    }
    const double peak = hdrContentPeakNits(info);
    if (peak > 0.0) {
        params.peak = peak;
    }
    return params;
}

HdrHandling hdrHandling(bool toneMapOn, bool routeKnown, bool graphicsCardConverts) {
    if (!toneMapOn) {
        return HdrHandling::ShownFlat;
    }
    if (!routeKnown) {
        return HdrHandling::Unknown;
    }
    return graphicsCardConverts ? HdrHandling::ToneMapped : HdrHandling::ProcessorConverted;
}

std::string formatNits(double nits) {
    if (!std::isfinite(nits) || nits <= 0.0) {
        return "0";
    }
    char buffer[48];
    if (nits >= 100.0) {
        std::snprintf(buffer, sizeof(buffer), "%.0f", nits);
    } else if (nits >= 1.0) {
        std::snprintf(buffer, sizeof(buffer), "%.1f", nits);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.4f", nits);
    }
    std::string text = buffer;
    if (text.find('.') != std::string::npos) {
        while (!text.empty() && text.back() == '0') {
            text.pop_back();
        }
        if (!text.empty() && text.back() == '.') {
            text.pop_back();
        }
    }
    return text.empty() ? "0" : text;
}

std::string hdrSummaryText(const std::string& transfer, int primariesCode, const HdrStreamInfo& info) {
    std::string text = transfer;
    const std::string primaries = primariesCodeName(primariesCode);
    if (!primaries.empty()) {
        text += text.empty() ? primaries : ", " + primaries;
    }
    const double peak = declaredPeak(info);
    if (peak > 0.0) {
        const std::string nits = formatNits(peak) + " nit";
        text += text.empty() ? nits : ", " + nits;
    }
    return text;
}

}
