#include "core/param_animation.hpp"

#include "core/json_field.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <nlohmann/json.hpp>

namespace nvj {

namespace {

const char* const kSourceNames[AnimSourceCount] = {"off", "time", "beats", "clip", "music", "crossfader", "music-speed", "mouse-x", "mouse-y", "transition"};
const char* const kSourceLabels[AnimSourceCount] = {"Off", "Time", "Beats", "Clip position", "Music", "Crossfader", "Music sets the speed", "Mouse X", "Mouse Y", "Clip transition"};
const char* const kPlayNames[AnimPlayCount] = {"loop", "pingpong", "once", "random"};
const char* const kPlayLabels[AnimPlayCount] = {"Loop", "Back and forth", "Once", "Random"};
const char* const kStartNames[AnimStartCount] = {"free", "clip", "load", "column"};
const char* const kStartLabels[AnimStartCount] = {"Runs all the time", "Starts with the clip", "Starts when the show is loaded", "Starts when a column is triggered"};
const char* const kEaseNames[EaseCount] = {"linear", "smooth", "sine", "elastic", "bounce", "hold", "sine-in", "sine-out", "quad-in", "quad-out", "quad-inout", "circ-in", "circ-out", "circ-inout", "expo-in", "expo-out", "expo-inout", "back-in", "back-out", "back-inout", "elastic-in", "elastic-inout", "bounce-in", "bounce-inout"};
const char* const kEaseLabels[EaseCount] = {"Linear", "Smooth", "Sine", "Elastic", "Bounce", "Hold", "Sine In", "Sine Out", "Quadratic In", "Quadratic Out", "Quadratic In/Out", "Circular In", "Circular Out", "Circular In/Out", "Exponential In", "Exponential Out", "Exponential In/Out", "Back In", "Back Out", "Back In/Out", "Elastic In", "Elastic In/Out", "Bounce In", "Bounce In/Out"};

int byName(const std::string& name, const char* const* names, int count, int fallback) {
    for (int i = 0; i < count; ++i) {
        if (name == names[i]) {
            return i;
        }
    }
    return fallback;
}

float finiteOr(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

float unit(float value) {
    return std::clamp(finiteOr(value, 0.0f), 0.0f, 1.0f);
}

std::uint64_t mixBits(std::uint64_t x) {
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBull;
    x ^= x >> 31;
    return x;
}

float hashUnit(std::int64_t n, std::uint32_t seed) {
    const std::uint64_t start = 0x632BE59BD9B4E019ull + static_cast<std::uint64_t>(seed) * 0xD1342543DE82EF95ull;
    return static_cast<float>(mixBits(static_cast<std::uint64_t>(n) * 0x9E3779B97F4A7C15ull + start) >> 40) / static_cast<float>(1ull << 24);
}

std::uint32_t seedOf(std::uint64_t value) {
    const std::uint32_t seed = static_cast<std::uint32_t>(mixBits(value) >> 32);
    return seed != 0 ? seed : 1u;
}

float bounceOut(float t) {
    const float n = 7.5625f;
    const float d = 2.75f;
    if (t < 1.0f / d) {
        return n * t * t;
    }
    if (t < 2.0f / d) {
        t -= 1.5f / d;
        return n * t * t + 0.75f;
    }
    if (t < 2.5f / d) {
        t -= 2.25f / d;
        return n * t * t + 0.9375f;
    }
    t -= 2.625f / d;
    return n * t * t + 0.984375f;
}

}

const char* animSourceName(int source) {
    return kSourceNames[std::clamp(source, 0, AnimSourceCount - 1)];
}

int animSourceFromName(const std::string& name) {
    return byName(name, kSourceNames, AnimSourceCount, AnimOff);
}

const char* animSourceLabel(int source) {
    return kSourceLabels[std::clamp(source, 0, AnimSourceCount - 1)];
}

const char* animPlayName(int play) {
    return kPlayNames[std::clamp(play, 0, AnimPlayCount - 1)];
}

int animPlayFromName(const std::string& name) {
    return byName(name, kPlayNames, AnimPlayCount, AnimLoop);
}

const char* animPlayLabel(int play) {
    return kPlayLabels[std::clamp(play, 0, AnimPlayCount - 1)];
}

const char* animStartName(int start) {
    return kStartNames[std::clamp(start, 0, AnimStartCount - 1)];
}

int animStartFromName(const std::string& name) {
    return byName(name, kStartNames, AnimStartCount, AnimStartFree);
}

const char* animStartLabel(int start) {
    return kStartLabels[std::clamp(start, 0, AnimStartCount - 1)];
}

const char* easeName(int ease) {
    return kEaseNames[std::clamp(ease, 0, EaseCount - 1)];
}

int easeFromName(const std::string& name) {
    return byName(name, kEaseNames, EaseCount, EaseLinear);
}

const char* easeLabel(int ease) {
    return kEaseLabels[std::clamp(ease, 0, EaseCount - 1)];
}

std::uint32_t animationSeed(const std::string& control) {
    std::uint64_t hash = 0xCBF29CE484222325ull;
    for (const char c : control) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 0x100000001B3ull;
    }
    return seedOf(hash);
}

std::uint32_t animationSeed(std::uint32_t chain, std::uint32_t slot, std::uint32_t param) {
    return seedOf((static_cast<std::uint64_t>(chain) << 32) ^ (static_cast<std::uint64_t>(slot) << 16) ^ static_cast<std::uint64_t>(param) ^ 0xA5A5A5A500000000ull);
}

float applyEase(int ease, float t) {
    t = unit(t);
    switch (ease) {
    case EaseSmooth:
        return t * t * (3.0f - 2.0f * t);
    case EaseSine:
        return 0.5f - 0.5f * std::cos(t * 3.14159265f);
    case EaseElastic: {
        if (t <= 0.0f || t >= 1.0f) {
            return t;
        }
        const float c = 2.0943951f;
        return std::pow(2.0f, -10.0f * t) * std::sin((t * 10.0f - 0.75f) * c) + 1.0f;
    }
    case EaseBounce:
        return bounceOut(t);
    case EaseHold:
        return t >= 1.0f ? 1.0f : 0.0f;
    case EaseSineIn:
        return 1.0f - std::cos(t * 1.57079633f);
    case EaseSineOut:
        return std::sin(t * 1.57079633f);
    case EaseQuadIn:
        return t * t;
    case EaseQuadOut:
        return 1.0f - (1.0f - t) * (1.0f - t);
    case EaseQuadInOut:
        return t < 0.5f ? 2.0f * t * t : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
    case EaseCircIn:
        return 1.0f - std::sqrt(std::max(0.0f, 1.0f - t * t));
    case EaseCircOut:
        return std::sqrt(std::max(0.0f, 1.0f - (t - 1.0f) * (t - 1.0f)));
    case EaseCircInOut:
        return t < 0.5f ? 0.5f * (1.0f - std::sqrt(std::max(0.0f, 1.0f - 4.0f * t * t))) : 0.5f * (std::sqrt(std::max(0.0f, 1.0f - (2.0f * t - 2.0f) * (2.0f * t - 2.0f))) + 1.0f);
    case EaseExpoIn:
        return t <= 0.0f ? 0.0f : std::pow(2.0f, 10.0f * t - 10.0f);
    case EaseExpoOut:
        return t >= 1.0f ? 1.0f : 1.0f - std::pow(2.0f, -10.0f * t);
    case EaseExpoInOut:
        if (t <= 0.0f || t >= 1.0f) {
            return t;
        }
        return t < 0.5f ? 0.5f * std::pow(2.0f, 20.0f * t - 10.0f) : 1.0f - 0.5f * std::pow(2.0f, -20.0f * t + 10.0f);
    case EaseBackIn: {
        const float c1 = 1.70158f;
        return (c1 + 1.0f) * t * t * t - c1 * t * t;
    }
    case EaseBackOut: {
        const float c1 = 1.70158f;
        const float u = t - 1.0f;
        return 1.0f + (c1 + 1.0f) * u * u * u + c1 * u * u;
    }
    case EaseBackInOut: {
        const float c2 = 1.70158f * 1.525f;
        return t < 0.5f ? (2.0f * t) * (2.0f * t) * ((c2 + 1.0f) * 2.0f * t - c2) * 0.5f : ((2.0f * t - 2.0f) * (2.0f * t - 2.0f) * ((c2 + 1.0f) * (2.0f * t - 2.0f) + c2) + 2.0f) * 0.5f;
    }
    case EaseElasticIn: {
        if (t <= 0.0f || t >= 1.0f) {
            return t;
        }
        const float c = 2.0943951f;
        return -std::pow(2.0f, 10.0f * t - 10.0f) * std::sin((t * 10.0f - 10.75f) * c);
    }
    case EaseElasticInOut: {
        if (t <= 0.0f || t >= 1.0f) {
            return t;
        }
        const float c = 1.39626340f;
        return t < 0.5f ? -0.5f * std::pow(2.0f, 20.0f * t - 10.0f) * std::sin((20.0f * t - 11.125f) * c) : 0.5f * std::pow(2.0f, -20.0f * t + 10.0f) * std::sin((20.0f * t - 11.125f) * c) + 1.0f;
    }
    case EaseBounceIn:
        return 1.0f - bounceOut(1.0f - t);
    case EaseBounceInOut:
        return t < 0.5f ? 0.5f * (1.0f - bounceOut(1.0f - 2.0f * t)) : 0.5f * (1.0f + bounceOut(2.0f * t - 1.0f));
    default:
        return t;
    }
}

void sortEnvelope(std::vector<EnvelopeKey>& keys) {
    std::stable_sort(keys.begin(), keys.end(), [](const EnvelopeKey& a, const EnvelopeKey& b) { return a.x < b.x; });
}

float envelopeAt(const std::vector<EnvelopeKey>& keys, float x) {
    x = unit(x);
    if (keys.empty()) {
        return x;
    }
    if (keys.size() == 1) {
        return unit(keys.front().y);
    }
    if (x <= keys.front().x) {
        return unit(keys.front().y);
    }
    if (x >= keys.back().x) {
        return unit(keys.back().y);
    }
    for (size_t i = 0; i + 1 < keys.size(); ++i) {
        const EnvelopeKey& a = keys[i];
        const EnvelopeKey& b = keys[i + 1];
        if (x >= a.x && x <= b.x) {
            const float span = b.x - a.x;
            const float t = span > 1e-6f ? (x - a.x) / span : 1.0f;
            const float eased = applyEase(b.ease, t);
            return a.y + (b.y - a.y) * eased;
        }
    }
    return unit(keys.back().y);
}

float spectrumRangeLevel(const float* spectrum, int bins, float low, float high) {
    if (spectrum == nullptr || bins <= 0) {
        return 0.0f;
    }
    low = std::clamp(finiteOr(low, 0.0f), 0.0f, 1.0f);
    high = std::clamp(finiteOr(high, 1.0f), 0.0f, 1.0f);
    if (high < low) {
        std::swap(low, high);
    }
    const int first = std::clamp(static_cast<int>(std::floor(low * static_cast<float>(bins))), 0, bins - 1);
    const int last = std::clamp(static_cast<int>(std::ceil(high * static_cast<float>(bins))) - 1, first, bins - 1);
    float sum = 0.0f;
    for (int i = first; i <= last; ++i) {
        sum += finiteOr(spectrum[i], 0.0f);
    }
    return unit(sum / static_cast<float>(last - first + 1));
}

float fallOff(float previous, float value, float fallSeconds, float deltaSeconds) {
    value = finiteOr(value, 0.0f);
    if (!(fallSeconds > 0.0f) || !(deltaSeconds > 0.0f) || !std::isfinite(previous) || value >= previous) {
        return value;
    }
    const float kept = std::exp(-deltaSeconds / std::min(fallSeconds, kMaxAnimFall));
    return std::max(value, previous * kept);
}

float animationPhase(const ParamAnimation& anim, const AnimInput& input) {
    float phase = 0.0f;
    switch (anim.source) {
    case AnimTime:
    case AnimBeats:
    case AnimMusicSpeed: {
        const bool beats = anim.source == AnimBeats;
        const double length = beats ? std::max(static_cast<double>(anim.beats), static_cast<double>(kMinAnimBeats)) : std::max(static_cast<double>(anim.seconds), static_cast<double>(kMinAnimSeconds));
        double position = anim.source == AnimMusicSpeed ? input.musicTime : (beats ? input.beats : input.seconds);
        const int start = anim.source == AnimMusicSpeed ? static_cast<int>(AnimStartFree) : anim.start;
        if (start == AnimStartClip) {
            const double own = !beats ? input.clipSeconds : input.clipBeats;
            position = own >= 0.0 ? own : position;
        } else if (start == AnimStartLoad) {
            const double own = !beats ? input.loadSeconds : input.loadBeats;
            position = own >= 0.0 ? own : position;
        } else if (start == AnimStartColumn) {
            const double own = !beats ? input.columnSeconds : input.columnBeats;
            position = own >= 0.0 ? own : position;
        }
        if (anim.phaseLock && anim.source == AnimBeats && anim.start != AnimStartFree && std::isfinite(position) && std::isfinite(input.beatPhase)) {
            const double startBeat = input.beatPhase - position;
            position += startBeat - std::floor(startBeat);
        }
        if (!std::isfinite(position) || !std::isfinite(length)) {
            return 0.0f;
        }
        const double cycles = std::max(0.0, position) / length;
        const double whole = std::floor(cycles);
        const float part = static_cast<float>(cycles - whole);
        switch (anim.play) {
        case AnimPingPong:
            phase = (static_cast<std::int64_t>(whole) % 2 == 0) ? part : 1.0f - part;
            break;
        case AnimOnce:
            phase = cycles >= 1.0 ? 1.0f : part;
            break;
        case AnimRandom:
            phase = hashUnit(static_cast<std::int64_t>(whole), input.seed);
            break;
        default:
            phase = part;
            break;
        }
        break;
    }
    case AnimClip:
        phase = input.clipPosition >= 0.0f ? unit(input.clipPosition) : 0.0f;
        break;
    case AnimMusic:
        phase = unit(finiteOr(input.music, 0.0f) * std::clamp(finiteOr(anim.gain, 1.0f), 0.0f, kMaxAnimGain));
        break;
    case AnimCrossfader:
        phase = unit(input.crossfader);
        break;
    case AnimMouseX:
        phase = unit(finiteOr(input.mouseX, 0.5f));
        break;
    case AnimMouseY:
        phase = unit(finiteOr(input.mouseY, 0.5f));
        break;
    case AnimTransition:
        phase = unit(finiteOr(input.transition, 0.0f));
        break;
    default:
        return 0.0f;
    }
    if (anim.reverse && anim.play != AnimRandom) {
        phase = 1.0f - phase;
    }
    return unit(phase);
}

float evaluateAnimation(const ParamAnimation& anim, const AnimInput& input) {
    const float shaped = envelopeAt(anim.envelope, animationPhase(anim, input));
    const float low = unit(anim.low);
    const float high = unit(anim.high);
    return unit(low + (high - low) * shaped);
}

ParamAnimation clampedAnimation(const ParamAnimation& anim) {
    ParamAnimation out = anim;
    out.source = std::clamp(out.source, 0, AnimSourceCount - 1);
    out.play = std::clamp(out.play, 0, AnimPlayCount - 1);
    out.start = std::clamp(out.start, 0, AnimStartCount - 1);
    out.low = unit(out.low);
    out.high = std::clamp(finiteOr(out.high, 1.0f), 0.0f, 1.0f);
    out.seconds = std::clamp(finiteOr(out.seconds, 4.0f), kMinAnimSeconds, kMaxAnimSeconds);
    out.beats = std::clamp(finiteOr(out.beats, 4.0f), kMinAnimBeats, kMaxAnimBeats);
    out.band = std::clamp(out.band, 1, 64);
    out.gain = std::clamp(finiteOr(out.gain, 1.0f), 0.0f, kMaxAnimGain);
    out.rangeLow = unit(out.rangeLow);
    out.rangeHigh = std::clamp(finiteOr(out.rangeHigh, 0.1f), 0.0f, 1.0f);
    if (out.rangeHigh < out.rangeLow) {
        std::swap(out.rangeLow, out.rangeHigh);
    }
    out.fall = std::clamp(finiteOr(out.fall, 0.0f), 0.0f, kMaxAnimFall);
    if (out.envelope.size() > static_cast<size_t>(kMaxEnvelopeKeys)) {
        out.envelope.resize(static_cast<size_t>(kMaxEnvelopeKeys));
    }
    for (EnvelopeKey& key : out.envelope) {
        key.x = unit(key.x);
        key.y = unit(key.y);
        key.ease = std::clamp(key.ease, 0, EaseCount - 1);
    }
    sortEnvelope(out.envelope);
    return out;
}

std::string animationToJson(const ParamAnimation& anim) {
    const ParamAnimation clean = clampedAnimation(anim);
    nlohmann::json j;
    j["version"] = 1;
    j["source"] = animSourceName(clean.source);
    j["low"] = clean.low;
    j["high"] = clean.high;
    j["seconds"] = clean.seconds;
    j["beats"] = clean.beats;
    j["play"] = animPlayName(clean.play);
    if (clean.start != AnimStartFree) {
        j["start"] = animStartName(clean.start);
    }
    if (clean.phaseLock) {
        j["phaseLock"] = true;
    }
    if (clean.useRange) {
        j["range"] = nlohmann::json::array({clean.rangeLow, clean.rangeHigh});
    }
    if (clean.fall > 0.0f) {
        j["fall"] = clean.fall;
    }
    j["reverse"] = clean.reverse;
    j["band"] = clean.band;
    j["gain"] = clean.gain;
    nlohmann::json keys = nlohmann::json::array();
    for (const EnvelopeKey& key : clean.envelope) {
        keys.push_back(nlohmann::json::array({key.x, key.y, easeName(key.ease)}));
    }
    j["envelope"] = keys;
    return j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool animationFromJson(const std::string& text, ParamAnimation& anim) {
    if (text.empty() || text.size() > kMaxAnimPresetBytes) {
        return false;
    }
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object()) {
        return false;
    }
    ParamAnimation out;
    if (j.contains("source") && j["source"].is_string()) {
        out.source = animSourceFromName(j["source"].get<std::string>());
    }
    const auto number = [&j](const char* key, float fallback) {
        return j.contains(key) && j[key].is_number() ? j[key].get<float>() : fallback;
    };
    out.low = number("low", 0.0f);
    out.high = number("high", 1.0f);
    out.seconds = number("seconds", 4.0f);
    out.beats = number("beats", 4.0f);
    out.gain = number("gain", 1.0f);
    out.band = field::whole(j, "band", 1);
    if (j.contains("play") && j["play"].is_string()) {
        out.play = animPlayFromName(j["play"].get<std::string>());
    }
    if (j.contains("start") && j["start"].is_string()) {
        out.start = animStartFromName(j["start"].get<std::string>());
    }
    if (j.contains("reverse") && j["reverse"].is_boolean()) {
        out.reverse = j["reverse"].get<bool>();
    }
    if (j.contains("phaseLock") && j["phaseLock"].is_boolean()) {
        out.phaseLock = j["phaseLock"].get<bool>();
    }
    if (j.contains("range") && j["range"].is_array() && j["range"].size() == 2 && j["range"][0].is_number() && j["range"][1].is_number()) {
        out.useRange = true;
        out.rangeLow = j["range"][0].get<float>();
        out.rangeHigh = j["range"][1].get<float>();
    }
    out.fall = number("fall", 0.0f);
    if (j.contains("envelope") && j["envelope"].is_array()) {
        for (const nlohmann::json& item : j["envelope"]) {
            if (!item.is_array() || item.size() < 2 || !item[0].is_number() || !item[1].is_number()) {
                continue;
            }
            EnvelopeKey key;
            key.x = item[0].get<float>();
            key.y = item[1].get<float>();
            if (item.size() > 2 && item[2].is_string()) {
                key.ease = easeFromName(item[2].get<std::string>());
            }
            out.envelope.push_back(key);
            if (out.envelope.size() >= static_cast<size_t>(kMaxEnvelopeKeys)) {
                break;
            }
        }
    }
    anim = clampedAnimation(out);
    return true;
}

}
