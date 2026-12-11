#pragma once

#include "core/show_timeline.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace nvj {

constexpr int kKnobCount = 64;
constexpr int kKnobPage = 8;
constexpr int kKnobsPerOwner = 8;
constexpr size_t kMaxKnobBindings = 16;
constexpr size_t kMaxKnobName = 24;
constexpr size_t kMaxCurveKeys = 8;
constexpr float kMinKnobRange = 0.01f;
constexpr double kMinCurveGap = 0.02;

enum class KnobScope { Project = 0, Deck, Layer, Master, Group, Clip };
constexpr int kKnobScopeCount = 6;

const char* knobScopeName(KnobScope scope);
KnobScope knobScopeFromName(const std::string& name);

struct KnobBinding {
    std::string target;
    float outLow = 0.0f;
    float outHigh = 1.0f;
    bool invert = false;
    float dialLow = 0.0f;
    float dialHigh = 1.0f;
    std::vector<Keyframe> curve;
    bool operator==(const KnobBinding&) const = default;
};

struct Knob {
    std::string name;
    KnobScope scope = KnobScope::Project;
    int scopeIndex = 0;
    int source = 0;
    float inLow = 0.0f;
    float inHigh = 1.0f;
    std::vector<KnobBinding> bindings;
    bool operator==(const Knob&) const = default;
};

using KnobSet = std::array<Knob, kKnobCount>;
using KnobReach = std::array<std::array<bool, kKnobCount>, kKnobCount>;

std::vector<Keyframe> straightCurve();
bool curveIsStraight(const std::vector<Keyframe>& curve);
void normalizeCurve(std::vector<Keyframe>& curve);
float curveValue(const std::vector<Keyframe>& curve, float x);

float knobInput(const Knob& knob, float value);
float bindingValue(const KnobBinding& binding, float x);

void normalizeKnob(Knob& knob);
bool knobIsDefault(const Knob& knob);
bool knobsAreDefault(const KnobSet& knobs);
bool knobInUse(const Knob& knob);
bool knobsInUse(const KnobSet& knobs);
int knobsOwnedBy(const KnobSet& knobs, KnobScope scope, int scopeIndex);
int freeKnob(const KnobSet& knobs);

int macroIndexOfTarget(const std::string& target);
bool scopeAllowsTarget(KnobScope scope, int scopeIndex, const std::string& target);
bool scopeActive(const Knob& knob, int activeDeck);

int sourceMacroIndex(int source);
KnobReach knobReach(const KnobSet& knobs);
bool reachLoops(const KnobReach& reach, int from, int to);
bool bindingWouldLoop(const KnobSet& knobs, int knob, const std::string& target);
bool targetClaimed(const KnobSet& knobs, int knob, const std::string& target);
std::vector<int> knobOrder(const KnobSet& knobs, const KnobReach& reach);

enum class BindingRefusal { None, Empty, Scope, Loop, Taken, Full, Duplicate };
BindingRefusal checkNewBinding(const KnobSet& knobs, int knob, const std::string& target);
bool addBinding(KnobSet& knobs, int knob, const std::string& target, BindingRefusal* why = nullptr);

}
