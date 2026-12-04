#pragma once

#include <array>

namespace nvj {

constexpr int kMaxDelayFrames = 8;
constexpr int kSyncBarBits = 12;
constexpr int kSkewWindow = 120;
constexpr int kTimingOutputs = 4;
constexpr int kTimingWindow = 240;
constexpr int kTimingMinSamples = 30;
constexpr int kMaxRefreshHz = 1000;
constexpr double kNominalMismatchHz = 0.5;
constexpr double kDriftWarningPpm = 250.0;
constexpr double kDriftSignificance = 3.0;
constexpr double kOutlierLongFactor = 1.5;
constexpr double kOutlierShortFactor = 0.5;

int clampDelay(int frames);
int syncBarValue(long long frame, int delayFrames);
bool syncBarBit(int value, int column);

class FrameHistory {
public:
    void configure(int maxDelay);
    void clear();
    int maxDelay() const { return maxDelay_; }
    int slots() const { return maxDelay_ > 0 ? maxDelay_ + 1 : 0; }
    int filled() const { return filled_; }
    int push();
    int slotFor(int delay) const;

private:
    int maxDelay_ = 0;
    int head_ = -1;
    int filled_ = 0;
};

class SkewTracker {
public:
    void add(double milliseconds);
    void reset();
    int count() const { return count_; }
    unsigned long long total() const { return total_; }
    double last() const { return last_; }
    double minimum() const;
    double average() const;
    double maximum() const;

private:
    std::array<double, kSkewWindow> values_{};
    int next_ = 0;
    int count_ = 0;
    unsigned long long total_ = 0;
    double last_ = 0.0;
};

enum class TimingWarning {
    None,
    RefreshRatesDiffer,
    SwapTimesDrift
};

struct OutputTiming {
    bool active = false;
    bool reference = false;
    int samples = 0;
    int nominalHz = 0;
    bool rateKnown = false;
    double measuredHz = 0.0;
    double intervalMs = 0.0;
    double jitterMs = 0.0;
    double longestMs = 0.0;
    int outliers = 0;
    bool phaseKnown = false;
    double phaseMs = 0.0;
    bool driftKnown = false;
    double driftPpm = 0.0;
    double driftErrorPpm = 0.0;
};

struct TimingSnapshot {
    std::array<OutputTiming, kTimingOutputs> outputs{};
    int active = 0;
    int reference = -1;
    TimingWarning warning = TimingWarning::None;
    int warningOutput = -1;
};

class SwapTimingTracker {
public:
    void setNominalHz(int output, int hz);
    void addFrame(const std::array<double, kTimingOutputs>& seconds, unsigned mask);
    void clear(int output);
    void reset();
    int referenceOutput() const { return reference_; }
    unsigned long long frames() const { return frames_; }
    unsigned long long rejected() const { return rejected_; }
    OutputTiming timing(int output) const;
    TimingSnapshot snapshot() const;

private:
    struct Sample {
        double seconds = 0.0;
        double offset = 0.0;
        bool paired = false;
    };

    struct Ring {
        std::array<Sample, kTimingWindow> samples{};
        int next = 0;
        int count = 0;
        int nominalHz = 0;
        const Sample& at(int index) const;
        const Sample& last() const;
        void push(const Sample& sample);
        void drop();
    };

    std::array<Ring, kTimingOutputs> rings_{};
    int reference_ = -1;
    unsigned long long frames_ = 0;
    unsigned long long rejected_ = 0;
};

}
