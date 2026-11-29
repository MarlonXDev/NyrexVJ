#include "control/mixxx_input.hpp"

#include <algorithm>

namespace nvj {

namespace {

constexpr double kFirstBackoff = 1.0;
constexpr double kMaxBackoff = 15.0;
constexpr double kReopenAfter = 5.0;

}

MixxxInput::MixxxInput() : factory_([]() { return createMidiInput(); }) {}

MixxxInput::~MixxxInput() {
    stop();
}

void MixxxInput::setFactory(Factory factory) {
    stop();
    factory_ = factory ? std::move(factory) : Factory([]() { return createMidiInput(); });
    nextAttempt_ = 0.0;
    backoff_ = kFirstBackoff;
}

void MixxxInput::stop() {
    if (input_) {
        input_->stop();
        input_.reset();
    }
}

void MixxxInput::configure(bool enabled, const std::string& device) {
    if (enabled == enabled_ && device == device_) {
        return;
    }
    stop();
    enabled_ = enabled;
    device_ = device;
    error_.clear();
    nextAttempt_ = 0.0;
    nextReopen_ = 0.0;
    backoff_ = kFirstBackoff;
}

void MixxxInput::refreshDevices() {
    std::unique_ptr<MidiInput> probe = factory_ ? factory_() : nullptr;
    devices_ = probe ? probe->listDevices() : std::vector<std::string>();
}

bool MixxxInput::tryOpen(double now) {
    ++attempts_;
    std::unique_ptr<MidiInput> input = factory_ ? factory_() : nullptr;
    std::string error;
    if (input && input->start(device_, error)) {
        input_ = std::move(input);
        error_.clear();
        backoff_ = kFirstBackoff;
        ++opened_;
        return true;
    }
    error_ = error.empty() ? "The MIDI port could not be opened" : error;
    nextAttempt_ = now + backoff_;
    backoff_ = std::min(backoff_ * 2.0, kMaxBackoff);
    return false;
}

void MixxxInput::poll(MixxxTracker& tracker, double now) {
    if (!enabled_ || device_.empty()) {
        stop();
        return;
    }
    if (input_ && !input_->running()) {
        stop();
    }
    if (!input_) {
        if (now < nextAttempt_ || !tryOpen(now)) {
            return;
        }
    }
    scratch_.clear();
    input_->drain(scratch_);
    for (const MidiMessage& message : scratch_) {
        if ((message.status & 0xF0) != 0xB0) {
            continue;
        }
        const double stamp = message.time > 0.0 && message.time <= now ? message.time : now;
        tracker.onControlChange(message.status & 0x0F, message.data1 & 0x7F, message.data2 & 0x7F, stamp);
    }
    if (tracker.lostFor(now) > kReopenAfter && now >= nextReopen_) {
        nextReopen_ = now + kReopenAfter;
        stop();
        nextAttempt_ = now;
    }
}

}
