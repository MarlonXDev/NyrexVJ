#include "check.hpp"
#include "core/composition.hpp"
#include "core/edit_clipboard.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cmath>
#include <string>

namespace {

using nvj::editclip::Kind;

int firstClip() {
    return 0;
}

void testCellRoundTrip() {
    nvj::Layer source;
    source.setCell(3, firstClip());
    source.playback[3].speed = 1.5f;
    source.transport[3].ignoreColumn = true;
    source.playback[3].syncBeats = 2.0f;
    source.clipTransform[3].scaleX = 1.25f;
    const std::string text = nvj::editclip::copyCell(source, 3);
    CHECK(nvj::editclip::kindOf(text) == Kind::Cell);
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(text);
    CHECK(pasted.ok());
    nvj::Layer target;
    target.setCell(0, 2);
    CHECK(nvj::editclip::pasteCell(target, 5, pasted));
    CHECK(target.cells[5] == firstClip());
    CHECK(target.playback[5] == source.playback[3]);
    CHECK(target.transport[5] == source.transport[3]);
    CHECK(target.clipTransform[5] == source.clipTransform[3]);
    CHECK(target.cells[0] == 2);
    CHECK(target.cells[3] == -1);
}

void testEmptyCellCannotBePasted() {
    nvj::Layer source;
    const std::string text = nvj::editclip::copyCell(source, 1);
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(text);
    CHECK(!pasted.ok());
    nvj::Layer target;
    target.setCell(2, 4);
    CHECK(!nvj::editclip::pasteCell(target, 2, pasted));
    CHECK(target.cells[2] == 4);
}

void testEffectRoundTrip() {
    nvj::EffectSlot slot;
    const int effect = nvj::effectLibrary().size() > 3 ? 3 : 0;
    nvj::setEffect(slot, effect);
    slot.params[1] = 0.8f;
    slot.enabled = false;
    slot.reactBand = nvj::BandBass;
    slot.reactAmount = 0.9f;
    slot.opacity = 0.6f;
    slot.blend = nvj::BlendScreen;
    const std::string text = nvj::editclip::copyEffect(slot);
    CHECK(nvj::editclip::kindOf(text) == Kind::Effect);
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(text);
    CHECK(pasted.ok());
    nvj::EffectSlot target;
    CHECK(nvj::editclip::pasteEffect(target, pasted));
    CHECK(target.effect == slot.effect);
    CHECK(target.params == slot.params);
    CHECK(target.enabled == false);
    CHECK(target.reactBand == nvj::BandBass);
    CHECK(target.reactAmount == 0.9f);
    CHECK(std::fabs(target.opacity - 0.6f) < 1e-5f);
    CHECK(target.blend == nvj::BlendScreen);
}

void testLayerRoundTrip() {
    nvj::Layer source;
    source.setCell(0, firstClip());
    source.setCell(4, 1);
    source.opacity = 0.4f;
    source.blend = 2;
    source.speed = 2.0f;
    source.activeColumn = 4;
    nvj::setEffect(source.fx[2], 1);
    source.fx[2].params[0] = 0.1f;
    const std::string text = nvj::editclip::copyLayer(source);
    CHECK(nvj::editclip::kindOf(text) == Kind::Layer);
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(text);
    CHECK(pasted.ok());
    nvj::Layer target;
    target.setCell(7, 3);
    target.activeColumn = 7;
    CHECK(nvj::editclip::pasteLayer(target, pasted));
    CHECK(target.cells[0] == firstClip() && target.cells[4] == 1);
    CHECK(target.cells[7] == -1);
    CHECK(target.opacity == 0.4f && target.blend == 2 && target.speed == 2.0f);
    CHECK(target.fx[2] == source.fx[2]);
    CHECK(target.activeColumn == -1);
}

void testLiveColumnStaysWhenStillFilled() {
    nvj::Layer source;
    source.setCell(2, 0);
    source.setCell(3, 1);
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(nvj::editclip::copyLayer(source));
    nvj::Layer target;
    target.setCell(3, 5);
    target.activeColumn = 3;
    CHECK(nvj::editclip::pasteLayer(target, pasted));
    CHECK(target.activeColumn == 3);
}

void testCopyDoesNotCarryLiveColumn() {
    nvj::Layer source;
    source.setCell(1, 0);
    source.activeColumn = 1;
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(nvj::editclip::copyLayer(source));
    CHECK(pasted.ok());
    CHECK(pasted.layer.activeColumn == -1);
}

void testGarbageIsRejected() {
    CHECK(nvj::editclip::kindOf("") == Kind::None);
    CHECK(!nvj::editclip::parse("").ok());
    CHECK(!nvj::editclip::parse("hello world").ok());
    CHECK(!nvj::editclip::parse("[1,2,3]").ok());
    CHECK(!nvj::editclip::parse("{\"kind\":\"layer\"}").ok());
    CHECK(!nvj::editclip::parse("{\"nyrexvj-clipboard\":1,\"kind\":\"banana\"}").ok());
    CHECK(!nvj::editclip::parse("{\"nyrexvj-clipboard\":1,\"kind\":\"layer\"}").ok());
    CHECK(!nvj::editclip::parse("{\"nyrexvj-clipboard\":1,\"kind\":\"effect\",\"effect\":5}").ok());
    CHECK(!nvj::editclip::parse("{\"nyrexvj-clipboard\":0,\"kind\":\"layer\",\"layer\":{}}").ok());
    const nvj::editclip::Pasted newer = nvj::editclip::parse("{\"nyrexvj-clipboard\":2,\"kind\":\"layer\",\"layer\":{}}");
    CHECK(!newer.ok() && !newer.error.empty());
    const std::string huge(nvj::editclip::kMaxBytes + 1, 'x');
    CHECK(!nvj::editclip::parse(huge).ok());
    nvj::Layer layer;
    layer.opacity = 0.5f;
    CHECK(!nvj::editclip::pasteLayer(layer, nvj::editclip::parse("nope")));
    CHECK(layer.opacity == 0.5f);
}

void testWrongKindIsNotPasted() {
    nvj::Layer layer;
    layer.setCell(0, 1);
    const nvj::editclip::Pasted effect = nvj::editclip::parse(nvj::editclip::copyEffect(nvj::EffectSlot{}));
    CHECK(!effect.ok());
    const nvj::editclip::Pasted cell = nvj::editclip::parse(nvj::editclip::copyCell(layer, 0));
    CHECK(cell.ok());
    nvj::Layer target;
    CHECK(!nvj::editclip::pasteLayer(target, cell));
    nvj::EffectSlot slot;
    CHECK(!nvj::editclip::pasteEffect(slot, cell));
    const nvj::editclip::Pasted whole = nvj::editclip::parse(nvj::editclip::copyLayer(layer));
    CHECK(!nvj::editclip::pasteCell(target, 0, whole));
}

void testUnknownClipsAreClearedAndNothingIsCreated() {
    const size_t library = nvj::clipLibrary().size();
    const std::string text =
        "{\"nyrexvj-clipboard\":1,\"kind\":\"layer\",\"layer\":{\"cells\":[null,\"No Such Clip In This Project\",\"Another Missing One\"],\"opacity\":0.3}}";
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(text);
    CHECK(pasted.ok());
    CHECK(pasted.warnings.size() == 2);
    CHECK(pasted.layer.cells[1] == -1 && pasted.layer.cells[2] == -1);
    CHECK(pasted.layer.opacity == 0.3f);
    CHECK(nvj::clipLibrary().size() == library);
    const std::string cell = "{\"nyrexvj-clipboard\":1,\"kind\":\"cell\",\"layer\":{\"cells\":[\"No Such Clip In This Project\"]}}";
    const nvj::editclip::Pasted single = nvj::editclip::parse(cell);
    CHECK(!single.ok());
    CHECK(nvj::clipLibrary().size() == library);
}

void testUnknownEffectIsRejected() {
    const std::string text = "{\"nyrexvj-clipboard\":1,\"kind\":\"effect\",\"effect\":{\"effect\":\"Not An Effect\"}}";
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(text);
    CHECK(!pasted.ok());
    CHECK(!pasted.warnings.empty());
}

void testValuesAreClamped() {
    nvj::EffectSlot slot;
    nvj::setEffect(slot, 1);
    std::string text = nvj::editclip::copyEffect(slot);
    nlohmann::json doc = nlohmann::json::parse(text);
    doc["effect"]["params"] = nlohmann::json::array({9.0, -3.0, 0.25, "x"});
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(doc.dump());
    CHECK(pasted.ok());
    CHECK(pasted.effect.params[0] == 1.0f && pasted.effect.params[1] == 0.0f && pasted.effect.params[2] == 0.25f);
    nlohmann::json layerDoc = nlohmann::json::parse(nvj::editclip::copyLayer(nvj::Layer{}));
    layerDoc["layer"]["opacity"] = 40.0;
    layerDoc["layer"]["speed"] = -2.0;
    const nvj::editclip::Pasted layer = nvj::editclip::parse(layerDoc.dump());
    CHECK(layer.ok());
    CHECK(layer.layer.opacity == 1.0f && layer.layer.speed == 0.1f);
}

void testCopyChangesNothing() {
    nvj::Layer layer;
    layer.setCell(0, 1);
    layer.fx[0].params[0] = 0.2f;
    const nvj::Layer before = layer;
    const size_t library = nvj::clipLibrary().size();
    (void)nvj::editclip::copyLayer(layer);
    (void)nvj::editclip::copyCell(layer, 0);
    (void)nvj::editclip::copyEffect(layer.fx[0]);
    CHECK(layer == before);
    CHECK(nvj::clipLibrary().size() == library);
}

}

void testChainRoundTripKeepsAnimations() {
    nvj::EffectChain chain{};
    const int effect = nvj::effectLibrary().size() > 3 ? 3 : 0;
    nvj::setEffect(chain[0], effect);
    nvj::setEffect(chain[2], 0);
    chain[0].params[2] = 0.7f;
    chain[0].label = "Glow";
    chain[0].color = 3;
    chain[0].animations[1].source = nvj::AnimBeats;
    chain[0].animations[1].low = 0.2f;
    chain[0].animations[1].high = 0.9f;
    chain[0].animations[1].beats = 8.0f;
    chain[0].animations[1].phaseLock = true;
    const std::string text = nvj::editclip::copyChain(chain);
    CHECK(nvj::editclip::kindOf(text) == Kind::Chain);
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(text);
    CHECK(pasted.ok());
    nvj::EffectChain target{};
    CHECK(nvj::editclip::pasteChain(target, pasted));
    CHECK(target[0].effect == effect && target[2].effect == 0 && target[1].effect < 0);
    CHECK(std::fabs(target[0].params[2] - 0.7f) < 1e-5f);
    CHECK(target[0].label == "Glow" && target[0].color == 3);
    CHECK(target[0].animations[1].source == nvj::AnimBeats);
    CHECK(std::fabs(target[0].animations[1].high - 0.9f) < 1e-5f);
    CHECK(target[0].animations[1].beats == 8.0f && target[0].animations[1].phaseLock);

    nvj::EffectChain partly{};
    nvj::setEffect(partly[0], 1);
    nvj::setEffect(partly[1], 1);
    CHECK(nvj::editclip::appendChain(partly, pasted) == 2);
    CHECK(partly[0].effect == 1 && partly[2].effect == effect && partly[3].effect == 0);
    CHECK(nvj::editclip::appendChain(partly, pasted) == 2 && partly.size() == 6);

    nvj::Layer layer;
    layer.fx = chain;
    const nvj::editclip::Pasted fromLayer = nvj::editclip::parse(nvj::editclip::copyLayer(layer));
    nvj::EffectChain master{};
    CHECK(nvj::editclip::pasteChain(master, fromLayer) && master[0].animations[1].source == nvj::AnimBeats);
    const nvj::editclip::Pasted cell = nvj::editclip::parse(nvj::editclip::copyCell(layer, 0));
    CHECK(!nvj::editclip::pasteChain(master, cell));
    {
        std::string many = "{\"nyrexvj-clipboard\":1,\"kind\":\"chain\",\"chain\":[";
        for (int i = 0; i < 33; ++i) {
            many += i == 0 ? "{}" : ",{}";
        }
        many += "]}";
        CHECK(!nvj::editclip::parse(many).ok());
        CHECK(nvj::editclip::parse("{\"nyrexvj-clipboard\":1,\"kind\":\"chain\",\"chain\":[{},{},{},{},{}]}").ok());
    }
}

void testCellsRoundTripIntoAnotherDeck() {
    nvj::Composition comp;
    nvj::Layer& upper = comp.layers[2];
    nvj::Layer& lower = comp.layers[1];
    upper.setCell(1, 0);
    upper.playback[1].speed = 1.5f;
    upper.notes[1] = "Intro";
    const std::string clipName = nvj::clipLibrary()[0].name;
    upper.labels.set(1, "Own name", clipName);
    CHECK(upper.clipFx[1].grow());
    nvj::setEffect(upper.clipFx[1][0], 1);
    lower.setCell(3, 1);
    lower.cellColors[3] = 5;
    const std::string text = nvj::editclip::copyCells(comp.layers, {{2, 1}, {2, 2}, {1, 3}});
    CHECK(nvj::editclip::kindOf(text) == Kind::Cells);
    const nvj::editclip::Pasted pasted = nvj::editclip::parse(text);
    CHECK(pasted.ok() && pasted.cells.size() == 2);

    comp.deckUsed[1] = true;
    CHECK(nvj::selectDeck(comp, 1));
    CHECK(comp.layers[2].cells[1] < 0);
    nvj::editclip::PasteResult result = nvj::editclip::pasteCells(comp, 3, 4, pasted);
    CHECK(result.placed == 2 && result.locked == 0 && result.outside == 0);
    CHECK(comp.layers[3].cells[4] == 0 && comp.layers[2].cells[6] == 1);
    CHECK(comp.layers[3].playback[4].speed == 1.5f && comp.layers[3].notes[4] == "Intro");
    CHECK(comp.layers[3].labelFor(4, clipName) == "Own name" && comp.layers[3].clipFx[4].size() == 1 && comp.layers[3].clipFx[4][0].effect == 1);
    CHECK(comp.layers[2].cellColors[6] == 5);

    nvj::setCellLocked(comp.layers[3], 4, true);
    result = nvj::editclip::pasteCells(comp, 3, 4, pasted);
    CHECK(result.placed == 1 && result.locked == 1);
    result = nvj::editclip::pasteCells(comp, 3, nvj::kColumnCount - 1, pasted);
    CHECK(result.placed == 1 && result.outside == 1);
    result = nvj::editclip::pasteCells(comp, 0, 0, pasted);
    CHECK(result.placed == 2 && comp.layers[1].cells[0] == 0 && comp.layers[0].cells[2] == 1);
    CHECK(nvj::editclip::pasteCells(comp, -1, 0, pasted).placed == 0);

    CHECK(nvj::editclip::copyCells(comp.layers, {{9, 9}, {40, 2}, {0, -3}}).empty());
    nvj::Layer single;
    CHECK(!nvj::editclip::pasteCell(single, 0, pasted));
    nlohmann::json doc = nlohmann::json::parse(text);
    doc["cells"][0]["down"] = "x";
    CHECK(nvj::editclip::parse(doc.dump()).cells.size() == 1);
    doc["cells"][1]["right"] = 4000;
    CHECK(!nvj::editclip::parse(doc.dump()).ok());
    CHECK(!nvj::editclip::parse("{\"nyrexvj-clipboard\":1,\"kind\":\"cells\",\"cells\":7}").ok());
    CHECK(!nvj::editclip::parse("{\"nyrexvj-clipboard\":1,\"kind\":\"cells\",\"cells\":[]}").ok());
}

int main() {
    testCellsRoundTripIntoAnotherDeck();
    testCellRoundTrip();
    testEmptyCellCannotBePasted();
    testEffectRoundTrip();
    testLayerRoundTrip();
    testLiveColumnStaysWhenStillFilled();
    testCopyDoesNotCarryLiveColumn();
    testGarbageIsRejected();
    testWrongKindIsNotPasted();
    testUnknownClipsAreClearedAndNothingIsCreated();
    testUnknownEffectIsRejected();
    testValuesAreClamped();
    testCopyChangesNothing();
    testChainRoundTripKeepsAnimations();
    return testing::finish();
}
