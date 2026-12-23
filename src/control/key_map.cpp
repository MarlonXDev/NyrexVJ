#include "control/key_map.hpp"

#include <algorithm>

namespace nvj {

void KeyMapper::apply(const std::vector<KeyBinding>& bindings, const std::vector<KeyEvent>& events, ControlRouter& router) {
    const size_t count = bindings.size();
    if (latched_.size() != count * 2) {
        latched_.assign(count * 2, false);
    }
    const auto& targets = controlTargets();
    for (size_t i = 0; i < count && i < events.size(); ++i) {
        const KeyBinding& binding = bindings[i];
        const KeyEvent& event = events[i];
        const size_t down = count + i;
        const bool released = latched_[down] && event.released && !event.pressed;
        latched_[down] = event.pressed || (latched_[down] && !event.released);
        const int target = controlTargetIndex(binding.target);
        if (target < 0) {
            continue;
        }
        const ControlKind kind = targets[static_cast<size_t>(target)].kind;
        if (binding.mode <= KeyMode::Hold && controlFollowsKey(targets[static_cast<size_t>(target)])) {
            if (event.pressed || released) {
                router.set(target, event.pressed ? 1.0f : 0.0f, false);
            }
            continue;
        }
        switch (binding.mode) {
        case KeyMode::Press:
            if (event.pressed) {
                if (kind == ControlKind::Toggle) {
                    router.toggle(target);
                } else {
                    router.set(target, binding.high, false);
                }
            }
            break;
        case KeyMode::Toggle:
            if (event.pressed) {
                if (kind == ControlKind::Toggle) {
                    router.toggle(target);
                } else {
                    const bool on = !latched_[i];
                    latched_[i] = on;
                    router.set(target, on ? binding.high : binding.low, false);
                }
            }
            break;
        case KeyMode::Hold:
            if (event.pressed) {
                router.set(target, binding.high, false);
            } else if (released) {
                router.set(target, binding.low, false);
            }
            break;
        case KeyMode::Value:
            if (event.pressed) {
                router.set(target, binding.value, false);
            }
            break;
        case KeyMode::MouseX:
        case KeyMode::MouseY:
            if (event.held && kind == ControlKind::Continuous) {
                const float axis = std::clamp(binding.mode == KeyMode::MouseX ? event.axisX : event.axisY, 0.0f, 1.0f);
                router.set(target, binding.low + (binding.high - binding.low) * axis, false);
            }
            break;
        }
    }
}

}
