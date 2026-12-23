#include "control/midi_feedback.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace nvj {

namespace {

constexpr int kNoteFlag = 0x10000;

enum LightState { LightEmpty = 0, LightLoaded, LightPlaying, LightWaiting };

LightState lightState(const ControlTarget& target, int index, const ControlRouter& router) {
    if (router.waiting(index)) {
        return LightWaiting;
    }
    if (target.item == ControlItem::ClipTrigger && !router.loaded(index)) {
        return LightEmpty;
    }
    return router.lit(index) ? LightPlaying : LightLoaded;
}

int lightColor(const MidiBinding& binding, LightState state, bool blinkOn) {
    switch (state) {
    case LightEmpty:
        return binding.colorEmpty;
    case LightLoaded:
        return binding.colorOff;
    case LightPlaying:
        return binding.colorOn;
    case LightWaiting:
        break;
    }
    if (binding.colorWaiting >= 0) {
        return binding.colorWaiting;
    }
    return blinkOn ? binding.colorOn : binding.colorOff;
}

}

int MidiFeedback::keyFor(const MidiBinding& binding) {
    const int channel = binding.channel > 0 ? binding.channel : 1;
    return (binding.kind == MidiKind::Note ? kNoteFlag : 0) | (channel << 8) | binding.number;
}

MidiMessage MidiFeedback::messageFor(int key, const Light& light) {
    MidiMessage message;
    message.status = ((key & kNoteFlag) != 0 ? 0x90 : 0xB0) | (light.channel - 1);
    message.data1 = key & 0x7F;
    message.data2 = light.data;
    return message;
}

void MidiFeedback::reset() {
    last_.clear();
}

void MidiFeedback::darken(std::vector<MidiMessage>& out) {
    for (auto& [key, light] : last_) {
        if (light.lamp && light.data != 0) {
            light.data = 0;
            out.push_back(messageFor(key, light));
        }
    }
    last_.clear();
}

void MidiFeedback::compute(const std::vector<MidiBinding>& bindings, const ControlRouter& router, std::vector<MidiMessage>& out, const MidiFeedbackView& view) {
    const auto& targets = controlTargets();
    std::set<int> seen;
    size_t produced = 0;
    for (const MidiBinding& binding : bindings) {
        const int index = controlTargetIndex(binding.target);
        if (index < 0 || !bindingOnPage(binding.page, view.page)) {
            continue;
        }
        const ControlTarget& target = targets[static_cast<size_t>(index)];
        const bool switchLike = target.kind != ControlKind::Continuous;
        if (binding.kind == MidiKind::Note && !switchLike) {
            continue;
        }
        const int key = keyFor(binding);
        if (!seen.insert(key).second) {
            continue;
        }
        if (!switchLike && !view.allowContinuous) {
            continue;
        }
        Light light;
        light.lamp = switchLike;
        light.channel = binding.channel > 0 ? binding.channel : 1;
        if (switchLike) {
            const LightState state = lightState(target, index, router);
            light.data = lightColor(binding, state, view.blinkOn);
            const int channel = binding.lightChannels[static_cast<size_t>(state)];
            light.channel = channel > 0 ? channel : light.channel;
        } else {
            const float span = binding.high - binding.low;
            if (std::fabs(span) < 1e-4f) {
                continue;
            }
            float position = std::clamp((router.value(index) - binding.low) / span, 0.0f, 1.0f);
            if (binding.curve > 0.0f && std::fabs(binding.curve - 1.0f) > 1e-4f) {
                position = std::pow(position, 1.0f / std::clamp(binding.curve, kMinMidiCurve, kMaxMidiCurve));
            }
            light.data = static_cast<int>(std::lround(position * 127.0f));
        }
        const auto found = last_.find(key);
        if (found != last_.end() && found->second == light) {
            continue;
        }
        if (produced >= kMaxFeedbackPerUpdate) {
            continue;
        }
        out.push_back(messageFor(key, light));
        last_[key] = light;
        ++produced;
    }
    for (auto it = last_.begin(); it != last_.end();) {
        if (seen.count(it->first) != 0) {
            ++it;
            continue;
        }
        if (it->second.lamp && it->second.data != 0) {
            if (produced >= kMaxFeedbackPerUpdate) {
                ++it;
                continue;
            }
            it->second.data = 0;
            out.push_back(messageFor(it->first, it->second));
            ++produced;
        }
        it = last_.erase(it);
    }
}

}
