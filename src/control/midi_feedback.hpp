#pragma once

#include "control/control_targets.hpp"
#include "control/midi_map.hpp"

#include <map>
#include <vector>

namespace nvj {

constexpr size_t kMaxFeedbackPerUpdate = 64;

struct MidiFeedbackView {
    bool allowContinuous = true;
    int page = 0;
    bool blinkOn = true;
};

class MidiFeedback {
public:
    void reset();
    void compute(const std::vector<MidiBinding>& bindings, const ControlRouter& router, std::vector<MidiMessage>& out, const MidiFeedbackView& view = {});
    void darken(std::vector<MidiMessage>& out);
    size_t tracked() const { return last_.size(); }

private:
    struct Light {
        int data = 0;
        int channel = 0;
        bool lamp = false;
        bool operator==(const Light&) const = default;
    };

    static int keyFor(const MidiBinding& binding);
    static MidiMessage messageFor(int key, const Light& light);

    std::map<int, Light> last_;
};

}
