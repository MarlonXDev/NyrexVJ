#pragma once

#include "control/control_targets.hpp"
#include "core/key_binding.hpp"

#include <vector>

namespace nvj {

struct KeyEvent {
    bool pressed = false;
    bool released = false;
    bool held = false;
    float axisX = 0.0f;
    float axisY = 0.0f;
};

class KeyMapper {
public:
    void apply(const std::vector<KeyBinding>& bindings, const std::vector<KeyEvent>& events, ControlRouter& router);
    void reset() { latched_.clear(); }

private:
    std::vector<bool> latched_;
};

}
