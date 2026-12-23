#include "render/engine.hpp"

#include "core/render_policy.hpp"

#include <algorithm>
#include <utility>

namespace nvj {

namespace {

constexpr double kJustStartedSeconds = 0.25;

int runningColumn(const std::array<Layer, kLayerCount>& layers, int group) {
    std::array<int, kColumnCount> count{};
    for (const Layer& layer : layers) {
        const int column = layer.activeColumn;
        if (column >= 0 && column < kColumnCount && layer.cells[static_cast<size_t>(column)] >= 0 && !layer.keepOnDeckSwitch && (group < 0 || layer.group == group + 1)) {
            ++count[static_cast<size_t>(column)];
        }
    }
    const auto most = std::max_element(count.begin(), count.end());
    return *most > 0 ? static_cast<int>(most - count.begin()) : -1;
}

int activeClip(const Layer& layer) {
    return layer.activeColumn >= 0 && layer.activeColumn < kColumnCount ? layer.cells[static_cast<size_t>(layer.activeColumn)] : -1;
}

}

void Engine::swapOutTimes() {
    std::swap(layerStartBeat_, outTimes_.startBeats);
    std::swap(triggerCounts_, outTimes_.triggers);
    std::swap(mediaStretch_, outTimes_.stretch);
    std::swap(loadTime_, outTimes_.loadTime);
    std::swap(loadBeat_, outTimes_.loadBeat);
    std::swap(columnTime_, outTimes_.columnTime);
    std::swap(columnBeat_, outTimes_.columnBeat);
}

void Engine::startColumnsWithDeck() {
    columnIndex_ = runningColumn(comp.layers, -1);
    columnTime_ = columnIndex_ >= 0 ? time_ : -1.0;
    columnBeat_ = beat_;
    pilotBag_ = 0;
    for (int g = 0; g < kGroupCount; ++g) {
        groupColumn_[static_cast<size_t>(g)] = runningColumn(comp.layers, g);
        groupTime_[static_cast<size_t>(g)] = time_;
        groupBag_[static_cast<size_t>(g)] = 0;
    }
}

bool Engine::generatorStays(int layer, int clip) const {
    return staying_[static_cast<size_t>(layer)] && clip >= 0 && clipLibrary()[static_cast<size_t>(clip)].isGenerator();
}

void Engine::followStayingLayers() {
    const std::array<double, kLayerCount> clocks = shownClocks();
    for (size_t l = 0; l < staying_.size(); ++l) {
        if (staying_[l] && activeClip(comp.layers[l]) == activeClip(outLayers_[l])) {
            outClocks_[l] = clocks[l];
        }
    }
}

void Engine::restartShaders(bool carryOver) {
    for (int l = 0; l < kLayerCount; ++l) {
        if (carryOver) {
            moveInstances(shaderStates_, l, 0, [](ShaderPassState& state) { state.destroy(); });
            moveInstances(strobes_, l, kStrobeClipKey, [](const strobe::State&) {});
            const bool stays = generatorStays(l, activeClip(outLayers_[static_cast<size_t>(l)]));
            for (const std::unique_ptr<GeneratorPlayer>& generator : generators_) {
                if (generator && !stays) {
                    generator->leaveWithDeck(l);
                }
            }
            continue;
        }
        for (const InstanceRange& range : layerInstances(l)) {
            for (auto it = shaderStates_.lower_bound(range.first); it != shaderStates_.end() && it->first < range.first + range.count; ++it) {
                it->second.restart = true;
            }
        }
    }
}

void Engine::forgetChains() {
    const int first = feedbackSet_ * kChainsPerSet * kMaxEffectSlots;
    const int last = first + kChainsPerSet * kMaxEffectSlots;
    for (int key = first; key < last; ++key) {
        releaseFeedback(feedback_[static_cast<size_t>(key)]);
    }
    for (auto it = shaderStates_.lower_bound(kEffectKeyBase + first); it != shaderStates_.end() && it->first < kEffectKeyBase + last; ++it) {
        it->second.restart = true;
    }
    strobes_.erase(strobes_.lower_bound(first), strobes_.lower_bound(last));
    smoothStates_.erase(smoothStates_.lower_bound(first), smoothStates_.lower_bound(last));
    std::erase_if(chainMusic_, [first, last](const auto& item) { return item.first >= first * kParamCount && item.first < last * kParamCount; });
}

std::vector<Engine::RunningVideo> Engine::runningVideos() const {
    const std::array<double, kLayerCount> clocks = shownClocks();
    std::vector<RunningVideo> running;
    for (int l = 0; l < kLayerCount; ++l) {
        const size_t li = static_cast<size_t>(l);
        const Layer& layer = comp.layers[li];
        const int clip = activeClip(layer);
        if (!isMediaClip(clip) || !media_[static_cast<size_t>(clip)]->controllable() || layer.bypass || !layerVisible(effective_[li].opacity)) {
            continue;
        }
        const RunningVideo item{clip, l, clocks[li], layerStartBeat_[li], layer.playback[static_cast<size_t>(layer.activeColumn)]};
        const auto turn = mediaDrawn_.find(clip);
        const auto known = std::find_if(running.begin(), running.end(), [clip](const RunningVideo& other) { return other.clip == clip; });
        if (known == running.end()) {
            running.push_back(item);
        } else if (turn != mediaDrawn_.end() && turn->second.instance == l) {
            *known = item;
        }
    }
    return running;
}

void Engine::letVideosRunOn(const std::vector<RunningVideo>& running, const std::array<bool, kLayerCount>& settled) {
    for (int l = 0; l < kLayerCount; ++l) {
        const size_t li = static_cast<size_t>(l);
        const Layer& layer = comp.layers[li];
        const int clip = activeClip(layer);
        const auto known = std::find_if(running.begin(), running.end(), [clip](const RunningVideo& item) { return item.clip == clip; });
        if (settled[li]) {
            const auto turn = mediaDrawn_.find(clip);
            if (turn != mediaDrawn_.end() && turn->second.instance == l + kLayerCount) {
                turn->second.instance = l;
            }
            continue;
        }
        if (clip < 0 || known == running.end() || !videoRunsOn(known->playback, layer.playback[static_cast<size_t>(layer.activeColumn)])) {
            continue;
        }
        layerClock_[li] = known->clock;
        layerStartBeat_[li] = known->startBeat;
        if (!comp.layers[static_cast<size_t>(known->layer)].keepOnDeckSwitch) {
            mediaDrawn_[clip].instance = l;
        }
        armAutopilot(l, false);
    }
}

bool Engine::sharesMedia(int clip, int instance, double clock) {
    MediaTurn& turn = mediaDrawn_[clip];
    if (offline_ || !media_[static_cast<size_t>(clip)]->isVideo()) {
        turn = MediaTurn{frameId_, instance, clock};
        return false;
    }
    const MediaTurnStep step = takeMediaTurn(turn, instance, clock, frameId_, std::max(kJustStartedSeconds, 4.0 * static_cast<double>(frameDelta_)));
    if (step == MediaTurnStep::Start) {
        keepStills(clip);
    }
    return step == MediaTurnStep::Share;
}

void Engine::drawMediaAgain(int clip, float scale, FitMode fit) {
    MediaPlayer& player = *media_[static_cast<size_t>(clip)];
    if (player.controllable() && !player.playhead().visible()) {
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }
    drawMediaAsItIs(player, scale, fit);
    const auto twin = loopTwins_.find(clip);
    if (twin != loopTwins_.end() && twin->second.player && twin->second.weight > 0.0f && twin->second.frame + 1 >= frameId_ && twin->second.player->texture() != 0) {
        blendMediaQuad(*twin->second.player, scale, fit, twin->second.weight);
    }
}

void Engine::keepStills(int clip) {
    if (!transition_.active || transition_.frozen || preparedPass_ || sparePlayers_) {
        return;
    }
    for (size_t l = 0; l < outStills_.size(); ++l) {
        const Layer& layer = outLayers_[l];
        OutStill& still = outStills_[l];
        if (activeClip(layer) != clip || still.clip == clip) {
            continue;
        }
        if (still.target.fbo && (still.target.width != out_.width || still.target.height != out_.height)) {
            still.target.destroy();
        }
        if (!still.target.fbo && !makeTarget(still.target, out_.width, out_.height)) {
            still.target.destroy();
            continue;
        }
        still.clip = clip;
        still.target.bind();
        glDisable(GL_BLEND);
        drawMediaAgain(clip, outEffective_[l].scale, layer.clipTransform[static_cast<size_t>(layer.activeColumn)].fit);
    }
}

bool Engine::drawStill(int clip, int instance, const RenderTarget& target) {
    const int layer = instance - kLayerCount;
    if (layer < 0 || layer >= kLayerCount || preparedPass_ || !transition_.active || outStills_[static_cast<size_t>(layer)].clip != clip) {
        return false;
    }
    const RenderTarget& still = outStills_[static_cast<size_t>(layer)].target;
    blitFiltered(still, target, still.width != target.width || still.height != target.height);
    return true;
}

}
