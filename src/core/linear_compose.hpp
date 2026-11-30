#pragma once

#include "core/color_model.hpp"

#include <cstdint>
#include <string>

namespace nvj {

enum class LinearTone { Clip, Shoulder, Filmic };

constexpr int kLinearToneCount = 3;
constexpr double kLinearPeakMin = 1.5;
constexpr double kLinearPeakMax = 16.0;
constexpr double kLinearPeakDefault = 4.0;

struct LinearCompose {
    bool enabled = false;
    LinearTone tone = LinearTone::Clip;
    double peak = kLinearPeakDefault;

    bool operator==(const LinearCompose&) const = default;
};

const char* linearToneName(LinearTone tone);
const char* linearToneLabel(LinearTone tone);
LinearTone linearToneFromName(const std::string& name, LinearTone fallback);
LinearCompose sanitized(LinearCompose settings);

double decodeExtended(double encoded);
Color3 encodeForOutput(const Color3& linear, LinearTone tone, double peak);
Color3 compositeOnto(const Color3& backLinear, const Color3& sourceEncoded, double sourceAlpha, double opacity, int blendMode);

std::uint64_t linearComposeBytes(int width, int height);

}
