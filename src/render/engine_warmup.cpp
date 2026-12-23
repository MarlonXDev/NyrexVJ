#include "render/engine.hpp"

#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/program_builder.hpp"
#include "render/transition_library.hpp"

#include <algorithm>

namespace nvj {

namespace {

constexpr std::uint64_t kColdScanInterval = 8;
constexpr int kThumbnailsAhead = 4;

}

void Engine::setAsyncPrograms(bool on) {
    if (on && !asyncPrograms_) {
        programs::limitCompilerThreads();
    }
    asyncPrograms_ = on;
}

bool Engine::programsPrepared(ProgramKind kind, const std::string& name, const std::function<void(std::vector<std::pair<std::string, std::string>>&)>& sources) {
    if (!asyncPrograms_ || offline_) {
        return true;
    }
    const std::pair<ProgramKind, std::string> id{kind, name};
    const auto found = preparing_.find(id);
    if (found == preparing_.end()) {
        std::vector<std::pair<std::string, std::string>> texts;
        sources(texts);
        std::vector<std::uint64_t>& keys = preparing_[id];
        for (const auto& text : texts) {
            keys.push_back(programs::prepare(text.first, text.second));
        }
        return keys.empty();
    }
    bool done = true;
    for (const std::uint64_t key : found->second) {
        done = programs::ready(key) && done;
    }
    return done;
}

void Engine::forgetPrepared(ProgramKind kind, const std::string& name) {
    preparing_.erase({kind, name});
}

bool Engine::clipPrepared(size_t index) {
    const ClipDef& def = clipLibrary()[index];
    if (!def.error.empty()) {
        return true;
    }
    return programsPrepared(ProgramKind::Clip, std::to_string(index), [&def](std::vector<std::pair<std::string, std::string>>& texts) {
        if (def.isAdvancedShader()) {
            for (int p = 0; p < static_cast<int>(def.plan->passes.size()); ++p) {
                texts.emplace_back(clipVertexSource(), planPassFragmentSource(*def.plan, def.shadertoy, p));
            }
        } else {
            texts.emplace_back(clipVertexSource(), clipFragmentSource(def));
        }
    });
}

bool Engine::effectPrepared(size_t index) {
    const EffectDef& def = effectLibrary()[index];
    if (!def.error.empty()) {
        return true;
    }
    return programsPrepared(ProgramKind::Effect, std::to_string(index), [&def, index, this](std::vector<std::pair<std::string, std::string>>& texts) {
        const bool builtInPlan = def.plan && !def.isIsf && !def.isGraph && !def.isPlugin;
        if (def.isIsf || (def.isGraph && def.plan) || builtInPlan) {
            for (int p = 0; def.plan && p < static_cast<int>(def.plan->passes.size()); ++p) {
                texts.emplace_back(clipVertexSource(), planPassFragmentSource(*def.plan, builtInPlan, p));
            }
        } else {
            texts.emplace_back(clipVertexSource(), effectFragmentSource(static_cast<int>(index), feedbackRateIndependent_));
        }
    });
}

bool Engine::transitionPrepared(const std::string& name) {
    const int index = customTransitionIndex(name);
    if (index < 0 || !transitionLibrary()[static_cast<size_t>(index)].usable()) {
        return true;
    }
    const TransitionDef& def = transitionLibrary()[static_cast<size_t>(index)];
    return programsPrepared(ProgramKind::Transition, name, [&def](std::vector<std::pair<std::string, std::string>>& texts) {
        for (int p = 0; p < static_cast<int>(def.plan->passes.size()); ++p) {
            texts.emplace_back(clipVertexSource(), planPassFragmentSource(*def.plan, def.shadertoy, p));
        }
    });
}

bool Engine::mixerPrepared(const std::string& name, const std::string& body) {
    return programsPrepared(ProgramKind::Mixer, name, [&body](std::vector<std::pair<std::string, std::string>>& texts) { texts.emplace_back(clipVertexSource(), assembleMixerSource(body)); });
}

int Engine::nextColdEffect() const {
    int cold = -1;
    const auto look = [&](const EffectChain& chain) {
        for (const EffectSlot& slot : chain) {
            if (cold >= 0) {
                return;
            }
            if (slot.effect < 0 || static_cast<size_t>(slot.effect) >= effects_.size() || (effects_[static_cast<size_t>(slot.effect)].tried && !effects_[static_cast<size_t>(slot.effect)].stale)) {
                continue;
            }
            const EffectDef& def = effectLibrary()[static_cast<size_t>(slot.effect)];
            if (def.transformKind == 0 && def.error.empty()) {
                cold = slot.effect;
            }
        }
    };
    const auto lookAt = [&](const auto& layers, const auto& groups, const Master& master) {
        for (const Layer& layer : layers) {
            look(layer.fx);
        }
        for (const LayerGroup& group : groups) {
            look(group.fx);
        }
        look(master.fx);
    };
    lookAt(comp.layers, comp.groups, comp.master);
    for (size_t d = 0; d < comp.decks.size() && cold < 0; ++d) {
        if (comp.deckUsed[d]) {
            lookAt(comp.decks[d].layers, comp.decks[d].groups, comp.decks[d].master);
        }
    }
    return cold;
}

void Engine::warmPrograms() {
    programs::advance();
    if (!asyncPrograms_ || offline_) {
        return;
    }
    if (warmEffect_ >= 0) {
        if (static_cast<size_t>(warmEffect_) >= effects_.size() || ensureEffect(static_cast<size_t>(warmEffect_)) || effects_[static_cast<size_t>(warmEffect_)].tried) {
            warmEffect_ = -1;
        }
        return;
    }
    if (frameId_ % kColdScanInterval != 0) {
        return;
    }
    warmEffect_ = nextColdEffect();
    if (warmEffect_ >= 0 || mixers_.empty()) {
        return;
    }
    for (const Layer& layer : comp.layers) {
        if (!layer.mixer.empty()) {
            readyMixer(layer.mixer);
        }
    }
}

bool Engine::thumbnailPrograms(size_t index) {
    if (!asyncPrograms_ || offline_) {
        return true;
    }
    bool ready = true;
    int ahead = 0;
    for (size_t i = index; i < clips_.size() && ahead < kThumbnailsAhead; ++i) {
        const ClipDef& def = clipLibrary()[i];
        const bool shader = !(i < scenes_.size() && scenes_[i]) && !(i < media_.size() && media_[i]) && !(i < generators_.size() && generators_[i]) && !def.isRoute() && !def.isClipList() && !def.isLive() && def.kind != ClipKind::SpoutSource;
        if (!shader || (clips_[i].tried && !clips_[i].stale)) {
            continue;
        }
        ++ahead;
        const bool done = clipPrepared(i);
        if (i == index) {
            ready = done;
        }
    }
    return ready;
}

}
