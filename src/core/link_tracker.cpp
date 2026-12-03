#include "core/link_tracker.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kJumpBeats = 0.25;
constexpr double kTempoEpsilon = 0.001;
constexpr double kSendDelta = 0.1;
constexpr double kSendInterval = 0.5;
constexpr double kCommandTimeout = 2.0;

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

    const bool tempoOk = std::isfinite(sample.bpm) && sample.bpm >= kMinBpm && sample.bpm <= kMaxBpm;
    const double bpm = tempoOk ? sample.bpm : bpm_;
    if (hasSample_ && tempoOk && std::fabs(bpm - bpm_) > kTempoEpsilon) {
        ++tempoChanges_;
    }

    const bool connected = peers_ > 0;
    if (!connected) {
        jumpNext_ = true;
        pending_ = false;
    }
    if (connected && !wasConnected) {
        transportPending_ = false;
        jumpNext_ = true;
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
    SyncObservation observation;
    observation.source = source_;
    observation.hasTempo = bpm_ >= kMinBpm && bpm_ <= kMaxBpm;
    observation.bpm = observation.hasTempo ? bpm_ : 0.0;
    observation.hasPhase = phasePending_;
    phasePending_ = false;
    observation.modulus = barAlign ? quantum_ : 1;
    observation.beat = barAlign ? phase_ : std::fmod(phase_, 1.0);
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
    const double target = std::clamp(clockBpm, kMinBpm, kMaxBpm);
    if (hasSample_ && std::fabs(target - bpm_) < kTempoEpsilon) {
        return false;
    }
    out = target;
    ++tempoSent_;
    return true;
}

}
