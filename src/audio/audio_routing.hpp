#pragma once

#include "audio/clip_audio_driver.hpp"
#include "audio/clip_audio_types.hpp"

#include <array>
#include <cstddef>
#include <string>

namespace nvj {

constexpr int kExtraAudioOutputs = 4;
constexpr int kAudioRoutes = kExtraAudioOutputs + 1;
constexpr int kMaxOutputChannels = 64;

struct ExtraAudioOutputConfig {
    std::string device;
    int channel = 1;
    float levelDb = 0.0f;
    bool mute = false;

    bool operator==(const ExtraAudioOutputConfig&) const = default;
    bool isDefault() const { return *this == ExtraAudioOutputConfig{}; }
};

using AudioRouteTable = std::array<int, kClipAudioLayers>;
using AudioRouteUse = std::array<bool, kAudioRoutes>;

int clampedAudioRoute(int route);
int normalizedOutputChannel(int channel);
int channelsForOutput(int channel);
ExtraAudioOutputConfig sanitisedExtraOutput(const ExtraAudioOutputConfig& config);
std::string soundOutputName(int route);
int soundOutputFromName(const std::string& name, int fallback);

int effectiveAudioRoute(int route, const AudioRouteUse& configured);
std::array<LayerAudioRequest, kClipAudioLayers> routedAudioRequests(const std::array<LayerAudioRequest, kClipAudioLayers>& requests, const AudioRouteTable& routes, const AudioRouteUse& configured, int output);
ClipAudioMix routedAudioMix(const ClipAudioMix& mix, const AudioRouteTable& routes, const AudioRouteUse& configured, int output, const ExtraAudioOutputConfig* extra);

void expandStereo(const float* stereo, float* out, size_t frames, int channels, int first);

}
