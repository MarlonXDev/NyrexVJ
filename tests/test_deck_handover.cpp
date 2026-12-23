#include "check.hpp"

#include "core/deck_handover.hpp"

#include <map>
#include <set>

namespace {

using namespace nvj;

constexpr double kStarted = 0.25;

void testInstances() {
    std::set<int> seen;
    for (int l = 0; l < kLayerCount; ++l) {
        for (const InstanceRange& range : layerInstances(l)) {
            for (int k = 0; k < range.count; ++k) {
                const int instance = range.first + k;
                CHECK(seen.insert(instance).second);
                CHECK(seen.insert(instance + range.shift).second);
            }
        }
    }
    const int layer = 3;
    const int listed = kClipListInstanceBase + layer * kClipListInstanceStride + 5;
    const int listedOut = kClipListInstanceBase + (layer + kLayerCount) * kClipListInstanceStride + 5;
    CHECK(outgoingInstance(layer) == layer + kLayerCount);
    CHECK(outgoingInstance(listed) == listedOut);
    CHECK(outgoingInstance(kLineUpInstanceBase + layer * kLineUpInstanceStride + 9) == kLineUpInstanceBase + (layer + kLayerCount) * kLineUpInstanceStride + 9);
    CHECK(outgoingInstance(kLineUpInstanceBase + listed * kLineUpInstanceStride + 9) == kLineUpInstanceBase + listedOut * kLineUpInstanceStride + 9);
    CHECK(outgoingInstance(layer + kLayerCount) == layer + kLayerCount);
    CHECK(outgoingInstance(-1) == -1);
    CHECK(outgoingInstance(kLayerCount * 2) == kLayerCount * 2);
}

void testMovedStores() {
    constexpr int kBase = 500;
    const int listed = kClipListInstanceBase + 2 * kClipListInstanceStride + 7;
    std::map<int, int> store{{kBase + 2, 20}, {kBase + 3, 30}, {kBase + 2 + kLayerCount, 99}, {kBase + listed, 27}, {40, 1}};
    int dropped = 0;
    moveInstances(store, 2, kBase, [&dropped](int value) { dropped += value; });
    CHECK(dropped == 99);
    CHECK(store.size() == 4);
    CHECK(store.count(kBase + 2) == 0 && store.at(kBase + 2 + kLayerCount) == 20);
    CHECK(store.at(kBase + 3) == 30 && store.at(40) == 1);
    CHECK(store.count(kBase + listed) == 0 && store.at(kBase + outgoingInstance(listed)) == 27);
    moveInstances(store, 2, kBase, [&dropped](int value) { dropped += value; });
    CHECK(store.count(kBase + 2 + kLayerCount) == 0);
    CHECK(dropped == 99 + 20 + 27);
}

void testOneVideoInTwoLayers() {
    MediaTurn turn;
    CHECK(takeMediaTurn(turn, 1, 0.0, 10, kStarted) == MediaTurnStep::Drive);
    CHECK(takeMediaTurn(turn, 1, 5.0, 11, kStarted) == MediaTurnStep::Drive);
    CHECK(takeMediaTurn(turn, 4, 3.0, 11, kStarted) == MediaTurnStep::Share);
    CHECK(takeMediaTurn(turn, 1, 5.1, 12, kStarted) == MediaTurnStep::Drive);
    CHECK(takeMediaTurn(turn, 4, 0.0, 12, kStarted) == MediaTurnStep::Start);
    CHECK(turn.instance == 4 && turn.clock == 0.0);
    CHECK(takeMediaTurn(turn, 1, 5.2, 13, kStarted) == MediaTurnStep::Share);
    CHECK(takeMediaTurn(turn, 4, 0.1, 13, kStarted) == MediaTurnStep::Drive);
    CHECK(takeMediaTurn(turn, 1, 5.3, 14, kStarted) == MediaTurnStep::Share);
    CHECK(takeMediaTurn(turn, 1, 5.4, 15, kStarted) == MediaTurnStep::Drive);
}

void testTheNextLayerTakesOverAtOnce() {
    MediaTurn turn;
    takeMediaTurn(turn, 1, 30.0, 20, kStarted);
    CHECK(takeMediaTurn(turn, 2, 35.0, 21, kStarted) == MediaTurnStep::Drive);
    CHECK(turn.instance == 2);
}

void testTwoLayersStartTogether() {
    MediaTurn turn;
    takeMediaTurn(turn, 7, 90.0, 30, kStarted);
    CHECK(takeMediaTurn(turn, 1, 0.02, 31, kStarted) == MediaTurnStep::Start);
    CHECK(takeMediaTurn(turn, 2, 0.02, 31, kStarted) == MediaTurnStep::Share);
    CHECK(takeMediaTurn(turn, 1, 0.04, 32, kStarted) == MediaTurnStep::Drive);
    CHECK(takeMediaTurn(turn, 2, 0.04, 32, kStarted) == MediaTurnStep::Share);
}

void testTheOldDeckFollowsTheNewOne() {
    MediaTurn turn;
    takeMediaTurn(turn, 2, 40.0, 50, kStarted);
    turn.instance = outgoingInstance(turn.instance);
    CHECK(takeMediaTurn(turn, 2, 0.016, 51, kStarted) == MediaTurnStep::Start);
    CHECK(takeMediaTurn(turn, 2 + kLayerCount, 40.016, 51, kStarted) == MediaTurnStep::Share);
    turn.instance = 5;
    turn.clock = 40.0;
    CHECK(takeMediaTurn(turn, 5, 40.03, 52, kStarted) == MediaTurnStep::Drive);
    CHECK(takeMediaTurn(turn, 2 + kLayerCount, 40.03, 52, kStarted) == MediaTurnStep::Share);
}

void testVideosThatRunOn() {
    ClipPlayback before;
    ClipPlayback after;
    CHECK(videoRunsOn(before, after));
    after.speed = 0.5f;
    after.syncBeats = 4.0f;
    CHECK(videoRunsOn(before, after));
    after.in = 3.0;
    CHECK(!videoRunsOn(before, after));
    before.in = 3.0;
    CHECK(videoRunsOn(before, after));
    after.loop = LoopMode::PingPong;
    CHECK(!videoRunsOn(before, after));
    before.loop = LoopMode::PingPong;
    CHECK(videoRunsOn(before, after));
    before.loop = LoopMode::OnceHold;
    after.loop = LoopMode::OnceHold;
    CHECK(!videoRunsOn(before, after));
    before = ClipPlayback{};
    after = ClipPlayback{};
    after.cues[0] = 2.0;
    CHECK(videoRunsOn(before, after));
    after.pauseCues = 1;
    CHECK(!videoRunsOn(before, after));
}

}

int main() {
    testInstances();
    testMovedStores();
    testOneVideoInTwoLayers();
    testTheNextLayerTakesOverAtOnce();
    testTwoLayersStartTogether();
    testTheOldDeckFollowsTheNewOne();
    testVideosThatRunOn();
    return testing::finish();
}
