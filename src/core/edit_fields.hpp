#pragma once

#include "core/composition.hpp"

#include <cstdint>
#include <vector>

namespace nvj {

enum class LiveField : std::uint8_t {
    Opacity,
    Mix,
    Speed,
    Scale,
    Blend,
    Bypass,
    Solo,
    Bus,
    TransitionSeconds,
    PilotKind,
    Hue,
    Saturation,
    Brightness,
    Contrast,
    CameraOrbit,
    CameraTilt,
    CameraFov,
    GlassRefraction,
    GlassDispersion,
    WorldX,
    WorldY,
    WorldZ,
    WorldYaw,
    WorldScale,
    MoveX,
    MoveY,
    SizeX,
    SizeY,
    Rotation,
    RotationX,
    RotationY,
    ColorA,
    ColorB,
    ClipOpacity,
    ClipSpeed,
    ClipLoop,
    EffectEnabled,
    EffectOpacity,
    EffectParam,
    EffectMove,
    ClipMove,
    ClipValue,
    SceneLookPart
};

constexpr std::uint8_t kEffectMoveCount = 7;

struct LiveKey {
    LiveField field = LiveField::Opacity;
    std::uint8_t slot = 0;
    std::uint8_t param = 0;
    bool operator==(const LiveKey&) const = default;
};

struct LiveValue {
    LiveKey key;
    double value = 0.0;
};

void readLiveValues(const Layer& layer, std::vector<LiveValue>& out);
void readLiveValues(const Master& master, std::vector<LiveValue>& out);
void readLiveValues(const LayerGroup& group, std::vector<LiveValue>& out);

bool liveValue(const Layer& layer, const LiveKey& key, double& value);
bool liveValue(const Master& master, const LiveKey& key, double& value);
bool liveValue(const LayerGroup& group, const LiveKey& key, double& value);

bool setLiveValue(Layer& layer, const LiveKey& key, double value);
bool setLiveValue(Master& master, const LiveKey& key, double value);
bool setLiveValue(LayerGroup& group, const LiveKey& key, double value);

}
