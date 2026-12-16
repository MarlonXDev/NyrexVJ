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

enum class TempoFold { Auto = 0, Off, Half, Double };

const char* tempoFoldName(TempoFold fold);
TempoFold tempoFoldFromName(const char* name);
double tempoFoldScale(double peerBpm, double current, TempoFold fold);

enum class LinkBeatState { Moving, Paused, Stale };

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
    void setTempoFold(TempoFold fold);
    TempoFold tempoFold() const { return fold_; }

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
    double clockBpm() const { return bpm_ * scale_; }
    double scale() const { return scale_; }
    bool tempoRefused() const { return refused_; }
    LinkBeatState beatState() const { return beatState_; }
    bool stale() const { return beatState_ == LinkBeatState::Stale; }
    double dataAge() const { return sampleAge_; }
    double stillFor() const;
    unsigned long long staleEvents() const { return staleEvents_; }
    unsigned long long recoveries() const { return recoveries_; }
    unsigned long long foldChanges() const { return foldChanges_; }
    unsigned long long refusedSamples() const { return refusedSamples_; }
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
    void updateBeatState(const LinkSample& sample, double phase, bool playing);

    SyncSource source_ = SyncSource::Link;
    TempoFold fold_ = TempoFold::Auto;
    double scale_ = 1.0;
    bool refused_ = false;
    LinkBeatState beatState_ = LinkBeatState::Moving;
    bool stillKnown_ = false;
    double stillPhase_ = 0.0;
    double stillSince_ = 0.0;
    double stillExpected_ = 0.0;
    double lastBeatTime_ = 0.0;
    double recoverSince_ = -1.0;
    double recoverExpected_ = 0.0;
    double recoverMoved_ = 0.0;
    unsigned long long staleEvents_ = 0;
    unsigned long long recoveries_ = 0;
    unsigned long long foldChanges_ = 0;
    unsigned long long refusedSamples_ = 0;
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
