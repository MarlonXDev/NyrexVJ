#pragma once

#include <array>
#include <cstddef>
#include <string>

namespace nvj {

constexpr float kMaxCoverFade = 5.0f;
constexpr float kMinCoverWait = 1.0f;
constexpr float kMaxCoverWait = 120.0f;
constexpr size_t kMaxCoverClipName = 240;

struct CoverSettings {
    std::string clip;
    std::array<float, 3> color{0.0f, 0.0f, 0.0f};
    float fade = 0.4f;
    bool byItself = false;
    float afterSeconds = 5.0f;
    float stillFade = 1.0f;
    bool inRecording = true;
    bool operator==(const CoverSettings&) const = default;
};

std::string coverSettingsToText(const CoverSettings& settings);
CoverSettings coverSettingsFromText(const std::string& text);

}
