#pragma once

#include "NyrexLink.h"
#include "NyrexState.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace NyrexCore {

constexpr std::size_t kMaxPendingEvents = 512;

enum class SessionEventKind : std::uint8_t { Connected, Beat, Onset, Disconnected };

struct SessionEvent {
    SessionEventKind kind = SessionEventKind::Connected;
    std::int32_t first = 0;
    std::int32_t second = 0;
};

struct SessionUpdate {
    bool wasConnected = false;
    bool connected = false;
    std::int32_t unsupportedSchema = 0;
    std::vector<SessionEvent> events;
};

class Session {
public:
    void setListening(bool listening, double now);
    void onPacket(const std::uint8_t* data, std::size_t size, double now);
    SessionUpdate update(double now);
    bool tryBeginPing(double now, double intervalSeconds, std::int32_t& id);
    bool cancelPing(std::int32_t id);
    bool hostAnswersPing() const;
    void resetLatency();

    bool connected() const { return connected_; }
    const NyrexState& state() const { return state_; }
    LinkStats linkStats(double now) const { return link_.stats(now); }
    LatencyStats latencyStats() const { return latency_.stats(); }

    template <typename T>
    T read(T NyrexState::*member) const {
        return connected_ ? state_.*member : T();
    }

    std::array<float, kSpectrumBands> spectrum() const;
    bool parameter(const std::string& name, float& value) const;
    std::vector<std::string> parameterNames() const;
    std::string version() const;

private:
    void resetDataKeepingIdentity();

    NyrexState state_;
    std::vector<std::pair<std::int32_t, std::int32_t>> pendingBeats_;
    std::vector<std::int32_t> pendingOnsets_;
    LinkMonitor link_;
    LatencyTracker latency_;
    bool connected_ = false;
};

}
