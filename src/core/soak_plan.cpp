#include "core/soak_plan.hpp"

#include "core/composition.hpp"
#include "core/frame_pacer.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace nvj {

namespace {

bool parseNumber(const std::string& text, double& value) {
    if (text.empty() || text.find_first_not_of("0123456789.eE+-") != std::string::npos) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const double parsed = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0' || errno == ERANGE || !std::isfinite(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

bool parseWholeNumber(const std::string& text, int& value) {
    if (text.empty() || text.size() > 6 || text.find_first_not_of("0123456789") != std::string::npos) {
        return false;
    }
    value = std::atoi(text.c_str());
    return true;
}

std::vector<std::string> splitFields(const std::string& text) {
    std::vector<std::string> fields;
    size_t from = 0;
    for (;;) {
        const size_t comma = text.find(',', from);
        fields.push_back(text.substr(from, comma == std::string::npos ? std::string::npos : comma - from));
        if (comma == std::string::npos) {
            break;
        }
        from = comma + 1;
    }
    return fields;
}

}

const char* soakScenarioName(SoakScenario scenario) {
    switch (scenario) {
    case SoakScenario::Looks: return "looks";
    case SoakScenario::Baseline: return "baseline";
    case SoakScenario::LayerTransition: return "layer-transition";
    case SoakScenario::Effects: return "effects";
    case SoakScenario::EffectBlend: return "effect-blend";
    case SoakScenario::Feedback: return "feedback";
    case SoakScenario::FeedbackByTime: return "feedback-time";
    }
    return "looks";
}

bool parseSoakScenario(const std::string& name, SoakScenario& scenario) {
    for (int i = 0; i < kSoakScenarioCount; ++i) {
        const SoakScenario candidate = static_cast<SoakScenario>(i);
        if (name == soakScenarioName(candidate)) {
            scenario = candidate;
            return true;
        }
    }
    return false;
}

bool soakScenarioIsMatrixCell(SoakScenario scenario) {
    return scenario != SoakScenario::Looks;
}

bool soakTransitionActive(double seconds, double lastLaunchSeconds) {
    return std::isfinite(seconds) && std::isfinite(lastLaunchSeconds) && lastLaunchSeconds >= 0.0 && seconds >= lastLaunchSeconds && seconds - lastLaunchSeconds < kSoakTransitionSeconds;
}

bool parseSoakResolution(const std::string& text, int& index) {
    std::string lowered = text;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    int width = 0;
    int height = 0;
    if (lowered == "4k" || lowered == "uhd") {
        width = 3840;
        height = 2160;
    } else if (const size_t cross = lowered.find('x'); cross != std::string::npos) {
        if (!parseWholeNumber(lowered.substr(0, cross), width) || !parseWholeNumber(lowered.substr(cross + 1), height)) {
            return false;
        }
    } else {
        if (!lowered.empty() && lowered.back() == 'p') {
            lowered.pop_back();
        }
        if (!parseWholeNumber(lowered, height)) {
            return false;
        }
    }
    for (int i = 0; i < kResolutionCount; ++i) {
        if (kResolutions[i].height == height && (width == 0 || kResolutions[i].width == width)) {
            index = i;
            return true;
        }
    }
    return false;
}

double soakSampleSeconds(double seconds) {
    return std::clamp(seconds / 30.0, 0.5, 60.0);
}

double soakScheduleDrift(double wallSeconds, long long frames, double periodSeconds) {
    if (!std::isfinite(wallSeconds) || !std::isfinite(periodSeconds) || frames < 0 || periodSeconds <= 0.0) {
        return 0.0;
    }
    return wallSeconds - static_cast<double>(frames) * periodSeconds;
}

double soakDriftPerHour(double driftSeconds, double wallSeconds) {
    if (!std::isfinite(driftSeconds) || !std::isfinite(wallSeconds) || wallSeconds <= 0.0) {
        return 0.0;
    }
    return driftSeconds / wallSeconds * 3600.0;
}

bool parseSoakSpec(const std::string& text, SoakPlan& plan, std::string& error) {
    plan = SoakPlan{};
    const std::vector<std::string> fields = splitFields(text);
    if (fields.size() > 4) {
        error = "use SECONDS, SECONDS,FPS, SECONDS,FPS,SCENARIO or SECONDS,FPS,SCENARIO,RESOLUTION";
        return false;
    }
    double seconds = 0.0;
    if (!parseNumber(fields[0], seconds)) {
        error = "the duration is not a number";
        return false;
    }
    if (seconds < kMinSoakSeconds || seconds > kMaxSoakSeconds) {
        error = "the duration must be between 5 and 86400 seconds";
        return false;
    }
    SoakPlan parsed;
    parsed.seconds = seconds;
    if (fields.size() > 1) {
        double fps = 0.0;
        if (!parseNumber(fields[1], fps) || fps != std::floor(fps)) {
            error = "the frame rate is not a whole number";
            return false;
        }
        if (fps < 1.0 || fps > 1000.0 || clampFpsLimit(static_cast<int>(fps)) != static_cast<int>(fps)) {
            error = "the frame rate must be 30, 60, 90, 120 or 144";
            return false;
        }
        parsed.fps = static_cast<int>(fps);
    }
    if (fields.size() > 2) {
        if (!parseSoakScenario(fields[2], parsed.scenario)) {
            error = "the scenario must be looks, baseline, layer-transition, effects, effect-blend, feedback or feedback-time";
            return false;
        }
    }
    if (fields.size() > 3) {
        if (!parseSoakResolution(fields[3], parsed.resolution)) {
            error = "the resolution must be 540, 720, 1080, 1440, 2160, 4k or WIDTHxHEIGHT of one of those";
            return false;
        }
    }
    if (parsed.scenario != SoakScenario::Looks) {
        parsed.lookEvery = 0;
        parsed.deckEvery = 0;
        parsed.qualityEvery = 0;
        if (parsed.resolution < 0) {
            parsed.resolution = kDefaultResolution;
        }
    }
    parsed.sampleSeconds = soakSampleSeconds(parsed.seconds);
    plan = parsed;
    return true;
}

SoakEvents soakEventsAt(const SoakPlan& plan, int second) {
    SoakEvents events;
    if (second <= 0) {
        return events;
    }
    events.look = !plan.media && plan.lookEvery > 0 && second % plan.lookEvery == 0;
    events.media = plan.media && plan.mediaEvery > 0 && second % plan.mediaEvery == 0;
    events.clear = plan.media && plan.clearEvery > 0 && second % plan.clearEvery == 0;
    events.deck = plan.deckEvery > 0 && second % plan.deckEvery == 0;
    events.quality = plan.qualityEvery > 0 && second % plan.qualityEvery == 0;
    return events;
}

const char* soakFaultName(SoakFaultKind kind) {
    switch (kind) {
    case SoakFaultKind::Stall: return "stall";
    case SoakFaultKind::Black: return "black";
    case SoakFaultKind::Freeze: return "freeze";
    case SoakFaultKind::Blackout: return "blackout";
    case SoakFaultKind::Fade: return "fade";
    case SoakFaultKind::Still: return "still";
    }
    return "stall";
}

double soakFaultDefaultSeconds(SoakFaultKind kind) {
    switch (kind) {
    case SoakFaultKind::Stall: return 3.0;
    case SoakFaultKind::Black: return 5.0;
    case SoakFaultKind::Freeze: return 5.0;
    case SoakFaultKind::Blackout: return 4.0;
    case SoakFaultKind::Fade: return 6.0;
    case SoakFaultKind::Still: return 5.0;
    }
    return 3.0;
}

bool parseSoakFaults(const std::string& text, std::vector<SoakFault>& faults, std::string& error) {
    std::vector<SoakFault> parsed;
    if (!text.empty()) {
        for (const std::string& token : splitFields(text)) {
            const size_t at = token.find('@');
            if (at == std::string::npos) {
                error = "the fault '" + token + "' is not KIND@START or KIND@START:SECONDS";
                return false;
            }
            SoakFault fault;
            const std::string name = token.substr(0, at);
            bool known = false;
            for (int i = 0; i < kSoakFaultKindCount; ++i) {
                if (name == soakFaultName(static_cast<SoakFaultKind>(i))) {
                    fault.kind = static_cast<SoakFaultKind>(i);
                    known = true;
                }
            }
            if (!known) {
                error = "the fault kind '" + name + "' must be stall, black, freeze, blackout, fade or still";
                return false;
            }
            const std::string rest = token.substr(at + 1);
            const size_t colon = rest.find(':');
            double start = 0.0;
            double length = soakFaultDefaultSeconds(fault.kind);
            if (!parseNumber(rest.substr(0, colon), start) || (colon != std::string::npos && !parseNumber(rest.substr(colon + 1), length))) {
                error = "the fault '" + token + "' has a start or length that is not a number";
                return false;
            }
            if (start < 0.0 || start > kMaxSoakSeconds || length <= 0.0 || length > 600.0) {
                error = "the fault '" + token + "' needs a start of 0 or more seconds and a length of more than 0 and at most 600 seconds";
                return false;
            }
            fault.at = start;
            fault.seconds = length;
            parsed.push_back(fault);
            if (parsed.size() > kMaxSoakFaults) {
                error = "at most 32 faults can be given";
                return false;
            }
        }
    }
    faults = parsed;
    return true;
}

bool soakFaultActive(const SoakFault& fault, double seconds) {
    return std::isfinite(seconds) && seconds >= fault.at && seconds < fault.at + fault.seconds;
}

double soakFaultFadeLevel(const SoakFault& fault, double seconds) {
    if (!soakFaultActive(fault, seconds)) {
        return 1.0;
    }
    const double down = fault.seconds * 0.5;
    const double progress = down > 0.0 ? (seconds - fault.at) / down : 1.0;
    return std::clamp(1.0 - progress, 0.0, 1.0);
}

}
