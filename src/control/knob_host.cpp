#include "control/knob_host.hpp"

namespace nvj {

bool knobTargetUsable(const std::string& target) {
    const int index = controlTargetIndex(target);
    if (index < 0) {
        return false;
    }
    const ControlTarget& entry = controlTargets()[static_cast<size_t>(index)];
    return entry.kind != ControlKind::Trigger && entry.item != ControlItem::Bpm;
}

bool ControlKnobHost::usable(const std::string& target, bool& toggle) const {
    const int index = controlTargetIndex(target);
    if (index < 0) {
        return false;
    }
    const ControlTarget& entry = controlTargets()[static_cast<size_t>(index)];
    if (entry.kind == ControlKind::Trigger || entry.item == ControlItem::Bpm) {
        return false;
    }
    toggle = entry.kind == ControlKind::Toggle;
    return true;
}

bool ControlKnobHost::read(const std::string& target, float& value) const {
    const int index = controlTargetIndex(target);
    if (index < 0) {
        return false;
    }
    value = control_.router().value(index);
    return true;
}

bool ControlKnobHost::write(const std::string& target, float value) {
    const int index = controlTargetIndex(target);
    if (index < 0) {
        return false;
    }
    const WriteScope scope(control_, WriteSource::Script);
    return control_.setTarget(index, value);
}

bool ControlKnobHost::heldElsewhere(const std::string& target) const {
    return held_ && held_(target);
}

float ControlKnobHost::source(int band) const {
    return source_ ? source_(band) : 0.0f;
}

}
