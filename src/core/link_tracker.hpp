#pragma once

#include "core/beat_clock.hpp"

namespace nvj {

constexpr int kLinkQuantumMin = 1;
constexpr int kLinkQuantumMax = 16;
constexpr int kLinkQuantumDefault = 4;

struct LinkSample {
    bool valid = false;
    int peers = 0;
    double time = 0.0;
    double bpm = 0.0;
    double phase = 0.0;
    bool playing = false;
    double age = 0.0;
    bool transportUnknown = false;
};

enum class LinkStatus { Off, Unavailable, Alone, Connected };

class LinkTracker {
public:
    void setQuantum(int quantum);
    int quantum() const { return quantum_; }
    void setSendTempo(bool enabled);
    bool sendTempo() const { return sendTempo_; }
    void setStartStop(bool enabled);
    bool startStop() const { return startStop_; }
    void setSource(SyncSource source) { source_ = source; }
    SyncSource source() const { return source_; }
    void setTempoOnly(bool enabled) { tempoOnly_ = enabled; }
    bool tempoOnly() const { return tempoOnly_; }
    void setAcknowledgedTransport(bool enabled);
    bool acknowledgedTransport() const { return acknowledgedTransport_; }

    void update(const LinkSample& sample);
    void reset();

    bool takeObservation(SyncObservation& out, bool barAlign);
    bool takeTransport(bool& playing);
    bool takeTempoToSend(double clockBpm, bool followingLink, double& out);
    bool takeLocalPlaying(bool local, bool& out);
    void noteLocalPlaying(bool local);

    bool enabled() const { return enabled_; }
    bool connected() const { return peers_ > 0; }
    LinkStatus status() const;
    int peers() const { return peers_; }
    double bpm() const { return bpm_; }
    double phase() const { return phase_; }
    bool playing() const { return playing_; }
    unsigned long long joins() const { return joins_; }
    unsigned long long leaves() const { return leaves_; }
    unsigned long long tempoChanges() const { return tempoChanges_; }
    unsigned long long jumps() const { return jumps_; }
    unsigned long long starts() const { return starts_; }
    unsigned long long stops() const { return stops_; }
    unsigned long long observations() const { return observations_; }
    unsigned long long tempoSent() const { return tempoSent_; }
    unsigned long long transportSent() const { return transportSent_; }

private:
    SyncSource source_ = SyncSource::Link;
    bool tempoOnly_ = false;
    bool acknowledgedTransport_ = false;
    bool commandOutstanding_ = false;
    bool commandValue_ = false;
    double commandAt_ = 0.0;
    double sampleAge_ = 0.0;
    bool phasePending_ = false;
    int quantum_ = kLinkQuantumDefault;
    bool sendTempo_ = false;
    bool startStop_ = false;

    bool enabled_ = false;
    bool hasSample_ = false;
    double now_ = 0.0;
    int peers_ = 0;
    double bpm_ = 0.0;
    double phase_ = 0.0;
    double phaseTime_ = 0.0;
    bool playing_ = false;

    bool pending_ = false;
    bool pendingJump_ = false;
    bool jumpNext_ = true;

    bool transportPending_ = false;
    bool transportValue_ = false;
    bool localKnown_ = false;
    bool localPlaying_ = false;

    bool tempoInitial_ = false;
    bool localBpmKnown_ = false;
    double localBpm_ = 0.0;
    double lastSend_ = -1.0e9;

    unsigned long long joins_ = 0;
    unsigned long long leaves_ = 0;
    unsigned long long tempoChanges_ = 0;
    unsigned long long jumps_ = 0;
    unsigned long long starts_ = 0;
    unsigned long long stops_ = 0;
    unsigned long long observations_ = 0;
    unsigned long long tempoSent_ = 0;
    unsigned long long transportSent_ = 0;
};

}
