#pragma once

#include "audio/clip_audio_driver.hpp"
#include "core/composition.hpp"
#include "core/playhead.hpp"

#include <array>
#include <functional>
#include <string>

namespace nvj {

class Engine;
struct TransitionSound;

struct ClipAudioLayerInfo {
    int clip = -1;
    bool audio = false;
    bool video = false;
    std::string name;
    std::string note;
};

using ClipSoundRequests = std::array<LayerAudioRequest, kClipAudioLayers>;
using ClipSoundInfo = std::array<ClipAudioLayerInfo, kLayerCount>;

class ClipSoundHeads {
public:
    using FeedFn = std::function<FeedStatus(int layer)>;

    void build(Engine& engine, const Composition& comp, const FeedFn& feed, ClipSoundRequests& requests, ClipSoundInfo& info);
    void reset();

private:
    struct AudioHead {
        int clip = -1;
        int column = -1;
        Playhead head;
        bool started = false;
        double lastClock = 0.0;
        double lastBeat = 0.0;
    };

    std::array<AudioHead, kLayerCount> heads_;
};

std::array<float, kClipAudioLayers> clipSoundFaders(const Composition& comp);
LayerAudioRequest transitionRequest(const TransitionSound& sound);

}
