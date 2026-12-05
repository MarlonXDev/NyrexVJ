#include "core/mixxx_bridge.hpp"

#include "core/redact.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace nvj {

namespace {

constexpr double kHeartbeatTimeout = 3.0;
constexpr double kPhaseTimeout = 0.5;
constexpr double kJumpBeats = 0.25;
constexpr double kLeaderBonus = 0.02;
constexpr double kStayFraction = 0.75;
constexpr double kLongestGap = 10.0;
constexpr double kLongestPhaseGap = 2.0;
constexpr double kPortGrace = 3.0;
constexpr double kDeckGrace = 2.5;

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

MixxxInterval summarize(const std::array<float, kMixxxIntervalSamples>& ring, unsigned long long count) {
    MixxxInterval result;
    result.count = count;
    const size_t used = static_cast<size_t>(std::min<unsigned long long>(count, kMixxxIntervalSamples));
    if (used == 0) {
        return result;
    }
    std::vector<double> values(ring.begin(), ring.begin() + static_cast<std::ptrdiff_t>(used));
    std::sort(values.begin(), values.end());
    double sum = 0.0;
    for (double value : values) {
        sum += value;
    }
    result.min = values.front();
    result.max = values.back();
    result.mean = sum / static_cast<double>(used);
    const size_t rank = static_cast<size_t>(std::ceil(0.95 * static_cast<double>(used)));
    result.p95 = values[std::min(rank == 0 ? size_t(0) : rank - 1, used - 1)];
    return result;
}

std::string intervalText(const MixxxInterval& interval) {
    if (interval.count == 0) {
        return "none yet";
    }
    char buffer[160];
    std::snprintf(buffer, sizeof(buffer), "%llu seen, last %d: min %.1f ms, mean %.1f ms, p95 %.1f ms, max %.1f ms", interval.count,
        static_cast<int>(std::min<unsigned long long>(interval.count, kMixxxIntervalSamples)), interval.min * 1000.0, interval.mean * 1000.0,
        interval.p95 * 1000.0, interval.max * 1000.0);
    return buffer;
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
    heartbeatValue_ = -1;
    heartbeatGaps_ = {};
    phaseGaps_ = {};
    heartbeatGapCount_ = 0;
    phaseGapCount_ = 0;
    history_ = {};
    historyCount_ = 0;
    messages_ = 0;
    ignored_ = 0;
    observations_ = 0;
    switches_ = 0;
    reconnects_ = 0;
    jumps_ = 0;
    incompatible_ = 0;
}

void MixxxTracker::setStatus(MixxxStatus status, double now) {
    status_ = status;
    const size_t size = static_cast<size_t>(kMixxxHistory);
    if (historyCount_ > 0 && history_[static_cast<size_t>((historyCount_ - 1) % size)].status == status) {
        return;
    }
    history_[static_cast<size_t>(historyCount_ % size)] = {now, status};
    ++historyCount_;
}

void MixxxTracker::noteInterval(std::array<float, kMixxxIntervalSamples>& ring, unsigned long long& count, double gap) {
    ring[static_cast<size_t>(count % kMixxxIntervalSamples)] = static_cast<float>(gap);
    ++count;
}

bool MixxxTracker::inScope(int index) const {
    return deckSetting_ == 0 || index == deckSetting_ - 1;
}

int MixxxTracker::decksReported() const {
    int count = 0;
    for (const MixxxDeck& d : decks_) {
        count += d.seen ? 1 : 0;
    }
    return count;
}

int MixxxTracker::decksLoaded() const {
    int count = 0;
    for (const MixxxDeck& d : decks_) {
        count += d.seen && d.loaded ? 1 : 0;
    }
    return count;
}

int MixxxTracker::decksPlaying() const {
    int count = 0;
    for (const MixxxDeck& d : decks_) {
        count += d.seen && d.loaded && d.playing ? 1 : 0;
    }
    return count;
}

int MixxxTracker::scopeReported() const {
    int count = 0;
    for (int i = 0; i < kMixxxDecks; ++i) {
        count += inScope(i) && decks_[static_cast<size_t>(i)].seen ? 1 : 0;
    }
    return count;
}

int MixxxTracker::scopeLoaded() const {
    int count = 0;
    for (int i = 0; i < kMixxxDecks; ++i) {
        const MixxxDeck& d = decks_[static_cast<size_t>(i)];
        count += inScope(i) && d.seen && d.loaded ? 1 : 0;
    }
    return count;
}

int MixxxTracker::scopePlaying() const {
    int count = 0;
    for (int i = 0; i < kMixxxDecks; ++i) {
        const MixxxDeck& d = decks_[static_cast<size_t>(i)];
        count += inScope(i) && d.seen && d.loaded && d.playing ? 1 : 0;
    }
    return count;
}

int MixxxTracker::scopeTempo() const {
    int count = 0;
    for (int i = 0; i < kMixxxDecks; ++i) {
        count += inScope(i) && usable(i) ? 1 : 0;
    }
    return count;
}

MixxxInterval MixxxTracker::heartbeatInterval() const {
    return summarize(heartbeatGaps_, heartbeatGapCount_);
}

MixxxInterval MixxxTracker::phaseInterval() const {
    return summarize(phaseGaps_, phaseGapCount_);
}

std::vector<MixxxStatusChange> MixxxTracker::history() const {
    std::vector<MixxxStatusChange> result;
    const size_t size = static_cast<size_t>(kMixxxHistory);
    const unsigned long long first = historyCount_ > size ? historyCount_ - size : 0;
    for (unsigned long long i = first; i < historyCount_; ++i) {
        result.push_back(history_[static_cast<size_t>(i % size)]);
    }
    return result;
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
            heartbeatValue_ = value;
            if (value == kMixxxHeartbeatValue) {
                const double gap = now - heartbeatTime_;
                if (heartbeatSeen_ && gap >= 0.0 && gap <= kLongestGap) {
                    noteInterval(heartbeatGaps_, heartbeatGapCount_, gap);
                }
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
        if (gap >= 0.0 && gap <= kLongestPhaseGap) {
            noteInterval(phaseGaps_, phaseGapCount_, gap);
        }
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
        setStatus(MixxxStatus::Off, now);
        return;
    }
    if (!heartbeatSeen_) {
        setStatus(wrongVersionSeen_ && now - wrongVersionTime_ <= kHeartbeatTimeout ? MixxxStatus::Incompatible : MixxxStatus::Waiting, now);
        return;
    }
    if (now - heartbeatTime_ > kHeartbeatTimeout) {
        if (status_ != MixxxStatus::Lost) {
            lostSince_ = now;
            pending_ = {};
        }
        setStatus(MixxxStatus::Lost, now);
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
    setStatus(selected_ >= 1 && usable(selected_ - 1) ? MixxxStatus::Following : MixxxStatus::Idle, now);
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

const char* mixxxHintName(MixxxHint hint) {
    switch (hint) {
    case MixxxHint::None:
        return "none";
    case MixxxHint::Off:
        return "off";
    case MixxxHint::ChoosePort:
        return "choose-port";
    case MixxxHint::OpenFailed:
        return "open-failed";
    case MixxxHint::NoMessages:
        return "no-messages";
    case MixxxHint::NoHeartbeat:
        return "no-heartbeat";
    case MixxxHint::WrongVersion:
        return "wrong-version";
    case MixxxHint::Lost:
        return "lost";
    case MixxxHint::DeckNotReported:
        return "deck-not-reported";
    case MixxxHint::NoDeckLoaded:
        return "no-deck-loaded";
    case MixxxHint::NoDeckPlaying:
        return "no-deck-playing";
    case MixxxHint::NoTempo:
        return "no-tempo";
    }
    return "none";
}

MixxxHint mixxxSetupHint(const MixxxDiagnostics& d) {
    if (!d.enabled) {
        return MixxxHint::Off;
    }
    if (!d.portChosen) {
        return MixxxHint::ChoosePort;
    }
    if (!d.portOpen) {
        return d.openAttempts > 0 ? MixxxHint::OpenFailed : MixxxHint::None;
    }
    switch (d.status) {
    case MixxxStatus::Off:
        return MixxxHint::Off;
    case MixxxStatus::Incompatible:
        return MixxxHint::WrongVersion;
    case MixxxStatus::Lost:
        return MixxxHint::Lost;
    case MixxxStatus::Following:
        return MixxxHint::None;
    case MixxxStatus::Waiting:
        if (d.sincePortOpened < kPortGrace) {
            return MixxxHint::None;
        }
        return d.portMessages == 0 ? MixxxHint::NoMessages : MixxxHint::NoHeartbeat;
    case MixxxStatus::Idle:
        break;
    }
    if (d.scopeReported == 0) {
        return d.deckSetting >= 1 && d.sinceConnected >= kDeckGrace ? MixxxHint::DeckNotReported : MixxxHint::None;
    }
    if (d.scopeLoaded == 0) {
        return MixxxHint::NoDeckLoaded;
    }
    if (d.scopePlaying == 0) {
        return MixxxHint::NoDeckPlaying;
    }
    if (d.scopeTempo == 0) {
        return MixxxHint::NoTempo;
    }
    return MixxxHint::None;
}

std::string mixxxDiagnosticsText(const MixxxDiagnostics& d, const std::string& version, const std::string& platform) {
    auto line = [](const char* format, auto... args) {
        char buffer[512];
        std::snprintf(buffer, sizeof(buffer), format, args...);
        return std::string(buffer) + "\n";
    };
    std::string text = "NyrexVJ Mixxx bridge diagnostics\n";
    text += "NyrexVJ: " + version + " (" + platform + ")\n";
    text += line("Protocol expected: %d (heartbeat value %d)", kMixxxProtocol, kMixxxHeartbeatValue);
    text += std::string("Follow Mixxx: ") + (d.enabled ? "on" : "off") + "\n";
    text += "MIDI port: " + (d.portChosen ? d.port : std::string("none chosen")) + (d.portChosen ? (d.portOpen ? " (open)" : " (not open)") : "") + "\n";
    text += line("Port opened %llu times in %llu attempts", d.portOpened, d.openAttempts);
    if (!d.openError.empty()) {
        text += "Open error: " + d.openError + "\n";
    }
    text += line("Messages read from the port: %llu, other than control changes: %llu", d.portMessages, d.portOtherMessages);
    if (d.sinceLastMessage >= 0.0) {
        text += line("Last message on the port: %.1f s ago", d.sinceLastMessage);
    } else {
        text += "Last message on the port: none\n";
    }
    if (d.heartbeatSeen) {
        text += line("Heartbeat: seen, last %.1f s ago, value %d", d.sinceHeartbeat, d.heartbeatValue);
    } else if (d.heartbeatValue >= 0) {
        text += line("Heartbeat: not accepted, value %d (expected %d)", d.heartbeatValue, kMixxxHeartbeatValue);
    } else {
        text += "Heartbeat: never seen\n";
    }
    text += std::string("Status: ") + mixxxStatusName(d.status) + "\n";
    text += std::string("Hint: ") + mixxxHintName(mixxxSetupHint(d)) + "\n";
    text += line("Accepted %llu, ignored %llu, wrong version %llu", d.accepted, d.ignored, d.incompatible);
    text += line("Deck setting: %s, followed deck: %d", d.deckSetting >= 1 ? ("deck " + std::to_string(d.deckSetting)).c_str() : "automatic", d.selected);
    text += line("Decks reported %d, loaded %d, playing %d", d.decksReported, d.decksLoaded, d.decksPlaying);
    text += "Heartbeat interval: " + intervalText(d.heartbeatInterval) + "\n";
    text += "Phase interval: " + intervalText(d.phaseInterval) + "\n";
    text += line("Reconnects %llu, deck changes %llu, phase jumps %llu", d.reconnects, d.switches, d.jumps);
    text += "Status history:\n";
    for (const MixxxStatusChange& change : d.history) {
        text += line("  %.1f s ago: %s", std::max(d.now - change.time, 0.0), mixxxStatusName(change.status));
    }
    return redact::redactSecrets(text);
}

}
