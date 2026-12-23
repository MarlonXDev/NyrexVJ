#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

enum AnimSource { AnimOff = 0, AnimTime, AnimBeats, AnimClip, AnimMusic, AnimCrossfader, AnimMusicSpeed, AnimMouseX, AnimMouseY, AnimTransition, AnimSourceCount };
enum AnimPlay { AnimLoop = 0, AnimPingPong, AnimOnce, AnimRandom, AnimPlayCount };
enum AnimStart { AnimStartFree = 0, AnimStartClip, AnimStartLoad, AnimStartColumn, AnimStartCount };
enum EaseKind { EaseLinear = 0, EaseSmooth, EaseSine, EaseElastic, EaseBounce, EaseHold, EaseSineIn, EaseSineOut, EaseQuadIn, EaseQuadOut, EaseQuadInOut, EaseCircIn, EaseCircOut, EaseCircInOut, EaseExpoIn, EaseExpoOut, EaseExpoInOut, EaseBackIn, EaseBackOut, EaseBackInOut, EaseElasticIn, EaseElasticInOut, EaseBounceIn, EaseBounceInOut, EaseCount };

constexpr int kMaxEnvelopeKeys = 16;
constexpr float kMinAnimSeconds = 0.05f;
constexpr float kMaxAnimSeconds = 600.0f;
constexpr float kMinAnimBeats = 0.25f;
constexpr float kMaxAnimBeats = 256.0f;
constexpr float kMaxAnimGain = 8.0f;
constexpr float kMaxAnimFall = 4.0f;
constexpr size_t kMaxAnimPresetName = 40;
constexpr size_t kMaxAnimPresetBytes = 16 * 1024;
constexpr size_t kMaxAnimPresets = 200;

struct EnvelopeKey {
    float x = 0.0f;
    float y = 0.0f;
    int ease = EaseLinear;
    bool operator==(const EnvelopeKey&) const = default;
};

struct ParamAnimation {
    int source = AnimOff;
    float low = 0.0f;
    float high = 1.0f;
    float seconds = 4.0f;
    float beats = 4.0f;
    int play = AnimLoop;
    int start = AnimStartFree;
    bool reverse = false;
    int band = 1;
    float gain = 1.0f;
    std::vector<EnvelopeKey> envelope;
    bool phaseLock = false;
    bool useRange = false;
    float rangeLow = 0.0f;
    float rangeHigh = 0.1f;
    float fall = 0.0f;
    bool operator==(const ParamAnimation&) const = default;
    bool active() const { return source != AnimOff; }
};

struct AnimInput {
    double seconds = 0.0;
    double beats = 0.0;
    float clipPosition = -1.0f;
    float music = 0.0f;
    float crossfader = 0.5f;
    double clipSeconds = -1.0;
    double clipBeats = -1.0;
    double loadSeconds = -1.0;
    double loadBeats = -1.0;
    double columnSeconds = -1.0;
    double columnBeats = -1.0;
    double beatPhase = 0.0;
    double musicTime = 0.0;
    float mouseX = 0.5f;
    float mouseY = 0.5f;
    float transition = 0.0f;
    std::uint32_t seed = 0;
};

float spectrumRangeLevel(const float* spectrum, int bins, float low, float high);
float fallOff(float previous, float value, float fallSeconds, float deltaSeconds);
const char* animSourceName(int source);
int animSourceFromName(const std::string& name);
const char* animSourceLabel(int source);
const char* animPlayName(int play);
int animPlayFromName(const std::string& name);
const char* animPlayLabel(int play);
const char* animStartName(int start);
int animStartFromName(const std::string& name);
const char* animStartLabel(int start);
const char* easeName(int ease);
int easeFromName(const std::string& name);
const char* easeLabel(int ease);

std::uint32_t animationSeed(const std::string& control);
std::uint32_t animationSeed(std::uint32_t chain, std::uint32_t slot, std::uint32_t param);

float applyEase(int ease, float t);
float envelopeAt(const std::vector<EnvelopeKey>& keys, float x);
float animationPhase(const ParamAnimation& anim, const AnimInput& input);
float evaluateAnimation(const ParamAnimation& anim, const AnimInput& input);
ParamAnimation clampedAnimation(const ParamAnimation& anim);
void sortEnvelope(std::vector<EnvelopeKey>& keys);

std::string animationToJson(const ParamAnimation& anim);
bool animationFromJson(const std::string& text, ParamAnimation& anim);

}
