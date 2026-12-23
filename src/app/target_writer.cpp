#include "app/target_writer.hpp"

#include "render/engine.hpp"

namespace nvj {

void writeTargetAnimations(Engine& engine, ControlRouter& router, int selectedLayer) {
    const auto& targets = controlTargets();
    for (const TargetAnimation& item : engine.comp.animations) {
        if (!item.anim.active()) {
            continue;
        }
        const int index = controlTargetIndex(item.target);
        if (index < 0 || targets[static_cast<size_t>(index)].kind == ControlKind::Trigger) {
            continue;
        }
        const int layer = targets[static_cast<size_t>(index)].layer;
        const int resolved = layer == kSelectedLayerTarget ? selectedLayer : layer;
        AnimInput input = engine.targetAnimInput(item.anim, resolved);
        input.seed = animationSeed(item.target);
        router.set(index, evaluateAnimation(item.anim, input), false);
    }
}

}
