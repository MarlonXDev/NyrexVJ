#pragma once

#include "control/mixxx_input.hpp"
#include "control/midi_input.hpp"

#include <memory>
#include <string>
#include <vector>

namespace mixxxtest {

struct Port {
    std::vector<nvj::MidiMessage> queue;
    std::vector<std::string> devices{"Loop A", "NyrexVJ Bridge"};
    double now = 0.0;
    bool open = true;
    bool failStart = false;
    int starts = 0;
    int stops = 0;
    std::string lastDevice;
};

class FakeMidi : public nvj::MidiInput {
public:
    explicit FakeMidi(std::shared_ptr<Port> port) : port_(std::move(port)) {}

    std::vector<std::string> listDevices() override { return port_->devices; }

    bool start(const std::string& name, std::string& error) override {
        ++port_->starts;
        port_->lastDevice = name;
        if (port_->failStart) {
            error = "The MIDI port could not be opened: " + name;
            return false;
        }
        running_ = true;
        port_->open = true;
        return true;
    }

    void stop() override {
        if (running_) {
            ++port_->stops;
        }
        running_ = false;
    }

    bool running() const override { return running_ && port_->open; }

    void drain(std::vector<nvj::MidiMessage>& messages) override {
        std::vector<nvj::MidiMessage> keep;
        for (const nvj::MidiMessage& m : port_->queue) {
            if (m.time <= port_->now) {
                messages.push_back(m);
            } else {
                keep.push_back(m);
            }
        }
        port_->queue = keep;
    }

private:
    std::shared_ptr<Port> port_;
    bool running_ = false;
};

inline nvj::MixxxInput::Factory factoryFor(const std::shared_ptr<Port>& port) {
    return [port]() { return std::unique_ptr<nvj::MidiInput>(new FakeMidi(port)); };
}

}
