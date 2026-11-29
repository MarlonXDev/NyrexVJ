#pragma once

#include "control/midi_input.hpp"
#include "core/mixxx_bridge.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

class MixxxInput {
public:
    using Factory = std::function<std::unique_ptr<MidiInput>()>;

    MixxxInput();
    ~MixxxInput();

    void setFactory(Factory factory);
    void configure(bool enabled, const std::string& device);
    void poll(MixxxTracker& tracker, double now);
    void refreshDevices();

    bool running() const { return input_ && input_->running(); }
    const std::string& error() const { return error_; }
    const std::vector<std::string>& devices() const { return devices_; }
    unsigned long long attempts() const { return attempts_; }
    unsigned long long opened() const { return opened_; }

private:
    void stop();
    bool tryOpen(double now);

    Factory factory_;
    std::unique_ptr<MidiInput> input_;
    std::vector<MidiMessage> scratch_;
    std::vector<std::string> devices_;
    std::string device_;
    std::string error_;
    bool enabled_ = false;
    double nextAttempt_ = 0.0;
    double backoff_ = 1.0;
    double nextReopen_ = 0.0;
    unsigned long long attempts_ = 0;
    unsigned long long opened_ = 0;
};

}
