#pragma once

#include "core/beat_clock.hpp"

#include <array>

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

    unsigned long long messages_ = 0;
    unsigned long long ignored_ = 0;
    unsigned long long observations_ = 0;
    unsigned long long switches_ = 0;
    unsigned long long reconnects_ = 0;
    unsigned long long jumps_ = 0;
    unsigned long long incompatible_ = 0;
};

const char* mixxxStatusName(MixxxStatus status);

}
