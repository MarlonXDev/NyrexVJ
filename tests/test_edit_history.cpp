#include "check.hpp"
#include "core/composition.hpp"
#include "core/edit_history.hpp"
#include "control/control_targets.hpp"
#include "core/preset.hpp"
#include "core/preset_json.hpp"
#include "render/clip_library.hpp"

#include <chrono>
#include <cctype>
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

}

int main() {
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
    return testing::finish();
}
