#include "check.hpp"

#include "core/composition.hpp"
#include "core/composition_shape.hpp"
#include "core/edit_history.hpp"
#include "core/looks.hpp"
#include "core/preset.hpp"
#include "render/effect_library.hpp"

#include <cmath>
#include <string>

namespace {

nvj::Composition show() {
    nvj::Composition comp;
    nvj::normalizeDecks(comp);
    nvj::restartShapeOrder(comp.order);
    comp.layerCount = 4;
    comp.layers[0].opacity = 1.0f;
    comp.layers[1].opacity = 0.2f;
    comp.layers[1].grade.hue = 0.45f;
    comp.layers[2].transform.rotation = 350.0f;
    nvj::setEffect(comp.layers[1].fx[0], nvj::effectIndexByName("Invert"));
    nvj::setEffect(comp.layers[1].fx[1], nvj::effectIndexByName("Trails"));
    comp.layers[1].fx[1].params[0] = 0.1f;
    comp.master.level = 0.8f;
    return comp;
}

nvj::Look lookNow(const nvj::Composition& comp, float time) {
    nvj::Look look;
    look.id = 7;
    look.time = time;
    look.even = true;
    look.data = nvj::captureLook(comp);
    return look;
}

void run(nvj::LookPlayer& player, nvj::Composition& comp, double seconds) {
    for (double t = 0.0; t < seconds - 1.0e-9; t += 0.05) {
        player.advance(comp, 0.05, comp.bpm);
    }
}

bool near(float a, float b, float tolerance = 0.002f) {
    return std::fabs(a - b) <= tolerance;
}

void testTravel() {
    nvj::Composition comp = show();
    nvj::Look look = lookNow(comp, 2.0f);
    comp.layers[0].opacity = 0.0f;
    comp.layers[0].blend = nvj::BlendAdd;
    comp.layers[1].grade.hue = -0.45f;
    comp.layers[1].fx[1].params[0] = 0.9f;
    comp.layers[1].fx[0].enabled = false;
    comp.layers[2].transform.rotation = 10.0f;
    nvj::LookPlayer player;
    player.start(nvj::planLook(comp, look), comp, look);
    CHECK(player.running() && player.runs(7));
    run(player, comp, 0.95);
    CHECK(near(comp.layers[0].opacity, 0.475f, 0.03f));
    CHECK(comp.layers[0].blend == nvj::BlendAdd && !comp.layers[1].fx[0].enabled);
    run(player, comp, 0.1);
    CHECK(comp.layers[0].blend == nvj::BlendNormal && comp.layers[1].fx[0].enabled);
    CHECK(std::fabs(comp.layers[1].grade.hue) > 0.449f);
    CHECK(comp.layers[2].transform.rotation <= 1.0f || comp.layers[2].transform.rotation >= 349.0f);
    run(player, comp, 1.1);
    CHECK(!player.running());
    CHECK(near(comp.layers[0].opacity, 1.0f) && near(comp.layers[1].grade.hue, 0.45f) && near(comp.layers[1].fx[1].params[0], 0.1f) && near(comp.layers[2].transform.rotation, 350.0f));
}

void testBeats() {
    nvj::Composition comp = show();
    comp.bpm = 120.0f;
    nvj::Look look = lookNow(comp, 4.0f);
    look.beats = true;
    comp.layers[0].opacity = 0.0f;
    nvj::LookPlayer player;
    player.start(nvj::planLook(comp, look), comp, look);
    run(player, comp, 1.0);
    CHECK(near(comp.layers[0].opacity, 0.5f, 0.03f));
    run(player, comp, 1.1);
    CHECK(!player.running() && comp.layers[0].opacity == 1.0f);
}

void testHandWins() {
    nvj::Composition comp = show();
    nvj::Look look = lookNow(comp, 2.0f);
    comp.layers[0].opacity = 0.0f;
    comp.layers[1].opacity = 1.0f;
    nvj::LookPlayer player;
    player.start(nvj::planLook(comp, look), comp, look);
    run(player, comp, 1.0);
    comp.layers[0].opacity = 0.33f;
    run(player, comp, 1.5);
    CHECK(comp.layers[0].opacity == 0.33f && near(comp.layers[1].opacity, 0.2f));
}

void testChangedShow() {
    nvj::Composition comp = show();
    nvj::Look look = lookNow(comp, 0.0f);
    nvj::setEffect(comp.layers[1].fx[1], nvj::effectIndexByName("Mirror"));
    comp.layers[1].fx[1].params[0] = 0.77f;
    comp.layers[1].name = "Drums";
    nvj::LookPlan plan = nvj::planLook(comp, look);
    CHECK(plan.gaps.size() == 1 && plan.gaps[0].effect == "Trails" && plan.gaps[0].row == 1);
    nvj::LookPlayer player;
    player.start(plan, comp, look);
    player.advance(comp, 0.02, comp.bpm);
    CHECK(comp.layers[1].fx[1].params[0] == 0.77f);

    comp = show();
    look = lookNow(comp, 0.0f);
    nvj::EffectSlot first = comp.layers[1].fx[0];
    comp.layers[1].fx[0] = comp.layers[1].fx[1];
    comp.layers[1].fx[1] = first;
    comp.layers[1].fx[0].params[0] = 0.6f;
    CHECK(nvj::planLook(comp, look).gaps.empty());
    player.start(nvj::planLook(comp, look), comp, look);
    player.advance(comp, 0.02, comp.bpm);
    CHECK(near(comp.layers[1].fx[0].params[0], 0.1f));
}

void testMovedLayers() {
    nvj::Composition comp = show();
    const nvj::Look look = lookNow(comp, 0.0f);
    CHECK(nvj::moveLayer(comp, 1, 3));
    comp.layers[3].opacity = 0.9f;
    nvj::LookPlayer player;
    player.start(nvj::planLook(comp, look), comp, look);
    player.advance(comp, 0.02, comp.bpm);
    CHECK(near(comp.layers[3].opacity, 0.2f));
    CHECK(nvj::removeLayer(comp, 3));
    const nvj::LookPlan plan = nvj::planLook(comp, look);
    CHECK(plan.gaps.size() == 1 && plan.gaps[0].effect.empty() && plan.gaps[0].row == 1);
}

void testShares() {
    nvj::Composition comp = show();
    nvj::Look look = lookNow(comp, 0.0f);
    look.shares = nvj::LookColors;
    comp.layers[0].opacity = 0.4f;
    comp.layers[1].grade.hue = 0.0f;
    comp.master.level = 0.1f;
    nvj::LookPlayer player;
    player.start(nvj::planLook(comp, look), comp, look);
    player.advance(comp, 0.02, comp.bpm);
    CHECK(comp.layers[0].opacity == 0.4f && near(comp.layers[1].grade.hue, 0.45f) && comp.master.level == 0.1f);
    look.shares = nvj::LookEverything;
    look.data = nvj::lookWithPart(*look.data, 0, false);
    player.start(nvj::planLook(comp, look), comp, look);
    player.advance(comp, 0.02, comp.bpm);
    CHECK(comp.layers[0].opacity == 0.4f && near(comp.master.level, 0.8f));
}

void testDeckSwitch() {
    nvj::Composition comp = show();
    comp.deckUsed[1] = true;
    nvj::Look look = lookNow(comp, 10.0f);
    comp.layers[0].opacity = 0.0f;
    nvj::LookPlayer player;
    player.start(nvj::planLook(comp, look), comp, look);
    run(player, comp, 1.0);
    nvj::selectDeck(comp, 1);
    comp.layers[0].opacity = 0.5f;
    player.advance(comp, 0.05, comp.bpm);
    CHECK(!player.running() && comp.layers[0].opacity == 0.5f);
    nvj::selectDeck(comp, 0);
    CHECK(near(comp.layers[0].opacity, 1.0f));
}

void testMovedDeck() {
    nvj::Composition comp = show();
    comp.deckUsed[1] = true;
    comp.decks[1].layers[0].opacity = 0.3f;
    nvj::Look look = lookNow(comp, 2.0f);
    comp.layers[0].opacity = 0.0f;
    nvj::LookPlayer player;
    player.start(nvj::planLook(comp, look), comp, look);
    run(player, comp, 1.0);
    nvj::ShapeWatch watch;
    nvj::followShape(comp, watch);
    CHECK(nvj::moveDeck(comp, 0, 1) && comp.activeDeck == 1);
    player.followDecks(nvj::followShape(comp, watch).decks);
    player.advance(comp, 0.05, comp.bpm);
    CHECK(player.running() && comp.layers[0].opacity > 0.4f && comp.layers[0].opacity < 0.7f);
    CHECK(comp.decks[0].layers[0].opacity == 0.3f);
    run(player, comp, 1.1);
    CHECK(!player.running() && near(comp.layers[0].opacity, 1.0f) && comp.decks[0].layers[0].opacity == 0.3f);
}

void testBlend() {
    nvj::Composition comp = show();
    const nvj::Look a = lookNow(comp, 1.0f);
    comp.layers[0].opacity = 0.0f;
    comp.layers[1].fx[1].params[0] = 0.9f;
    const nvj::Look b = lookNow(comp, 1.0f);
    for (const float share : {0.0f, 0.25f, 1.0f}) {
        nvj::LookPlan plan = nvj::planLookBlend(comp, a, b);
        nvj::applyLook(comp, plan, share);
        CHECK(near(comp.layers[0].opacity, 1.0f - share) && near(comp.layers[1].fx[1].params[0], 0.1f + 0.8f * share));
    }
}

void testStoreAndFile() {
    nvj::Composition comp = show();
    const std::uint32_t first = nvj::storeLook(comp, "Calm");
    comp.layers[0].opacity = 0.25f;
    const std::uint32_t second = nvj::storeLook(comp, "Loud");
    CHECK(first != 0 && second != 0 && first != second && comp.looks.list.size() == 2);
    comp.looks.list[1].time = 8.0f;
    comp.looks.list[1].beats = true;
    comp.looks.list[1].shares = nvj::LookFaders | nvj::LookEffects;
    comp.looks.list[1].color = 3;
    comp.looks.from = second;
    comp.looks.to = first;
    std::string error;
    nvj::Composition back;
    CHECK(nvj::compositionFromJson(nvj::compositionToJson(comp), back, error));
    CHECK(back.looks.list.size() == 2);
    if (back.looks.list.size() == 2) {
        const nvj::Look& loud = back.looks.list[1];
        CHECK(back.looks.list[0].name == "Calm" && loud.name == "Loud" && loud.time == 8.0f && loud.beats && loud.color == 3 && loud.shares == (nvj::LookFaders | nvj::LookEffects));
        CHECK(back.looks.from == loud.id && back.looks.to == back.looks.list[0].id);
        back.layers[0].opacity = 0.9f;
        back.layers[1].fx[1].params[0] = 0.5f;
        nvj::LookPlan plan = nvj::planLook(back, loud);
        CHECK(plan.gaps.empty());
        nvj::applyLook(back, plan, 1.0f);
        CHECK(near(back.layers[0].opacity, 0.25f) && near(back.layers[1].fx[1].params[0], 0.1f));
    }
    CHECK(nvj::moveLook(comp.looks, 1, 0) && comp.looks.list[0].id == second);
    CHECK(nvj::removeLook(comp.looks, second) && comp.looks.from == 0 && comp.looks.to == first);
    CHECK(nvj::storeLookAgain(comp, first));
    for (size_t i = comp.looks.list.size(); i < nvj::kMaxLooks; ++i) {
        CHECK(nvj::storeLook(comp, "x") != 0);
    }
    CHECK(nvj::storeLook(comp, "too many") == 0);

    nvj::Composition none;
    CHECK(nvj::compositionToJson(none).find("\"looks\"") == std::string::npos);
    nvj::Composition broken;
    CHECK(nvj::compositionFromJson("{\"format\": \"nyrexvj-preset\", \"version\": 1, \"looks\": {\"list\": [7, {\"name\": 3, \"time\": \"x\", \"layers\": [{\"index\": 99}, {\"index\": 0, \"values\": {\"opacity\": 1e40, \"x\": -900}, \"fx\": [{\"slot\": -4, \"name\": \"Trails\"}]}]}]}, \"layers\": []}", broken, error) || !error.empty());
    for (const nvj::Look& look : broken.looks.list) {
        nvj::LookPlan plan = nvj::planLook(broken, look);
        nvj::applyLook(broken, plan, 1.0f);
        CHECK(broken.layers[0].opacity >= 0.0f && broken.layers[0].opacity <= 1.0f && broken.layers[0].transform.x >= -nvj::kTransformMaxShift);
    }
}

void testUndo() {
    nvj::Composition comp = show();
    nvj::EditHistory history;
    history.reset(comp);
    const std::uint32_t id = nvj::storeLook(comp, "Calm");
    history.checkpoint(comp);
    CHECK(history.undoCount() == 1);
    const nvj::Look look = comp.looks.list[0];
    comp.layers[0].opacity = 0.0f;
    comp.layers[1].fx[1].params[0] = 0.8f;
    history.checkpoint(comp);
    const size_t steps = history.undoCount();

    nvj::LookPlan plan = nvj::planLook(comp, look);
    nvj::applyLook(comp, plan, 1.0f);
    history.checkpoint(comp);
    history.beginAutomation(comp);
    nvj::applyLook(comp, plan, 0.0f);
    history.endAutomation(comp);
    CHECK(comp.layers[0].opacity == 0.0f);
    nvj::LookPlayer player;
    player.start(plan, comp, look);
    for (int i = 0; i < 100; ++i) {
        history.beginAutomation(comp);
        player.advance(comp, 0.05, comp.bpm);
        history.endAutomation(comp);
        history.observe(comp, 0.05, false);
    }
    CHECK(!player.running() && comp.layers[0].opacity == 1.0f);
    CHECK(history.undoCount() == steps + 1);
    CHECK(history.undo(comp, 1000));
    CHECK(comp.layers[0].opacity == 0.0f && near(comp.layers[1].fx[1].params[0], 0.8f));
    CHECK(history.redo(comp, 1000));
    CHECK(comp.layers[0].opacity == 1.0f && near(comp.layers[1].fx[1].params[0], 0.1f));
    history.undo(comp, 1000);
    history.undo(comp, 1000);
    CHECK(history.undo(comp, 1000) && comp.looks.empty());
    CHECK(history.redo(comp, 1000) && comp.looks.list.size() == 1 && comp.looks.list[0].id == id);
}

}

int main() {
    testTravel();
    testBeats();
    testHandWins();
    testChangedShow();
    testMovedLayers();
    testShares();
    testDeckSwitch();
    testMovedDeck();
    testBlend();
    testStoreAndFile();
    testUndo();
    return testing::finish();
}
