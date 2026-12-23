#pragma once

#include "audio/clip_audio_fx.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace nvj {

constexpr int kClipAudioRate = 48000;
constexpr int kClipAudioChannels = 2;
constexpr int kClipAudioLayers = 16;
constexpr int kClipAudioGroups = 8;
constexpr int kTransitionLane = kClipAudioLayers;
constexpr int kSoundLanes = kClipAudioLayers + 1;

static_assert(kAudioFxGroupBuses == kClipAudioGroups);
static_assert(kAudioFxLayerBuses == kClipAudioLayers);

constexpr float kMinStripDb = -60.0f;
constexpr float kMaxStripDb = 12.0f;
constexpr float kMaxEqDb = 12.0f;
constexpr float kMinFilterHz = 20.0f;
constexpr float kMaxFilterHz = 20000.0f;
constexpr float kMinCeilingDb = -24.0f;
constexpr float kMaxCeilingDb = 0.0f;
constexpr float kDefaultCeilingDb = -1.0f;

enum class StripFilter { Off = 0, LowPass = 1, HighPass = 2 };

const char* stripFilterName(StripFilter filter);
StripFilter stripFilterFromName(const std::string& name);

inline float finiteAudioOr(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

inline float dbToGain(float db) {
    if (!(db > kMinStripDb)) {
        return 0.0f;
    }
    return std::pow(10.0f, std::min(db, kMaxStripDb) / 20.0f);
}

struct AudioStrip {
    float gainDb = 0.0f;
    bool mute = false;
    bool solo = false;
    float eqLowDb = 0.0f;
    float eqMidDb = 0.0f;
    float eqHighDb = 0.0f;
    StripFilter filter = StripFilter::Off;
    float filterHz = 1000.0f;
    float pan = 0.0f;

    bool operator==(const AudioStrip&) const = default;
    bool isDefault() const { return *this == AudioStrip{}; }
    bool hasEq() const { return eqLowDb != 0.0f || eqMidDb != 0.0f || eqHighDb != 0.0f; }
};

AudioStrip sanitisedStrip(const AudioStrip& strip);

struct ClipAudioMix {
    std::array<AudioStrip, kClipAudioLayers> layers;
    std::array<AudioStrip, kClipAudioGroups> groups;
    AudioStrip master;
    bool limiter = true;
    float ceilingDb = kDefaultCeilingDb;
    AudioFxSettings fx;

    bool operator==(const ClipAudioMix&) const = default;
    bool isDefault() const { return *this == ClipAudioMix{}; }
};

ClipAudioMix sanitisedMix(const ClipAudioMix& mix);

float gainDbWithMix(float gainDb, float mix);
ClipAudioMix withMixFaders(const ClipAudioMix& mix, const std::array<float, kClipAudioLayers>& layerMix, float masterMix);

}
