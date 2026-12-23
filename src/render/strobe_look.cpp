#include "render/strobe_look.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

const char* kEffectBody = R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float light = paramAt(15);
    if (paramAt(5) >= 0.5) {
        return vec4(mix(c.rgb, max(vec3(c.a) - c.rgb, 0.0), light), c.a);
    }
    vec3 hue = clamp(abs(fract(vec3(paramAt(3)) + vec3(0.0, 2.0, 1.0) / 3.0) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
    vec3 tint = mix(vec3(1.0), hue, paramAt(4));
    if (p.z < 0.5) {
        return vec4(c.rgb + tint * light, c.a);
    }
    return vec4(c.rgb * (1.0 - tint * light), c.a);
}
)glsl";

constexpr const char* kClipText = R"glsl(#pragma nyrexvj param rate list "Rate" 1 "1/2" 0 "1" 1 "2" 2 "3" 3 "4" 4 "6" 5 "8" 6
#pragma nyrexvj param fade float "Fade out" 0 1 0.25
#pragma nyrexvj param burst int "Flashes in a row" 0 8 0
#pragma nyrexvj param random float "Random" 0 1 0
#pragma nyrexvj param trigger list "Trigger" 0 "Beat" 0 "Kick" 1 "Snare" 2 "Kick and snare" 3
#pragma nyrexvj param strength float "Colour" 0 1 0.6
#pragma nyrexvj param dark bool "Invert" off
#pragma nyrexvj param limit int "Most flashes per second (0 = no limit)" 0 25 3
uniform float uFlash;
void main() {
    vec3 tint = uRainbow > 0.5 ? vec3(1.0) : mix(vec3(1.0), uColorA, strength);
    fragColor = vec4(tint * (dark ? 1.0 - uFlash : uFlash), 1.0);
}
)glsl";

ParamDisplay toggle() {
    ParamDisplay shown;
    shown.kind = 1;
    return shown;
}

ParamDisplay whole(float high) {
    ParamDisplay shown;
    shown.high = high;
    shown.whole = true;
    return shown;
}

bool on(float value) {
    return value >= 0.5f;
}

}

EffectDef strobeEffect() {
    EffectDef def;
    def.name = kStrobeName;
    def.paramNames = {"Rate", "Duty", "Mode", "Hue", "Colour", "Invert", "Random", "Triplets", "Fade out", "Flashes in a row", "Kick", "Snare", "Most flashes per second (0 = no limit)", nullptr, nullptr, nullptr};
    def.defaults = {0.5f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, strobe::kDefaultPerSecond / strobe::kMaxPerSecond, 0.0f, 0.0f, 0.0f};
    def.body = kEffectBody;
    for (const size_t index : {size_t{5}, size_t{7}, size_t{10}, size_t{11}}) {
        def.display[index] = toggle();
    }
    def.display[9] = whole(static_cast<float>(strobe::kMaxBurst));
    def.display[kStrobeLimitParam] = whole(strobe::kMaxPerSecond);
    return def;
}

strobe::Settings strobeEffectSettings(const std::array<float, kParamCount>& params) {
    strobe::Settings settings;
    settings.perBeat = std::exp2(std::floor(-1.0f + 4.0f * params[0] + 0.5f));
    settings.hold = 0.05f + 0.45f * params[1];
    settings.random = params[6];
    settings.triplets = on(params[7]);
    settings.fade = params[8];
    settings.burst = static_cast<int>(std::lround(params[9] * static_cast<float>(strobe::kMaxBurst)));
    settings.onKick = on(params[10]);
    settings.onSnare = on(params[11]);
    settings.limitPerSecond = std::round(params[kStrobeLimitParam] * strobe::kMaxPerSecond);
    return settings;
}

void settleOldStrobe(size_t storedParams, std::array<float, kParamCount>& params) {
    if (storedParams > 0 && storedParams <= static_cast<size_t>(kBaseParamCount)) {
        params[kStrobeLimitParam] = 0.0f;
    }
}

const char* strobeClipText() {
    return kClipText;
}

strobe::Settings strobeClipSettings(const ShaderValues& values) {
    constexpr std::array<float, 7> kRates{0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f};
    const auto pick = [&values](size_t slot, int count) { return std::clamp(static_cast<int>(std::lround(values[slot])), 0, count - 1); };
    strobe::Settings settings;
    settings.perBeat = kRates[static_cast<size_t>(pick(0, static_cast<int>(kRates.size())))];
    settings.hold = 0.0f;
    settings.fade = std::max(values[1], 0.01f);
    settings.burst = pick(2, strobe::kMaxBurst + 1);
    settings.random = values[3];
    const int trigger = pick(4, 4);
    settings.onKick = (trigger & 1) != 0;
    settings.onSnare = (trigger & 2) != 0;
    settings.limitPerSecond = std::round(values[7]);
    return settings;
}

}
