#pragma once

#include "control/control_system.hpp"
#include "core/node_inputs.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace nvj {

constexpr size_t kMaxSignalAddresses = 256;
constexpr size_t kMaxSignalArguments = 16;

class NodeSignals final : public ControlTap, public NodeSignalSource {
public:
    struct Address {
        std::array<float, kMaxSignalArguments> values{};
        size_t count = 0;
        double at = -1.0;
        double wantedAt = -1.0e9;
        unsigned long long messages = 0;
    };

    struct LastController {
        int number = -1;
        int channel = 0;
        unsigned long long count = 0;
    };

    void advance(double seconds) { now_ = seconds; }
    void midi(const MidiMessage& message) override;
    void osc(const OscMessage& message) override;
    NodeSignalValue nodeSignal(const NodeSignal& signal) override;

    std::vector<std::pair<std::string, Address>> addresses() const;
    const LastController& lastController() const { return lastController_; }
    const LastController& lastNote() const { return lastPressed_; }

private:
    static constexpr size_t kChannels = 17;

    struct Note {
        bool held = false;
        float velocity = 0.0f;
        double at = -1.0;
        unsigned long long presses = 0;
    };

    struct LastNote {
        int note = -1;
        float velocity = 0.0f;
        double at = -1.0;
    };

    void press(size_t channel, size_t note, float velocity);
    void release(size_t channel, size_t note);
    float since(double at) const;
    Address* roomFor(const std::string& address);

    double now_ = 0.0;
    std::array<std::array<float, 128>, kChannels> controllers_{};
    std::array<std::array<Note, 128>, kChannels> notes_{};
    std::array<int, kChannels> heldCount_{};
    std::array<LastNote, kChannels> last_{};
    std::array<float, kChannels> bend_{};
    std::map<std::string, Address> addresses_;
    LastController lastController_;
    LastController lastPressed_;
};

}
