#pragma once

#include <array>
#include <deque>

namespace nvj {

enum class TempoRange { Auto = 0, Slow, Fast };
enum class BeatFold { Off = 0, Half, Double };

constexpr int kTempoRangeCount = 3;
constexpr int kBeatFoldCount = 3;

struct TempoLimits {
    double low = 80.0;
    double high = 200.0;
};

TempoLimits tempoLimits(TempoRange range);
const char* tempoRangeName(TempoRange range);
TempoRange tempoRangeFromName(const char* name);
const char* beatFoldName(BeatFold fold);
BeatFold beatFoldFromName(const char* name);
double beatFoldFactor(BeatFold fold);

struct TrackerState {
    float bpm = 0.0f;
    float tempoConfidence = 0.0f;
    float beatConfidence = 0.0f;
    float phase = -1.0f;
    bool hasTempo = false;
    bool locked = false;
};

class BeatTracker {
public:
    void reset();
    void setLatency(double seconds) { latency_ = seconds; }
    void setRange(TempoRange range);
    void setFold(BeatFold fold) { fold_ = fold; }
    void setHold(bool hold, double now);
    bool holding() const { return hold_; }
    void addOnset(double time, float strength);
    int advance(double now, bool active);
    double lastBeatTime() const { return lastFire_; }
    const TrackerState& state() const { return state_; }

private:
    static constexpr double kWindow = 10.0;
    static constexpr double kBinStep = 0.25;
    static constexpr double kFirstBpm = 55.0;
    static constexpr int kBins = 621;
    static constexpr size_t kMaxOnsets = 200;

    struct Onset {
        double time = 0.0;
        float strength = 0.0f;
    };

    struct Alignment {
        double strength = 0.0;
        double phase = 0.0;
    };

    void evaluate(double now);
    void weighTempos();
    double chooseOctave(double bpm, double now) const;
    Alignment align(double bpm, double now, double horizon) const;
    float confidenceFor(double strength, double weight) const;

    std::deque<Onset> onsets_;
    std::array<double, kMaxOnsets> weights_{};
    std::array<float, kBins> histogram_{};
    std::array<float, kBins> preference_{};
    bool preferenceKnown_ = false;
    TrackerState state_;
    TempoRange range_ = TempoRange::Auto;
    BeatFold fold_ = BeatFold::Off;
    double bpm_ = 0.0;
    double gridPhase_ = 0.0;
    double gridBeat_ = 0.0;
    bool gridKnown_ = false;
    double latency_ = 0.0;
    double lastEvaluation_ = -10.0;
    double lastAdvance_ = 0.0;
    double lastFire_ = -10.0;
    double lastActive_ = 0.0;
    double previousFraction_ = -1.0;
    double candidateBpm_ = 0.0;
    int candidateCount_ = 0;
    double totalWeight_ = 0.0;
    double holdReleased_ = -100.0;
    bool hold_ = false;
    bool locked_ = false;
};

}
