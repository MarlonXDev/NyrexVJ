#include "check.hpp"

#include "audio/clip_audio_types.hpp"
#include "control/control_targets.hpp"
#include "core/clip_transport.hpp"
#include "core/composition.hpp"
#include "core/layer_fade.hpp"
#include "core/layer_strip.hpp"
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
    std::array<float, kClipAudioLayers> ones{};
    ones.fill(1.0f);
    const ClipAudioMix unchanged = withMixFaders(base, ones, 1.0f);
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

void testLayerFade() {
    LayerFade fade;
    LayerFadeStep step = stepLayerFade(fade, 3, 0, 2.0f, TransitionDissolve, 10.0);
    CHECK(!step.swapToFrom);
    CHECK(!step.blend);
    CHECK(step.capture);

    step = stepLayerFade(fade, 3, 0, 2.0f, TransitionDissolve, 10.5);
    CHECK(!step.swapToFrom && !step.blend && step.capture);

    step = stepLayerFade(fade, 4, 1, 2.0f, TransitionDissolve, 11.0);
    CHECK(step.swapToFrom);
    CHECK(step.blend);
    CHECK(step.progress == 0.0f);
    CHECK(step.type == TransitionDissolve);

    step = stepLayerFade(fade, 4, 1, 2.0f, TransitionDissolve, 12.0);
    CHECK(!step.swapToFrom);
    CHECK(step.blend);
    CHECK(std::fabs(step.progress - 0.5f) < 1.0e-5f);

    step = stepLayerFade(fade, 4, 1, 2.0f, TransitionDissolve, 13.0);
    CHECK(!step.blend);
    CHECK(step.capture);

    step = stepLayerFade(fade, 4, 1, 2.0f, TransitionDissolve, 14.0);
    CHECK(!step.blend);

    stepLayerFade(fade, 5, 2, 4.0f, TransitionWipe, 20.0);
    step = stepLayerFade(fade, 5, 2, 4.0f, TransitionWipe, 21.0);
    CHECK(step.blend && step.type == TransitionWipe);
    step = stepLayerFade(fade, 6, 3, 4.0f, TransitionZoom, 21.5);
    CHECK(step.swapToFrom && step.blend && step.progress == 0.0f && step.type == TransitionZoom);

    step = stepLayerFade(fade, 7, 4, 0.0f, TransitionFade, 22.0);
    CHECK(!step.swapToFrom && !step.blend && !step.capture);
    step = stepLayerFade(fade, 8, 5, 2.0f, TransitionFade, 22.5);
    CHECK(!step.swapToFrom && !step.blend);

    LayerFade empty;
    step = stepLayerFade(empty, -1, -1, 2.0f, TransitionFade, 1.0);
    CHECK(!step.blend && !step.capture);
    step = stepLayerFade(empty, 1, 0, 2.0f, TransitionFade, 2.0);
    step = stepLayerFade(empty, -1, -1, 2.0f, TransitionFade, 3.0);
    CHECK(!step.blend && !step.swapToFrom);
    step = stepLayerFade(empty, 2, 1, 2.0f, TransitionFade, 4.0);
    CHECK(!step.swapToFrom && !step.blend);

    LayerFade bad;
    stepLayerFade(bad, 1, 0, 1.0f, 999, 1.0);
    step = stepLayerFade(bad, 2, 1, 1.0f, 999, 2.0);
    CHECK(step.blend && step.type == TransitionTypeCount - 1);
    step = stepLayerFade(bad, 3, 2, std::numeric_limits<float>::quiet_NaN(), TransitionFade, 3.0);
    CHECK(!step.blend && !step.swapToFrom);
    LayerFade clock;
    stepLayerFade(clock, 1, 0, 1.0f, TransitionFade, 5.0);
    step = stepLayerFade(clock, 2, 1, 1.0f, TransitionFade, 6.0);
    CHECK(step.blend);
    step = stepLayerFade(clock, 2, 1, 1.0f, TransitionFade, 3.0);
    CHECK(!step.blend);
    step = stepLayerFade(clock, 2, 1, 1.0f, TransitionFade, std::numeric_limits<double>::infinity());
    CHECK(!step.blend);
}

void testLayerStrip() {
    LayerStripState state;
    CHECK(state.width == kLayerStripDefaultWidth);
    CHECK(state.width >= 130.0f && state.width <= 160.0f);
    CHECK(!state.collapsed && state.showComposition && state.scale == 1.0f);
    CHECK(layerStripWidth(state) == kLayerStripDefaultWidth);
    CHECK(layerStripWidth(state, 1.5f) == kLayerStripDefaultWidth * 1.5f);
    CHECK(layerStripWidth(state, std::numeric_limits<float>::quiet_NaN()) == kLayerStripDefaultWidth);
    CHECK(layerStripWidth(state, 99.0f) == kLayerStripDefaultWidth * 8.0f);

    LayerStripState wide;
    wide.width = 900.0f;
    wide.scale = 9.0f;
    const LayerStripState clamped = sanitizeLayerStrip(wide);
    CHECK(clamped.width == kLayerStripMaxWidth && clamped.scale == kLayerStripMaxScale);
    LayerStripState tiny;
    tiny.width = -5.0f;
    tiny.scale = 0.0f;
    CHECK(sanitizeLayerStrip(tiny).width == kLayerStripMinWidth && sanitizeLayerStrip(tiny).scale == kLayerStripMinScale);
    LayerStripState broken;
    broken.width = std::numeric_limits<float>::quiet_NaN();
    broken.scale = std::numeric_limits<float>::infinity();
    CHECK(sanitizeLayerStrip(broken).width == kLayerStripDefaultWidth && sanitizeLayerStrip(broken).scale == 1.0f);

    LayerStripState collapsed;
    collapsed.collapsed = true;
    CHECK(layerStripWidth(collapsed) == kLayerStripCollapsedWidth);
    CHECK(layerStripWidth(collapsed) < kLayerStripMinWidth);
    collapsed.scale = 1.25f;
    CHECK(std::fabs(layerStripWidth(collapsed) - kLayerStripCollapsedWidth * 1.25f) < 1.0e-4f);

    LayerStripState custom;
    custom.width = 170.0f;
    custom.scale = 1.25f;
    custom.collapsed = true;
    custom.showComposition = false;
    custom.showSpeed = false;
    custom.cellCountdown = false;
    const std::string text = formatLayerStrip(custom);
    LayerStripState loaded;
    size_t at = 0;
    int applied = 0;
    while (at < text.size()) {
        const size_t end = text.find('\n', at);
        const std::string line = text.substr(at, end - at);
        const size_t eq = line.find('=');
        if (eq != std::string::npos && applyLayerStripSetting(loaded, line.substr(0, eq), line.substr(eq + 1))) {
            ++applied;
        }
        at = end == std::string::npos ? text.size() : end + 1;
    }
    CHECK(applied == 6);
    CHECK(loaded.width == 170.0f && loaded.collapsed && !loaded.showComposition && !loaded.showSpeed && !loaded.cellCountdown);
    CHECK(std::fabs(loaded.scale - 1.25f) < 1.0e-4f);

    LayerStripState untouched;
    CHECK(!applyLayerStripSetting(untouched, "Width", "abc"));
    CHECK(!applyLayerStripSetting(untouched, "Width", ""));
    CHECK(!applyLayerStripSetting(untouched, "Width", "nan"));
    CHECK(!applyLayerStripSetting(untouched, "Width", "inf"));
    CHECK(!applyLayerStripSetting(untouched, "Collapsed", "yes"));
    CHECK(!applyLayerStripSetting(untouched, "Unknown", "1"));
    CHECK(!applyLayerStripSetting(untouched, "Scale", std::string(200, '9')));
    CHECK(untouched == LayerStripState{});
    CHECK(applyLayerStripSetting(untouched, "Width", "9999"));
    CHECK(untouched.width == kLayerStripMaxWidth);

    const StripLayout layout = layoutLayerStrip(LayerStripState{}, 2.0f);
    CHECK(layout.faders);
    CHECK(layout.master.x < layout.audio.x && layout.audio.x < layout.video.x);
    CHECK(layout.leftWidth > 60.0f);
    CHECK(layout.video.x + layout.video.width <= kLayerStripDefaultWidth + 0.5f);
    CHECK(layout.master.width >= 10.0f);
    LayerStripState small;
    small.width = kLayerStripMinWidth;
    const StripLayout narrow = layoutLayerStrip(small, 2.0f);
    CHECK(narrow.video.x + narrow.video.width <= kLayerStripMinWidth + 0.5f);
    CHECK(narrow.leftWidth >= 40.0f);
    const StripLayout folded = layoutLayerStrip(collapsed, 2.0f);
    CHECK(!folded.faders && folded.leftWidth == kLayerStripCollapsedWidth * 1.25f);
    const StripLayout big = layoutLayerStrip(LayerStripState{}, 3.0f, 1.5f);
    CHECK(big.faders && big.video.x + big.video.width <= kLayerStripDefaultWidth * 1.5f + 0.5f);
    CHECK(big.master.width >= layout.master.width * 1.4f && big.leftWidth > layout.leftWidth * 1.3f);
    const StripLayout bigFolded = layoutLayerStrip(collapsed, 3.0f, 2.0f);
    CHECK(!bigFolded.faders && bigFolded.leftWidth == kLayerStripCollapsedWidth * 1.25f * 2.0f);
    const StripLayout oddGap = layoutLayerStrip(LayerStripState{}, std::numeric_limits<float>::quiet_NaN());
    CHECK(oddGap.faders && std::isfinite(oddGap.video.x));

    CHECK(std::string(layerBusLabel(0)) == "-");
    CHECK(std::string(layerBusLabel(1)) == "A");
    CHECK(std::string(layerBusLabel(2)) == "B");
    CHECK(std::string(layerBusLabel(7)) == "-");
    CHECK(nextLayerBus(0) == 1 && nextLayerBus(1) == 2 && nextLayerBus(2) == 0);
    CHECK(nextLayerBus(-3) == 0 && nextLayerBus(40) == 0);
}

int main() {
    testTargets();
    testMixAndBus();
    testAutopilotAndSteps();
    testStepTarget();
    testAudioMix();
    testPreset();
    testLayerFade();
    testLayerStrip();
    return testing::finish();
}
