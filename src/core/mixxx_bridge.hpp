#pragma once

#include "core/beat_clock.hpp"

#include <array>
#include <string>
#include <vector>

namespace nvj {

constexpr int kMixxxDecks = 4;
constexpr int kMixxxGlobalChannel = 15;
constexpr int kMixxxProtocol = 1;
constexpr int kMixxxHeartbeatValue = 64 + kMixxxProtocol;

constexpr int kMixxxCcCrossfaderHigh = 1;
constexpr int kMixxxCcHeartbeat = 3;
constexpr int kMixxxCcBpmHigh = 20;
constexpr int kMixxxCcBpmMiddle = 21;
constexpr int kMixxxCcBpmLow = 22;
constexpr int kMixxxCcPhaseHigh = 23;
constexpr int kMixxxCcPhaseLow = 24;
constexpr int kMixxxCcFlags = 25;
constexpr int kMixxxCcVolume = 26;
constexpr int kMixxxCcOrientation = 27;
constexpr int kMixxxCcCrossfaderLow = 33;

constexpr int kMixxxFlagPlaying = 1;
constexpr int kMixxxFlagLoaded = 2;
constexpr int kMixxxFlagLeader = 4;
constexpr int kMixxxFlagCue = 8;

enum class MixxxOrientation { Left, Center, Right };

enum class MixxxStatus { Off, Waiting, Idle, Following, Lost, Incompatible };

struct MixxxDeck {
    bool seen = false;
    bool playing = false;
    bool loaded = false;
    bool leader = false;
    bool cue = false;
    double bpm = 0.0;
    double phase = 0.0;
    double phaseTime = -1.0e9;
    double bpmTime = -1.0e9;
    int volume = 127;
    MixxxOrientation orientation = MixxxOrientation::Center;
};

constexpr int kMixxxIntervalSamples = 128;
constexpr int kMixxxHistory = 16;

struct MixxxInterval {
    unsigned long long count = 0;
    double min = 0.0;
    double mean = 0.0;
    double p95 = 0.0;
    double max = 0.0;
};

struct MixxxStatusChange {
    double time = 0.0;
    MixxxStatus status = MixxxStatus::Off;
};

enum class MixxxHint {
    None,
    Off,
    ChoosePort,
    OpenFailed,
    NoMessages,
    NoHeartbeat,
    WrongVersion,
    Lost,
    DeckNotReported,
    NoDeckLoaded,
    NoDeckPlaying,
    NoTempo
};

struct MixxxDiagnostics {
    bool enabled = false;
    bool portChosen = false;
    bool portOpen = false;
    std::string port;
    std::string openError;
    unsigned long long openAttempts = 0;
    unsigned long long portOpened = 0;
    unsigned long long portMessages = 0;
    unsigned long long portOtherMessages = 0;
    double now = 0.0;
    double sinceLastMessage = -1.0;
    double sincePortOpened = -1.0;
    double sinceConnected = -1.0;
    MixxxStatus status = MixxxStatus::Off;
    bool heartbeatSeen = false;
    int heartbeatValue = -1;
    double sinceHeartbeat = -1.0;
    unsigned long long accepted = 0;
    unsigned long long ignored = 0;
    unsigned long long incompatible = 0;
    unsigned long long reconnects = 0;
    unsigned long long switches = 0;
    unsigned long long jumps = 0;
    int deckSetting = 0;
    int selected = 0;
    int decksReported = 0;
    int decksLoaded = 0;
    int decksPlaying = 0;
    int scopeReported = 0;
    int scopeLoaded = 0;
    int scopePlaying = 0;
    int scopeTempo = 0;
    MixxxInterval heartbeatInterval;
    MixxxInterval phaseInterval;
    std::vector<MixxxStatusChange> history;
};

struct MixxxSignals {
    bool valid = false;
    float crossfader = 0.0f;
    float playing = 0.0f;
    float cue = 0.0f;
};

class MixxxTracker {
public:
    void setEnabled(bool enabled);
    void setDeck(int deck);
    int deckSetting() const { return deckSetting_; }
    bool enabled() const { return enabled_; }

    void onControlChange(int channel, int controller, int value, double now);
    void update(double now);
    void reset();
    bool takeObservation(SyncObservation& out, double now);

    MixxxStatus status() const { return status_; }
    bool connected() const { return status_ == MixxxStatus::Idle || status_ == MixxxStatus::Following; }
    double lostFor(double now) const;
    int selected() const { return selected_; }
    const MixxxDeck& deck(int index) const;
    bool crossfaderKnown() const { return crossfaderKnown_; }
    double crossfader() const { return crossfader_; }
    MixxxSignals signals() const;
    double secondsSinceHeartbeat(double now) const;
    int heartbeatValue() const { return heartbeatValue_; }
    bool heartbeatSeen() const { return heartbeatSeen_; }
    int decksReported() const;
    int decksLoaded() const;
    int decksPlaying() const;
    int scopeReported() const;
    int scopeLoaded() const;
    int scopePlaying() const;
    int scopeTempo() const;
    MixxxInterval heartbeatInterval() const;
    MixxxInterval phaseInterval() const;
    std::vector<MixxxStatusChange> history() const;

    unsigned long long messages() const { return messages_; }
    unsigned long long ignored() const { return ignored_; }
    unsigned long long observations() const { return observations_; }
    unsigned long long switches() const { return switches_; }
    unsigned long long reconnects() const { return reconnects_; }
    unsigned long long jumps() const { return jumps_; }
    unsigned long long incompatible() const { return incompatible_; }

private:
    struct Parts {
        int bpmHigh = 0;
        int bpmMiddle = 0;
        int phaseHigh = 0;
        int crossfaderHigh = 0;
    };

    bool usable(int index) const;
    double audibility(int index) const;
    int chooseDeck();
    void setStatus(MixxxStatus status, double now);
    void noteInterval(std::array<float, kMixxxIntervalSamples>& ring, unsigned long long& count, double gap);
    bool inScope(int index) const;

    bool enabled_ = false;
    int deckSetting_ = 0;
    MixxxStatus status_ = MixxxStatus::Off;
    bool heartbeatSeen_ = false;
    bool wrongVersionSeen_ = false;
    double heartbeatTime_ = -1.0e9;
    double wrongVersionTime_ = -1.0e9;
    double lostSince_ = -1.0;
    double now_ = 0.0;

    std::array<MixxxDeck, kMixxxDecks> decks_{};
    std::array<Parts, kMixxxDecks> parts_{};
    std::array<bool, kMixxxDecks> pending_{};
    std::array<bool, kMixxxDecks> jump_{};
    Parts globalParts_;
    bool crossfaderKnown_ = false;
    double crossfader_ = 0.5;

    int selected_ = 0;
    int autoDeck_ = 0;
    bool jumpNext_ = true;

    int heartbeatValue_ = -1;
    std::array<float, kMixxxIntervalSamples> heartbeatGaps_{};
    std::array<float, kMixxxIntervalSamples> phaseGaps_{};
    unsigned long long heartbeatGapCount_ = 0;
    unsigned long long phaseGapCount_ = 0;
    std::array<MixxxStatusChange, kMixxxHistory> history_{};
    unsigned long long historyCount_ = 0;

    unsigned long long messages_ = 0;
    unsigned long long ignored_ = 0;
    unsigned long long observations_ = 0;
    unsigned long long switches_ = 0;
    unsigned long long reconnects_ = 0;
    unsigned long long jumps_ = 0;
    unsigned long long incompatible_ = 0;
};

const char* mixxxStatusName(MixxxStatus status);
const char* mixxxHintName(MixxxHint hint);
MixxxHint mixxxSetupHint(const MixxxDiagnostics& diagnostics);
std::string mixxxDiagnosticsText(const MixxxDiagnostics& diagnostics, const std::string& version, const std::string& platform);

}
