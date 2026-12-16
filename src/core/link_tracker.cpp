#include "core/link_tracker.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace nvj {

namespace {

constexpr double kJumpBeats = 0.25;
constexpr double kTempoEpsilon = 0.001;
constexpr double kSendDelta = 0.1;
constexpr double kSendInterval = 0.5;
constexpr double kCommandTimeout = 2.0;
constexpr double kStillEpsilon = 0.002;
constexpr double kStaleBeats = 1.0;
constexpr double kPauseBeats = 0.25;
constexpr double kStaleSeconds = 0.75;
constexpr double kRecoverSeconds = 0.5;
constexpr double kRecoverTolerance = 0.25;
constexpr double kComfort = 1.05;

double wrapTo(double value, double modulus) {
    double r = std::fmod(value, modulus);
    if (r >= modulus * 0.5) {
        r -= modulus;
    } else if (r < -modulus * 0.5) {
        r += modulus;
    }
    return r;
}

}

const char* tempoFoldName(TempoFold fold) {
    switch (fold) {
    case TempoFold::Off:
        return "off";
    case TempoFold::Half:
        return "half";
    case TempoFold::Double:
        return "double";
    default:
        return "auto";
    }
}

TempoFold tempoFoldFromName(const char* name) {
    if (name == nullptr) {
        return TempoFold::Auto;
    }
    const std::string text(name);
    if (text == "off") {
        return TempoFold::Off;
    }
    if (text == "half") {
        return TempoFold::Half;
    }
    if (text == "double") {
        return TempoFold::Double;
    }
    return TempoFold::Auto;
}

double tempoFoldScale(double peerBpm, double current, TempoFold fold) {
    if (!std::isfinite(peerBpm) || peerBpm <= 0.0) {
        return 0.0;
    }
    auto fits = [peerBpm](double scale) {
        const double bpm = peerBpm * scale;
        return scale > 0.0 && bpm >= kMinBpm && bpm <= kMaxBpm;
    };
    if (fold == TempoFold::Off) {
        return fits(1.0) ? 1.0 : 0.0;
    }
    const double base = fold == TempoFold::Half ? 0.5 : (fold == TempoFold::Double ? 2.0 : 1.0);
    const double bpm = peerBpm * base;
    const bool comfortable = bpm >= kMinBpm * kComfort && bpm <= kMaxBpm / kComfort;
    if (fits(base) && (current == base || comfortable || !fits(current))) {
        return base;
    }
    if (fits(current)) {
        return current;
    }
    double scale = base;
    for (int i = 0; i < 8 && peerBpm * scale > kMaxBpm; ++i) {
        scale *= 0.5;
    }
    for (int i = 0; i < 8 && peerBpm * scale < kMinBpm; ++i) {
        scale *= 2.0;
    }
    return fits(scale) ? scale : 0.0;
}

void LinkTracker::setTempoFold(TempoFold fold) {
    if (fold == fold_) {
        return;
    }
    fold_ = fold;
    if (bpm_ > 0.0) {
        const double scale = tempoFoldScale(bpm_, 0.0, fold_);
        refused_ = scale <= 0.0;
        scale_ = refused_ ? 1.0 : scale;
    } else {
        scale_ = 1.0;
        refused_ = false;
    }
}

double LinkTracker::stillFor() const {
    if (!stillKnown_ || beatState_ == LinkBeatState::Moving) {
        return 0.0;
    }
    return std::max(lastBeatTime_ - stillSince_, 0.0);
}

void LinkTracker::updateBeatState(const LinkSample& sample, double phase, bool playing) {
    const double t = sample.time;
    if (!stillKnown_) {
        stillKnown_ = true;
        stillPhase_ = phase;
        stillSince_ = t;
        lastBeatTime_ = t;
        stillExpected_ = 0.0;
        recoverSince_ = -1.0;
        beatState_ = LinkBeatState::Moving;
        return;
    }
    const double dt = std::max(t - lastBeatTime_, 0.0);
    lastBeatTime_ = std::max(lastBeatTime_, t);
    const double expected = dt * std::max(bpm_, 0.0) / 60.0;
    const double moved = std::fabs(wrapTo(phase - stillPhase_, static_cast<double>(quantum_)));
    if (moved > kStillEpsilon) {
        if (beatState_ == LinkBeatState::Stale) {
            if (recoverSince_ < 0.0) {
                recoverSince_ = t;
                recoverExpected_ = 0.0;
                recoverMoved_ = 0.0;
            } else {
                recoverExpected_ += expected;
                recoverMoved_ += moved;
                if (t - recoverSince_ >= kRecoverSeconds) {
                    const double ratio = recoverExpected_ > 0.0 ? recoverMoved_ / recoverExpected_ : 0.0;
                    if (std::fabs(ratio - 1.0) <= kRecoverTolerance) {
                        beatState_ = LinkBeatState::Moving;
                        ++recoveries_;
                    }
                    recoverSince_ = beatState_ == LinkBeatState::Stale ? t : -1.0;
                    recoverExpected_ = 0.0;
                    recoverMoved_ = 0.0;
                }
            }
        } else {
            beatState_ = LinkBeatState::Moving;
        }
        stillPhase_ = phase;
        stillSince_ = t;
        stillExpected_ = 0.0;
        return;
    }
    stillExpected_ += expected;
    recoverSince_ = -1.0;
    if (!sample.transportUnknown && !playing) {
        if (beatState_ == LinkBeatState::Moving && stillExpected_ >= kPauseBeats) {
            beatState_ = LinkBeatState::Paused;
        }
        return;
    }
    if (beatState_ != LinkBeatState::Stale && stillExpected_ >= kStaleBeats && t - stillSince_ >= kStaleSeconds) {
        beatState_ = LinkBeatState::Stale;
        ++staleEvents_;
    }
}

void LinkTracker::setQuantum(int quantum) {
    const int clamped = std::clamp(quantum, kLinkQuantumMin, kLinkQuantumMax);
    if (clamped != quantum_) {
        quantum_ = clamped;
        jumpNext_ = true;
    }
}

void LinkTracker::setSendTempo(bool enabled) {
    if (enabled && !sendTempo_) {
        tempoInitial_ = true;
    }
    sendTempo_ = enabled;
}

void LinkTracker::setStartStop(bool enabled) {
    if (enabled != startStop_) {
        startStop_ = enabled;
        transportPending_ = false;
        localKnown_ = false;
        commandOutstanding_ = false;
    }
}

void LinkTracker::setAcknowledgedTransport(bool enabled) {
    acknowledgedTransport_ = enabled;
    commandOutstanding_ = false;
}

void LinkTracker::reset() {
    enabled_ = false;
    hasSample_ = false;
    peers_ = 0;
    bpm_ = 0.0;
    phase_ = 0.0;
    playing_ = false;
    pending_ = false;
    phasePending_ = false;
    pendingJump_ = false;
    jumpNext_ = true;
    transportPending_ = false;
    commandOutstanding_ = false;
    sampleAge_ = 0.0;
    scale_ = 1.0;
    refused_ = false;
    beatState_ = LinkBeatState::Moving;
    stillKnown_ = false;
    stillExpected_ = 0.0;
    recoverSince_ = -1.0;
    localKnown_ = false;
    localBpmKnown_ = false;
    tempoInitial_ = sendTempo_;
    joins_ = 0;
    leaves_ = 0;
    tempoChanges_ = 0;
    jumps_ = 0;
    starts_ = 0;
    stops_ = 0;
    observations_ = 0;
    tempoSent_ = 0;
    transportSent_ = 0;
    staleEvents_ = 0;
    recoveries_ = 0;
    foldChanges_ = 0;
    refusedSamples_ = 0;
}

LinkStatus LinkTracker::status() const {
    if (!enabled_) {
        return LinkStatus::Off;
    }
    return peers_ > 0 ? LinkStatus::Connected : LinkStatus::Alone;
}

void LinkTracker::update(const LinkSample& sample) {
    if (!sample.valid) {
        if (enabled_ || hasSample_) {
            reset();
        }
        return;
    }
    enabled_ = true;
    now_ = sample.time;
    sampleAge_ = std::isfinite(sample.age) ? std::max(sample.age, 0.0) : 0.0;
    if (commandOutstanding_ && now_ - commandAt_ > kCommandTimeout) {
        commandOutstanding_ = false;
    }
    const bool samplePlaying = sample.transportUnknown ? playing_ : sample.playing;
    const int peers = std::max(sample.peers, 0);
    const bool wasConnected = peers_ > 0;
    if (peers > peers_) {
        joins_ += static_cast<unsigned long long>(peers - peers_);
    } else if (peers < peers_) {
        leaves_ += static_cast<unsigned long long>(peers_ - peers);
    }
    peers_ = peers;

    const bool tempoOk = std::isfinite(sample.bpm) && sample.bpm >= kPeerMinBpm && sample.bpm <= kPeerMaxBpm;
    const double bpm = tempoOk ? sample.bpm : bpm_;
    if (hasSample_ && tempoOk && std::fabs(bpm - bpm_) > kTempoEpsilon) {
        ++tempoChanges_;
    }
    if (tempoOk) {
        const double scale = tempoFoldScale(bpm, scale_, fold_);
        refused_ = scale <= 0.0;
        if (!refused_) {
            if (hasSample_ && scale != scale_) {
                ++foldChanges_;
                pendingJump_ = true;
            }
            scale_ = scale;
        }
    }
    if (refused_) {
        ++refusedSamples_;
    }

    const bool connected = peers_ > 0;
    if (!connected) {
        jumpNext_ = true;
        pending_ = false;
    }
    if (connected && !wasConnected) {
        transportPending_ = false;
        jumpNext_ = true;
        stillKnown_ = false;
        beatState_ = LinkBeatState::Moving;
    } else if (connected && startStop_ && hasSample_ && samplePlaying != playing_) {
        if (acknowledgedTransport_ && commandOutstanding_) {
            if (samplePlaying == commandValue_) {
                commandOutstanding_ = false;
            }
        } else {
            transportPending_ = true;
            transportValue_ = samplePlaying;
        }
        if (samplePlaying) {
            ++starts_;
        } else {
            ++stops_;
        }
    }

    if (connected && std::isfinite(sample.phase)) {
        const double quantum = static_cast<double>(quantum_);
        double phase = std::fmod(sample.phase, quantum);
        if (phase < 0.0) {
            phase += quantum;
        }
        bool jump = jumpNext_;
        if (!jump && hasSample_ && wasConnected) {
            const double predicted = phase_ + (sample.time - phaseTime_) * bpm_ / 60.0;
            if (std::fabs(wrapTo(phase - predicted, quantum)) > kJumpBeats) {
                jump = true;
                ++jumps_;
            }
        }
        jumpNext_ = false;
        pendingJump_ = pendingJump_ || jump;
        pending_ = true;
        phasePending_ = true;
        phase_ = phase;
        phaseTime_ = sample.time;
        updateBeatState(sample, phase, samplePlaying);
    } else if (connected && tempoOnly_ && tempoOk) {
        pending_ = true;
    }

    bpm_ = bpm;
    playing_ = samplePlaying;
    hasSample_ = true;
}

bool LinkTracker::takeObservation(SyncObservation& out, bool barAlign) {
    if (!pending_) {
        return false;
    }
    pending_ = false;
    if (refused_ || beatState_ == LinkBeatState::Stale) {
        phasePending_ = false;
        return false;
    }
    SyncObservation observation;
    observation.source = source_;
    const double clockBpm = bpm_ * scale_;
    observation.hasTempo = clockBpm >= kMinBpm && clockBpm <= kMaxBpm;
    observation.bpm = observation.hasTempo ? clockBpm : 0.0;
    const bool paused = beatState_ == LinkBeatState::Paused;
    observation.hasPhase = phasePending_ && !paused;
    observation.phaseLost = paused;
    phasePending_ = false;
    const double scaled = phase_ * scale_;
    observation.modulus = barAlign ? static_cast<double>(quantum_) * scale_ : 1.0;
    observation.beat = barAlign ? scaled : std::fmod(scaled, 1.0);
    observation.age = sampleAge_;
    observation.jump = pendingJump_;
    pendingJump_ = false;
    ++observations_;
    out = observation;
    return true;
}

bool LinkTracker::takeTransport(bool& playing) {
    if (!transportPending_ || !startStop_) {
        return false;
    }
    transportPending_ = false;
    playing = transportValue_;
    return true;
}

void LinkTracker::noteLocalPlaying(bool local) {
    localKnown_ = true;
    localPlaying_ = local;
}

bool LinkTracker::takeLocalPlaying(bool local, bool& out) {
    if (!startStop_ || !enabled_) {
        localKnown_ = false;
        return false;
    }
    if (!localKnown_) {
        noteLocalPlaying(local);
        return false;
    }
    if (local == localPlaying_) {
        return false;
    }
    localPlaying_ = local;
    const bool unanswered = acknowledgedTransport_ && commandOutstanding_;
    if (local == playing_ && !unanswered) {
        return false;
    }
    if (acknowledgedTransport_) {
        commandOutstanding_ = true;
        commandValue_ = local;
        commandAt_ = now_;
    }
    out = local;
    ++transportSent_;
    return true;
}

bool LinkTracker::takeTempoToSend(double clockBpm, bool followingLink, double& out) {
    if (!sendTempo_ || !enabled_ || !std::isfinite(clockBpm)) {
        return false;
    }
    if (followingLink) {
        localBpm_ = clockBpm;
        localBpmKnown_ = true;
        tempoInitial_ = false;
        return false;
    }
    if (!localBpmKnown_) {
        localBpm_ = clockBpm;
        localBpmKnown_ = true;
    }
    const bool changed = std::fabs(clockBpm - localBpm_) >= kSendDelta;
    if (!tempoInitial_ && !changed) {
        return false;
    }
    if (!tempoInitial_ && now_ - lastSend_ < kSendInterval) {
        return false;
    }
    tempoInitial_ = false;
    lastSend_ = now_;
    localBpm_ = clockBpm;
    const double scale = scale_ > 0.0 ? scale_ : 1.0;
    const double target = std::clamp(clockBpm / scale, kPeerMinBpm, kPeerMaxBpm);
    if (hasSample_ && std::fabs(target - bpm_) < kTempoEpsilon) {
        return false;
    }
    out = target;
    ++tempoSent_;
    return true;
}

}
