#include "audio/audio_routing.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

int clampedAudioRoute(int route) {
    return route >= 0 && route < kAudioRoutes ? route : 0;
}

int normalizedOutputChannel(int channel) {
    const int clamped = std::clamp(channel, 1, kMaxOutputChannels - 1);
    return clamped % 2 == 0 ? clamped - 1 : clamped;
}

int channelsForOutput(int channel) {
    return normalizedOutputChannel(channel) + 1;
}

ExtraAudioOutputConfig sanitisedExtraOutput(const ExtraAudioOutputConfig& config) {
    ExtraAudioOutputConfig result = config;
    if (result.device.size() > 512) {
        result.device.clear();
    }
    result.channel = normalizedOutputChannel(result.channel);
    result.levelDb = std::isfinite(result.levelDb) ? std::clamp(result.levelDb, kMinStripDb, kMaxStripDb) : 0.0f;
    return result;
}

std::string soundOutputName(int route) {
    const int r = clampedAudioRoute(route);
    return r == 0 ? std::string("main") : "out" + std::to_string(r + 1);
}

int soundOutputFromName(const std::string& name, int fallback) {
    if (name == "main") {
        return 0;
    }
    for (int r = 1; r < kAudioRoutes; ++r) {
        if (name == soundOutputName(r)) {
            return r;
        }
    }
    return fallback;
}

int effectiveAudioRoute(int route, const AudioRouteUse& configured) {
    const int r = clampedAudioRoute(route);
    return r > 0 && configured[static_cast<size_t>(r)] ? r : 0;
}

std::array<LayerAudioRequest, kClipAudioLayers> routedAudioRequests(const std::array<LayerAudioRequest, kClipAudioLayers>& requests, const AudioRouteTable& routes, const AudioRouteUse& configured, int output) {
    std::array<LayerAudioRequest, kClipAudioLayers> result = requests;
    for (size_t l = 0; l < result.size(); ++l) {
        const int route = effectiveAudioRoute(routes[l], configured);
        if (route != output) {
            result[l].wanted = false;
        }
        if (output != 0) {
            result[l].group = 0;
        }
    }
    return result;
}

ClipAudioMix routedAudioMix(const ClipAudioMix& mix, const AudioRouteTable& routes, const AudioRouteUse& configured, int output, const ExtraAudioOutputConfig* extra) {
    ClipAudioMix result = mix;
    for (size_t l = 0; l < result.layers.size(); ++l) {
        if (effectiveAudioRoute(routes[l], configured) != output) {
            result.layers[l].solo = false;
        }
    }
    if (output == 0) {
        return result;
    }
    for (AudioStrip& group : result.groups) {
        group = AudioStrip{};
    }
    for (AudioFxChainSettings& chain : result.fx.groups) {
        chain = AudioFxChainSettings{};
    }
    result.fx.master = AudioFxChainSettings{};
    result.master = AudioStrip{};
    if (extra != nullptr) {
        result.master.gainDb = extra->levelDb;
        result.master.mute = extra->mute;
    }
    return result;
}

void expandStereo(const float* stereo, float* out, size_t frames, int channels, int first) {
    const int count = std::max(channels, 1);
    std::memset(out, 0, frames * static_cast<size_t>(count) * sizeof(float));
    if (first < 0 || first >= count) {
        return;
    }
    const bool pair = first + 1 < count;
    for (size_t n = 0; n < frames; ++n) {
        float* frame = out + n * static_cast<size_t>(count);
        if (pair) {
            frame[first] = stereo[2 * n];
            frame[first + 1] = stereo[2 * n + 1];
        } else {
            frame[first] = 0.5f * (stereo[2 * n] + stereo[2 * n + 1]);
        }
    }
}

}
