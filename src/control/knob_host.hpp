#pragma once

#include "control/control_system.hpp"
#include "core/knob_runner.hpp"

#include <functional>

namespace nvj {

class ControlKnobHost final : public KnobHost {
public:
    using SourceFn = std::function<float(int)>;
    using HeldFn = std::function<bool(const std::string&)>;

    ControlKnobHost(ControlSystem& control, SourceFn source, HeldFn held) : control_(control), source_(std::move(source)), held_(std::move(held)) {}

    bool usable(const std::string& target, bool& toggle) const override;
    bool read(const std::string& target, float& value) const override;
    bool write(const std::string& target, float value) override;
    bool heldElsewhere(const std::string& target) const override;
    float source(int band) const override;

private:
    ControlSystem& control_;
    SourceFn source_;
    HeldFn held_;
};

bool knobTargetUsable(const std::string& target);

}
