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
    received_ = 0;
    foreign_ = 0;
    lastMessageTime_ = -1.0;
    openedAt_ = -1.0;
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
        openedAt_ = now;
        return true;
    }
    error_ = error.empty() ? "Could not open the MIDI device, another program may be using it" : error;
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
        const double stamp = message.time > 0.0 && message.time <= now ? message.time : now;
        ++received_;
        lastMessageTime_ = stamp;
        if ((message.status & 0xF0) != 0xB0) {
            ++foreign_;
            continue;
        }
        tracker.onControlChange(message.status & 0x0F, message.data1 & 0x7F, message.data2 & 0x7F, stamp);
    }
    if (tracker.lostFor(now) > kReopenAfter && now >= nextReopen_) {
        nextReopen_ = now + kReopenAfter;
        stop();
        nextAttempt_ = now;
    }
}

MixxxDiagnostics MixxxInput::diagnose(const MixxxTracker& tracker, double now) const {
    MixxxDiagnostics d;
    d.now = now;
    d.enabled = tracker.enabled();
    d.portChosen = enabled_ && !device_.empty();
    d.port = device_;
    d.portOpen = running();
    d.openError = d.portOpen ? std::string() : error_;
    d.openAttempts = attempts_;
    d.portOpened = opened_;
    d.portMessages = received_;
    d.portOtherMessages = foreign_;
    d.sinceLastMessage = lastMessageTime_ >= 0.0 ? std::max(now - lastMessageTime_, 0.0) : -1.0;
    d.sincePortOpened = d.portOpen && openedAt_ >= 0.0 ? std::max(now - openedAt_, 0.0) : -1.0;
    d.status = tracker.status();
    d.heartbeatSeen = tracker.heartbeatSeen();
    d.heartbeatValue = tracker.heartbeatValue();
    d.sinceHeartbeat = tracker.secondsSinceHeartbeat(now);
    d.accepted = tracker.messages();
    d.ignored = tracker.ignored();
    d.incompatible = tracker.incompatible();
    d.reconnects = tracker.reconnects();
    d.switches = tracker.switches();
    d.jumps = tracker.jumps();
    d.deckSetting = tracker.deckSetting();
    d.selected = tracker.selected();
    d.decksReported = tracker.decksReported();
    d.decksLoaded = tracker.decksLoaded();
    d.decksPlaying = tracker.decksPlaying();
    d.scopeReported = tracker.scopeReported();
    d.scopeLoaded = tracker.scopeLoaded();
    d.scopePlaying = tracker.scopePlaying();
    d.scopeTempo = tracker.scopeTempo();
    d.heartbeatInterval = tracker.heartbeatInterval();
    d.phaseInterval = tracker.phaseInterval();
    d.history = tracker.history();
    const bool connected = d.status == MixxxStatus::Idle || d.status == MixxxStatus::Following;
    if (connected && !d.history.empty()) {
        double since = d.history.back().time;
        for (size_t i = d.history.size(); i-- > 0;) {
            if (d.history[i].status != MixxxStatus::Idle && d.history[i].status != MixxxStatus::Following) {
                break;
            }
            since = d.history[i].time;
        }
        d.sinceConnected = std::max(now - since, 0.0);
    }
    return d;
}

}
