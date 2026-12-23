#include "core/modulation.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace nvj {

namespace {

constexpr double kTwoPi = 6.283185307179586;
std::atomic<unsigned> remoteBandMask{0};

float hash01(long long cell, int seed) {
    std::uint64_t x = static_cast<std::uint64_t>(cell) * 0x9E3779B97F4A7C15ull + static_cast<std::uint64_t>(seed + 1) * 0xBF58476D1CE4E5B9ull;
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBull;
    x ^= x >> 31;
    return static_cast<float>(x >> 40) / 16777216.0f;
}

}

float lfoCycleBeats(const Lfo& lfo) {
    return kLfoRateBeats[std::clamp(lfo.rate, 0, kLfoRateCount - 1)];
}

float lfoValue(const Lfo& lfo, int index, double beat) {
    if (!std::isfinite(beat)) {
        return 0.0f;
    }
    const double position = beat / static_cast<double>(lfoCycleBeats(lfo)) + static_cast<double>(std::clamp(lfo.phase, 0.0f, 1.0f));
    const double whole = std::floor(position);
    const float p = static_cast<float>(position - whole);
    switch (lfo.shape) {
    case LfoTriangle:
        return p < 0.5f ? p * 2.0f : 2.0f - p * 2.0f;
    case LfoSaw:
        return p;
    case LfoSquare:
        return p < 0.5f ? 1.0f : 0.0f;
    case LfoRandom:
        return hash01(static_cast<long long>(whole), index);
    case LfoSmooth: {
        const float a = hash01(static_cast<long long>(whole), index);
        const float b = hash01(static_cast<long long>(whole) + 1, index);
        const float t = p * p * (3.0f - 2.0f * p);
        return a + (b - a) * t;
    }
    case LfoRampDown:
        return 1.0f - p;
    case LfoPulse:
        return p < 0.125f ? 1.0f : 0.0f;
    case LfoBounce: {
        const float t = 1.0f - p;
        return 1.0f - t * t * std::fabs(std::cos(static_cast<float>(kTwoPi) * 1.5f * p));
    }
    case LfoExpRise:
        return (std::exp2(p * 6.0f) - 1.0f) / 63.0f;
    case LfoEaseInOut: {
        const float t = p < 0.5f ? p * 2.0f : 2.0f - p * 2.0f;
        return std::clamp(t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f), 0.0f, 1.0f);
    }
    case LfoSteps: {
        const int count = std::clamp(lfo.stepCount, 1, kMaxLfoSteps);
        const int step = std::clamp(static_cast<int>(p * static_cast<float>(count)), 0, count - 1);
        return std::clamp(lfo.steps[static_cast<size_t>(step)], 0.0f, 1.0f);
    }
    default:
        return static_cast<float>(0.5 - 0.5 * std::cos(kTwoPi * static_cast<double>(p)));
    }
}

void setRemoteBandMask(unsigned mask) {
    remoteBandMask.store(mask);
}

bool remoteBandVisible(int band, int current) {
    if (band < BandRemote1 || band > BandRemote8 || band == current) {
        return true;
    }
    return ((remoteBandMask.load() >> static_cast<unsigned>(band - BandRemote1)) & 1u) != 0u;
}

int clampBeatsPerBar(int beats) {
    return std::clamp(beats, kMinBeatsPerBar, kMaxBeatsPerBar);
}

bool isAudioSource(int source) {
    return (source >= BandBass && source <= BandKick) || (source >= BandSnare && source <= BandDrop);
}

bool isAudioInputSource(int source) {
    return audioInputBandOffset(source) >= 0;
}

float delayedLfoValue(int source, const Modulators& modulators, double beat, float delay) {
    if (source < BandLfo1 || source > BandLfo4) {
        return 0.0f;
    }
    const int index = source - BandLfo1;
    const Lfo& lfo = modulators.lfos[static_cast<size_t>(index)];
    const double shift = static_cast<double>(std::clamp(delay, 0.0f, 1.0f)) * static_cast<double>(lfoCycleBeats(lfo));
    return lfoValue(lfo, index, beat - shift);
}

float modulationSource(int source, const AudioFeatures& audio, const Modulators& modulators, double beat, int beatsPerBar, double timecode, const AudioInputBands* inputs) {
    if (source <= BandOff || source >= AudioBandCount) {
        return 0.0f;
    }
    if (isAudioInputSource(source)) {
        if (inputs == nullptr) {
            return 0.0f;
        }
        const int offset = audioInputBandOffset(source);
        return inputs->band(offset / kInputBandCount, offset % kInputBandCount + 1);
    }
    if (source >= BandSnare && source <= BandDrop) {
        const float events[] = {audio.snare, audio.hat, audio.buildUp, audio.breakdown, audio.drop};
        return std::clamp(events[source - BandSnare], 0.0f, 1.0f);
    }
    if (isAudioSource(source)) {
        return audio.band(source);
    }
    if (source >= BandLfo1 && source <= BandLfo4) {
        const int index = source - BandLfo1;
        return lfoValue(modulators.lfos[static_cast<size_t>(index)], index, beat);
    }
    if (source >= BandMacro1 && source <= BandMacro8) {
        return std::clamp(modulators.macros[static_cast<size_t>(source - BandMacro1)], 0.0f, 1.0f);
    }
    if (source == BandPitch) {
        return std::clamp(audio.pitch, 0.0f, 1.0f);
    }
    if (source == BandNote) {
        return std::clamp(audio.note, 0.0f, 1.0f);
    }
    if (source == BandTimecodeSecond || source == BandTimecodeMinute) {
        if (!std::isfinite(timecode) || timecode < 0.0) {
            return 0.0f;
        }
        const double period = source == BandTimecodeSecond ? 1.0 : 60.0;
        const double phase = timecode / period;
        return static_cast<float>(phase - std::floor(phase));
    }
    if ((source >= BandPlugin1 && source <= BandPlugin8) || (source >= BandPersonPresent && source <= BandPersonCount) || (source >= BandMixxxCrossfader && source <= BandMixxxCue) || source == BandCrossfader || (source >= BandRemote1 && source <= BandRemote8)) {
        return 0.0f;
    }
    if (!std::isfinite(beat)) {
        return 0.0f;
    }
    const double length = source == BandBar ? static_cast<double>(clampBeatsPerBar(beatsPerBar)) : 1.0;
    const double position = beat / length;
    return static_cast<float>(position - std::floor(position));
}

}
