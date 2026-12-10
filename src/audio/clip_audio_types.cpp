#include "audio/clip_audio_types.hpp"

namespace nvj {

const char* stripFilterName(StripFilter filter) {
    switch (filter) {
    case StripFilter::LowPass:
        return "lowpass";
    case StripFilter::HighPass:
        return "highpass";
    default:
        return "off";
    }
}

StripFilter stripFilterFromName(const std::string& name) {
    if (name == "lowpass") {
        return StripFilter::LowPass;
    }
    if (name == "highpass") {
        return StripFilter::HighPass;
    }
    return StripFilter::Off;
}

AudioStrip sanitisedStrip(const AudioStrip& strip) {
    AudioStrip result = strip;
    result.gainDb = std::clamp(finiteAudioOr(strip.gainDb, 0.0f), kMinStripDb, kMaxStripDb);
    result.eqLowDb = std::clamp(finiteAudioOr(strip.eqLowDb, 0.0f), -kMaxEqDb, kMaxEqDb);
    result.eqMidDb = std::clamp(finiteAudioOr(strip.eqMidDb, 0.0f), -kMaxEqDb, kMaxEqDb);
    result.eqHighDb = std::clamp(finiteAudioOr(strip.eqHighDb, 0.0f), -kMaxEqDb, kMaxEqDb);
    const int filter = static_cast<int>(strip.filter);
    result.filter = filter >= 0 && filter <= 2 ? strip.filter : StripFilter::Off;
    result.filterHz = std::clamp(finiteAudioOr(strip.filterHz, 1000.0f), kMinFilterHz, kMaxFilterHz);
    result.pan = std::clamp(finiteAudioOr(strip.pan, 0.0f), -1.0f, 1.0f);
    return result;
}

float gainDbWithMix(float gainDb, float mix) {
    const float clean = std::clamp(finiteAudioOr(mix, 1.0f), 0.0f, 1.0f);
    if (clean >= 1.0f) {
        return gainDb;
    }
    if (clean <= 0.0f) {
        return kMinStripDb;
    }
    return std::clamp(gainDb + 20.0f * std::log10(clean), kMinStripDb, kMaxStripDb);
}

ClipAudioMix withMixFaders(const ClipAudioMix& mix, const std::array<float, kClipAudioLayers>& layerMix, float masterMix) {
    ClipAudioMix result = mix;
    for (size_t i = 0; i < result.layers.size(); ++i) {
        result.layers[i].gainDb = gainDbWithMix(result.layers[i].gainDb, layerMix[i]);
    }
    result.master.gainDb = gainDbWithMix(result.master.gainDb, masterMix);
    return result;
}

ClipAudioMix sanitisedMix(const ClipAudioMix& mix) {
    ClipAudioMix result = mix;
    for (AudioStrip& strip : result.layers) {
        strip = sanitisedStrip(strip);
    }
    for (AudioStrip& strip : result.groups) {
        strip = sanitisedStrip(strip);
    }
    result.master = sanitisedStrip(mix.master);
    result.ceilingDb = std::clamp(finiteAudioOr(mix.ceilingDb, kDefaultCeilingDb), kMinCeilingDb, kMaxCeilingDb);
    result.fx = sanitisedFx(mix.fx);
    return result;
}

}
