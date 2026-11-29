#include "core/mixxx_bridge.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kHeartbeatTimeout = 3.0;
constexpr double kPhaseTimeout = 0.5;
constexpr double kJumpBeats = 0.25;
constexpr double kLeaderBonus = 0.02;
constexpr double kStayFraction = 0.75;

const MixxxDeck kEmptyDeck{};

double wrapHalf(double value) {
    double r = std::fmod(value, 1.0);
    if (r >= 0.5) {
        r -= 1.0;
    } else if (r < -0.5) {
        r += 1.0;
    }
    return r;
}

bool tempoOk(double bpm) {
    return std::isfinite(bpm) && bpm >= kMinBpm && bpm <= kMaxBpm;
}

MixxxOrientation decodeOrientation(int value) {
    if (value < 43) {
        return MixxxOrientation::Left;
    }
    if (value > 85) {
        return MixxxOrientation::Right;
    }
    return MixxxOrientation::Center;
}

}

const char* mixxxStatusName(MixxxStatus status) {
    switch (status) {
    case MixxxStatus::Off:
        return "Off";
    case MixxxStatus::Waiting:
        return "Waiting";
    case MixxxStatus::Idle:
        return "Idle";
    case MixxxStatus::Following:
        return "Following";
    case MixxxStatus::Lost:
        return "Lost";
    case MixxxStatus::Incompatible:
        return "Incompatible";
    }
    return "Off";
}

void MixxxTracker::setEnabled(bool enabled) {
    if (enabled == enabled_) {
        return;
    }
    reset();
    enabled_ = enabled;
    status_ = enabled ? MixxxStatus::Waiting : MixxxStatus::Off;
}

void MixxxTracker::setDeck(int deck) {
    const int clamped = deck < 0 || deck > kMixxxDecks ? 0 : deck;
    if (clamped != deckSetting_) {
        deckSetting_ = clamped;
        autoDeck_ = 0;
        jumpNext_ = true;
    }
}

void MixxxTracker::reset() {
    status_ = enabled_ ? MixxxStatus::Waiting : MixxxStatus::Off;
    heartbeatSeen_ = false;
    wrongVersionSeen_ = false;
    heartbeatTime_ = -1.0e9;
    wrongVersionTime_ = -1.0e9;
    lostSince_ = -1.0;
    decks_ = {};
    parts_ = {};
    pending_ = {};
    jump_ = {};
    globalParts_ = {};
    crossfaderKnown_ = false;
    crossfader_ = 0.5;
    selected_ = 0;
    autoDeck_ = 0;
    jumpNext_ = true;
    messages_ = 0;
    ignored_ = 0;
    observations_ = 0;
    switches_ = 0;
    reconnects_ = 0;
    jumps_ = 0;
    incompatible_ = 0;
}

const MixxxDeck& MixxxTracker::deck(int index) const {
    if (index < 0 || index >= kMixxxDecks) {
        return kEmptyDeck;
    }
    return decks_[static_cast<size_t>(index)];
}

double MixxxTracker::lostFor(double now) const {
    return status_ == MixxxStatus::Lost && lostSince_ >= 0.0 ? std::max(now - lostSince_, 0.0) : 0.0;
}

double MixxxTracker::secondsSinceHeartbeat(double now) const {
    return heartbeatSeen_ ? std::max(now - heartbeatTime_, 0.0) : -1.0;
}

MixxxSignals MixxxTracker::signals() const {
    MixxxSignals result;
    if (!connected()) {
        return result;
    }
    result.valid = true;
    result.crossfader = static_cast<float>(crossfader_);
    if (selected_ >= 1) {
        const MixxxDeck& d = decks_[static_cast<size_t>(selected_ - 1)];
        result.playing = d.playing ? 1.0f : 0.0f;
        result.cue = d.cue ? 1.0f : 0.0f;
    }
    return result;
}

void MixxxTracker::onControlChange(int channel, int controller, int value, double now) {
    if (!enabled_) {
        return;
    }
    value &= 0x7F;
    if (channel == kMixxxGlobalChannel) {
        if (controller == kMixxxCcHeartbeat) {
            if (value == kMixxxHeartbeatValue) {
                heartbeatSeen_ = true;
                heartbeatTime_ = now;
                ++messages_;
            } else {
                wrongVersionSeen_ = true;
                wrongVersionTime_ = now;
                ++incompatible_;
                ++ignored_;
            }
            return;
        }
        if (!heartbeatSeen_) {
            ++ignored_;
            return;
        }
        if (controller == kMixxxCcCrossfaderHigh) {
            globalParts_.crossfaderHigh = value;
            ++messages_;
        } else if (controller == kMixxxCcCrossfaderLow) {
            crossfader_ = static_cast<double>((globalParts_.crossfaderHigh << 7) | value) / 16383.0;
            crossfaderKnown_ = true;
            ++messages_;
        } else {
            ++ignored_;
        }
        return;
    }
    if (channel < 0 || channel >= kMixxxDecks || !heartbeatSeen_) {
        ++ignored_;
        return;
    }
    const size_t i = static_cast<size_t>(channel);
    MixxxDeck& d = decks_[i];
    Parts& p = parts_[i];
    switch (controller) {
    case kMixxxCcBpmHigh:
        p.bpmHigh = value;
        break;
    case kMixxxCcBpmMiddle:
        p.bpmMiddle = value;
        break;
    case kMixxxCcBpmLow:
        d.bpm = static_cast<double>((p.bpmHigh << 14) | (p.bpmMiddle << 7) | value) / 1000.0;
        d.bpmTime = now;
        d.seen = true;
        break;
    case kMixxxCcPhaseHigh:
        p.phaseHigh = value;
        break;
    case kMixxxCcPhaseLow: {
        const double phase = static_cast<double>((p.phaseHigh << 7) | value) / 16384.0;
        const double gap = now - d.phaseTime;
        bool jump = gap > kPhaseTimeout || !tempoOk(d.bpm);
        if (!jump && std::fabs(wrapHalf(phase - (d.phase + gap * d.bpm / 60.0))) > kJumpBeats) {
            jump = true;
            ++jumps_;
        }
        if (jump) {
            jump_[i] = true;
        }
        d.phase = phase;
        d.phaseTime = now;
        d.seen = true;
        pending_[i] = d.playing;
        break;
    }
    case kMixxxCcFlags: {
        const bool playing = (value & kMixxxFlagPlaying) != 0;
        if (playing && !d.playing) {
            jump_[i] = true;
            d.phaseTime = -1.0e9;
        }
        if (!playing) {
            pending_[i] = false;
        }
        d.playing = playing;
        d.loaded = (value & kMixxxFlagLoaded) != 0;
        d.leader = (value & kMixxxFlagLeader) != 0;
        d.cue = (value & kMixxxFlagCue) != 0;
        d.seen = true;
        break;
    }
    case kMixxxCcVolume:
        d.volume = value;
        d.seen = true;
        break;
    case kMixxxCcOrientation:
        d.orientation = decodeOrientation(value);
        d.seen = true;
        break;
    default:
        ++ignored_;
        return;
    }
    ++messages_;
}

bool MixxxTracker::usable(int index) const {
    if (index < 0 || index >= kMixxxDecks) {
        return false;
    }
    const MixxxDeck& d = decks_[static_cast<size_t>(index)];
    return d.seen && d.loaded && d.playing && tempoOk(d.bpm);
}

double MixxxTracker::audibility(int index) const {
    const MixxxDeck& d = decks_[static_cast<size_t>(index)];
    double gain = 1.0;
    if (crossfaderKnown_) {
        const double x = crossfader_;
        if (d.orientation == MixxxOrientation::Left) {
            gain = x <= 0.5 ? 1.0 : 2.0 * (1.0 - x);
        } else if (d.orientation == MixxxOrientation::Right) {
            gain = x >= 0.5 ? 1.0 : 2.0 * x;
        }
    }
    return static_cast<double>(d.volume) / 127.0 * gain + (d.leader ? kLeaderBonus : 0.0);
}

int MixxxTracker::chooseDeck() {
    if (deckSetting_ >= 1) {
        return decks_[static_cast<size_t>(deckSetting_ - 1)].seen ? deckSetting_ : 0;
    }
    int best = -1;
    double bestWeight = -1.0;
    for (int i = 0; i < kMixxxDecks; ++i) {
        if (!usable(i)) {
            continue;
        }
        const double weight = audibility(i);
        if (weight > bestWeight) {
            best = i;
            bestWeight = weight;
        }
    }
    if (best < 0) {
        autoDeck_ = 0;
        return 0;
    }
    if (autoDeck_ >= 1 && usable(autoDeck_ - 1) && audibility(autoDeck_ - 1) >= bestWeight * kStayFraction) {
        best = autoDeck_ - 1;
    }
    autoDeck_ = best + 1;
    return autoDeck_;
}

void MixxxTracker::update(double now) {
    now_ = now;
    if (!enabled_) {
        status_ = MixxxStatus::Off;
        return;
    }
    if (!heartbeatSeen_) {
        status_ = wrongVersionSeen_ && now - wrongVersionTime_ <= kHeartbeatTimeout ? MixxxStatus::Incompatible : MixxxStatus::Waiting;
        return;
    }
    if (now - heartbeatTime_ > kHeartbeatTimeout) {
        if (status_ != MixxxStatus::Lost) {
            lostSince_ = now;
            pending_ = {};
        }
        status_ = MixxxStatus::Lost;
        return;
    }
    if (status_ == MixxxStatus::Lost) {
        ++reconnects_;
        jumpNext_ = true;
        lostSince_ = -1.0;
    }
    const int chosen = chooseDeck();
    if (chosen != selected_) {
        selected_ = chosen;
        ++switches_;
        jumpNext_ = true;
    }
    status_ = selected_ >= 1 && usable(selected_ - 1) ? MixxxStatus::Following : MixxxStatus::Idle;
}

bool MixxxTracker::takeObservation(SyncObservation& out, double now) {
    if (status_ != MixxxStatus::Following) {
        return false;
    }
    const size_t i = static_cast<size_t>(selected_ - 1);
    if (!pending_[i]) {
        return false;
    }
    pending_[i] = false;
    const MixxxDeck& d = decks_[i];
    const double age = std::max(now - d.phaseTime, 0.0);
    if (age > kPhaseTimeout) {
        return false;
    }
    SyncObservation observation;
    observation.source = SyncSource::Mixxx;
    observation.hasTempo = true;
    observation.bpm = d.bpm;
    observation.hasPhase = true;
    observation.modulus = 1;
    observation.beat = d.phase;
    observation.age = age;
    observation.jump = jumpNext_ || jump_[i];
    jumpNext_ = false;
    jump_[i] = false;
    ++observations_;
    out = observation;
    return true;
}

}
