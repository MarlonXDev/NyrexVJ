#include "render/engine.hpp"

#include "core/at_exit.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nvj {

namespace {

constexpr int kPreparedWidth = 480;
constexpr unsigned long long kPreparedIdleFrames = 120;
constexpr double kTakeWaitSeconds = 0.25;
constexpr double kPreparedPause = 0.030;
constexpr double kPreparedPauseUnderLoad = 0.125;
constexpr double kPreparedLoadShare = 0.85;

int cellInColumn(const Layer& layer, int column) {
    return column >= 0 && column < kColumnCount ? layer.cells[static_cast<size_t>(column)] : -1;
}

int evenSize(double value) {
    return std::max(2, static_cast<int>(std::lround(value * 0.5)) * 2);
}

void carryClip(const Layer& from, Layer& to, int column) {
    const size_t c = static_cast<size_t>(column);
    to.setCell(c, from.cells[c]);
    to.playback[c] = from.playback[c];
    to.transport[c] = from.transport[c];
    to.clipTransform[c] = from.clipTransform[c];
    to.clipFx[c] = from.clipFx[c];
    to.clipOpacity[c] = from.clipOpacity[c];
    to.activeColumn = column;
}

}

bool Engine::prepareDeck(int index) {
    if (deckView_.on()) {
        return false;
    }
    if (index < 0) {
        endPreparing();
        return true;
    }
    if (!deckCanBeViewed(comp, index)) {
        return false;
    }
    if (prepared_.deck != index) {
        endPreparing();
        prepared_.deck = index;
        prepared_.clocks.fill(0.0);
        prepared_.startBeats.fill(beat_);
        prepared_.shownCell.fill(-1);
        prepared_.lastTime = time_;
    }
    return true;
}

void Engine::endPreparing() {
    if (prepared_.deck >= 0 && !deckView_.on()) {
        std::array<Layer, kLayerCount>& layers = prepared_.deck == comp.activeDeck ? comp.layers : comp.decks[static_cast<size_t>(prepared_.deck)].layers;
        for (Layer& layer : layers) {
            layer.activeColumn = cellInColumn(layer, layer.activeColumn) >= 0 ? layer.activeColumn : -1;
        }
    }
    prepared_.deck = -1;
    prepared_.taking = false;
    prepared_.drawn = false;
    prepared_.playing = false;
    prepared_.mediaReady = false;
    prepared_.drawnAt = -1.0;
}

bool Engine::enterPreparedDeck() {
    return openDeckView(comp, prepared_.deck, deckView_);
}

void Engine::leavePreparedDeck() {
    closeDeckView(comp, deckView_);
}

bool Engine::layerKeptFromAir(int layer) const {
    return std::any_of(deckView_.guarded.begin(), deckView_.guarded.end(), [layer](const auto& item) { return item.first == layer; });
}

bool Engine::clipOnAir(int clip) const {
    if (!deckView_.on()) {
        return clipOnScreen(clip);
    }
    const auto plays = [clip](const Layer& layer) { return cellInColumn(layer, layer.activeColumn) == clip; };
    const auto playing = [&plays](const std::array<Layer, kLayerCount>& layers) { return std::any_of(layers.begin(), layers.end(), plays); };
    const auto kept = [&](const KeptLayer& item) {
        const std::array<Layer, kLayerCount>& home = item.home == comp.activeDeck ? comp.layers : std::as_const(comp.decks)[static_cast<size_t>(item.home)].layers;
        return plays(home[static_cast<size_t>(item.layer)]);
    };
    return playing(std::as_const(comp.decks)[static_cast<size_t>(deckView_.air)].layers) || std::any_of(deckView_.kept.begin(), deckView_.kept.end(), kept) || (transition_.active && playing(outLayers_));
}

void Engine::cuePreparedClip(int layer, int column) {
    if (layerKeptFromAir(layer)) {
        return;
    }
    Layer& target = comp.layers[static_cast<size_t>(layer)];
    if (target.locked && (target.activeColumn >= 0 ? target.activeColumn != column : cellInColumn(target, column) < 0)) {
        return;
    }
    target.activeColumn = cellInColumn(target, column) >= 0 ? column : -1;
    prepared_.shownCell[static_cast<size_t>(layer)] = -1;
}

void Engine::cuePreparedColumn(int column) {
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        const bool groupIgnores = layer.group > 0 && layer.group <= kGroupCount && comp.groups[static_cast<size_t>(layer.group - 1)].ignoreColumn;
        if (cellInColumn(layer, column) >= 0 && !layer.transport[static_cast<size_t>(column)].ignoreColumn && !layer.ignoreColumn && !groupIgnores) {
            cuePreparedClip(l, column);
        }
    }
}

bool Engine::takePreparedDeck() {
    if (deckView_.on() || prepared_.deck < 0 || !deckCanBeViewed(comp, prepared_.deck)) {
        return false;
    }
    if (exactLaunch_ || quantizer_.grid() != QuantizeGrid::Off) {
        return requestSwitchDeck(prepared_.deck);
    }
    prepared_.taking = true;
    prepared_.mediaReady = prepared_.mediaReady && !prepared_.playing;
    prepared_.takeSince = clock_;
    return true;
}

void Engine::servicePreparedDeck() {
    if (prepared_.deck < 0) {
        return;
    }
    if (!deckCanBeViewed(comp, prepared_.deck)) {
        endPreparing();
        return;
    }
    if (prepared_.taking && (prepared_.mediaReady || clock_ - prepared_.takeSince >= kTakeWaitSeconds)) {
        prepared_.taking = false;
        requestSwitchDeck(prepared_.deck);
    }
}

bool Engine::preparedPlayingClip(int clip) const {
    return prepared_.playing && std::any_of(prepared_.layers.begin(), prepared_.layers.end(), [clip](const Layer& layer) { return cellInColumn(layer, layer.activeColumn) == clip; });
}

bool Engine::mediaBusyOnAir(int clip) const {
    const size_t index = static_cast<size_t>(clip);
    return clipOnScreen(clip) || (index < mediaAirFrame_.size() && mediaAirFrame_[index] + 1 >= frameId_);
}

void Engine::drawMediaAsItIs(MediaPlayer& player, float scale, FitMode fit) {
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (player.state() == MediaState::Ready && player.texture() != 0 && player.width() > 0 && player.height() > 0) {
        drawMediaQuad(player, scale, false, fit);
    }
}

bool Engine::ensurePreparedTargets() {
    const double width = static_cast<double>(std::max(out_.width, 1));
    const double height = static_cast<double>(std::max(out_.height, 1));
    const double factor = std::min({kPreparedWidth / width, kPreparedWidth / height, 1.0});
    const int wide = evenSize(width * factor);
    const int high = evenSize(height * factor);
    if (prepared_.out.fbo && prepared_.out.width == wide && prepared_.out.height == high) {
        return true;
    }
    releasePreparedTargets();
    for (RenderTarget* target : {&prepared_.layerA, &prepared_.layerB, &prepared_.compA, &prepared_.compB, &prepared_.out}) {
        if (!makeTarget(*target, wide, high)) {
            releasePreparedTargets();
            return false;
        }
    }
    return true;
}

void Engine::releasePreparedTargets() {
    for (RenderTarget* target : {&prepared_.layerA, &prepared_.layerB, &prepared_.compA, &prepared_.compB, &prepared_.scaledA, &prepared_.scaledB, &prepared_.linearA, &prepared_.linearB, &prepared_.mixA, &prepared_.mixB, &prepared_.groups[0], &prepared_.groups[1], &prepared_.alpha, &prepared_.out}) {
        target->destroy();
    }
    prepared_.mixReady = false;
    prepared_.groupsReady = false;
    prepared_.mixFailed = false;
    prepared_.drawn = false;
}

std::uint64_t Engine::preparedBytes() const {
    std::uint64_t total = 0;
    for (const RenderTarget* target : {&prepared_.layerA, &prepared_.layerB, &prepared_.compA, &prepared_.compB, &prepared_.linearA, &prepared_.linearB, &prepared_.mixA, &prepared_.mixB, &prepared_.groups[0], &prepared_.groups[1], &prepared_.alpha, &prepared_.out}) {
        total += static_cast<std::uint64_t>(target->bytes());
    }
    return total;
}

void Engine::swapPreparedTargets() {
    std::swap(layerA_, prepared_.layerA);
    std::swap(layerB_, prepared_.layerB);
    std::swap(compA_, prepared_.compA);
    std::swap(compB_, prepared_.compB);
    std::swap(layerLoA_, prepared_.scaledA);
    std::swap(layerLoB_, prepared_.scaledB);
    std::swap(linA_, prepared_.linearA);
    std::swap(linB_, prepared_.linearB);
    std::swap(mixA_, prepared_.mixA);
    std::swap(mixB_, prepared_.mixB);
    std::swap(groupTarget_, prepared_.groups);
    std::swap(alphaScratch_, prepared_.alpha);
    std::swap(out_, prepared_.out);
    std::swap(mixTargetsReady_, prepared_.mixReady);
    std::swap(groupTargetsReady_, prepared_.groupsReady);
    std::swap(mixTargetsFailed_, prepared_.mixFailed);
    std::swap(layerStartBeat_, prepared_.startBeats);
}

void Engine::keepPreparedFeedback() {
    const size_t span = static_cast<size_t>(kChainsPerSet * kMaxEffectSlots);
    const size_t first = static_cast<size_t>(feedbackSet_ ^ 1) * span;
    for (size_t k = first; k < first + span; ++k) {
        feedbackUsed_[k] = feedbackUsed_[k] || feedback_[k].fbo != 0;
    }
}

void Engine::fillPreparedLayers() {
    const DeckData& deck = std::as_const(comp.decks)[static_cast<size_t>(prepared_.deck)];
    for (size_t l = 0; l < prepared_.layers.size(); ++l) {
        const Layer& live = comp.layers[l];
        Layer& shown = prepared_.layers[l];
        if (live.keepOnDeckSwitch) {
            shown = live;
            prepared_.clocks[l] = layerClock_[l];
            prepared_.startBeats[l] = layerStartBeat_[l];
            continue;
        }
        shown = deck.layers[l];
        if (cellInColumn(shown, shown.activeColumn) < 0) {
            shown.activeColumn = shown.triggerFirst ? firstFilledColumn(shown) : -1;
        }
        const int column = live.activeColumn;
        if (cellInColumn(live, column) >= 0 && live.transport[static_cast<size_t>(column)].persistent && (!shown.locked || shown.cells[static_cast<size_t>(column)] == live.cells[static_cast<size_t>(column)])) {
            carryClip(live, shown, column);
            prepared_.clocks[l] = layerClock_[l];
            prepared_.startBeats[l] = layerStartBeat_[l];
            continue;
        }
        const int cell = shown.activeColumn >= 0 ? shown.activeColumn * 100000 + shown.cells[static_cast<size_t>(shown.activeColumn)] : -2;
        if (prepared_.shownCell[l] != cell) {
            prepared_.shownCell[l] = cell;
            prepared_.clocks[l] = 0.0;
            prepared_.startBeats[l] = beat_;
        }
    }
}

void Engine::renderPreparedDeck() {
    const bool wanted = std::exchange(prepared_.wanted, false) && prepared_.deck >= 0 && !offline_;
    prepared_.playing = false;
    if (wanted) {
        prepared_.wantedFrame = frameId_;
    } else {
        if (prepared_.out.fbo && frameId_ - prepared_.wantedFrame > kPreparedIdleFrames) {
            releasePreparedTargets();
        }
        return;
    }
    if (transition_.active || prepared_.taking || quantizer_.pendingDeck() == prepared_.deck || !deckCanBeViewed(comp, prepared_.deck)) {
        prepared_.lastTime = time_;
        return;
    }
    prepared_.playing = true;
    const double pause = gpuMs_ > qualityBudgetMs_ * kPreparedLoadShare ? kPreparedPauseUnderLoad : kPreparedPause;
    if (prepared_.drawn && clock_ - prepared_.drawnAt < pause) {
        keepPreparedFeedback();
        return;
    }
    if (!ensurePreparedTargets()) {
        prepared_.playing = false;
        return;
    }
    prepared_.drawnAt = clock_;
    const double step = std::clamp(time_ - prepared_.lastTime, 0.0, 0.25);
    prepared_.lastTime = time_;
    fillPreparedLayers();
    const DeckData& deck = std::as_const(comp.decks)[static_cast<size_t>(prepared_.deck)];
    float level = 1.0f;
    ColorGrade grade;
    computeEffectiveFor(prepared_.layers, deck.groups, deck.master, prepared_.effective, level, grade);
    const double rate = std::fabs(static_cast<double>(globalClipRate(comp)));
    for (size_t l = 0; l < prepared_.layers.size(); ++l) {
        prepared_.clocks[l] += comp.layers[l].keepOnDeckSwitch ? 0.0 : step * static_cast<double>(prepared_.effective[l].speed) * rate;
    }

    const bool wasBlack = std::exchange(blackout, false);
    const bool wasHeld = std::exchange(holdOutput, false);
    const bool busWanted = std::exchange(busCaptureWanted_, false);
    const bool mixSeen = mixActiveSeen_;
    const bool linearFailed = linearFailed_;
    const IdleRelease mixIdle = mixIdle_;
    const int worlds = worldLayers_;
    swapPreparedTargets();
    preparedPass_ = true;
    sparePlayers_ = true;
    lineUpPass_ = &lineUpPrepared_;
    const AtExit back([&]() {
        lineUpPass_ = &lineUpAir_;
        sparePlayers_ = false;
        preparedPass_ = false;
        swapPreparedTargets();
        worldLayers_ = worlds;
        mixIdle_ = mixIdle;
        linearFailed_ = linearFailed;
        mixActiveSeen_ = mixSeen;
        busCaptureWanted_ = busWanted;
        holdOutput = wasHeld;
        blackout = wasBlack;
    });
    RenderTarget* result = renderDeck(prepared_.layers, deck.groups, deck.master, prepared_.effective, prepared_.clocks, feedbackSet_ ^ 1, false);
    finalPass(*result, grade, 1.0f, out_);
    prepared_.drawn = true;
}

}
