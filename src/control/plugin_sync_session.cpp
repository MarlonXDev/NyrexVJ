#include "control/plugin_sync_session.hpp"

#include "core/plugin_table.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace nvj {

double pluginSyncClockSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

PluginSyncSession::PluginSyncSession(std::shared_ptr<SyncProvider> provider, std::function<double()> clock) : provider_(std::move(provider)), clock_(clock ? std::move(clock) : std::function<double()>(pluginSyncClockSeconds)) {}

PluginSyncSession::~PluginSyncSession() {
    if (provider_) {
        provider_->stop();
    }
}

void PluginSyncSession::setEnabled(bool) {}

void PluginSyncSession::setStartStopSync(bool enabled) {
    startStop_ = enabled;
}

LinkSample PluginSyncSession::sample(double quantum) {
    LinkSample out;
    if (!provider_) {
        return out;
    }
    provider_->setQuantum(quantum);
    PluginSyncState state;
    double receivedAt = 0.0;
    unsigned long long sequence = 0;
    const double now = clock_();
    if (!provider_->latest(state, receivedAt, sequence)) {
        stale_ = seen_;
        return out;
    }
    if (!seen_ || sequence != sequence_) {
        sequence_ = sequence;
        changedAt_ = now;
        seen_ = true;
    }
    stale_ = now - changedAt_ > plugintable::kPluginSyncStale;
    last_ = state;
    if (stale_) {
        return out;
    }
    const bool usable = state.status == NVJ_SYNC_ALONE || state.status == NVJ_SYNC_ACTIVE;
    if (!usable || (state.flags & NVJ_SYNC_HAS_TEMPO) == 0u) {
        return out;
    }
    out.valid = true;
    out.peers = state.status == NVJ_SYNC_ACTIVE ? static_cast<int>(std::max<uint32_t>(state.participants, 2u)) - 1 : 0;
    const bool receiveTimeKnown = receivedAt > 0.0 && receivedAt <= now && now - receivedAt <= 2.0 * plugintable::kPluginSyncStale;
    const double sinceReceived = std::max(now - (receiveTimeKnown ? receivedAt : changedAt_), 0.0);
    const double age = std::clamp(state.age, 0.0, 1.0) + sinceReceived;
    out.age = age;
    out.time = now - age;
    out.bpm = state.bpm;
    out.phase = (state.flags & NVJ_SYNC_HAS_BEAT) != 0u ? state.beat : std::nan("");
    out.transportUnknown = (state.flags & NVJ_SYNC_HAS_TRANSPORT) == 0u;
    out.playing = !out.transportUnknown && state.playing != 0u;
    return out;
}

void PluginSyncSession::requestTempo(double bpm) {
    if (!provider_) {
        return;
    }
    if ((last_.flags & NVJ_SYNC_CAN_SET_TEMPO) == 0u) {
        ++ignoredTempo_;
        return;
    }
    provider_->requestTempo(bpm);
}

void PluginSyncSession::requestPlaying(bool playing) {
    if (!provider_) {
        return;
    }
    if ((last_.flags & NVJ_SYNC_CAN_SET_TRANSPORT) == 0u || !startStop_) {
        ++ignoredTransport_;
        return;
    }
    provider_->requestPlaying(playing);
}

}
