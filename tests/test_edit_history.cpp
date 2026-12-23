#include "check.hpp"
#include "core/composition.hpp"
#include "core/composition_shape.hpp"
#include "core/edit_clipboard.hpp"
#include "core/edit_history.hpp"
#include "control/control_targets.hpp"
#include "core/looks.hpp"
#include "core/preset.hpp"
#include "core/preset_json.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <chrono>
#include <functional>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr int kClips = 40;

void settle(nvj::EditHistory& history, const nvj::Composition& comp) {
    history.observe(comp, 0.5, false);
    history.observe(comp, 0.5, false);
}

struct Fixture {
    std::unique_ptr<nvj::Composition> holder = std::make_unique<nvj::Composition>();
    nvj::Composition& comp = *holder;
    nvj::EditHistory history;

    Fixture() {
        history.reset(comp);
    }
};

void testGroupsAreUndone() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.groups[0].opacity = 0.25f;
    comp.groups[1].bypass = true;
    settle(history, comp);
    CHECK(history.canUndo());
    CHECK(history.undo(comp, kClips));
    CHECK(comp.groups[0].opacity == 1.0f);
    CHECK(!comp.groups[1].bypass);
    CHECK(history.redo(comp, kClips));
    CHECK(comp.groups[0].opacity == 0.25f);
    CHECK(comp.groups[1].bypass);
}

void testBatchIsOneStep() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    {
        nvj::EditHistory::Transaction batch(history, comp);
        comp.layers[0].setCell(0, 3);
        settle(history, comp);
        comp.layers[1].opacity = 0.4f;
        settle(history, comp);
        comp.layers[2].fx[0].effect = 5;
        settle(history, comp);
        comp.groups[0].opacity = 0.5f;
        comp.modulators.lfos[1].rate = 9;
        comp.deckSettings.seconds = 4.0f;
        settle(history, comp);
        CHECK(history.undoCount() == 0);
        CHECK(history.inTransaction());
    }
    CHECK(!history.inTransaction());
    CHECK(history.undoCount() == 1);
    CHECK(history.undo(comp, kClips));
    CHECK(history.lastResult().changed == 6 && history.lastResult().skipped == 0);
    CHECK(comp.layers[0].cells[0] == -1);
    CHECK(comp.layers[1].opacity == 1.0f);
    CHECK(comp.layers[2].fx[0].effect == -1);
    CHECK(comp.groups[0].opacity == 1.0f);
    CHECK(comp.modulators.lfos[1].rate == nvj::Lfo{}.rate);
    CHECK(comp.deckSettings.seconds == nvj::DeckSettings{}.seconds);
    CHECK(history.canRedo() && history.undoCount() == 0);
    CHECK(history.redo(comp, kClips));
    CHECK(comp.layers[0].cells[0] == 3);
    CHECK(comp.layers[1].opacity == 0.4f);
    CHECK(comp.layers[2].fx[0].effect == 5);
    CHECK(comp.groups[0].opacity == 0.5f);
    CHECK(comp.modulators.lfos[1].rate == 9);
    CHECK(comp.deckSettings.seconds == 4.0f);
}

void testNestedTransactionAndBlockedUndo() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.2f;
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    history.beginTransaction(comp);
    history.beginTransaction(comp);
    comp.layers[0].opacity = 0.7f;
    history.endTransaction(comp);
    CHECK(history.inTransaction());
    CHECK(!history.undo(comp, kClips));
    CHECK(comp.layers[0].opacity == 0.7f);
    history.endTransaction(comp);
    CHECK(!history.inTransaction());
    CHECK(history.undoCount() == 2);
    history.endTransaction(comp);
    CHECK(history.undoCount() == 2);
}

void testCheckpointSeparatesSteps() {
    Fixture first;
    nvj::EditHistory& merged = first.history;
    nvj::Composition& a = first.comp;
    a.layers[0].opacity = 0.3f;
    merged.observe(a, 0.05, false);
    a.layers[1].opacity = 0.3f;
    settle(merged, a);
    CHECK(merged.undoCount() == 1);

    Fixture second;
    nvj::EditHistory& split = second.history;
    nvj::Composition& b = second.comp;
    b.layers[0].opacity = 0.3f;
    split.observe(b, 0.05, false);
    split.checkpoint(b);
    b.layers[1].opacity = 0.3f;
    settle(split, b);
    CHECK(split.undoCount() == 2);
    CHECK(split.undo(b, kClips));
    CHECK(b.layers[1].opacity == 1.0f && b.layers[0].opacity == 0.3f);
}

void testChangesAfterTheStepAreKept() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.5f;
    settle(history, comp);
    comp.layers[1].opacity = 0.6f;
    comp.groups[1].opacity = 0.7f;
    history.adopt(comp);
    CHECK(history.undoCount() == 1);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[0].opacity == 1.0f);
    CHECK(comp.layers[1].opacity == 0.6f);
    CHECK(comp.groups[1].opacity == 0.7f);
    CHECK(history.lastResult().changed == 1 && history.lastResult().skipped == 0);
    CHECK(history.redo(comp, kClips));
    CHECK(comp.layers[0].opacity == 0.5f);
    CHECK(comp.layers[1].opacity == 0.6f);
}

void testConflictingPartIsKeptAndCounted() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.5f;
    comp.layers[1].blend = 2;
    settle(history, comp);
    comp.layers[0].blend = 3;
    history.adopt(comp);
    CHECK(history.undo(comp, kClips));
    CHECK(history.lastResult().changed == 1 && history.lastResult().skipped == 1);
    CHECK(comp.layers[0].opacity == 0.5f && comp.layers[0].blend == 3);
    CHECK(comp.layers[1].blend == nvj::Layer{}.blend);
    CHECK(!history.canRedo() || history.redoCount() == 1);
}

void testOnlyConflictsLeavesNothingToUndo() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.5f;
    settle(history, comp);
    comp.layers[0].opacity = 0.9f;
    history.adopt(comp);
    CHECK(!history.undo(comp, kClips));
    CHECK(!history.lastResult().done && history.lastResult().skipped == 1 && history.lastResult().changed == 0);
    CHECK(comp.layers[0].opacity == 0.9f);
    CHECK(!history.canRedo());
    CHECK(!history.undo(comp, kClips));
    CHECK(history.lastResult().skipped == 0);
}

void testRemoteChangesAreNotLocalSteps() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[2].opacity = 0.1f;
    comp.groups[0].blend = 4;
    history.adopt(comp);
    CHECK(!history.canUndo());
    CHECK(history.undoCount() == 0);
}

void testLiveTriggersAreNotUndone() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].activeColumn = 2;
    comp.layers[3].activeColumn = 5;
    settle(history, comp);
    CHECK(!history.canUndo());
    comp.layers[1].opacity = 0.4f;
    settle(history, comp);
    comp.layers[0].activeColumn = 6;
    comp.layers[1].activeColumn = 1;
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[1].opacity == 1.0f);
    CHECK(comp.layers[0].activeColumn == 6);
    CHECK(comp.layers[1].activeColumn == 1);
    CHECK(comp.layers[3].activeColumn == 5);
    CHECK(history.redo(comp, kClips));
    CHECK(comp.layers[0].activeColumn == 6);
    CHECK(comp.layers[1].activeColumn == 1);
}

void testPerformanceControlsAreNotInTheHistory() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.crossfader.position = 0.9f;
    comp.modulators.macros[0] = 0.8f;
    comp.audioMix.master.gainDb = -6.0f;
    comp.bpm = 140.0f;
    settle(history, comp);
    CHECK(!history.canUndo());
    CHECK(history.undoCount() == 0);
}

void testBoundsOfSteps() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    for (int i = 0; i < 200; ++i) {
        comp.layers[0].opacity = 0.01f * static_cast<float>(i % 90 + 1) + 0.001f * static_cast<float>(i);
        settle(history, comp);
    }
    CHECK(history.undoCount() == nvj::EditHistory::kLimit);
    size_t undone = 0;
    while (history.undo(comp, kClips)) {
        ++undone;
    }
    CHECK(undone == nvj::EditHistory::kLimit);
    CHECK(history.redoCount() == nvj::EditHistory::kLimit);
}

void testBoundsOfBytes() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    for (int i = 0; i < 60; ++i) {
        for (nvj::DeckData& deck : comp.decks) {
            for (nvj::Layer& layer : deck.layers) {
                layer.opacity = 0.01f * static_cast<float>(i + 1);
            }
            deck.master.level = 0.5f + 0.005f * static_cast<float>(i);
            for (nvj::LayerGroup& group : deck.groups) {
                group.opacity = 0.9f - 0.01f * static_cast<float>(i);
            }
        }
        for (bool& used : comp.deckUsed) {
            used = true;
        }
        settle(history, comp);
    }
    CHECK(history.undoCount() >= 1);
    CHECK(history.bytes() <= nvj::EditHistory::kMaxBytes + history.bytes() / history.undoCount());
    CHECK(history.undoCount() < 60);
}

void testNoMediaIsTouched() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    const size_t library = nvj::clipLibrary().size();
    comp.layers[0].setCell(0, 7);
    comp.layers[0].setCell(1, 9);
    settle(history, comp);
    CHECK(history.undo(comp, kClips));
    CHECK(nvj::clipLibrary().size() == library);
    CHECK(history.redo(comp, 8));
    CHECK(comp.layers[0].cells[0] == 7);
    CHECK(comp.layers[0].cells[1] == -1);
    CHECK(nvj::clipLibrary().size() == library);
}

void testRestartCompatibility() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.35f;
    comp.groups[0].opacity = 0.45f;
    comp.layers[1].fx[0].effect = 2;
    settle(history, comp);
    CHECK(history.undo(comp, kClips));
    CHECK(history.redo(comp, kClips));
    const nlohmann::json saved = nvj::compositionToJsonValue(comp);
    const auto loadedHeap = std::make_unique<nvj::Composition>();
    nvj::Composition& loaded = *loadedHeap;
    std::string error;
    CHECK(nvj::compositionFromJsonValue(saved, loaded, error));
    CHECK(loaded.layers[0].opacity == 0.35f);
    CHECK(loaded.groups[0].opacity == 0.45f);
    CHECK(loaded.layers[1].fx[0].effect == 2);
    CHECK(nvj::compositionToJsonValue(loaded) == saved);
    nvj::EditHistory after;
    after.reset(loaded);
    CHECK(!after.canUndo() && !after.canRedo() && after.undoCount() == 0);
    CHECK(saved.dump().find("undo") == std::string::npos);
    CHECK(saved.dump().find("history") == std::string::npos);
}

void testDecks() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    CHECK(nvj::selectDeck(comp, 1));
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    CHECK(nvj::selectDeck(comp, 0));
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    comp.decks[1].layers[2].opacity = 0.3f;
    comp.decks[1].master.level = 0.2f;
    settle(history, comp);
    CHECK(history.undoCount() == 2);
    comp.layers[0].opacity = 0.6f;
    settle(history, comp);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[0].opacity == 1.0f);
    CHECK(comp.decks[1].layers[2].opacity == 0.3f);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.decks[1].layers[2].opacity == 1.0f && comp.decks[1].master.level == 1.0f);
    CHECK(comp.layers[0].opacity == 1.0f);
    CHECK(comp.activeDeck == 0);
}

void testNewEditClearsRedo() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.2f;
    settle(history, comp);
    CHECK(history.undo(comp, kClips));
    CHECK(history.canRedo());
    comp.layers[0].opacity = 0.8f;
    settle(history, comp);
    CHECK(!history.canRedo());
    CHECK(history.undoCount() == 1);
    CHECK(!history.redo(comp, kClips));
}

void testActiveColumnNeverRestoredIntoOtherDecks() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].setCell(2, 4);
    comp.layers[0].activeColumn = 2;
    settle(history, comp);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[0].cells[2] == -1);
    CHECK(comp.layers[0].activeColumn == 2);
    CHECK(history.redo(comp, kClips));
    CHECK(comp.layers[0].cells[2] == 4);
    CHECK(comp.layers[0].activeColumn == 2);
}

void testLoadingAProjectIsOneStep() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.6f;
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    const std::vector<nvj::Composition>& looks = nvj::factoryPresets();
    CHECK(!looks.empty());
    const auto beforeHeap = std::make_unique<nvj::Composition>(comp);
    const nvj::Composition& before = *beforeHeap;
    comp = looks[looks.size() / 2];
    settle(history, comp);
    CHECK(history.undoCount() == 2);
    CHECK(history.undo(comp, 100000));
    CHECK(comp.layers[0].opacity == 0.6f);
    CHECK(comp.layers[0].cells == before.layers[0].cells);
    CHECK(comp.groups[0] == before.groups[0]);
    CHECK(history.redo(comp, 100000));
    CHECK(comp.layers[0].cells == looks[looks.size() / 2].layers[0].cells);
}

void testNoControlTargetCanChangeTheHistory() {
    const char* forbidden[] = {"undo", "redo", "copy", "paste", "history", "clipboard"};
    for (const nvj::ControlTarget& target : nvj::controlTargets()) {
        std::string id = target.id;
        for (char& c : id) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        for (const char* word : forbidden) {
            CHECK(id.find(word) == std::string::npos);
        }
    }
    CHECK(!nvj::controlTargets().empty());
}

void testCostOfStepsWithSixteenDecks() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    using Clock = std::chrono::steady_clock;
    double captureMs = 0.0;
    for (int i = 0; i < 64; ++i) {
        comp.layers[i % nvj::kLayerCount].opacity = 0.1f + 0.01f * static_cast<float>(i);
        comp.decks[static_cast<size_t>(i % 16)].layers[i % nvj::kLayerCount].fx[0].effect = i % 5;
        const Clock::time_point start = Clock::now();
        settle(history, comp);
        captureMs += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
    CHECK(history.undoCount() == 64);
    CHECK(history.bytes() <= nvj::EditHistory::kMaxBytes);
    double undoMs = 0.0;
    int undone = 0;
    while (history.canUndo()) {
        const Clock::time_point start = Clock::now();
        history.undo(comp, kClips);
        undoMs += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        ++undone;
    }
    CHECK(undone == 64);
    std::printf("history with 16 decks: %.3f ms to record a step, %.3f ms to undo one, %zu bytes for 64 steps\n",
                captureMs / 64.0, undoMs / 64.0, static_cast<size_t>(history.bytes()));
}


std::unique_ptr<nvj::Composition> snapshot(const nvj::Composition& comp) {
    auto copy = std::make_unique<nvj::Composition>(comp);
    const size_t active = static_cast<size_t>(std::clamp(copy->activeDeck, 0, nvj::kDeckCount - 1));
    copy->decks[active] = nvj::captureDeck(*copy);
    return copy;
}

bool sameState(const nvj::Composition& a, const nvj::Composition& b) {
    const auto left = snapshot(a);
    const auto right = snapshot(b);
    return left->name == right->name && left->bpm == right->bpm && left->beatsPerBar == right->beatsPerBar && left->modulators == right->modulators &&
           left->resolution == right->resolution && left->master == right->master && left->layers == right->layers && left->groups == right->groups &&
           left->crossfader == right->crossfader && left->audioMix == right->audioMix && left->autopilotSeed == right->autopilotSeed &&
           left->activeDeck == right->activeDeck && left->deckUsed == right->deckUsed && left->deckNames == right->deckNames && left->decks == right->decks &&
           left->deckSettings == right->deckSettings && left->looks == right->looks;
}

struct ActionCase {
    const char* name;
    bool undoable;
    std::function<void(nvj::Composition&)> setup;
    std::function<void(nvj::Composition&)> change;
};

std::vector<ActionCase> actionCases() {
    using nvj::Composition;
    std::vector<ActionCase> cases;
    const std::function<void(Composition&)> none = [](Composition&) {};
    const auto add = [&cases, &none](const char* name, bool undoable, std::function<void(Composition&)> change) {
        cases.push_back(ActionCase{name, undoable, none, std::move(change)});
    };
    const auto addFrom = [&cases](const char* name, std::function<void(Composition&)> setup, std::function<void(Composition&)> change) {
        cases.push_back(ActionCase{name, true, std::move(setup), std::move(change)});
    };
    const auto addNotFrom = [&cases](const char* name, std::function<void(Composition&)> setup, std::function<void(Composition&)> change) {
        cases.push_back(ActionCase{name, false, std::move(setup), std::move(change)});
    };
    add("master level", true, [](Composition& c) { c.master.level = 0.4f; });
    add("master mix", true, [](Composition& c) { c.master.mix = 0.4f; });
    add("master color grade", true, [](Composition& c) { c.master.grade.hue = 0.3f; });
    add("master transform", true, [](Composition& c) { c.master.transform.x = 0.25f; });
    add("master audio modulation", true, [](Composition& c) { c.master.mods[0].band = nvj::BandBass; });
    add("master effect chosen", true, [](Composition& c) { c.master.fx[1].effect = 2; });
    add("master effect switched off", true, [](Composition& c) { c.master.fx[0].enabled = false; });
    add("layer opacity", true, [](Composition& c) { c.layers[1].opacity = 0.35f; });
    add("layer blend mode", true, [](Composition& c) { c.layers[1].blend = nvj::BlendAdd; });
    add("layer bypass", true, [](Composition& c) { c.layers[2].bypass = true; });
    add("layer solo", true, [](Composition& c) { c.layers[2].solo = true; });
    add("layer mix", true, [](Composition& c) { c.layers[2].mix = 0.2f; });
    add("layer transition type", true, [](Composition& c) { c.layers[3].transitionType = nvj::TransitionZoom; });
    add("layer transition time", true, [](Composition& c) { c.layers[3].transitionSeconds = 1.0f; });
    add("layer bus", true, [](Composition& c) { c.layers[3].bus = nvj::MixBus::A; });
    add("layer group assignment", true, [](Composition& c) { c.layers[3].group = 1; });
    add("layer colors", true, [](Composition& c) { c.layers[0].colorA = {0.1f, 0.2f, 0.3f}; c.layers[0].rainbow = true; });
    add("layer speed", true, [](Composition& c) { c.layers[0].speed = 2.0f; });
    add("layer scale", true, [](Composition& c) { c.layers[0].scale = 1.5f; });
    add("layer transform", true, [](Composition& c) { c.layers[0].transform.rotation = 45.0f; });
    add("layer color grade", true, [](Composition& c) { c.layers[0].grade.saturation = 0.2f; });
    add("layer audio modulation", true, [](Composition& c) {
        c.layers[0].mods[1].band = nvj::BandKick;
        c.layers[0].mods[1].target = nvj::TargetHue;
        c.layers[0].mods[1].amount = 0.9f;
    });
    add("layer effect chosen", true, [](Composition& c) { c.layers[0].fx[0].effect = 3; });
    add("layer effect parameter", true, [](Composition& c) { c.layers[0].fx[0].params[1] = 0.1f; });
    add("layer effect opacity", true, [](Composition& c) { c.layers[0].fx[0].opacity = 0.3f; });
    add("layer effect blend", true, [](Composition& c) { c.layers[0].fx[0].blend = nvj::BlendAdd; });
    add("layer effect audio reaction", true, [](Composition& c) { c.layers[0].fx[0].reactBand = nvj::BandMid; });
    add("layer effect transform", true, [](Composition& c) { c.layers[0].fx[2].transform.y = 0.5f; });
    addFrom("layer effect removed", [](Composition& c) { c.layers[0].fx[0].effect = 3; }, [](Composition& c) { c.layers[0].fx[0].effect = -1; });
    add("clip placed in a cell", true, [](Composition& c) { c.layers[1].setCell(3, 6); });
    addFrom("clip removed from a cell", [](Composition& c) { c.layers[1].setCell(0, 4); }, [](Composition& c) { c.layers[1].setCell(0, -1); });
    add("cell label", true, [](Composition& c) { c.layers[1].cells[0] = 2; c.layers[1].labels.set(0, "Intro", "Clip"); });
    add("clip playback range", true, [](Composition& c) { c.layers[1].playback[0].in = 2.0; c.layers[1].playback[0].out = 5.0; });
    add("clip playback speed", true, [](Composition& c) { c.layers[1].playback[0].speed = 0.5f; });
    add("clip trigger mode", true, [](Composition& c) { c.layers[1].transport[0].mode = nvj::TriggerMode::Toggle; });
    add("clip follow action", true, [](Composition& c) { c.layers[1].transport[0].follow.kind = nvj::FollowKind::Next; });
    add("clip transform", true, [](Composition& c) { c.layers[1].clipTransform[2].scaleX = 2.0f; });
    add("layer camera", true, [](Composition& c) { c.layers[1].cameraOrbit = 0.5f; c.layers[1].cameraTilt = 0.2f; c.layers[1].cameraFov = 0.3f; });
    add("layer world", true, [](Composition& c) { c.layers[1].worldX = 0.5f; c.layers[1].worldYaw = 0.25f; });
    add("layer autopilot", true, [](Composition& c) { c.layers[1].autopilot.kind = nvj::FollowKind::Next; });
    add("group opacity", true, [](Composition& c) { c.groups[0].opacity = 0.2f; });
    add("group blend mode", true, [](Composition& c) { c.groups[0].blend = nvj::BlendAdd; });
    add("group bypass", true, [](Composition& c) { c.groups[1].bypass = true; });
    add("group bus", true, [](Composition& c) { c.groups[1].bus = nvj::MixBus::B; });
    add("group transform", true, [](Composition& c) { c.groups[1].transform.x = 0.1f; });
    add("group effect", true, [](Composition& c) { c.groups[1].fx[0].effect = 2; });
    add("lfo shape", true, [](Composition& c) { c.modulators.lfos[0].shape = nvj::LfoSquare; });
    add("lfo rate", true, [](Composition& c) { c.modulators.lfos[1].rate = 2; });
    add("lfo phase", true, [](Composition& c) { c.modulators.lfos[2].phase = 0.5f; });
    add("deck transition type", true, [](Composition& c) { c.deckSettings.transition = nvj::TransitionZoom; });
    add("deck transition seconds", true, [](Composition& c) { c.deckSettings.seconds = 3.0f; });
    add("deck transition in beats", true, [](Composition& c) { c.deckSettings.syncBeats = true; c.deckSettings.beats = 8; });
    add("deck automatic cycle", true, [](Composition& c) { c.deckSettings.autoCycle = true; c.deckSettings.cycleBeats = 32; });
    add("deck custom transition", true, [](Composition& c) { c.deckSettings.customTransition = "Transition: Mine"; });
    add("deck name", true, [](Composition& c) { c.deckNames[3] = "Chill"; });
    add("deck taken into use", true, [](Composition& c) { c.deckUsed[5] = true; });
    add("stored deck layer", true, [](Composition& c) { c.decks[4].layers[2].opacity = 0.3f; });
    add("stored deck master", true, [](Composition& c) { c.decks[4].master.level = 0.3f; });
    add("stored deck group", true, [](Composition& c) { c.decks[4].groups[0].opacity = 0.3f; });
    add("beats per bar", true, [](Composition& c) { c.beatsPerBar = 3; });
    add("store a look", true, [](Composition& c) { nvj::storeLook(c, "Calm"); });
    addFrom("look time", [](Composition& c) { nvj::storeLook(c, "Calm"); }, [](Composition& c) { c.looks.list[0].time = 8.0f; });
    addFrom("delete a look", [](Composition& c) { nvj::storeLook(c, "Calm"); }, [](Composition& c) { nvj::removeLook(c.looks, c.looks.list[0].id); });
    addFrom("replace a clip everywhere", [](Composition& c) { c.layers[0].setCell(0, 3); c.layers[1].setCell(2, 3); }, [](Composition& c) { nvj::replaceClipEverywhere(c, 3, 7, true); });
    addNotFrom("live trigger of a column", [](Composition& c) { c.layers[0].cells[3] = 5; }, [](Composition& c) { c.layers[0].activeColumn = 3; });
    add("crossfader position", false, [](Composition& c) { c.crossfader.position = 0.9f; });
    add("crossfader curve", false, [](Composition& c) { c.crossfader.curve = nvj::CrossfaderCurve::ConstantPower; });
    add("crossfader neutral below", false, [](Composition& c) { c.crossfader.neutralBelow = true; });
    add("macro value", false, [](Composition& c) { c.modulators.macros[2] = 0.7f; });
    add("macro knob setup", false, [](Composition& c) { c.modulators.knobs[0].name = "Sweep"; });
    add("clip sound mix", false, [](Composition& c) { c.audioMix.master.gainDb = -9.0f; });
    add("clip sound effect value", true, [](Composition& c) { c.audioMix.fx.groups[0].compressor.thresholdDb = -33.0f; });
    add("clip sound effect switch", true, [](Composition& c) { c.audioMix.fx.master.delay.enabled = true; });
    add("clip sound effect bypass", true, [](Composition& c) { c.audioMix.fx.groups[1].bypass = true; });
    add("clip sound effect several values", true, [](Composition& c) { c.audioMix.fx.master.reverb.enabled = true; c.audioMix.fx.master.reverb.size = 0.9f; c.audioMix.fx.master.reverb.mix = 0.6f; });
    add("tempo", false, [](Composition& c) { c.bpm = 140.0f; });
    add("project name", false, [](Composition& c) { c.name = "Renamed"; });
    add("picture size", false, [](Composition& c) { c.resolution = 3; });
    add("autopilot seed", false, [](Composition& c) { c.autopilotSeed = 99u; });
    return cases;
}

void testEveryActionIsEitherAStepOrNot() {
    const std::vector<ActionCase> cases = actionCases();
    CHECK(cases.size() >= 76);
    size_t steps = 0;
    size_t notSteps = 0;
    for (const ActionCase& item : cases) {
        Fixture fixture;
        nvj::EditHistory& history = fixture.history;
        nvj::Composition& comp = fixture.comp;
        item.setup(comp);
        history.reset(comp);
        const auto before = snapshot(comp);
        item.change(comp);
        const auto changed = snapshot(comp);
        settle(history, comp);
        if (item.undoable) {
            ++steps;
            if (sameState(*before, *changed)) {
                std::printf("the action changes nothing: %s\n", item.name);
            }
            CHECK(!sameState(*before, *changed));
            if (history.undoCount() != 1) {
                std::printf("expected one step: %s (%zu)\n", item.name, history.undoCount());
            }
            CHECK(history.undoCount() == 1 && history.canUndo());
            CHECK(history.undo(comp, kClips));
            CHECK(history.lastResult().changed >= 1 && history.lastResult().skipped == 0);
            if (!sameState(comp, *before)) {
                std::printf("undo did not bring back: %s\n", item.name);
            }
            CHECK(sameState(comp, *before));
            CHECK(history.canRedo() && history.redoCount() == 1 && history.undoCount() == 0);
            CHECK(history.redo(comp, kClips));
            if (!sameState(comp, *changed)) {
                std::printf("redo did not bring back: %s\n", item.name);
            }
            CHECK(sameState(comp, *changed));
        } else {
            ++notSteps;
            if (sameState(*before, *changed)) {
                std::printf("the action changes nothing: %s\n", item.name);
            }
            CHECK(!sameState(*before, *changed));
            if (history.undoCount() != 0 || history.canUndo()) {
                std::printf("expected no step: %s (%zu)\n", item.name, history.undoCount());
            }
            CHECK(history.undoCount() == 0 && !history.canUndo());
            CHECK(!history.undo(comp, kClips));
            CHECK(sameState(comp, *changed));
        }
    }
    std::printf("undo table: %zu actions are a step, %zu are not\n", steps, notSteps);
}

void testTheFileHasNoSectionTheActionTableDoesNotKnow() {
    const auto holder = std::make_unique<nvj::Composition>();
    holder->audioMix.master.gainDb = -3.0f;
    holder->autopilotSeed = 7u;
    holder->crossfader.position = 0.2f;
    holder->groups[0].opacity = 0.5f;
    nvj::storeLook(*holder, "Calm");
    const nlohmann::json saved = nvj::compositionToJsonValue(*holder);
    const std::vector<std::string> known = {"app", "audio", "autopilotSeed", "beatsPerBar", "bpm", "crossfader", "decks", "format", "groups", "layers", "looks", "master", "modulators", "name", "resolution"};
    for (auto it = saved.begin(); it != saved.end(); ++it) {
        const bool listed = std::find(known.begin(), known.end(), it.key()) != known.end();
        if (!listed) {
            std::printf("new section in the composition file, add it to the undo table: %s\n", it.key().c_str());
        }
        CHECK(listed);
    }
    for (const std::string& key : known) {
        if (!saved.contains(key)) {
            std::printf("the file no longer has the section %s, remove it from the undo table\n", key.c_str());
        }
        CHECK(saved.contains(key));
    }
}

void testPastedItemsAndTheMediaManagerAreOneStepEach() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.4f;
    comp.layers[0].setCell(1, 5);
    comp.layers[0].fx[0].effect = 3;
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    const std::string layerText = nvj::editclip::copyLayer(comp.layers[0]);
    const std::string cellText = nvj::editclip::copyCell(comp.layers[0], 1);
    const std::string effectText = nvj::editclip::copyEffect(comp.layers[0].fx[0]);
    CHECK(history.undoCount() == 1);
    {
        nvj::EditHistory::Transaction batch(history, comp);
        const nvj::editclip::Pasted pasted = nvj::editclip::parse(layerText);
        CHECK(pasted.ok() && nvj::editclip::pasteLayer(comp.layers[3], pasted));
    }
    CHECK(history.undoCount() == 2 && comp.layers[3].opacity == 0.4f);
    {
        nvj::EditHistory::Transaction batch(history, comp);
        const nvj::editclip::Pasted pasted = nvj::editclip::parse(cellText);
        CHECK(pasted.ok() && nvj::editclip::pasteCell(comp.layers[2], 0, pasted));
    }
    CHECK(history.undoCount() == 3 && comp.layers[2].cells[0] == 5);
    {
        nvj::EditHistory::Transaction batch(history, comp);
        const nvj::editclip::Pasted pasted = nvj::editclip::parse(effectText);
        CHECK(pasted.ok() && nvj::editclip::pasteEffect(comp.layers[2].fx[1], pasted));
    }
    CHECK(history.undoCount() == 4 && comp.layers[2].fx[1].effect == 3);
    CHECK(history.undo(comp, kClips) && comp.layers[2].fx[1].effect == -1);
    CHECK(history.undo(comp, kClips) && comp.layers[2].cells[0] == -1);
    CHECK(history.undo(comp, kClips) && comp.layers[3].opacity == 1.0f);
    CHECK(history.undoCount() == 1);
    {
        nvj::EditHistory::Transaction batch(history, comp);
        CHECK(nvj::replaceClipEverywhere(comp, 5, 7, true) >= 1);
    }
    CHECK(history.undoCount() == 2);
    CHECK(comp.layers[0].cells[1] == 7);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[0].cells[1] == 5);
}

void testAnEditStillPendingIsUndoneFirst() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.3f;
    history.observe(comp, 0.05, false);
    CHECK(history.undoCount() == 0 && history.canUndo());
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[0].opacity == 1.0f);
    CHECK(history.canRedo() && history.undoCount() == 0 && !history.canUndo());
    CHECK(history.redo(comp, kClips));
    CHECK(comp.layers[0].opacity == 0.3f);
}

void testDraggingAndMerging() {
    Fixture dragging;
    nvj::EditHistory& history = dragging.history;
    nvj::Composition& comp = dragging.comp;
    for (int i = 1; i <= 30; ++i) {
        comp.layers[0].opacity = 1.0f - 0.02f * static_cast<float>(i);
        history.observe(comp, 0.5, true);
    }
    CHECK(history.undoCount() == 0 && history.canUndo());
    history.observe(comp, 0.5, false);
    history.observe(comp, 0.5, false);
    CHECK(history.undoCount() == 1);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[0].opacity == 1.0f);

    Fixture quick;
    nvj::EditHistory& merged = quick.history;
    nvj::Composition& second = quick.comp;
    second.layers[0].opacity = 0.5f;
    merged.observe(second, 0.1, false);
    second.layers[1].opacity = 0.5f;
    merged.observe(second, 0.1, false);
    second.layers[2].opacity = 0.5f;
    merged.observe(second, 0.1, false);
    CHECK(merged.undoCount() == 0);
    merged.observe(second, 0.5, false);
    CHECK(merged.undoCount() == 1);
    CHECK(merged.undo(second, kClips));
    CHECK(second.layers[0].opacity == 1.0f && second.layers[1].opacity == 1.0f && second.layers[2].opacity == 1.0f);

    Fixture apart;
    nvj::EditHistory& separate = apart.history;
    nvj::Composition& third = apart.comp;
    third.layers[0].opacity = 0.5f;
    separate.observe(third, 0.1, false);
    separate.observe(third, 0.5, false);
    CHECK(separate.undoCount() == 1);
    third.layers[1].opacity = 0.5f;
    separate.observe(third, 0.1, false);
    separate.observe(third, 0.5, false);
    CHECK(separate.undoCount() == 2);

    Fixture back;
    nvj::EditHistory& returned = back.history;
    nvj::Composition& fourth = back.comp;
    fourth.layers[0].opacity = 0.5f;
    returned.observe(fourth, 0.1, false);
    fourth.layers[0].opacity = 1.0f;
    returned.observe(fourth, 0.1, false);
    settle(returned, fourth);
    CHECK(returned.undoCount() == 0 && !returned.canUndo());
}

void testALoadIsSeparatedFromAPendingEdit() {
    const std::vector<nvj::Composition>& looks = nvj::factoryPresets();
    CHECK(!looks.empty());
    const nvj::Composition& look = looks[looks.size() / 2];

    Fixture separated;
    nvj::EditHistory& withCheckpoint = separated.history;
    nvj::Composition& a = separated.comp;
    a.layers[0].opacity = 0.6f;
    withCheckpoint.observe(a, 0.05, false);
    withCheckpoint.checkpoint(a);
    a = look;
    settle(withCheckpoint, a);
    CHECK(withCheckpoint.undoCount() == 2);
    CHECK(withCheckpoint.undo(a, 100000));
    CHECK(a.layers[0].opacity == 0.6f);
    CHECK(withCheckpoint.undo(a, 100000));
    CHECK(a.layers[0].opacity == 1.0f);

    Fixture glued;
    nvj::EditHistory& without = glued.history;
    nvj::Composition& b = glued.comp;
    b.layers[0].opacity = 0.6f;
    without.observe(b, 0.05, false);
    b = look;
    settle(without, b);
    CHECK(without.undoCount() == 1);
}

void testProjectDataIsOnlyAStepThroughTheCheckpoint() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.name = "Before";
    comp.bpm = 100.0f;
    comp.resolution = 1;
    history.reset(comp);

    const nvj::EditHistory::Project before = nvj::EditHistory::projectOf(comp);
    history.checkpoint(comp);
    comp.name = "Imported";
    comp.bpm = 150.0f;
    comp.resolution = 3;
    comp.layers[1].opacity = 0.2f;
    comp.layers[0].setCell(0, 4);
    history.checkpointProject(comp, before);
    CHECK(history.undoCount() == 1);
    CHECK(history.undo(comp, kClips));
    CHECK(history.lastResult().changed >= 3 && history.lastResult().skipped == 0);
    CHECK(history.lastResult().size == 1);
    comp.resolution = history.lastResult().size;
    CHECK(comp.name == "Before" && comp.bpm == 100.0f);
    CHECK(comp.layers[1].opacity == 1.0f && comp.layers[0].cells[0] == -1);
    CHECK(history.redo(comp, kClips));
    CHECK(comp.name == "Imported" && comp.bpm == 150.0f);
    CHECK(history.lastResult().size == 3);
    comp.resolution = history.lastResult().size;
    CHECK(comp.layers[1].opacity == 0.2f);
    CHECK(!history.redo(comp, kClips));

    nvj::EditHistory::Project same = nvj::EditHistory::projectOf(comp);
    history.checkpointProject(comp, same);
    CHECK(history.undoCount() == 1);
}

void testAMergedImportIsOneStep() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.5f;
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    history.checkpoint(comp);
    for (int slot = 3; slot <= 5; ++slot) {
        comp.deckUsed[static_cast<size_t>(slot)] = true;
        comp.deckNames[static_cast<size_t>(slot)] = "Imported " + std::to_string(slot);
        comp.decks[static_cast<size_t>(slot)].layers[1].opacity = 0.25f;
        comp.decks[static_cast<size_t>(slot)].layers[0].setCell(0, slot);
    }
    history.checkpoint(comp);
    CHECK(history.undoCount() == 2);
    CHECK(history.undo(comp, kClips));
    for (int slot = 3; slot <= 5; ++slot) {
        CHECK(!comp.deckUsed[static_cast<size_t>(slot)]);
        CHECK(comp.deckNames[static_cast<size_t>(slot)].empty());
        CHECK(comp.decks[static_cast<size_t>(slot)] == nvj::emptyDeck());
    }
    CHECK(comp.layers[0].opacity == 0.5f);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[0].opacity == 1.0f);
}

void testSlotChangeBoundary() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.5f;
    settle(history, comp);
    CHECK(history.undoCount() == 1);

    CHECK(nvj::selectDeck(comp, 2));
    settle(history, comp);
    CHECK(history.undoCount() == 2);
    CHECK(comp.activeDeck == 2 && comp.deckUsed[2]);
    CHECK(comp.layers[0].opacity == 1.0f);

    comp.layers[0].opacity = 0.25f;
    settle(history, comp);
    CHECK(history.undoCount() == 3);
    CHECK(comp.decks[0].layers[0].opacity == 0.5f);

    CHECK(history.undo(comp, kClips));
    CHECK(comp.activeDeck == 2 && comp.layers[0].opacity == 1.0f);
    CHECK(comp.decks[0].layers[0].opacity == 0.5f);

    CHECK(history.undo(comp, kClips));
    CHECK(comp.activeDeck == 2 && comp.deckUsed[2]);
    CHECK(comp.decks[0].layers[0].opacity == 0.5f);

    CHECK(nvj::selectDeck(comp, 0));
    CHECK(comp.layers[0].opacity == 0.5f);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[0].opacity == 1.0f);
    CHECK(comp.activeDeck == 0);
    CHECK(!history.undo(comp, kClips));

    CHECK(history.redo(comp, kClips));
    CHECK(comp.layers[0].opacity == 0.5f);
    CHECK(comp.activeDeck == 0);
}

void testASwitchAloneNeverFillsTheLiveLayersOfAnotherSlot() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[1].opacity = 0.4f;
    comp.layers[2].setCell(4, 9);
    settle(history, comp);
    CHECK(nvj::selectDeck(comp, 3));
    settle(history, comp);
    CHECK(comp.layers[1].opacity == 1.0f && comp.layers[2].cells[4] == -1);
    CHECK(nvj::selectDeck(comp, 0));
    settle(history, comp);
    CHECK(comp.layers[1].opacity == 0.4f && comp.layers[2].cells[4] == 9);
    CHECK(history.undoCount() == 2);
    CHECK(history.undo(comp, kClips));
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[1].opacity == 1.0f && comp.layers[2].cells[4] == -1);
    CHECK(comp.decks[3] == nvj::emptyDeck());
}

void testARunningTimelineBlockIsNoStep() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    nvj::Layer& layer = comp.layers[2];
    const size_t cell = static_cast<size_t>(nvj::kColumnCount) - 1;
    layer.setCell(cell, 7);
    layer.guestOf[cell] = -7;
    layer.activeColumn = static_cast<int>(cell);
    for (int i = 0; i <= 10; ++i) {
        layer.clipOpacity[cell] = static_cast<float>(i) / 10.0f;
        layer.clipTransform[cell].rotation = static_cast<float>(i) * 3.0f;
        layer.playback[cell].speed = 1.0f + static_cast<float>(i) * 0.1f;
        settle(history, comp);
    }
    CHECK(history.undoCount() == 0 && !history.canUndo());
    layer.opacity = 0.5f;
    settle(history, comp);
    CHECK(history.undoCount() == 1);
}

void testNoStepWithoutAnyChange() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    for (int i = 0; i < 10; ++i) {
        settle(history, comp);
        history.checkpoint(comp);
    }
    CHECK(history.undoCount() == 0 && !history.canUndo() && !history.canRedo());
    {
        nvj::EditHistory::Transaction batch(history, comp);
    }
    CHECK(history.undoCount() == 0);
}

void testResetStartsAnEmptyHistory() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.6f;
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    nvj::EditHistory fresh;
    const auto replacedHolder = std::make_unique<nvj::Composition>();
    nvj::Composition& replaced = *replacedHolder;
    replaced.name = "Next project";
    fresh.reset(replaced);
    CHECK(!fresh.canUndo() && !fresh.canRedo());
    CHECK(!fresh.undo(replaced, kClips) && !fresh.redo(replaced, kClips));
    CHECK(replaced.name == "Next project");
    replaced.layers[0].opacity = 0.7f;
    settle(fresh, replaced);
    fresh.reset(replaced);
    CHECK(!fresh.canUndo());
    CHECK(replaced.layers[0].opacity == 0.7f);
}

void testPastTheLimitTheOldestStepIsForgotten() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    const size_t total = nvj::EditHistory::kLimit + 5;
    for (size_t i = 0; i < total; ++i) {
        comp.layers[0].opacity = 0.2f + 0.01f * static_cast<float>(i);
        settle(history, comp);
    }
    CHECK(history.undoCount() == nvj::EditHistory::kLimit);
    size_t undone = 0;
    while (history.undo(comp, kClips)) {
        ++undone;
    }
    CHECK(undone == nvj::EditHistory::kLimit);
    CHECK(comp.layers[0].opacity > 0.2f && comp.layers[0].opacity < 1.0f);
}

struct Animated : Fixture {
    double time = 0.0;
    bool guarded = true;

    explicit Animated(bool watch) : guarded(watch) {
        comp.layers[0].setCell(0, 3);
        comp.layers[1].setCell(0, 4);
        comp.layers[1].fx[0].effect = 2;
        comp.master.fx[0].effect = 1;
        history.reset(comp);
    }

    void write() {
        const float wave = 0.5f + 0.4f * static_cast<float>(std::sin(time * 3.0));
        comp.layers[1].opacity = wave;
        comp.layers[1].transform.x = wave * 0.5f;
        comp.layers[1].fx[0].params[0] = wave;
        comp.layers[1].clipOpacity[0] = wave;
        comp.master.fx[0].opacity = wave;
        comp.groups[0].opacity = wave;
    }

    void play(double seconds) {
        for (double end = time + seconds; time < end; time += 1.0 / 60.0) {
            if (guarded) {
                history.beginAutomation(comp);
            }
            write();
            if (guarded) {
                history.endAutomation(comp);
            }
            history.observe(comp, 1.0 / 60.0, false);
        }
    }
};

void testWithoutTheWatchAnAnimationSwallowsTheSteps() {
    Animated show(false);
    show.play(1.0);
    show.comp.layers[0].opacity = 0.4f;
    show.play(1.0);
    show.comp.layers[2].opacity = 0.6f;
    show.play(1.0);
    CHECK(show.history.undoCount() == 0);
    CHECK(show.history.undo(show.comp, kClips));
    CHECK(show.comp.layers[0].opacity == 1.0f && show.comp.layers[2].opacity == 1.0f);
    show.play(0.1);
    show.history.checkpoint(show.comp);
    CHECK(!show.history.canRedo());
}

void testAnAnimationNeitherJoinsNorBlocksSteps() {
    Animated show(true);
    nvj::EditHistory& history = show.history;
    nvj::Composition& comp = show.comp;
    show.play(2.0);
    CHECK(!history.canUndo() && history.undoCount() == 0);
    comp.layers[0].opacity = 0.4f;
    show.play(1.0);
    CHECK(history.undoCount() == 1);
    comp.layers[1].blend = nvj::BlendMultiply;
    comp.layers[1].fx[0].params[1] = 0.9f;
    show.play(1.0);
    CHECK(history.undoCount() == 2);
    comp.layers[1].fx[1].effect = 5;
    show.play(1.0);
    CHECK(history.undoCount() == 3);

    const float before = comp.layers[1].opacity;
    CHECK(history.undo(comp, kClips));
    CHECK(history.lastResult().skipped == 0 && history.lastResult().changed == 1);
    CHECK(comp.layers[1].fx[1].effect == -1);
    CHECK(comp.layers[1].opacity == before);
    CHECK(comp.layers[1].blend == nvj::BlendMultiply);
    show.play(2.0);
    CHECK(history.canRedo() && history.redoCount() == 1 && history.undoCount() == 2);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[1].blend != nvj::BlendMultiply);
    CHECK(comp.layers[1].fx[0].params[1] != 0.9f);
    CHECK(comp.layers[0].opacity == 0.4f);
    show.play(1.0);
    CHECK(history.undo(comp, kClips));
    CHECK(comp.layers[0].opacity == 1.0f);
    CHECK(!history.canUndo() && history.redoCount() == 3);
    show.play(3.0);
    CHECK(history.redo(comp, kClips) && history.redo(comp, kClips) && history.redo(comp, kClips));
    CHECK(history.lastResult().skipped == 0);
    CHECK(comp.layers[0].opacity == 0.4f && comp.layers[1].blend == nvj::BlendMultiply && comp.layers[1].fx[1].effect == 5 && comp.layers[1].fx[0].params[1] == 0.9f);
}

void testAnEditOfAnAnimatedValueIsStillAStep() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layers[0].opacity = 0.5f;
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    for (int i = 0; i < 30; ++i) {
        history.beginAutomation(comp);
        comp.layers[0].opacity = 0.5f + 0.01f * static_cast<float>(i);
        history.endAutomation(comp);
        history.observe(comp, 1.0 / 60.0, false);
    }
    CHECK(history.undoCount() == 1 && history.canUndo());
    CHECK(history.undo(comp, kClips));
    CHECK(history.lastResult().skipped == 0);
    CHECK(comp.layers[0].opacity == 1.0f);
}

void testMovedClipsAndSourceValuesAreNoSteps() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    nvj::Layer& layer = comp.layers[3];
    layer.setCell(2, 6);
    layer.fx[1].effect = nvj::effectIndexByName("Transform");
    CHECK(layer.fx[1].effect >= 0);
    history.reset(comp);
    for (int i = 1; i <= 90; ++i) {
        const float wave = 0.01f * static_cast<float>(i);
        history.beginAutomation(comp);
        layer.clipTransform[2].x = wave;
        layer.clipTransform[2].rotationY = wave * 90.0f;
        layer.playback[2].values[5] = wave;
        layer.fx[1].transform.scaleX = 1.0f + wave;
        layer.sceneLook.glow = wave;
        history.endAutomation(comp);
        history.observe(comp, 1.0 / 60.0, false);
    }
    CHECK(history.undoCount() == 0 && !history.canUndo());
    layer.opacity = 0.5f;
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    CHECK(history.undo(comp, kClips));
    CHECK(layer.opacity == 1.0f);
    CHECK(layer.clipTransform[2].x == 0.9f && layer.playback[2].values[5] == 0.9f && layer.sceneLook.glow == 0.9f && layer.fx[1].transform.scaleX == 1.9f);
}

void testMovingLayersUnderAnAnimation() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.layerCount = 4;
    comp.layers[1].setCell(0, 4);
    comp.layers[2].setCell(0, 5);
    nvj::numberCells(comp);
    history.reset(comp);
    int target = 1;
    nvj::ShapeWatch watch;
    nvj::followShape(comp, watch);
    const auto play = [&](int frames) {
        for (int i = 0; i < frames; ++i) {
            const nvj::ShapeChange change = nvj::followShape(comp, watch);
            if (!change.layers.empty()) {
                target = change.layers[static_cast<size_t>(target)];
            }
            history.beginAutomation(comp);
            comp.layers[static_cast<size_t>(target)].opacity = 0.2f + 0.01f * static_cast<float>(i % 20);
            history.endAutomation(comp);
            history.observe(comp, 1.0 / 60.0, false);
        }
    };
    play(10);
    {
        nvj::EditHistory::Transaction batch(history, comp);
        CHECK(nvj::moveLayer(comp, 1, 2));
    }
    play(60);
    CHECK(target == 2 && comp.layers[2].cells[0] == 4);
    CHECK(history.undoCount() == 1);
    CHECK(history.undo(comp, kClips));
    CHECK(history.lastResult().skipped == 0);
    CHECK(comp.layers[1].cells[0] == 4 && comp.layers[2].cells[0] == 5);
    CHECK(comp.layers[2].opacity == 1.0f);
    play(60);
    CHECK(target == 1);
    CHECK(comp.layers[2].opacity == 1.0f && comp.layers[1].opacity < 0.5f);
    CHECK(history.redo(comp, kClips));
    CHECK(history.lastResult().skipped == 0);
    play(10);
    CHECK(target == 2 && comp.layers[2].cells[0] == 4 && comp.layers[1].opacity == 1.0f);
}

void testKeptLayersKeepTheirHomeThroughUndo() {
    Fixture fixture;
    nvj::EditHistory& history = fixture.history;
    nvj::Composition& comp = fixture.comp;
    comp.deckUsed[1] = true;
    comp.layers[3].setCell(0, 7);
    comp.layers[3].keepOnDeckSwitch = true;
    comp.decks[1].layers[3].setCell(0, 9);
    nvj::numberCells(comp);
    history.reset(comp);
    CHECK(nvj::selectDeck(comp, 1));
    settle(history, comp);
    CHECK(comp.layers[3].cells[0] == 7);
    CHECK(history.undoCount() == 0);
    comp.layers[3].opacity = 0.3f;
    settle(history, comp);
    CHECK(history.undoCount() == 1);
    CHECK(history.undo(comp, kClips));
    CHECK(history.lastResult().skipped == 0);
    CHECK(comp.layers[3].opacity == 1.0f && comp.layers[3].cells[0] == 7);
    CHECK(history.redo(comp, kClips));
    CHECK(comp.layers[3].opacity == 0.3f);
    CHECK(nvj::selectDeck(comp, 0));
    CHECK(comp.layers[3].cells[0] == 7 && comp.layers[3].opacity == 0.3f);
    CHECK(comp.decks[1].layers[3].cells[0] == 9);
    CHECK(comp.decks[1].layers[3].opacity == 1.0f);
}

}

int main() {
    testWithoutTheWatchAnAnimationSwallowsTheSteps();
    testAnAnimationNeitherJoinsNorBlocksSteps();
    testAnEditOfAnAnimatedValueIsStillAStep();
    testMovingLayersUnderAnAnimation();
    testKeptLayersKeepTheirHomeThroughUndo();
    testGroupsAreUndone();
    testBatchIsOneStep();
    testNestedTransactionAndBlockedUndo();
    testCheckpointSeparatesSteps();
    testChangesAfterTheStepAreKept();
    testConflictingPartIsKeptAndCounted();
    testOnlyConflictsLeavesNothingToUndo();
    testRemoteChangesAreNotLocalSteps();
    testLiveTriggersAreNotUndone();
    testPerformanceControlsAreNotInTheHistory();
    testBoundsOfSteps();
    testBoundsOfBytes();
    testNoMediaIsTouched();
    testRestartCompatibility();
    testDecks();
    testNewEditClearsRedo();
    testActiveColumnNeverRestoredIntoOtherDecks();
    testLoadingAProjectIsOneStep();
    testNoControlTargetCanChangeTheHistory();
    testCostOfStepsWithSixteenDecks();
    testEveryActionIsEitherAStepOrNot();
    testTheFileHasNoSectionTheActionTableDoesNotKnow();
    testPastedItemsAndTheMediaManagerAreOneStepEach();
    testAnEditStillPendingIsUndoneFirst();
    testALoadIsSeparatedFromAPendingEdit();
    testProjectDataIsOnlyAStepThroughTheCheckpoint();
    testAMergedImportIsOneStep();
    testASwitchAloneNeverFillsTheLiveLayersOfAnotherSlot();
    testARunningTimelineBlockIsNoStep();
    testMovedClipsAndSourceValuesAreNoSteps();
    testNoStepWithoutAnyChange();
    testResetStartsAnEmptyHistory();
    testDraggingAndMerging();
    testSlotChangeBoundary();
    testPastTheLimitTheOldestStepIsForgotten();
    return testing::finish();
}
