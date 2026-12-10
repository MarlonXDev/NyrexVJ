#include "check.hpp"
#include "control/control_targets.hpp"
#include "core/composition.hpp"
#include "core/mixer.hpp"
#include "core/preset.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace nvj;

namespace {

bool close(float a, float b, float tolerance = 1e-4f) {
    return std::fabs(a - b) <= tolerance;
}

void testGains() {
    CrossGains left = crossfaderGains(0.0f, CrossfaderCurve::Linear);
    CrossGains right = crossfaderGains(1.0f, CrossfaderCurve::Linear);
    CHECK(close(left.a, 1.0f) && close(left.b, 0.0f));
    CHECK(close(right.a, 0.0f) && close(right.b, 1.0f));
    CrossGains middle = crossfaderGains(0.5f, CrossfaderCurve::Linear);
    CHECK(close(middle.a, 0.5f) && close(middle.b, 0.5f));
    CrossGains quarter = crossfaderGains(0.25f, CrossfaderCurve::Linear);
    CHECK(close(quarter.a, 0.75f) && close(quarter.b, 0.25f));

    for (const CrossfaderCurve curve : {CrossfaderCurve::Linear, CrossfaderCurve::ConstantPower, CrossfaderCurve::BothInMiddle, CrossfaderCurve::Cut}) {
        const CrossGains a = crossfaderGains(0.0f, curve);
        const CrossGains b = crossfaderGains(1.0f, curve);
        CHECK(close(a.a, 1.0f) && close(a.b, 0.0f));
        CHECK(close(b.a, 0.0f) && close(b.b, 1.0f));
    }

    bool power = true;
    for (int i = 0; i <= 20; ++i) {
        const CrossGains g = crossfaderGains(static_cast<float>(i) / 20.0f, CrossfaderCurve::ConstantPower);
        power = power && close(g.a * g.a + g.b * g.b, 1.0f, 1e-3f);
    }
    CHECK(power);

    bool monotone = true;
    float lastA = 2.0f;
    float lastB = -1.0f;
    for (int i = 0; i <= 40; ++i) {
        for (const CrossfaderCurve curve : {CrossfaderCurve::Linear, CrossfaderCurve::ConstantPower, CrossfaderCurve::BothInMiddle}) {
            const CrossGains g = crossfaderGains(static_cast<float>(i) / 40.0f, curve);
            monotone = monotone && g.a >= -1e-6f && g.a <= 1.0f + 1e-6f && g.b >= -1e-6f && g.b <= 1.0f + 1e-6f;
        }
        const CrossGains g = crossfaderGains(static_cast<float>(i) / 40.0f, CrossfaderCurve::Linear);
        monotone = monotone && g.a <= lastA + 1e-6f && g.b >= lastB - 1e-6f;
        lastA = g.a;
        lastB = g.b;
    }
    CHECK(monotone);

    const CrossGains both = crossfaderGains(0.5f, CrossfaderCurve::BothInMiddle);
    CHECK(close(both.a, 1.0f) && close(both.b, 1.0f));
    const CrossGains bothLow = crossfaderGains(0.25f, CrossfaderCurve::BothInMiddle);
    CHECK(close(bothLow.a, 1.0f) && close(bothLow.b, 0.5f));

    const CrossGains cutLow = crossfaderGains(0.499f, CrossfaderCurve::Cut);
    const CrossGains cutHigh = crossfaderGains(0.5f, CrossfaderCurve::Cut);
    CHECK(close(cutLow.a, 1.0f) && close(cutLow.b, 0.0f));
    CHECK(close(cutHigh.a, 0.0f) && close(cutHigh.b, 1.0f));

    const CrossGains below = crossfaderGains(-3.0f, CrossfaderCurve::Linear);
    const CrossGains above = crossfaderGains(7.0f, CrossfaderCurve::Linear);
    CHECK(close(below.a, 1.0f) && close(below.b, 0.0f));
    CHECK(close(above.a, 0.0f) && close(above.b, 1.0f));
    const CrossGains notNumber = crossfaderGains(std::numeric_limits<float>::quiet_NaN(), CrossfaderCurve::Linear);
    CHECK(close(notNumber.a, 0.5f) && close(notNumber.b, 0.5f));
    const CrossGains infinite = crossfaderGains(std::numeric_limits<float>::infinity(), CrossfaderCurve::Linear);
    CHECK(close(infinite.a, 0.5f) && close(infinite.b, 0.5f));
}

void testNames() {
    for (int i = 0; i < kMixBusCount; ++i) {
        const MixBus bus = static_cast<MixBus>(i);
        CHECK(mixBusFromName(mixBusName(bus), MixBus::A) == bus);
    }
    for (int i = 0; i < kCrossfaderCurveCount; ++i) {
        const CrossfaderCurve curve = static_cast<CrossfaderCurve>(i);
        CHECK(crossfaderCurveFromName(crossfaderCurveName(curve), CrossfaderCurve::Cut) == curve);
    }
    CHECK(mixBusFromName("nonsense", MixBus::B) == MixBus::B);
    CHECK(mixBusFromName("", MixBus::A) == MixBus::A);
    CHECK(crossfaderCurveFromName("nonsense", CrossfaderCurve::ConstantPower) == CrossfaderCurve::ConstantPower);
    CHECK(crossfaderCurveFromName("", CrossfaderCurve::Cut) == CrossfaderCurve::Cut);
}

void testDefaults() {
    const auto compHeap = std::make_unique<Composition>();
    Composition& comp = *compHeap;
    CHECK(!mixIsActive(comp.layers));
    CHECK(comp.crossfader.position == 0.5f);
    CHECK(comp.crossfader.curve == CrossfaderCurve::Linear);
    CHECK(!comp.crossfader.neutralBelow);
    for (const Layer& layer : comp.layers) {
        CHECK(layer.bus == MixBus::Neutral && layer.group == 0);
    }
    for (const LayerGroup& group : comp.groups) {
        CHECK(group.bus == MixBus::Neutral && group.opacity == 1.0f && group.blend == BlendNormal && !group.bypass);
        for (const EffectSlot& slot : group.fx) {
            CHECK(slot.effect < 0);
        }
    }
    comp.layers[2].bus = MixBus::A;
    CHECK(mixIsActive(comp.layers));
    comp.layers[2].bus = MixBus::Neutral;
    comp.layers[1].group = 2;
    CHECK(mixIsActive(comp.layers));
    comp.layers[1].group = 9;
    CHECK(!layerInGroup(comp.layers[1]));
    CHECK(!mixIsActive(comp.layers));
}

void testBusOfLayer() {
    const auto compHeap = std::make_unique<Composition>();
    Composition& comp = *compHeap;
    comp.layers[0].bus = MixBus::B;
    CHECK(busOfLayer(comp.layers[0], comp.groups) == MixBus::B);
    comp.layers[0].group = 1;
    comp.groups[0].bus = MixBus::A;
    CHECK(busOfLayer(comp.layers[0], comp.groups) == MixBus::A);
    comp.groups[0].bus = MixBus::Neutral;
    CHECK(busOfLayer(comp.layers[0], comp.groups) == MixBus::Neutral);
}

void testUnits() {
    const auto compHeap = std::make_unique<Composition>();
    Composition& comp = *compHeap;
    std::array<MixUnit, kLayerCount> units{};
    int count = mixUnits(comp.layers, units);
    CHECK(count == kLayerCount);
    bool single = true;
    for (int i = 0; i < count; ++i) {
        single = single && units[static_cast<size_t>(i)].group == 0 && units[static_cast<size_t>(i)].count == 1 && units[static_cast<size_t>(i)].layers[0] == i;
    }
    CHECK(single);

    comp.layers[0].group = 1;
    comp.layers[2].group = 1;
    comp.layers[3].group = 2;
    count = mixUnits(comp.layers, units);
    CHECK(count == kLayerCount - 1);
    CHECK(units[0].group == 1 && units[0].count == 2 && units[0].layers[0] == 0 && units[0].layers[1] == 2);
    CHECK(units[1].group == 0 && units[1].count == 1 && units[1].layers[0] == 1);
    CHECK(units[2].group == 2 && units[2].count == 1 && units[2].layers[0] == 3);

    const auto allHeap = std::make_unique<Composition>();

    Composition& all = *allHeap;
    for (Layer& layer : all.layers) {
        layer.group = 1;
    }
    count = mixUnits(all.layers, units);
    CHECK(count == 1 && units[0].group == 1 && units[0].count == kLayerCount);
    bool ordered = true;
    for (int i = 0; i < kLayerCount; ++i) {
        ordered = ordered && units[0].layers[static_cast<size_t>(i)] == i;
    }
    CHECK(ordered);

    const auto mixedHeap = std::make_unique<Composition>();

    Composition& mixed = *mixedHeap;
    mixed.layers[1].group = 1;
    mixed.layers[3].group = 1;
    count = mixUnits(mixed.layers, units);
    CHECK(count == kLayerCount - 1);
    CHECK(units[0].group == 0 && units[0].layers[0] == 0);
    CHECK(units[1].group == 1 && units[1].count == 2 && units[1].layers[0] == 1 && units[1].layers[1] == 3);
    CHECK(units[2].group == 0 && units[2].layers[0] == 2);
}

void testClamps() {
    LayerGroup group;
    group.opacity = 7.0f;
    group.blend = 999;
    group.bus = static_cast<MixBus>(42);
    LayerGroup fixed = clampedGroup(group);
    CHECK(fixed.opacity == 1.0f && fixed.blend >= 0 && fixed.blend < BlendModeCount && fixed.bus == MixBus::Neutral);
    group.opacity = std::numeric_limits<float>::quiet_NaN();
    group.blend = -4;
    fixed = clampedGroup(group);
    CHECK(fixed.opacity == 1.0f && fixed.blend == 0);
    group.opacity = -2.0f;
    CHECK(clampedGroup(group).opacity == 0.0f);

    Crossfader fader;
    fader.position = 4.0f;
    fader.curve = static_cast<CrossfaderCurve>(99);
    Crossfader fixedFader = clampedCrossfader(fader);
    CHECK(fixedFader.position == 1.0f && fixedFader.curve == CrossfaderCurve::Linear);
    fader.position = std::numeric_limits<float>::quiet_NaN();
    CHECK(clampedCrossfader(fader).position == 0.5f);
    fader.position = -1.0f;
    CHECK(clampedCrossfader(fader).position == 0.0f);
}

void testPreset() {
    const auto baseHeap = std::make_unique<Composition>();
    Composition& base = *baseHeap;
    const std::string plain = compositionToJson(base);
    CHECK(plain.find("\"crossfader\"") == std::string::npos);
    CHECK(plain.find("\"groups\"") == std::string::npos);
    CHECK(plain.find("\"bus\"") == std::string::npos);

    const auto compHeap = std::make_unique<Composition>();

    Composition& comp = *compHeap;
    comp.layers[0].bus = MixBus::A;
    comp.layers[1].bus = MixBus::B;
    comp.layers[2].group = 1;
    comp.layers[3].group = 2;
    comp.groups[0].bus = MixBus::A;
    comp.groups[0].opacity = 0.4f;
    comp.groups[0].blend = BlendAdd;
    comp.groups[0].bypass = true;
    comp.groups[0].fx[0].effect = 3;
    comp.groups[0].fx[0].enabled = false;
    comp.groups[0].fx[0].params = {0.1f, 0.2f, 0.3f, 0.4f};
    comp.groups[1].bus = MixBus::B;
    comp.crossfader.position = 0.8f;
    comp.crossfader.curve = CrossfaderCurve::ConstantPower;
    comp.crossfader.neutralBelow = true;
    const std::string text = compositionToJson(comp);
    const auto loadedHeap = std::make_unique<Composition>();
    Composition& loaded = *loadedHeap;
    std::string error;
    CHECK(compositionFromJson(text, loaded, error) && error.empty());
    CHECK(loaded.layers[0].bus == MixBus::A && loaded.layers[1].bus == MixBus::B);
    CHECK(loaded.layers[2].group == 1 && loaded.layers[3].group == 2);
    CHECK(loaded.groups[0] == comp.groups[0]);
    CHECK(loaded.groups[1] == comp.groups[1]);
    CHECK(loaded.crossfader == comp.crossfader);
    CHECK(compositionToJson(loaded) == text);

    const auto decksHeap = std::make_unique<Composition>();

    Composition& decks = *decksHeap;
    decks.decks[1].groups[0].opacity = 0.25f;
    decks.decks[1].groups[0].bus = MixBus::B;
    decks.deckUsed[1] = true;
    const auto loadedDecksHeap = std::make_unique<Composition>();
    Composition& loadedDecks = *loadedDecksHeap;
    CHECK(compositionFromJson(compositionToJson(decks), loadedDecks, error));
    CHECK(loadedDecks.decks[1].groups[0] == decks.decks[1].groups[0]);
    CHECK(loadedDecks.decks[0].groups[0] == LayerGroup{});

    const auto legacyHeap = std::make_unique<Composition>();

    Composition& legacy = *legacyHeap;
    CHECK(compositionFromJson(plain, legacy, error));
    CHECK(legacy.crossfader == Crossfader{});
    CHECK(legacy.groups[0] == LayerGroup{} && legacy.groups[1] == LayerGroup{});
    for (const Layer& layer : legacy.layers) {
        CHECK(layer.bus == MixBus::Neutral && layer.group == 0);
    }
}

void testPresetDamaged() {
    const auto compHeap = std::make_unique<Composition>();
    Composition& comp = *compHeap;
    comp.layers[0].bus = MixBus::A;
    comp.layers[1].group = 1;
    comp.crossfader.position = 0.7f;
    comp.groups[0].opacity = 0.5f;
    const nlohmann::json good = nlohmann::json::parse(compositionToJson(comp));
    std::string error;

    nlohmann::json broken = good;
    broken["layers"][0]["bus"] = "sideways";
    const auto loadedHeap = std::make_unique<Composition>();
    Composition& loaded = *loadedHeap;
    CHECK(compositionFromJson(broken.dump(), loaded, error));
    CHECK(loaded.layers[0].bus == MixBus::Neutral);

    broken = good;
    broken["layers"][1]["group"] = 9;
    const auto outOfRangeHeap = std::make_unique<Composition>();
    Composition& outOfRange = *outOfRangeHeap;
    CHECK(compositionFromJson(broken.dump(), outOfRange, error));
    CHECK(outOfRange.layers[1].group >= 0 && outOfRange.layers[1].group <= kGroupCount);

    broken = good;
    broken["layers"][1]["group"] = "one";
    const auto wrongGroupHeap = std::make_unique<Composition>();
    Composition& wrongGroup = *wrongGroupHeap;
    CHECK(compositionFromJson(broken.dump(), wrongGroup, error));
    CHECK(wrongGroup.layers[1].group >= 0 && wrongGroup.layers[1].group <= kGroupCount);

    broken = good;
    broken["crossfader"]["position"] = 12.0;
    const auto clampedHeap = std::make_unique<Composition>();
    Composition& clamped = *clampedHeap;
    CHECK(compositionFromJson(broken.dump(), clamped, error));
    CHECK(clamped.crossfader.position == 1.0f);

    broken = good;
    broken["crossfader"]["curve"] = "wobbly";
    const auto curveHeap = std::make_unique<Composition>();
    Composition& curve = *curveHeap;
    CHECK(compositionFromJson(broken.dump(), curve, error));
    CHECK(curve.crossfader.curve == CrossfaderCurve::Linear && close(curve.crossfader.position, 0.7f));

    broken = good;
    broken["groups"][0]["opacity"] = -3.0;
    const auto negativeHeap = std::make_unique<Composition>();
    Composition& negative = *negativeHeap;
    CHECK(compositionFromJson(broken.dump(), negative, error));
    CHECK(negative.groups[0].opacity >= 0.0f && negative.groups[0].opacity <= 1.0f);

    broken = good;
    broken["crossfader"] = nlohmann::json::array({1, 2});
    broken["groups"] = "none";
    const auto wrongTypeHeap = std::make_unique<Composition>();
    Composition& wrongType = *wrongTypeHeap;
    CHECK(compositionFromJson(broken.dump(), wrongType, error));
    CHECK(wrongType.crossfader == Crossfader{});
    CHECK(wrongType.groups[0] == LayerGroup{} && wrongType.groups[1] == LayerGroup{});

    broken = good;
    broken["groups"] = nlohmann::json::array({1, "x", nlohmann::json::object()});
    const auto junkHeap = std::make_unique<Composition>();
    Composition& junk = *junkHeap;
    CHECK(compositionFromJson(broken.dump(), junk, error));
    CHECK(junk.groups[0] == LayerGroup{} && junk.groups[1] == LayerGroup{});
}

void testDecks() {
    const auto compHeap = std::make_unique<Composition>();
    Composition& comp = *compHeap;
    comp.groups[0].opacity = 0.3f;
    comp.groups[0].bus = MixBus::A;
    comp.crossfader.position = 0.9f;
    comp.deckUsed[1] = true;
    CHECK(selectDeck(comp, 1));
    CHECK(comp.groups[0] == LayerGroup{});
    CHECK(comp.crossfader.position == 0.9f);
    comp.groups[1].opacity = 0.6f;
    CHECK(selectDeck(comp, 0));
    CHECK(close(comp.groups[0].opacity, 0.3f) && comp.groups[0].bus == MixBus::A);
    CHECK(comp.groups[1] == LayerGroup{});
    CHECK(comp.crossfader.position == 0.9f);
    CHECK(selectDeck(comp, 1));
    CHECK(close(comp.groups[1].opacity, 0.6f));
    const DeckData captured = captureDeck(comp);
    CHECK(captured.groups[1] == comp.groups[1]);
}

class FakeHost : public ControlHost {
public:
    void triggerClip(int, int) override {}
    void triggerColumn(int) override {}
    void clearLayer(int) override {}
    void switchDeck(int) override {}
    void tap() override {}
    void resync() override {}
    bool blackout() const override { return false; }
    void setBlackout(bool) override {}
};

void testControls() {
    const int fader = controlTargetIndex("mixer/crossfader");
    const int toA = controlTargetIndex("mixer/to-a");
    const int toB = controlTargetIndex("mixer/to-b");
    CHECK(fader >= 0 && toA >= 0 && toB >= 0);
    CHECK(controlTargets()[static_cast<size_t>(fader)].kind == ControlKind::Continuous);
    CHECK(controlTargets()[static_cast<size_t>(toA)].kind == ControlKind::Trigger);
    CHECK(controlTargets()[static_cast<size_t>(toB)].kind == ControlKind::Trigger);

    const auto compHeap = std::make_unique<Composition>();

    Composition& comp = *compHeap;
    FakeHost host;
    ControlRouter router(comp, host);
    CHECK(router.set(fader, 0.25f, false));
    CHECK(close(comp.crossfader.position, 0.25f));
    CHECK(close(router.value(fader), 0.25f));
    CHECK(router.set(fader, 3.0f, false));
    CHECK(comp.crossfader.position == 1.0f);
    CHECK(router.set(toA, 1.0f, true));
    CHECK(comp.crossfader.position == 0.0f);
    CHECK(router.set(toA, 0.0f, true));
    CHECK(router.set(toB, 1.0f, true));
    CHECK(comp.crossfader.position == 1.0f);
    CHECK(router.set(fader, 0.5f, false));
    CHECK(comp.crossfader.position == 0.5f);
    CHECK(router.value(toB) == 0.0f);

    const std::vector<ControlTarget>& all = controlTargets();
    bool unique = true;
    for (size_t i = 0; i < all.size(); ++i) {
        for (size_t j = i + 1; j < all.size(); ++j) {
            unique = unique && all[i].id != all[j].id;
        }
    }
    CHECK(unique);
}

}

int main() {
    testGains();
    testNames();
    testDefaults();
    testBusOfLayer();
    testUnits();
    testClamps();
    testPreset();
    testPresetDamaged();
    testDecks();
    testControls();
    return testing::finish();
}
