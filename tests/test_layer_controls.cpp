#include "check.hpp"

#include "audio/clip_audio_types.hpp"
#include "control/control_targets.hpp"
#include "core/clip_transport.hpp"
#include "core/composition.hpp"
#include "core/preset.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace nvj;

namespace {

class RecordingHost final : public ControlHost {
public:
    void triggerClip(int, int) override {}
    void triggerColumn(int) override {}
    void clearLayer(int layer) override { cleared.push_back(layer); }
    void stepClip(int layer, int direction) override { steps.emplace_back(layer, direction); }
    void switchDeck(int) override {}
    void tap() override {}
    void resync() override {}
    bool blackout() const override { return false; }
    void setBlackout(bool) override {}

    std::vector<int> cleared;
    std::vector<std::pair<int, int>> steps;
};

bool close(float a, float b, float tolerance = 1e-3f) {
    return std::fabs(a - b) <= tolerance;
}

void testTargets() {
    for (int layer = 1; layer <= kLayerCount; ++layer) {
        const std::string prefix = "layer/" + std::to_string(layer) + "/";
        CHECK(controlTargetIndex(prefix + "mix") >= 0);
        CHECK(controlTargetIndex(prefix + "bus-a") >= 0);
        CHECK(controlTargetIndex(prefix + "bus-b") >= 0);
        CHECK(controlTargetIndex(prefix + "previous") >= 0);
        CHECK(controlTargetIndex(prefix + "next") >= 0);
        CHECK(controlTargetIndex(prefix + "autopilot-next") >= 0);
        CHECK(controlTargetIndex(prefix + "autopilot-previous") >= 0);
        CHECK(controlTargetIndex(prefix + "autopilot-random") >= 0);
        CHECK(controlTargetIndex(prefix + "transition-time") >= 0);
    }
    CHECK(controlTargetIndex("master/mix") >= 0);
    CHECK(controlTargetIndex("master/stop") >= 0);
    CHECK(controlTargetIndex("layer/1/mix") >= 0 && controlTargets()[static_cast<size_t>(controlTargetIndex("layer/1/mix"))].kind == ControlKind::Continuous);
    CHECK(controlTargets()[static_cast<size_t>(controlTargetIndex("layer/1/bus-a"))].kind == ControlKind::Toggle);
    CHECK(controlTargets()[static_cast<size_t>(controlTargetIndex("layer/1/next"))].kind == ControlKind::Trigger);

    const std::vector<ControlTarget>& all = controlTargets();
    bool unique = true;
    for (size_t i = 0; i < all.size(); ++i) {
        for (size_t j = i + 1; j < all.size(); ++j) {
            unique = unique && all[i].id != all[j].id;
        }
    }
    CHECK(unique);
}

void testMixAndBus() {
    const auto compHeap = std::make_unique<Composition>();
    Composition& comp = *compHeap;
    RecordingHost host;
    ControlRouter router(comp, host);

    const int mix = controlTargetIndex("layer/2/mix");
    CHECK(router.set(mix, 0.4f, false));
    CHECK(close(comp.layers[1].mix, 0.4f) && close(router.value(mix), 0.4f));
    CHECK(comp.layers[0].mix == 1.0f && comp.layers[2].mix == 1.0f);
    CHECK(router.set(mix, 7.0f, false) && comp.layers[1].mix == 1.0f);
    CHECK(!router.set(mix, std::numeric_limits<float>::quiet_NaN(), false));

    const int masterMix = controlTargetIndex("master/mix");
    CHECK(router.set(masterMix, 0.25f, false) && close(comp.master.mix, 0.25f) && close(router.value(masterMix), 0.25f));

    const int busA = controlTargetIndex("layer/3/bus-a");
    const int busB = controlTargetIndex("layer/3/bus-b");
    CHECK(router.set(busA, 1.0f, false));
    CHECK(comp.layers[2].bus == MixBus::A && router.state(busA) && !router.state(busB));
    CHECK(router.set(busB, 1.0f, false));
    CHECK(comp.layers[2].bus == MixBus::B && !router.state(busA) && router.state(busB));
    CHECK(router.set(busA, 0.0f, false));
    CHECK(comp.layers[2].bus == MixBus::B);
    CHECK(router.set(busB, 0.0f, false));
    CHECK(comp.layers[2].bus == MixBus::Neutral && !router.state(busA) && !router.state(busB));

    const int time = controlTargetIndex("layer/1/transition-time");
    CHECK(router.set(time, 0.5f, false));
    CHECK(close(comp.layers[0].transitionSeconds, kMaxLayerTransitionSeconds * 0.5f) && close(router.value(time), 0.5f));
    CHECK(router.set(time, 0.0f, false) && comp.layers[0].transitionSeconds == 0.0f);
}

void testAutopilotAndSteps() {
    const auto compHeap = std::make_unique<Composition>();
    Composition& comp = *compHeap;
    RecordingHost host;
    ControlRouter router(comp, host);

    const int next = controlTargetIndex("layer/1/autopilot-next");
    const int previous = controlTargetIndex("layer/1/autopilot-previous");
    const int random = controlTargetIndex("layer/1/autopilot-random");
    CHECK(comp.layers[0].autopilot.kind == FollowKind::Hold);
    CHECK(router.set(next, 1.0f, false));
    CHECK(comp.layers[0].autopilot.kind == FollowKind::Next && router.state(next) && !router.state(previous) && !router.state(random));
    CHECK(router.set(random, 1.0f, false));
    CHECK(comp.layers[0].autopilot.kind == FollowKind::Random && !router.state(next) && router.state(random));
    CHECK(router.set(next, 0.0f, false));
    CHECK(comp.layers[0].autopilot.kind == FollowKind::Random);
    CHECK(router.set(random, 0.0f, false));
    CHECK(comp.layers[0].autopilot.kind == FollowKind::Hold);
    CHECK(comp.layers[1].autopilot.kind == FollowKind::Hold);

    CHECK(router.set(controlTargetIndex("layer/2/next"), 1.0f, true));
    CHECK(router.set(controlTargetIndex("layer/2/previous"), 1.0f, true));
    CHECK(host.steps.size() == 2);
    CHECK(host.steps[0] == std::make_pair(1, 1) && host.steps[1] == std::make_pair(1, -1));
    CHECK(router.set(controlTargetIndex("layer/2/next"), 1.0f, true));
    CHECK(host.steps.size() == 2);

    CHECK(router.set(controlTargetIndex("master/stop"), 1.0f, true));
    CHECK(host.cleared.size() == static_cast<size_t>(kLayerCount));
    for (int layer = 0; layer < kLayerCount; ++layer) {
        CHECK(host.cleared[static_cast<size_t>(layer)] == layer);
    }
}

void testStepTarget() {
    int cells[kColumnCount];
    for (int& cell : cells) {
        cell = -1;
    }
    CHECK(stepClipTarget(cells, kColumnCount, -1, 1) == -1);
    CHECK(stepClipTarget(cells, kColumnCount, -1, -1) == -1);
    cells[2] = 5;
    CHECK(stepClipTarget(cells, kColumnCount, -1, 1) == 2);
    CHECK(stepClipTarget(cells, kColumnCount, -1, -1) == 2);
    CHECK(stepClipTarget(cells, kColumnCount, 2, 1) == -1);
    CHECK(stepClipTarget(cells, kColumnCount, 2, -1) == -1);
    cells[0] = 1;
    cells[5] = 9;
    CHECK(stepClipTarget(cells, kColumnCount, -1, 1) == 0);
    CHECK(stepClipTarget(cells, kColumnCount, -1, -1) == 5);
    CHECK(stepClipTarget(cells, kColumnCount, 0, 1) == 2);
    CHECK(stepClipTarget(cells, kColumnCount, 2, 1) == 5);
    CHECK(stepClipTarget(cells, kColumnCount, 5, 1) == 0);
    CHECK(stepClipTarget(cells, kColumnCount, 0, -1) == 5);
    CHECK(stepClipTarget(cells, kColumnCount, 5, -1) == 2);
    CHECK(stepClipTarget(cells, kColumnCount, 99, 1) == 0);
    CHECK(stepClipTarget(cells, kColumnCount, 0, 0) == -1);
    CHECK(stepClipTarget(nullptr, kColumnCount, 0, 1) == -1);
}

void testAudioMix() {
    CHECK(gainDbWithMix(0.0f, 1.0f) == 0.0f);
    CHECK(gainDbWithMix(-3.0f, 1.0f) == -3.0f);
    CHECK(gainDbWithMix(0.0f, 0.0f) == kMinStripDb);
    CHECK(gainDbWithMix(0.0f, -1.0f) == kMinStripDb);
    CHECK(close(gainDbWithMix(0.0f, 0.5f), -6.0206f));
    CHECK(close(gainDbWithMix(-10.0f, 0.1f), -30.0f));
    CHECK(gainDbWithMix(0.0f, std::numeric_limits<float>::quiet_NaN()) == 0.0f);
    CHECK(gainDbWithMix(0.0f, 5.0f) == 0.0f);
    CHECK(gainDbWithMix(0.0f, 1e-9f) == kMinStripDb);

    ClipAudioMix base;
    base.layers[1].gainDb = -2.0f;
    base.groups[0].gainDb = -4.0f;
    std::array<float, kClipAudioLayers> layerMix{};
    layerMix.fill(1.0f);
    layerMix[1] = 0.5f;
    const ClipAudioMix mixed = withMixFaders(base, layerMix, 0.5f);
    CHECK(close(mixed.layers[1].gainDb, -2.0f - 6.0206f));
    CHECK(mixed.layers[0].gainDb == 0.0f && mixed.layers[2].gainDb == 0.0f);
    CHECK(close(mixed.master.gainDb, -6.0206f));
    CHECK(mixed.groups[0].gainDb == -4.0f);
    CHECK(base.layers[1].gainDb == -2.0f && base.master.gainDb == 0.0f);
    const ClipAudioMix unchanged = withMixFaders(base, std::array<float, kClipAudioLayers>{1.0f, 1.0f, 1.0f, 1.0f}, 1.0f);
    CHECK(unchanged == base);
}

void testPreset() {
    const auto baseHeap = std::make_unique<Composition>();
    const std::string plain = compositionToJson(*baseHeap);
    CHECK(plain.find("\"mix\"") == std::string::npos);
    CHECK(plain.find("\"transitionSeconds\"") == std::string::npos);

    const auto compHeap = std::make_unique<Composition>();
    Composition& comp = *compHeap;
    comp.layers[0].mix = 0.6f;
    comp.layers[1].transitionSeconds = 2.5f;
    comp.layers[1].transitionType = TransitionZoom;
    comp.layers[2].transitionSeconds = 1.0f;
    comp.master.mix = 0.75f;
    const std::string text = compositionToJson(comp);
    const auto loadedHeap = std::make_unique<Composition>();
    Composition& loaded = *loadedHeap;
    std::string error;
    CHECK(compositionFromJson(text, loaded, error) && error.empty());
    CHECK(close(loaded.layers[0].mix, 0.6f));
    CHECK(close(loaded.layers[1].transitionSeconds, 2.5f) && loaded.layers[1].transitionType == TransitionZoom);
    CHECK(close(loaded.layers[2].transitionSeconds, 1.0f) && loaded.layers[2].transitionType == TransitionFade);
    CHECK(close(loaded.master.mix, 0.75f));
    CHECK(loaded.layers[3].mix == 1.0f && loaded.layers[3].transitionSeconds == 0.0f);
    CHECK(compositionToJson(loaded) == text);

    const auto legacyHeap = std::make_unique<Composition>();
    CHECK(compositionFromJson(plain, *legacyHeap, error));
    for (const Layer& layer : legacyHeap->layers) {
        CHECK(layer.mix == 1.0f && layer.transitionSeconds == 0.0f && layer.transitionType == TransitionFade);
    }
    CHECK(legacyHeap->master.mix == 1.0f);

    nlohmann::json document = nlohmann::json::parse(text);
    CHECK(document.contains("layers") && document["layers"].is_array());
    document["layers"][0]["mix"] = "x";
    document["layers"][1]["transitionSeconds"] = 99.0;
    document["layers"][2]["transitionSeconds"] = -4.0;
    document["layers"][1]["transition"] = "no such transition";
    const auto damagedHeap = std::make_unique<Composition>();
    CHECK(compositionFromJson(document.dump(), *damagedHeap, error));
    CHECK(damagedHeap->layers[0].mix == 1.0f);
    CHECK(damagedHeap->layers[1].transitionSeconds == kMaxLayerTransitionSeconds && damagedHeap->layers[1].transitionType == TransitionFade);
    CHECK(damagedHeap->layers[2].transitionSeconds == 0.0f);
}

}

int main() {
    testTargets();
    testMixAndBus();
    testAutopilotAndSteps();
    testStepTarget();
    testAudioMix();
    testPreset();
    return testing::finish();
}
