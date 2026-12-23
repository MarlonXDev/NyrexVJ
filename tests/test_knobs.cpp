#include "check.hpp"
#include "core/composition.hpp"
#include "core/knob.hpp"
#include "core/knob_runner.hpp"
#include "core/preset.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace nvj;

namespace {

bool close(float a, float b, float tolerance = 1e-4f) {
    return std::fabs(a - b) <= tolerance;
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.compare(0, prefix.size(), prefix) == 0;
}

class FakeHost final : public KnobHost {
public:
    bool usable(const std::string& target, bool& toggle) const override {
        toggle = target.size() >= 7 && target.compare(target.size() - 7, 7, "/bypass") == 0;
        if (target == "master/bpm" || target.find("/clip/") != std::string::npos || target.find("/clear") != std::string::npos) {
            return false;
        }
        return startsWith(target, "layer/") || startsWith(target, "master/") || startsWith(target, "macro/") || startsWith(target, "mixer/");
    }
    bool read(const std::string& target, float& value) const override {
        const auto it = values.find(target);
        value = it == values.end() ? 0.0f : it->second;
        return true;
    }
    bool write(const std::string& target, float value) override {
        values[target] = value;
        ++writes;
        return true;
    }
    bool heldElsewhere(const std::string& target) const override { return held.count(target) != 0; }
    float source(int band) const override { return band >= 0 && band < AudioBandCount ? sources[static_cast<size_t>(band)] : 0.0f; }

    float get(const std::string& target) const {
        const auto it = values.find(target);
        return it == values.end() ? -1.0f : it->second;
    }

    std::map<std::string, float> values;
    std::set<std::string> held;
    std::array<float, AudioBandCount> sources{};
    int writes = 0;
};

KnobSet makeKnobs() {
    return KnobSet{};
}

void addTarget(KnobSet& knobs, int knob, const std::string& target, float low = 0.0f, float high = 1.0f, bool invert = false) {
    KnobBinding binding;
    binding.target = target;
    binding.outLow = low;
    binding.outHigh = high;
    binding.invert = invert;
    knobs[static_cast<size_t>(knob)].bindings.push_back(binding);
}

void frame(KnobRunner& runner, const KnobSet& knobs, FakeHost& host, int deck = 0) {
    runner.update(knobs, deck, true, host);
}

void testDefaults() {
    const KnobSet knobs = makeKnobs();
    CHECK(knobsAreDefault(knobs));
    CHECK(!knobsInUse(knobs));
    CHECK(knobs[0].inLow == 0.0f && knobs[0].inHigh == 1.0f);
    CHECK(kMacroCount == kKnobCount);
    Knob named;
    named.name = "Drop";
    CHECK(!knobIsDefault(named));
    Knob source;
    source.source = BandLfo1;
    CHECK(knobInUse(source));
}

void testDialRange() {
    KnobBinding binding;
    binding.dialLow = 0.0f;
    binding.dialHigh = 0.5f;
    CHECK(close(bindingValue(binding, 0.25f), 0.5f));
    CHECK(close(bindingValue(binding, 0.75f), 1.0f));
    binding.dialLow = 0.5f;
    binding.dialHigh = 1.0f;
    CHECK(close(bindingValue(binding, 0.25f), 0.0f));
    CHECK(close(bindingValue(binding, 0.75f), 0.5f));
    Knob knob;
    knob.bindings.push_back(binding);
    knob.bindings[0].target = "layer/1/opacity";
    knob.bindings[0].dialLow = 0.9f;
    knob.bindings[0].dialHigh = 0.2f;
    normalizeKnob(knob);
    CHECK(knob.bindings[0].dialHigh > knob.bindings[0].dialLow);
    KnobSet set{};
    CHECK(freeKnob(set) == 0);
    set[0].scope = KnobScope::Layer;
    set[0].scopeIndex = 2;
    set[5].scope = KnobScope::Layer;
    set[5].scopeIndex = 2;
    CHECK(knobsOwnedBy(set, KnobScope::Layer, 2) == 2);
    CHECK(knobsOwnedBy(set, KnobScope::Layer, 3) == 0);
    CHECK(freeKnob(set) == 1);
    CHECK(kKnobCount == 64 && kKnobCount % kKnobPage == 0);
}

void testCurveEndpoints() {
    KnobBinding binding;
    CHECK(close(bindingValue(binding, 0.0f), 0.0f));
    CHECK(close(bindingValue(binding, 1.0f), 1.0f));
    CHECK(close(bindingValue(binding, 0.25f), 0.25f));
    CHECK(close(bindingValue(binding, -1.0f), 0.0f));
    CHECK(close(bindingValue(binding, 7.0f), 1.0f));
    CHECK(close(bindingValue(binding, std::numeric_limits<float>::quiet_NaN()), 0.0f));

    binding.curve = {Keyframe{0.0, 0.2f, KeyShape::Linear}, Keyframe{0.5, 0.9f, KeyShape::Linear}, Keyframe{1.0, 0.4f, KeyShape::Linear}};
    normalizeCurve(binding.curve);
    CHECK(binding.curve.size() == 3);
    CHECK(close(bindingValue(binding, 0.0f), 0.2f));
    CHECK(close(bindingValue(binding, 0.5f), 0.9f));
    CHECK(close(bindingValue(binding, 1.0f), 0.4f));
    CHECK(close(bindingValue(binding, 0.25f), 0.55f));
    CHECK(close(bindingValue(binding, 0.75f), 0.65f));

    binding.curve = {Keyframe{0.0, 0.0f, KeyShape::Smooth}, Keyframe{1.0, 1.0f, KeyShape::Linear}};
    normalizeCurve(binding.curve);
    CHECK(binding.curve.size() == 2);
    CHECK(close(bindingValue(binding, 0.0f), 0.0f));
    CHECK(close(bindingValue(binding, 0.5f), 0.5f));
    CHECK(close(bindingValue(binding, 0.25f), 0.15625f));
    CHECK(close(bindingValue(binding, 1.0f), 1.0f));

    binding.curve = {Keyframe{0.0, 0.0f, KeyShape::Hold}, Keyframe{0.5, 1.0f, KeyShape::Hold}, Keyframe{1.0, 0.0f, KeyShape::Linear}};
    normalizeCurve(binding.curve);
    CHECK(close(bindingValue(binding, 0.0f), 0.0f));
    CHECK(close(bindingValue(binding, 0.49f), 0.0f));
    CHECK(close(bindingValue(binding, 0.5f), 1.0f));
    CHECK(close(bindingValue(binding, 0.99f), 1.0f));
    CHECK(close(bindingValue(binding, 1.0f), 0.0f));
}

void testCurveNormalize() {
    std::vector<Keyframe> curve = {Keyframe{0.8, 0.5f, KeyShape::Linear}, Keyframe{0.3, 0.1f, KeyShape::Linear}};
    normalizeCurve(curve);
    CHECK(curve.size() == 2);
    CHECK(curve.front().seconds == 0.0 && curve.back().seconds == 1.0);
    CHECK(close(curve.front().value, 0.1f) && close(curve.back().value, 0.5f));

    curve = {Keyframe{0.0, 0.0f, KeyShape::Linear}, Keyframe{0.001, 0.7f, KeyShape::Linear}, Keyframe{1.0, 1.0f, KeyShape::Linear}};
    normalizeCurve(curve);
    CHECK(curve.empty());

    curve = {Keyframe{0.0, 0.0f, KeyShape::Linear}};
    normalizeCurve(curve);
    CHECK(curve.empty());

    curve = {Keyframe{-3.0, -2.0f, KeyShape::Linear}, Keyframe{9.0, 5.0f, KeyShape::Linear}};
    normalizeCurve(curve);
    CHECK(curve.empty());
    curve = {Keyframe{-3.0, -2.0f, KeyShape::Linear}, Keyframe{9.0, 0.5f, KeyShape::Smooth}};
    normalizeCurve(curve);
    CHECK(curve.size() == 2 && curve.front().seconds == 0.0 && curve.front().value == 0.0f && curve.back().seconds == 1.0 && close(curve.back().value, 0.5f));

    curve.clear();
    for (int i = 0; i < 40; ++i) {
        curve.push_back(Keyframe{static_cast<double>(i) / 39.0, static_cast<float>(i % 2), KeyShape::Linear});
    }
    normalizeCurve(curve);
    CHECK(curve.size() <= kMaxCurveKeys);
    CHECK(curve.front().seconds == 0.0 && curve.back().seconds == 1.0);
    for (size_t i = 1; i < curve.size(); ++i) {
        CHECK(curve[i].seconds - curve[i - 1].seconds >= kMinCurveGap - 1e-9);
    }

    curve = {Keyframe{std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<float>::quiet_NaN(), KeyShape::Linear}, Keyframe{1.0, 1.0f, KeyShape::Linear}};
    normalizeCurve(curve);
    CHECK(curve.empty());

    CHECK(curveIsStraight(straightCurve()));
    CHECK(curveIsStraight({}));
}

void testRanges() {
    Knob knob;
    knob.inLow = 0.25f;
    knob.inHigh = 0.75f;
    CHECK(close(knobInput(knob, 0.25f), 0.0f));
    CHECK(close(knobInput(knob, 0.5f), 0.5f));
    CHECK(close(knobInput(knob, 0.75f), 1.0f));
    CHECK(close(knobInput(knob, 0.0f), 0.0f));
    CHECK(close(knobInput(knob, 1.0f), 1.0f));

    KnobBinding binding;
    binding.outLow = 0.2f;
    binding.outHigh = 0.8f;
    CHECK(close(bindingValue(binding, 0.0f), 0.2f));
    CHECK(close(bindingValue(binding, 1.0f), 0.8f));
    CHECK(close(bindingValue(binding, 0.5f), 0.5f));
    binding.invert = true;
    CHECK(close(bindingValue(binding, 0.0f), 0.8f));
    CHECK(close(bindingValue(binding, 1.0f), 0.2f));
    binding.outLow = 0.9f;
    binding.outHigh = 0.1f;
    binding.invert = false;
    CHECK(close(bindingValue(binding, 0.0f), 0.9f));
    CHECK(close(bindingValue(binding, 1.0f), 0.1f));

    Knob damaged;
    damaged.inLow = 0.9f;
    damaged.inHigh = 0.1f;
    normalizeKnob(damaged);
    CHECK(damaged.inHigh - damaged.inLow >= kMinKnobRange - 1e-6f);
    CHECK(damaged.inLow >= 0.0f && damaged.inHigh <= 1.0f);
    damaged.inLow = std::numeric_limits<float>::quiet_NaN();
    damaged.inHigh = std::numeric_limits<float>::infinity();
    normalizeKnob(damaged);
    CHECK(damaged.inLow == 0.0f && damaged.inHigh == 1.0f);
}

void testMultipleBindings() {
    KnobSet knobs = makeKnobs();
    addTarget(knobs, 0, "layer/1/opacity");
    addTarget(knobs, 0, "layer/2/opacity", 0.2f, 0.6f);
    addTarget(knobs, 0, "master/level", 0.0f, 1.0f, true);
    addTarget(knobs, 0, "layer/3/scale");
    knobs[0].bindings[3].curve = {Keyframe{0.0, 0.0f, KeyShape::Hold}, Keyframe{0.5, 1.0f, KeyShape::Hold}, Keyframe{1.0, 1.0f, KeyShape::Linear}};
    addTarget(knobs, 0, "layer/1/bypass");

    KnobRunner runner;
    FakeHost host;
    host.values["macro/1"] = 0.5f;
    frame(runner, knobs, host);
    CHECK(close(host.get("layer/1/opacity"), 0.5f));
    CHECK(close(host.get("layer/2/opacity"), 0.4f));
    CHECK(close(host.get("master/level"), 0.5f));
    CHECK(close(host.get("layer/3/scale"), 1.0f));
    CHECK(host.get("layer/1/bypass") == 1.0f);
    for (size_t b = 0; b < 5; ++b) {
        CHECK(runner.bindingStatus(0, b) == KnobStatus::Following);
    }

    host.values["macro/1"] = 0.0f;
    frame(runner, knobs, host);
    CHECK(close(host.get("layer/1/opacity"), 0.0f));
    CHECK(close(host.get("layer/2/opacity"), 0.2f));
    CHECK(close(host.get("master/level"), 1.0f));
    CHECK(close(host.get("layer/3/scale"), 0.0f));
    CHECK(host.get("layer/1/bypass") == 0.0f);

    const int before = host.writes;
    frame(runner, knobs, host);
    frame(runner, knobs, host);
    CHECK(host.writes == before);

    host.values["macro/1"] = 1.0f;
    frame(runner, knobs, host);
    CHECK(close(host.get("layer/1/opacity"), 1.0f));
    CHECK(close(host.get("layer/2/opacity"), 0.6f));
    CHECK(close(host.get("master/level"), 0.0f));
}

void testManualPriority() {
    KnobSet knobs = makeKnobs();
    addTarget(knobs, 0, "layer/1/opacity");
    addTarget(knobs, 0, "layer/2/opacity");
    KnobRunner runner;
    FakeHost host;
    host.values["macro/1"] = 0.3f;
    frame(runner, knobs, host);
    CHECK(close(host.get("layer/1/opacity"), 0.3f));

    host.values["layer/1/opacity"] = 0.9f;
    host.values["macro/1"] = 0.6f;
    frame(runner, knobs, host);
    CHECK(close(host.get("layer/1/opacity"), 0.9f));
    CHECK(close(host.get("layer/2/opacity"), 0.6f));
    CHECK(runner.bindingStatus(0, 0) == KnobStatus::Overridden);
    CHECK(runner.bindingStatus(0, 1) == KnobStatus::Following);
    CHECK(runner.overriddenCount() == 1);
    CHECK(runner.overrides() == 1);

    host.values["macro/1"] = 0.1f;
    frame(runner, knobs, host);
    frame(runner, knobs, host);
    CHECK(close(host.get("layer/1/opacity"), 0.9f));
    CHECK(close(host.get("layer/2/opacity"), 0.1f));

    runner.release(0);
    CHECK(runner.overriddenCount() == 0);
    frame(runner, knobs, host);
    CHECK(close(host.get("layer/1/opacity"), 0.1f));
    CHECK(runner.bindingStatus(0, 0) == KnobStatus::Following);

    host.values["layer/2/opacity"] = 0.77f;
    frame(runner, knobs, host);
    CHECK(runner.knobOverridden(0));
    runner.releaseAll();
    CHECK(!runner.knobOverridden(0));
}

void testSourceAndHand() {
    KnobSet knobs = makeKnobs();
    knobs[1].source = BandLfo1;
    addTarget(knobs, 1, "layer/1/opacity");
    KnobRunner runner;
    FakeHost host;
    host.sources[BandLfo1] = 0.25f;
    frame(runner, knobs, host);
    CHECK(close(host.get("macro/2"), 0.25f));
    CHECK(close(host.get("layer/1/opacity"), 0.25f));
    CHECK(runner.sourceStatus(1) == KnobStatus::Following);

    host.sources[BandLfo1] = 0.8f;
    frame(runner, knobs, host);
    CHECK(close(host.get("macro/2"), 0.8f));
    CHECK(close(host.get("layer/1/opacity"), 0.8f));

    host.values["macro/2"] = 0.1f;
    host.sources[BandLfo1] = 0.9f;
    frame(runner, knobs, host);
    CHECK(runner.sourceStatus(1) == KnobStatus::Overridden);
    CHECK(close(host.get("macro/2"), 0.1f));
    CHECK(close(host.get("layer/1/opacity"), 0.1f));
    host.sources[BandLfo1] = 0.2f;
    frame(runner, knobs, host);
    CHECK(close(host.get("macro/2"), 0.1f));

    runner.release(1);
    frame(runner, knobs, host);
    CHECK(close(host.get("macro/2"), 0.2f));
    CHECK(close(host.get("layer/1/opacity"), 0.2f));
}

void testLoopsRefused() {
    KnobSet knobs = makeKnobs();
    BindingRefusal why = BindingRefusal::None;
    CHECK(!addBinding(knobs, 0, "macro/1", &why));
    CHECK(why == BindingRefusal::Loop);
    CHECK(addBinding(knobs, 0, "macro/2", &why));
    CHECK(addBinding(knobs, 1, "macro/3", &why));
    CHECK(!addBinding(knobs, 1, "macro/1", &why));
    CHECK(why == BindingRefusal::Loop);
    CHECK(!addBinding(knobs, 2, "macro/1", &why));
    CHECK(why == BindingRefusal::Loop);
    CHECK(!addBinding(knobs, 2, "macro/2", &why));
    CHECK(why == BindingRefusal::Loop);
    CHECK(addBinding(knobs, 2, "macro/4", &why));
    CHECK(bindingWouldLoop(knobs, 3, "macro/1"));
    CHECK(!bindingWouldLoop(knobs, 3, "macro/5"));
    CHECK(!bindingWouldLoop(knobs, 3, "layer/1/opacity"));

    KnobSet viaSource = makeKnobs();
    viaSource[0].source = BandMacro2;
    CHECK(!addBinding(viaSource, 0, "macro/2", &why));
    CHECK(why == BindingRefusal::Loop);
    CHECK(addBinding(viaSource, 1, "macro/3", &why));
    viaSource[2].source = BandMacro1;
    CHECK(bindingWouldLoop(viaSource, 1, "macro/1") == false);

    KnobSet damaged = makeKnobs();
    addTarget(damaged, 0, "macro/2");
    addTarget(damaged, 1, "macro/1");
    addTarget(damaged, 1, "layer/1/opacity");
    KnobRunner runner;
    FakeHost host;
    host.values["macro/1"] = 0.7f;
    host.values["macro/2"] = 0.4f;
    frame(runner, damaged, host);
    CHECK(runner.bindingStatus(0, 0) == KnobStatus::Loop);
    CHECK(runner.bindingStatus(1, 0) == KnobStatus::Loop);
    CHECK(close(host.get("macro/1"), 0.7f));
    CHECK(close(host.get("macro/2"), 0.4f));
    CHECK(runner.bindingStatus(1, 1) == KnobStatus::Following);
    CHECK(close(host.get("layer/1/opacity"), 0.4f));

    KnobSet sourceLoop = makeKnobs();
    sourceLoop[0].source = BandMacro1;
    KnobRunner second;
    FakeHost other;
    other.values["macro/1"] = 0.5f;
    frame(second, sourceLoop, other);
    CHECK(second.sourceStatus(0) == KnobStatus::Loop);
    CHECK(other.writes == 0);
}

void testChain() {
    KnobSet knobs = makeKnobs();
    addTarget(knobs, 2, "macro/1");
    addTarget(knobs, 0, "macro/5", 0.0f, 0.5f);
    addTarget(knobs, 4, "layer/1/opacity");
    const KnobReach reach = knobReach(knobs);
    const std::vector<int> order = knobOrder(knobs, reach);
    CHECK(order.size() == static_cast<size_t>(kKnobCount));
    size_t pos2 = 99;
    size_t pos0 = 99;
    size_t pos4 = 99;
    for (size_t i = 0; i < order.size(); ++i) {
        pos2 = order[i] == 2 ? i : pos2;
        pos0 = order[i] == 0 ? i : pos0;
        pos4 = order[i] == 4 ? i : pos4;
    }
    CHECK(pos2 < pos0 && pos0 < pos4);

    KnobRunner runner;
    FakeHost host;
    host.values["macro/3"] = 1.0f;
    frame(runner, knobs, host);
    CHECK(close(host.get("macro/1"), 1.0f));
    CHECK(close(host.get("macro/5"), 0.5f));
    CHECK(close(host.get("layer/1/opacity"), 0.5f));
}

void testTaken() {
    KnobSet knobs = makeKnobs();
    addTarget(knobs, 0, "layer/1/opacity");
    addTarget(knobs, 3, "layer/1/opacity");
    KnobRunner runner;
    FakeHost host;
    host.values["macro/1"] = 0.2f;
    host.values["macro/4"] = 0.9f;
    frame(runner, knobs, host);
    frame(runner, knobs, host);
    CHECK(runner.bindingStatus(0, 0) == KnobStatus::Following);
    CHECK(runner.bindingStatus(3, 0) == KnobStatus::Taken);
    CHECK(close(host.get("layer/1/opacity"), 0.2f));
    CHECK(runner.overriddenCount() == 0);

    BindingRefusal why = BindingRefusal::None;
    CHECK(!addBinding(knobs, 5, "layer/1/opacity", &why));
    CHECK(why == BindingRefusal::Taken);
    CHECK(!addBinding(knobs, 0, "layer/1/opacity", &why));
    CHECK(why == BindingRefusal::Duplicate);

    KnobSet driven = makeKnobs();
    driven[1].source = BandLfo1;
    CHECK(!addBinding(driven, 0, "macro/2", &why));
    CHECK(why == BindingRefusal::Taken);
}

void testScopes() {
    KnobSet knobs = makeKnobs();
    knobs[0].scope = KnobScope::Layer;
    knobs[0].scopeIndex = 1;
    addTarget(knobs, 0, "layer/2/opacity");
    addTarget(knobs, 0, "layer/1/opacity");
    addTarget(knobs, 0, "master/level");
    knobs[1].scope = KnobScope::Master;
    addTarget(knobs, 1, "master/level");
    addTarget(knobs, 1, "mixer/crossfader");
    addTarget(knobs, 1, "layer/1/opacity");
    knobs[2].scope = KnobScope::Deck;
    knobs[2].scopeIndex = 3;
    addTarget(knobs, 2, "layer/4/opacity");

    KnobRunner runner;
    FakeHost host;
    host.values["macro/1"] = 0.5f;
    host.values["macro/2"] = 0.5f;
    host.values["macro/3"] = 0.5f;
    frame(runner, knobs, host, 0);
    CHECK(runner.bindingStatus(0, 0) == KnobStatus::Following);
    CHECK(runner.bindingStatus(0, 1) == KnobStatus::OutOfScope);
    CHECK(runner.bindingStatus(0, 2) == KnobStatus::OutOfScope);
    CHECK(host.get("layer/1/opacity") == -1.0f);
    CHECK(close(host.get("layer/2/opacity"), 0.5f));
    CHECK(runner.bindingStatus(1, 0) == KnobStatus::Following);
    CHECK(runner.bindingStatus(1, 1) == KnobStatus::Following);
    CHECK(runner.bindingStatus(1, 2) == KnobStatus::OutOfScope);
    CHECK(runner.bindingStatus(2, 0) == KnobStatus::Inactive);
    CHECK(host.get("layer/4/opacity") == -1.0f);

    frame(runner, knobs, host, 3);
    CHECK(runner.bindingStatus(2, 0) == KnobStatus::Following);
    CHECK(close(host.get("layer/4/opacity"), 0.5f));

    CHECK(scopeAllowsTarget(KnobScope::Project, 0, "layer/4/opacity"));
    CHECK(scopeAllowsTarget(KnobScope::Layer, 3, "layer/4/opacity"));
    CHECK(!scopeAllowsTarget(KnobScope::Layer, 3, "layer/1/opacity"));
    CHECK(!scopeAllowsTarget(KnobScope::Layer, 0, "layer/10/opacity"));
    CHECK(scopeAllowsTarget(KnobScope::Master, 0, "mixer/crossfader"));
    CHECK(!scopeAllowsTarget(KnobScope::Master, 0, "macro/1"));
    CHECK(scopeAllowsTarget(KnobScope::Clip, 2 * kColumnCount + 5, "layer/3/opacity"));
    CHECK(!scopeAllowsTarget(KnobScope::Clip, 2 * kColumnCount + 5, "layer/2/opacity"));
    CHECK(scopeAllowsTarget(KnobScope::Group, 1, "layer/4/speed") && !scopeAllowsTarget(KnobScope::Group, 1, "master/level"));
    CHECK(knobScopeFromName(knobScopeName(KnobScope::Clip)) == KnobScope::Clip && knobScopeFromName("group") == KnobScope::Group);
    Knob wide;
    wide.scope = KnobScope::Clip;
    wide.scopeIndex = 9999;
    normalizeKnob(wide);
    CHECK(wide.scopeIndex == kLayerCount * kColumnCount - 1);

    Knob deck;
    deck.scope = KnobScope::Deck;
    deck.scopeIndex = 5;
    CHECK(!scopeActive(deck, 4) && scopeActive(deck, 5));

    BindingRefusal why = BindingRefusal::None;
    KnobSet fresh = makeKnobs();
    fresh[0].scope = KnobScope::Layer;
    fresh[0].scopeIndex = 0;
    CHECK(!addBinding(fresh, 0, "layer/2/opacity", &why));
    CHECK(why == BindingRefusal::Scope);
    CHECK(addBinding(fresh, 0, "layer/1/opacity", &why));
}

void testHeldAndUnusable() {
    KnobSet knobs = makeKnobs();
    addTarget(knobs, 0, "layer/1/opacity");
    addTarget(knobs, 0, "layer/1/clip/1");
    addTarget(knobs, 0, "nothing/here");
    addTarget(knobs, 0, "master/bpm");
    KnobRunner runner;
    FakeHost host;
    host.held.insert("layer/1/opacity");
    host.values["macro/1"] = 0.5f;
    frame(runner, knobs, host);
    CHECK(runner.bindingStatus(0, 0) == KnobStatus::Held);
    CHECK(runner.bindingStatus(0, 1) == KnobStatus::Unusable);
    CHECK(runner.bindingStatus(0, 2) == KnobStatus::Unusable);
    CHECK(runner.bindingStatus(0, 3) == KnobStatus::Unusable);
    CHECK(host.writes == 0);
    host.held.clear();
    frame(runner, knobs, host);
    CHECK(runner.bindingStatus(0, 0) == KnobStatus::Following);
    CHECK(close(host.get("layer/1/opacity"), 0.5f));
}

void testPauseAndDeckSwitch() {
    KnobSet knobs = makeKnobs();
    addTarget(knobs, 0, "layer/1/opacity");
    KnobRunner runner;
    FakeHost host;
    host.values["macro/1"] = 0.5f;
    frame(runner, knobs, host);
    CHECK(close(host.get("layer/1/opacity"), 0.5f));

    host.values["layer/1/opacity"] = 0.1f;
    runner.update(knobs, 0, false, host);
    CHECK(runner.bindingStatus(0, 0) == KnobStatus::Paused);
    CHECK(close(host.get("layer/1/opacity"), 0.1f));
    runner.update(knobs, 0, true, host);
    CHECK(runner.bindingStatus(0, 0) == KnobStatus::Following);
    CHECK(close(host.get("layer/1/opacity"), 0.5f));

    host.values["layer/1/opacity"] = 0.8f;
    frame(runner, knobs, host);
    CHECK(runner.knobOverridden(0));
    frame(runner, knobs, host, 2);
    CHECK(!runner.knobOverridden(0));
    CHECK(close(host.get("layer/1/opacity"), 0.5f));

    KnobSet edited = knobs;
    host.values["layer/1/opacity"] = 0.3f;
    frame(runner, edited, host, 2);
    CHECK(runner.knobOverridden(0));
    edited[0].bindings[0].outHigh = 0.5f;
    frame(runner, edited, host, 2);
    CHECK(!runner.knobOverridden(0));
    CHECK(close(host.get("layer/1/opacity"), 0.25f));

    runner.idle();
    CHECK(runner.overriddenCount() == 0);
}

void testMovedPlacesKeepTheHand() {
    KnobSet knobs = makeKnobs();
    FakeHost host;
    KnobRunner runner;
    addTarget(knobs, 0, "layer/2/opacity");
    host.values["macro/1"] = 0.5f;
    frame(runner, knobs, host, 2);
    CHECK(close(host.get("layer/2/opacity"), 0.5f));
    host.values["layer/2/opacity"] = 0.9f;
    frame(runner, knobs, host, 2);
    CHECK(runner.knobOverridden(0));

    std::vector<int> decks = {1, 2, 0};
    runner.follow(knobs, decks);
    frame(runner, knobs, host, 0);
    CHECK(runner.knobOverridden(0) && close(host.get("layer/2/opacity"), 0.9f));

    knobs[0].bindings[0].target = "layer/3/opacity";
    host.values["layer/3/opacity"] = 0.9f;
    host.values["layer/2/opacity"] = 0.2f;
    runner.follow(knobs, {});
    frame(runner, knobs, host, 0);
    CHECK(runner.knobOverridden(0) && close(host.get("layer/3/opacity"), 0.9f) && close(host.get("layer/2/opacity"), 0.2f));

    frame(runner, knobs, host, 1);
    CHECK(!runner.knobOverridden(0) && close(host.get("layer/3/opacity"), 0.5f));
}

void testNormalizeKnob() {
    Knob knob;
    knob.name = std::string(60, 'a');
    knob.scope = KnobScope::Layer;
    knob.scopeIndex = 99;
    knob.source = 9999;
    for (int i = 0; i < 40; ++i) {
        KnobBinding binding;
        binding.target = "layer/1/param" + std::to_string(i % 20);
        binding.outLow = i % 2 == 0 ? -4.0f : 0.5f;
        binding.outHigh = i % 3 == 0 ? 9.0f : 0.5f;
        knob.bindings.push_back(binding);
    }
    KnobBinding empty;
    knob.bindings.push_back(empty);
    KnobBinding longTarget;
    longTarget.target = std::string(500, 'x');
    knob.bindings.push_back(longTarget);
    normalizeKnob(knob);
    CHECK(knob.name.size() == kMaxKnobName);
    CHECK(knob.scopeIndex == kLayerCount - 1);
    CHECK(knob.source == BandOff);
    CHECK(knob.bindings.size() <= kMaxKnobBindings);
    for (const KnobBinding& binding : knob.bindings) {
        CHECK(!binding.target.empty() && binding.target.size() <= kMaxTargetText);
        CHECK(binding.outLow >= 0.0f && binding.outLow <= 1.0f && binding.outHigh >= 0.0f && binding.outHigh <= 1.0f);
    }

    Knob utf;
    utf.name = std::string(23, 'a') + "\xC3\xA4\xC3\xB6";
    normalizeKnob(utf);
    CHECK(utf.name.size() == 23);

    Knob control;
    control.name = "a\nb\tc";
    normalizeKnob(control);
    CHECK(control.name == "abc");
}

void testJson() {
    auto comp = std::make_unique<Composition>();
    const std::string plain = compositionToJson(*comp);
    CHECK(plain.find("\"knobs\"") == std::string::npos);

    Knob& a = comp->modulators.knobs[0];
    a.name = "Drop";
    a.scope = KnobScope::Deck;
    a.scopeIndex = 2;
    a.source = BandLfo2;
    a.inLow = 0.125f;
    a.inHigh = 0.875f;
    KnobBinding first;
    first.target = "layer/1/opacity";
    first.outLow = 0.25f;
    first.outHigh = 0.75f;
    first.invert = true;
    first.curve = {Keyframe{0.0, 0.0f, KeyShape::Smooth}, Keyframe{0.5, 0.75f, KeyShape::Hold}, Keyframe{1.0, 1.0f, KeyShape::Linear}};
    a.bindings.push_back(first);
    KnobBinding second;
    second.target = "master/level";
    a.bindings.push_back(second);
    comp->modulators.knobs[3].name = "Only a name";
    comp->modulators.macros[0] = 0.5f;

    const std::string text = compositionToJson(*comp);
    CHECK(text.find("\"knobs\"") != std::string::npos);
    auto back = std::make_unique<Composition>();
    std::string error;
    CHECK(compositionFromJson(text, *back, error));
    CHECK(back->modulators.knobs == comp->modulators.knobs);
    CHECK(back->modulators.macros == comp->modulators.macros);
    CHECK(compositionToJson(*back) == text);

    auto old = std::make_unique<Composition>();
    CHECK(compositionFromJson(plain, *old, error));
    CHECK(knobsAreDefault(old->modulators.knobs));
    CHECK(compositionToJson(*old) == plain);

    nlohmann::json doc = nlohmann::json::parse(text);
    doc["modulators"].erase("knobs");
    auto migrated = std::make_unique<Composition>();
    CHECK(compositionFromJson(doc.dump(), *migrated, error));
    CHECK(knobsAreDefault(migrated->modulators.knobs));
    CHECK(close(migrated->modulators.macros[0], 0.5f));
}

void testJsonDamaged() {
    auto comp = std::make_unique<Composition>();
    nlohmann::json doc = nlohmann::json::parse(compositionToJson(*comp));
    nlohmann::json bindings = nlohmann::json::array();
    for (int i = 0; i < 40; ++i) {
        bindings.push_back({{"target", "layer/1/hue" + std::to_string(i)}, {"outLow", -3}, {"outHigh", 99}, {"invert", "yes"}, {"curve", nlohmann::json::array({1, "a", {{"x", 7}, {"y", -1}}})}});
    }
    bindings.push_back(5);
    bindings.push_back({{"target", 5}});
    nlohmann::json knobs = nlohmann::json::array();
    knobs.push_back({{"name", 12}, {"scope", "nowhere"}, {"scopeIndex", 900}, {"source", "no such band"}, {"inLow", "x"}, {"inHigh", 7}, {"bindings", bindings}});
    knobs.push_back("junk");
    knobs.push_back(nlohmann::json::array());
    for (int i = 0; i < 20; ++i) {
        knobs.push_back({{"name", "extra"}});
    }
    doc["modulators"]["knobs"] = knobs;
    std::string error;
    auto loaded = std::make_unique<Composition>();
    CHECK(compositionFromJson(doc.dump(), *loaded, error));
    const Knob& knob = loaded->modulators.knobs[0];
    CHECK(knob.scope == KnobScope::Project && knob.scopeIndex == 0 && knob.source == BandOff);
    CHECK(knob.bindings.size() == kMaxKnobBindings);
    for (const KnobBinding& binding : knob.bindings) {
        CHECK(binding.outLow >= 0.0f && binding.outHigh <= 1.0f);
        CHECK(binding.curve.empty() || binding.curve.size() >= 2);
    }
    CHECK(knob.inHigh - knob.inLow >= kMinKnobRange - 1e-6f);
    CHECK(loaded->modulators.knobs[1].name.empty());
    CHECK(loaded->modulators.knobs[2].name.empty());
    CHECK(loaded->modulators.knobs[7].name == "extra");
}

void testCopyAndSize() {
    auto comp = std::make_unique<Composition>();
    comp->modulators.knobs[0].name = "x";
    const Composition copy = *comp;
    CHECK(copy.modulators.knobs == comp->modulators.knobs);
    std::printf("Composition size: %zu bytes, Knob: %zu bytes\n", sizeof(Composition), sizeof(Knob));
}

void testCost() {
    KnobSet knobs = makeKnobs();
    for (int k = 0; k < kKnobCount; ++k) {
        for (int b = 0; b < static_cast<int>(kMaxKnobBindings); ++b) {
            KnobBinding binding;
            binding.target = "layer/" + std::to_string(b % 4 + 1) + "/fx/" + std::to_string(b / 4 + 1) + "/param/" + std::to_string(k % 4 + 1);
            binding.curve = {Keyframe{0.0, 0.0f, KeyShape::Smooth}, Keyframe{0.5, 0.8f, KeyShape::Linear}, Keyframe{1.0, 1.0f, KeyShape::Linear}};
            knobs[static_cast<size_t>(k)].bindings.push_back(binding);
        }
        knobs[static_cast<size_t>(k)].source = BandLfo1 + (k % 4);
    }
    for (Knob& knob : knobs) {
        normalizeKnob(knob);
    }
    KnobRunner runner;
    FakeHost host;
    const int frames = 2000;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < frames; ++i) {
        host.sources[BandLfo1] = 0.5f + 0.5f * std::sin(static_cast<float>(i) * 0.05f);
        host.sources[BandLfo2] = 0.5f + 0.5f * std::sin(static_cast<float>(i) * 0.07f);
        host.sources[BandLfo3] = 0.5f + 0.5f * std::sin(static_cast<float>(i) * 0.03f);
        host.sources[BandLfo4] = 0.5f + 0.5f * std::sin(static_cast<float>(i) * 0.11f);
        frame(runner, knobs, host);
    }
    const double micro = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / frames;
    std::printf("update with 8 knobs and 128 bindings: %.2f microseconds per frame, %llu writes\n", micro, runner.writes());
    CHECK(micro < 2000.0);
}

}

int main() {
    testDefaults();
    testCurveEndpoints();
    testDialRange();
    testCurveNormalize();
    testRanges();
    testMultipleBindings();
    testManualPriority();
    testSourceAndHand();
    testLoopsRefused();
    testChain();
    testTaken();
    testScopes();
    testHeldAndUnusable();
    testPauseAndDeckSwitch();
    testMovedPlacesKeepTheHand();
    testNormalizeKnob();
    testJson();
    testJsonDamaged();
    testCopyAndSize();
    testCost();
    return testing::finish();
}
