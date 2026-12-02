#pragma once

#include "control/link_session.hpp"
#include "core/plugin_host.hpp"

#include <functional>
#include <memory>

namespace nvj {

class PluginSyncSession : public LinkSession {
public:
    explicit PluginSyncSession(std::shared_ptr<SyncProvider> provider, std::function<double()> clock = std::function<double()>());
    ~PluginSyncSession() override;
    void setEnabled(bool enabled) override;
    void setStartStopSync(bool enabled) override;
    LinkSample sample(double quantum) override;
    void requestTempo(double bpm) override;
    void requestPlaying(bool playing) override;

    bool stale() const { return stale_; }
    const PluginSyncState& lastState() const { return last_; }
    unsigned long long ignoredTempoRequests() const { return ignoredTempo_; }
    unsigned long long ignoredTransportRequests() const { return ignoredTransport_; }

private:
    std::shared_ptr<SyncProvider> provider_;
    std::function<double()> clock_;
    PluginSyncState last_;
    unsigned long long sequence_ = 0;
    double changedAt_ = 0.0;
    bool seen_ = false;
    bool stale_ = false;
    bool startStop_ = false;
    unsigned long long ignoredTempo_ = 0;
    unsigned long long ignoredTransport_ = 0;
};

double pluginSyncClockSeconds();

}
