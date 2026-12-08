#include "NyrexSession.h"

#include "NyrexContract.h"

#include <utility>

namespace NyrexCore {

void Session::setListening(bool listening, double now) {
    link_.setListening(listening, now);
}

void Session::onPacket(const std::uint8_t* data, std::size_t size, double now) {
    if (data == nullptr || size == 0) {
        return;
    }

    NyrexEvents events;
    applyPacket(state_, data, size, events);

    link_.onPacket(now);
    if (events.hello) {
        link_.onHello(now, state_.schemaSupported);
    }
    if (events.bye) {
        link_.onBye(now);
    }
    for (const std::int32_t pong : events.pongs) {
        latency_.onPong(pong, now);
    }
    for (const std::pair<std::int32_t, std::int32_t>& beat : events.beats) {
        if (pendingBeats_.size() < kMaxPendingEvents) {
            pendingBeats_.push_back(beat);
        }
    }
    for (const std::int32_t onset : events.onsets) {
        if (pendingOnsets_.size() < kMaxPendingEvents) {
            pendingOnsets_.push_back(onset);
        }
    }
}

SessionUpdate Session::update(double now) {
    SessionUpdate out;
    out.wasConnected = connected_;
    const LinkChange change = link_.evaluate(now);
    connected_ = link_.connected();
    out.connected = connected_;
    out.unsupportedSchema = change.incompatible ? static_cast<std::int32_t>(state_.schema) : 0;

    if (!out.wasConnected && connected_) {
        SessionEvent event;
        event.kind = SessionEventKind::Connected;
        out.events.push_back(event);
    }
    if (connected_) {
        for (const std::pair<std::int32_t, std::int32_t>& beat : pendingBeats_) {
            SessionEvent event;
            event.kind = SessionEventKind::Beat;
            event.first = beat.first;
            event.second = beat.second;
            out.events.push_back(event);
        }
        for (const std::int32_t onset : pendingOnsets_) {
            SessionEvent event;
            event.kind = SessionEventKind::Onset;
            event.first = onset;
            out.events.push_back(event);
        }
    }
    pendingBeats_.clear();
    pendingOnsets_.clear();

    latency_.expire(now);

    if (out.wasConnected && !connected_) {
        SessionEvent event;
        event.kind = SessionEventKind::Disconnected;
        out.events.push_back(event);
        resetDataKeepingIdentity();
        latency_.reset();
    }
    return out;
}

bool Session::tryBeginPing(double now, double intervalSeconds, std::int32_t& id) {
    if (!connected_ || !hostAnswersPing() || !latency_.due(now, intervalSeconds)) {
        return false;
    }
    id = latency_.beginPing(now);
    return id > 0;
}

bool Session::cancelPing(std::int32_t id) {
    return latency_.cancelPing(id);
}

bool Session::hostAnswersPing() const {
    return connected_ && NyrexCore::hostAnswersPing(state_.appVersion);
}

void Session::resetLatency() {
    latency_.reset();
}

std::array<float, kSpectrumBands> Session::spectrum() const {
    if (connected_) {
        return state_.spectrum;
    }
    return std::array<float, kSpectrumBands>{};
}

bool Session::parameter(const std::string& name, float& value) const {
    if (!connected_) {
        return false;
    }
    const auto found = state_.parameters.find(name);
    if (found == state_.parameters.end()) {
        return false;
    }
    value = found->second;
    return true;
}

std::vector<std::string> Session::parameterNames() const {
    std::vector<std::string> names;
    if (connected_) {
        names.reserve(state_.parameters.size());
        for (const auto& entry : state_.parameters) {
            names.push_back(entry.first);
        }
    }
    return names;
}

std::string Session::version() const {
    return connected_ ? state_.appVersion : std::string();
}

void Session::resetDataKeepingIdentity() {
    NyrexState fresh;
    fresh.helloSeen = state_.helloSeen;
    fresh.schemaSupported = state_.schemaSupported;
    fresh.appName = state_.appName;
    fresh.appVersion = state_.appVersion;
    fresh.schema = state_.schema;
    fresh.inputPort = state_.inputPort;
    state_ = std::move(fresh);
}

}
