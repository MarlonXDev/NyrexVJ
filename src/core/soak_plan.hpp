#pragma once

#include <string>
#include <vector>

namespace nvj {

constexpr double kMinSoakSeconds = 5.0;
constexpr double kMaxSoakSeconds = 86400.0;
constexpr double kMinJudgedSoakSeconds = 60.0;

enum class SoakScenario { Looks, Baseline, LayerTransition, Effects, EffectBlend, Feedback, FeedbackByTime };

constexpr int kSoakScenarioCount = 7;
constexpr double kSoakTransitionSeconds = 1.0;
constexpr double kSoakTransitionEvery = 2.0;

struct SoakPlan {
    double seconds = 60.0;
    int fps = 60;
    SoakScenario scenario = SoakScenario::Looks;
    int resolution = -1;
    double sampleSeconds = 2.0;
    int lookEvery = 20;
    int deckEvery = 7;
    int qualityEvery = 11;
    bool media = false;
    int mediaEvery = 2;
    int clearEvery = 9;
};

enum class SoakFaultKind { Stall, Black, Freeze, Blackout, Fade, Still };

constexpr int kSoakFaultKindCount = 6;
constexpr size_t kMaxSoakFaults = 32;

struct SoakFault {
    SoakFaultKind kind = SoakFaultKind::Stall;
    double at = 0.0;
    double seconds = 0.0;
};

struct SoakEvents {
    bool look = false;
    bool deck = false;
    bool quality = false;
    bool media = false;
    bool clear = false;
};

bool parseSoakSpec(const std::string& text, SoakPlan& plan, std::string& error);
bool parseSoakScenario(const std::string& name, SoakScenario& scenario);
bool parseSoakResolution(const std::string& text, int& index);
const char* soakScenarioName(SoakScenario scenario);
bool soakScenarioIsMatrixCell(SoakScenario scenario);
bool soakTransitionActive(double seconds, double lastLaunchSeconds);
double soakSampleSeconds(double seconds);
double soakScheduleDrift(double wallSeconds, long long frames, double periodSeconds);
double soakDriftPerHour(double driftSeconds, double wallSeconds);
SoakEvents soakEventsAt(const SoakPlan& plan, int second);
const char* soakFaultName(SoakFaultKind kind);
double soakFaultDefaultSeconds(SoakFaultKind kind);
bool parseSoakFaults(const std::string& text, std::vector<SoakFault>& faults, std::string& error);
bool soakFaultActive(const SoakFault& fault, double seconds);
double soakFaultFadeLevel(const SoakFault& fault, double seconds);

}
