#include "app/app.hpp"

#include "core/frame_stats.hpp"
#include "core/growth_check.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace nvj {

namespace {

constexpr double kMegabyte = 1024.0 * 1024.0;
constexpr double kSampleSeconds = 5.0;
constexpr double kActionSeconds = 0.35;
constexpr double kStallMs = 1000.0;
constexpr double kMinJudgedSeconds = 120.0;
constexpr long long kMaxSnapshots = 5;
constexpr const char* kStreamTarget = "srt://127.0.0.1:18799";

enum class Action { Deck, Column, Launch, Effect, Resolution, Quality, Record, Stream, Show, Look, Minimise, Snapshot, Outputs, Clear, Undo, Blackout, Count };

constexpr std::array<const char*, static_cast<size_t>(Action::Count)> kActionNames = {"deck", "column", "launch", "effect", "resolution", "quality", "record", "stream", "show", "look", "minimise", "snapshot", "outputs", "clear", "undo", "blackout"};
constexpr std::array<int, static_cast<size_t>(Action::Count)> kActionWeights = {10, 14, 18, 16, 3, 3, 4, 3, 3, 5, 4, 3, 3, 4, 4, 3};

}

struct App::StressState {
    double seconds = 0.0;
    double elapsed = 0.0;
    double nextAction = 1.0;
    double nextSample = kSampleSeconds;
    double minimisedUntil = -1.0;
    double cpuAtSample = 0.0;
    std::mt19937 random{1};
    std::array<long long, static_cast<size_t>(Action::Count)> done{};
    FrameStats window{4096};
    LogHistogram run;
    std::vector<double> rss;
    std::vector<double> gpu;
    std::vector<double> threads;
    std::vector<double> handles;
    nlohmann::json samples = nlohmann::json::array();
    long long frames = 0;
    long long stalls = 0;
    long long failures = 0;
    int glErrors = 0;
    unsigned lastGlError = 0;
    std::string lastFailure;
    std::filesystem::path recordings;
    bool finished = false;
    bool passed = false;
    nlohmann::json report;

    int pick(int count) { return count > 0 ? static_cast<int>(random() % static_cast<unsigned>(count)) : 0; }
    float unit() { return static_cast<float>(random() % 1000u) / 999.0f; }
};

void App::startStressTest(double seconds, unsigned seed) {
    stress_ = std::make_shared<StressState>();
    stress_->seconds = std::max(seconds, 5.0);
    stress_->random.seed(seed);
    stress_->cpuAtSample = platform::processCpuSeconds();
    stress_->recordings = std::filesystem::path(userDataDir()) / "stress recordings";
    std::snprintf(recordFolder_, sizeof(recordFolder_), "%s", stress_->recordings.string().c_str());
    settings_.recordFolder = recordFolder_;
    settings_.recordStartAt = 0;
    settings_.recordLengthKind = 0;
    settings_.streamOutUrl = kStreamTarget;
    std::snprintf(streamOutUrl_, sizeof(streamOutUrl_), "%s", kStreamTarget);
    const std::vector<Composition>& looks = factoryPresets();
    for (int deck = 0; deck < 4 && !looks.empty(); ++deck) {
        engine_.switchDeck(deck);
        engine_.loadLook(looks[static_cast<size_t>(deck) % looks.size()]);
    }
    logLine("Stress test: " + std::to_string(stress_->seconds) + " s, seed " + std::to_string(seed));
}

bool App::stressMinimised() const {
    return stress_ && !stress_->finished && stress_->elapsed < stress_->minimisedUntil;
}

void App::runStressAction() {
    StressState& s = *stress_;
    int total = 0;
    for (const int weight : kActionWeights) {
        total += weight;
    }
    int at = s.pick(total);
    size_t index = 0;
    while (index + 1 < kActionWeights.size() && at >= kActionWeights[index]) {
        at -= kActionWeights[index];
        ++index;
    }
    ++s.done[index];
    const std::vector<Composition>& looks = factoryPresets();
    const int layer = s.pick(std::min(engine_.comp.layerCount, 6));
    switch (static_cast<Action>(index)) {
    case Action::Deck:
        engine_.switchDeck(s.pick(4));
        break;
    case Action::Column:
        engine_.triggerColumn(s.pick(8));
        break;
    case Action::Launch: {
        const int column = s.pick(8);
        const int clip = s.pick(static_cast<int>(clipLibrary().size()));
        const ClipDef& def = clipLibrary()[static_cast<size_t>(clip)];
        if (!def.isLive() && !def.isRoute() && !def.isFilePlaceholder() && def.error.empty()) {
            engine_.comp.layers[static_cast<size_t>(layer)].setCell(column, clip);
        }
        engine_.trigger(layer, column);
        break;
    }
    case Action::Effect: {
        const int effect = s.pick(static_cast<int>(effectLibrary().size()));
        EffectSlot& slot = engine_.comp.layers[static_cast<size_t>(layer)].fx[static_cast<size_t>(s.pick(3))];
        if (effectLibrary()[static_cast<size_t>(effect)].error.empty()) {
            setEffect(slot, effect);
            slot.enabled = s.pick(4) != 0;
            for (float& value : slot.params) {
                value = s.unit();
            }
        }
        break;
    }
    case Action::Resolution:
        engine_.setResolutionIndex(s.pick(3));
        break;
    case Action::Quality:
        settings_.renderQuality = s.pick(4);
        break;
    case Action::Record:
        if (recorder_.active()) {
            stopRecording();
        } else if (startRecording()) {
            settings_.recordFrom.clear();
        }
        break;
    case Action::Stream:
        if (streamOut_.active()) {
            stopStreamOut();
        } else {
            startStreamOut();
        }
        break;
    case Action::Show: {
        Composition copy;
        std::string error;
        if (compositionFromJson(compositionToJson(engine_.comp), copy, error)) {
            loadComposition(copy, "Stress show");
        }
        break;
    }
    case Action::Look:
        if (!looks.empty()) {
            loadComposition(looks[static_cast<size_t>(s.pick(static_cast<int>(looks.size())))], "Stress look");
        }
        break;
    case Action::Minimise:
        s.minimisedUntil = s.elapsed + 0.5 + static_cast<double>(s.unit()) * 1.5;
        break;
    case Action::Snapshot:
        if (s.done[index] <= kMaxSnapshots) {
            pictures_.takeSnapshot(engine_.outputTexture(), engine_.width(), engine_.height(), s.recordings / "snapshot.png", "Stress snapshot");
        }
        break;
    case Action::Outputs:
        if (outputs_.anyOpen()) {
            outputs_.closeAll();
        } else {
            openOutputWindowsNormally();
        }
        break;
    case Action::Clear:
        engine_.clearLayer(layer);
        break;
    case Action::Undo:
        undoEdit();
        break;
    case Action::Blackout:
        engine_.blackout = !engine_.blackout;
        break;
    case Action::Count:
        break;
    }
}

int App::tickStressTest(double frameSeconds) {
    if (!stress_) {
        return 0;
    }
    StressState& s = *stress_;
    if (s.finished) {
        return s.passed ? 1 : 2;
    }
    s.elapsed += frameSeconds;
    ++s.frames;
    s.window.add(frameSeconds * 1000.0);
    s.run.add(frameSeconds * 1000.0);
    s.stalls += frameSeconds * 1000.0 > kStallMs ? 1 : 0;
    for (GLenum value = glGetError(); value != GL_NO_ERROR && s.glErrors < 1000; value = glGetError()) {
        ++s.glErrors;
        s.lastGlError = value;
    }
    const bool closing = s.elapsed > s.seconds - 4.0;
    if (closing) {
        if (recorder_.recording()) {
            stopRecording();
        }
        if (streamOut_.active()) {
            stopStreamOut();
        }
    } else if (s.elapsed >= s.nextAction) {
        s.nextAction = s.elapsed + kActionSeconds * (0.5 + static_cast<double>(s.unit()));
        runStressAction();
    }
    if (s.elapsed >= s.nextSample) {
        s.nextSample += kSampleSeconds;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(s.recordings, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().string() != recordLastPath_ || !recorder_.active()) {
                std::error_code removeProblem;
                std::filesystem::remove(it->path(), removeProblem);
            }
        }
        const FrameSummary summary = s.window.summary();
        const double cpu = platform::processCpuSeconds();
        nlohmann::json sample;
        sample["t"] = s.elapsed;
        sample["frames"] = summary.count;
        sample["p50Ms"] = summary.p50;
        sample["p95Ms"] = summary.p95;
        sample["maxMs"] = summary.max;
        sample["rssMB"] = static_cast<double>(platform::processMemoryBytes()) / kMegabyte;
        sample["gpuEstimateMB"] = static_cast<double>(engine_.gpuMemory().total()) / kMegabyte;
        sample["threads"] = platform::processThreadCount();
        sample["handles"] = platform::processHandleCount();
        sample["cpuPercentOfOneCore"] = (cpu - s.cpuAtSample) / kSampleSeconds * 100.0;
        s.cpuAtSample = cpu;
        s.rss.push_back(sample["rssMB"].get<double>());
        s.gpu.push_back(sample["gpuEstimateMB"].get<double>());
        s.threads.push_back(sample["threads"].get<double>());
        s.handles.push_back(sample["handles"].get<double>());
        logLine("Stress " + std::to_string(static_cast<int>(s.elapsed)) + " s: " + sample.dump());
        s.samples.push_back(std::move(sample));
        s.window.clear();
    }
    if (s.elapsed < s.seconds) {
        return 0;
    }
    s.finished = true;
    const bool judge = s.seconds >= kMinJudgedSeconds;
    const GrowthResult rss = assessGrowth(s.rss, 0.4, GrowthLimits{160.0, 0.20});
    const GrowthResult threads = assessGrowth(s.threads, 0.4, GrowthLimits{8.0, 0.25});
    const GrowthResult handles = assessGrowth(s.handles, 0.4, GrowthLimits{32.0, 0.25});
    const bool leak = judge && (rss.leak || threads.leak || handles.leak);
    s.passed = !leak && s.failures == 0 && s.glErrors == 0;
    nlohmann::json actions;
    for (size_t i = 0; i < kActionNames.size(); ++i) {
        actions[kActionNames[i]] = s.done[i];
    }
    const FrameSummary run = s.run.summary();
    s.report = {{"kind", "stress"}, {"seconds", s.elapsed}, {"frames", s.frames}, {"actions", actions}, {"stallsOver1s", s.stalls}, {"frameMs", {{"p50", run.p50}, {"p95", run.p95}, {"p99", run.p99}, {"max", run.max}}}, {"caughtErrors", s.failures}, {"lastCaughtError", s.lastFailure}, {"glErrors", s.glErrors}, {"lastGlError", s.lastGlError}, {"judged", judge}, {"growth", {{"rssMB", {{"first", rss.first}, {"last", rss.last}, {"limit", rss.limit}, {"leak", rss.leak}}}, {"threads", {{"first", threads.first}, {"last", threads.last}, {"limit", threads.limit}, {"leak", threads.leak}}}, {"handles", {{"first", handles.first}, {"last", handles.last}, {"limit", handles.limit}, {"leak", handles.leak}}}}}, {"samples", s.samples}, {"passed", s.passed}};
    logLine("Stress test " + std::string(s.passed ? "passed" : "FAILED") + ": " + std::to_string(s.frames) + " frames, " + std::to_string(s.stalls) + " stalls over one second, slowest frame " + std::to_string(run.max) + " ms, " + std::to_string(s.failures) + " caught errors, " + std::to_string(s.glErrors) + " OpenGL errors");
    return s.passed ? 1 : 2;
}

void App::noteStressFailure(const std::string& problem) {
    if (stress_) {
        ++stress_->failures;
        stress_->lastFailure = problem;
    }
}

std::string App::stressReport() const {
    return stress_ ? stress_->report.dump(2) : std::string();
}

}
