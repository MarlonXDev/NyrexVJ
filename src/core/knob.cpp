#include "core/knob.hpp"

#include "core/composition.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

float cleanUnit(float value, float fallback) {
    if (!std::isfinite(value)) {
        return fallback;
    }
    return std::clamp(value, 0.0f, 1.0f);
}

std::string cleanText(const std::string& text, size_t limit) {
    std::string out;
    out.reserve(std::min(text.size(), limit));
    for (const char c : text) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) {
            continue;
        }
        out.push_back(c);
    }
    if (out.size() > limit) {
        size_t cut = limit;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0u) == 0x80u) {
            --cut;
        }
        out.resize(cut);
    }
    return out;
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

}

const char* knobScopeName(KnobScope scope) {
    switch (scope) {
    case KnobScope::Deck:
        return "deck";
    case KnobScope::Layer:
        return "layer";
    case KnobScope::Master:
        return "master";
    case KnobScope::Group:
        return "group";
    case KnobScope::Clip:
        return "clip";
    default:
        return "project";
    }
}

KnobScope knobScopeFromName(const std::string& name) {
    if (name == "deck") {
        return KnobScope::Deck;
    }
    if (name == "layer") {
        return KnobScope::Layer;
    }
    if (name == "master") {
        return KnobScope::Master;
    }
    if (name == "group") {
        return KnobScope::Group;
    }
    if (name == "clip") {
        return KnobScope::Clip;
    }
    return KnobScope::Project;
}

std::vector<Keyframe> straightCurve() {
    Keyframe first;
    first.seconds = 0.0;
    first.value = 0.0f;
    first.shape = KeyShape::Linear;
    Keyframe last;
    last.seconds = 1.0;
    last.value = 1.0f;
    last.shape = KeyShape::Linear;
    return {first, last};
}

bool curveIsStraight(const std::vector<Keyframe>& curve) {
    if (curve.empty()) {
        return true;
    }
    return curve.size() == 2 && curve[0].seconds == 0.0 && curve[0].value == 0.0f && curve[0].shape == KeyShape::Linear && curve[1].seconds == 1.0 && curve[1].value == 1.0f;
}

void normalizeCurve(std::vector<Keyframe>& curve) {
    if (curve.empty()) {
        return;
    }
    std::vector<Keyframe> keys = curve;
    for (Keyframe& key : keys) {
        key.seconds = std::isfinite(key.seconds) ? std::clamp(key.seconds, 0.0, 1.0) : 0.0;
        key.value = cleanUnit(key.value, 0.0f);
    }
    std::stable_sort(keys.begin(), keys.end(), [](const Keyframe& a, const Keyframe& b) { return a.seconds < b.seconds; });
    std::vector<Keyframe> kept;
    for (const Keyframe& key : keys) {
        if (!kept.empty() && key.seconds - kept.back().seconds < kMinCurveGap) {
            continue;
        }
        kept.push_back(key);
    }
    if (kept.size() > kMaxCurveKeys) {
        kept.resize(kMaxCurveKeys);
    }
    if (kept.size() < 2) {
        curve.clear();
        return;
    }
    kept.front().seconds = 0.0;
    kept.back().seconds = 1.0;
    curve = curveIsStraight(kept) ? std::vector<Keyframe>() : kept;
}

float curveValue(const std::vector<Keyframe>& curve, float x) {
    const float clamped = cleanUnit(x, 0.0f);
    if (curve.size() < 2) {
        return clamped;
    }
    return cleanUnit(evaluateKeys(curve, static_cast<double>(clamped), false), clamped);
}

float knobInput(const Knob& knob, float value) {
    const float range = knob.inHigh - knob.inLow;
    if (!(range > 0.0f)) {
        return value >= knob.inLow ? 1.0f : 0.0f;
    }
    return cleanUnit((value - knob.inLow) / range, 0.0f);
}

float bindingValue(const KnobBinding& binding, float x) {
    if (binding.dialLow != 0.0f || binding.dialHigh != 1.0f) {
        const float span = binding.dialHigh - binding.dialLow;
        x = span > 1e-4f ? std::clamp((x - binding.dialLow) / span, 0.0f, 1.0f) : (x >= binding.dialLow ? 1.0f : 0.0f);
    }
    float y = curveValue(binding.curve, x);
    if (binding.invert) {
        y = 1.0f - y;
    }
    return cleanUnit(binding.outLow + (binding.outHigh - binding.outLow) * y, 0.0f);
}

void normalizeKnob(Knob& knob) {
    knob.name = cleanText(knob.name, kMaxKnobName);
    const int scope = static_cast<int>(knob.scope);
    knob.scope = scope < 0 || scope >= kKnobScopeCount ? KnobScope::Project : knob.scope;
    if (knob.scope == KnobScope::Deck) {
        knob.scopeIndex = std::clamp(knob.scopeIndex, 0, kDeckCount - 1);
    } else if (knob.scope == KnobScope::Layer) {
        knob.scopeIndex = std::clamp(knob.scopeIndex, 0, kLayerCount - 1);
    } else if (knob.scope == KnobScope::Group) {
        knob.scopeIndex = std::clamp(knob.scopeIndex, 0, kGroupCount - 1);
    } else if (knob.scope == KnobScope::Clip) {
        knob.scopeIndex = std::clamp(knob.scopeIndex, 0, kLayerCount * kColumnCount - 1);
    } else {
        knob.scopeIndex = 0;
    }
    if (knob.source < 0 || knob.source >= AudioBandCount) {
        knob.source = BandOff;
    }
    const float low = cleanUnit(knob.inLow, 0.0f);
    const float high = cleanUnit(knob.inHigh, 1.0f);
    knob.inLow = std::clamp(low, 0.0f, 1.0f - kMinKnobRange);
    knob.inHigh = std::clamp(high, knob.inLow + kMinKnobRange, 1.0f);
    std::vector<KnobBinding> kept;
    for (KnobBinding& binding : knob.bindings) {
        binding.target = cleanText(binding.target, kMaxTargetText);
        if (binding.target.empty() || kept.size() >= kMaxKnobBindings) {
            continue;
        }
        const bool seen = std::any_of(kept.begin(), kept.end(), [&](const KnobBinding& other) { return other.target == binding.target; });
        if (seen) {
            continue;
        }
        binding.outLow = cleanUnit(binding.outLow, 0.0f);
        binding.outHigh = cleanUnit(binding.outHigh, 1.0f);
        binding.dialLow = std::clamp(cleanUnit(binding.dialLow, 0.0f), 0.0f, 1.0f - kMinKnobRange);
        binding.dialHigh = std::clamp(cleanUnit(binding.dialHigh, 1.0f), binding.dialLow + kMinKnobRange, 1.0f);
        normalizeCurve(binding.curve);
        kept.push_back(std::move(binding));
    }
    knob.bindings = std::move(kept);
}

bool knobIsDefault(const Knob& knob) {
    return knob == Knob{};
}

bool knobsAreDefault(const KnobSet& knobs) {
    return std::all_of(knobs.begin(), knobs.end(), [](const Knob& knob) { return knobIsDefault(knob); });
}

bool knobInUse(const Knob& knob) {
    return knob.source != BandOff || !knob.bindings.empty();
}

bool knobsInUse(const KnobSet& knobs) {
    return std::any_of(knobs.begin(), knobs.end(), [](const Knob& knob) { return knobInUse(knob); });
}

int macroIndexOfTarget(const std::string& target) {
    if (target.size() != 7 || !startsWith(target, "macro/")) {
        return -1;
    }
    const int number = target[6] - '0';
    return number >= 1 && number <= kKnobCount ? number - 1 : -1;
}

bool scopeAllowsTarget(KnobScope scope, int scopeIndex, const std::string& target) {
    switch (scope) {
    case KnobScope::Layer:
        return startsWith(target, "layer/" + std::to_string(scopeIndex + 1) + "/");
    case KnobScope::Master:
        return startsWith(target, "master/") || startsWith(target, "mixer/");
    case KnobScope::Clip:
        return startsWith(target, "layer/" + std::to_string(scopeIndex / kColumnCount + 1) + "/");
    case KnobScope::Group:
        return startsWith(target, "layer/") || startsWith(target, "sound/group/" + std::to_string(scopeIndex + 1) + "/");
    default:
        return true;
    }
}

bool scopeActive(const Knob& knob, int activeDeck) {
    return knob.scope != KnobScope::Deck || knob.scopeIndex == activeDeck;
}

int sourceMacroIndex(int source) {
    return source >= BandMacro1 && source <= BandMacro8 ? source - BandMacro1 : -1;
}

KnobReach knobReach(const KnobSet& knobs) {
    KnobReach reach{};
    for (int a = 0; a < kKnobCount; ++a) {
        const int from = sourceMacroIndex(knobs[static_cast<size_t>(a)].source);
        if (from >= 0) {
            reach[static_cast<size_t>(from)][static_cast<size_t>(a)] = true;
        }
        for (const KnobBinding& binding : knobs[static_cast<size_t>(a)].bindings) {
            const int to = macroIndexOfTarget(binding.target);
            if (to >= 0) {
                reach[static_cast<size_t>(a)][static_cast<size_t>(to)] = true;
            }
        }
    }
    for (size_t k = 0; k < kKnobCount; ++k) {
        for (size_t i = 0; i < kKnobCount; ++i) {
            if (!reach[i][k]) {
                continue;
            }
            for (size_t j = 0; j < kKnobCount; ++j) {
                if (reach[k][j]) {
                    reach[i][j] = true;
                }
            }
        }
    }
    return reach;
}

bool reachLoops(const KnobReach& reach, int from, int to) {
    if (from < 0 || to < 0 || from >= kKnobCount || to >= kKnobCount) {
        return false;
    }
    return from == to || reach[static_cast<size_t>(to)][static_cast<size_t>(from)];
}

bool bindingWouldLoop(const KnobSet& knobs, int knob, const std::string& target) {
    const int to = macroIndexOfTarget(target);
    if (to < 0) {
        return false;
    }
    return reachLoops(knobReach(knobs), knob, to);
}

bool targetClaimed(const KnobSet& knobs, int knob, const std::string& target) {
    for (int other = 0; other < kKnobCount; ++other) {
        if (other == knob) {
            continue;
        }
        const Knob& entry = knobs[static_cast<size_t>(other)];
        for (const KnobBinding& binding : entry.bindings) {
            if (binding.target == target) {
                return true;
            }
        }
    }
    const int macro = macroIndexOfTarget(target);
    return macro >= 0 && macro != knob && knobs[static_cast<size_t>(macro)].source != BandOff;
}

std::vector<int> knobOrder(const KnobSet&, const KnobReach& reach) {
    std::vector<int> order;
    std::array<bool, kKnobCount> done{};
    for (int round = 0; round < kKnobCount; ++round) {
        bool picked = false;
        for (int i = 0; i < kKnobCount; ++i) {
            if (done[static_cast<size_t>(i)]) {
                continue;
            }
            bool ready = true;
            for (int j = 0; j < kKnobCount && ready; ++j) {
                if (j != i && !done[static_cast<size_t>(j)] && reach[static_cast<size_t>(j)][static_cast<size_t>(i)] && !reach[static_cast<size_t>(i)][static_cast<size_t>(j)]) {
                    ready = false;
                }
            }
            if (ready) {
                done[static_cast<size_t>(i)] = true;
                order.push_back(i);
                picked = true;
            }
        }
        if (!picked) {
            break;
        }
    }
    for (int i = 0; i < kKnobCount; ++i) {
        if (!done[static_cast<size_t>(i)]) {
            order.push_back(i);
        }
    }
    return order;
}

BindingRefusal checkNewBinding(const KnobSet& knobs, int knob, const std::string& target) {
    if (knob < 0 || knob >= kKnobCount || target.empty() || target.size() > kMaxTargetText) {
        return BindingRefusal::Empty;
    }
    const Knob& entry = knobs[static_cast<size_t>(knob)];
    if (entry.bindings.size() >= kMaxKnobBindings) {
        return BindingRefusal::Full;
    }
    for (const KnobBinding& binding : entry.bindings) {
        if (binding.target == target) {
            return BindingRefusal::Duplicate;
        }
    }
    if (!scopeAllowsTarget(entry.scope, entry.scopeIndex, target)) {
        return BindingRefusal::Scope;
    }
    if (bindingWouldLoop(knobs, knob, target)) {
        return BindingRefusal::Loop;
    }
    if (targetClaimed(knobs, knob, target)) {
        return BindingRefusal::Taken;
    }
    return BindingRefusal::None;
}

bool addBinding(KnobSet& knobs, int knob, const std::string& target, BindingRefusal* why) {
    const BindingRefusal refusal = checkNewBinding(knobs, knob, target);
    if (why != nullptr) {
        *why = refusal;
    }
    if (refusal != BindingRefusal::None) {
        return false;
    }
    KnobBinding binding;
    binding.target = target;
    knobs[static_cast<size_t>(knob)].bindings.push_back(std::move(binding));
    return true;
}

int knobsOwnedBy(const KnobSet& knobs, KnobScope scope, int scopeIndex) {
    int count = 0;
    for (const Knob& knob : knobs) {
        if (knob.scope == scope && knob.scopeIndex == scopeIndex && !knobIsDefault(knob)) {
            ++count;
        }
    }
    return count;
}

int freeKnob(const KnobSet& knobs) {
    for (int i = 0; i < kKnobCount; ++i) {
        if (knobIsDefault(knobs[static_cast<size_t>(i)])) {
            return i;
        }
    }
    return -1;
}

}
