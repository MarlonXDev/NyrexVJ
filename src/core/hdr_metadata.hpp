#pragma once

#include "core/color_model.hpp"

#include <array>
#include <optional>
#include <string>

namespace nvj {

constexpr int kAvColPriBt709 = 1;
constexpr int kAvColPriBt2020 = 9;
constexpr int kAvColPriSmpte432 = 12;

constexpr double kHdrPeakMinNits = 400.0;
constexpr double kHdrPeakMaxNits = kPqPeakNits;

struct HdrRational {
    long long num = 0;
    long long den = 0;
};

struct HdrRawMastering {
    std::array<std::array<HdrRational, 2>, 3> primaries{};
    std::array<HdrRational, 2> whitePoint{};
    HdrRational minLuminance;
    HdrRational maxLuminance;
    bool hasPrimaries = false;
    bool hasLuminance = false;
};

struct HdrRawLight {
    unsigned long long maxCll = 0;
    unsigned long long maxFall = 0;
};

struct HdrStreamInfo {
    bool hasContentLight = false;
    int maxCll = 0;
    int maxFall = 0;
    bool hasMasteringLuminance = false;
    double masteringMaxNits = 0.0;
    double masteringMinNits = 0.0;
    bool hasMasteringPrimaries = false;
    std::array<double, 8> masteringChromaticity{};

    bool known() const { return hasContentLight || hasMasteringLuminance || hasMasteringPrimaries; }
    bool operator==(const HdrStreamInfo&) const = default;
};

enum class HdrHandling { Unknown, ShownFlat, ToneMapped, ProcessorConverted };

HdrStreamInfo hdrStreamInfo(const HdrRawMastering* mastering, const HdrRawLight* light);
double hdrDeclaredPeakNits(const HdrStreamInfo& info);
double hdrContentPeakNits(const HdrStreamInfo& info);
std::optional<Primaries> hdrPrimariesFromCode(int code);
std::optional<Primaries> hdrMasteringGamut(const HdrStreamInfo& info);
HdrToSdr applyHdrMetadata(HdrToSdr params, int primariesCode, const HdrStreamInfo& info);
HdrHandling hdrHandling(bool toneMapOn, bool routeKnown, bool graphicsCardConverts);
std::string hdrSummaryText(const std::string& transfer, int primariesCode, const HdrStreamInfo& info);
std::string formatNits(double nits);

}
