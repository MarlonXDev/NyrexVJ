#include "app/bench.hpp"

#include "app/frame_guard.hpp"
#include "app/soak_watch.hpp"

#include "audio/audio_features.hpp"
#include "core/frame_pacer.hpp"
#include "core/frame_stats.hpp"
#include "core/growth_check.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/run_conditions.hpp"
#include "core/soak_plan.hpp"
#include "platform/platform.hpp"
#include "render/asset_import.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

constexpr double kMegabyte = 1024.0 * 1024.0;

struct Series {
    std::vector<double> rss;
    std::vector<double> gpu;
    std::vector<double> threads;
    std::vector<double> handles;
};

json summaryJson(const FrameSummary& summary) {
    json item;
    item["count"] = summary.count;
    item["avg"] = summary.avg;
    item["min"] = summary.min;
    item["p50"] = summary.p50;
    item["p95"] = summary.p95;
    item["p99"] = summary.p99;
    item["max"] = summary.max;
    return item;
}

json runSummaryJson(const LogHistogram& histogram) {
    json item = summaryJson(histogram.summary());
    item["method"] = "log-histogram";
    item["relativeError"] = LogHistogram::relativeError();
    return item;
}

json growthJson(const GrowthResult& result, const std::string& unit, bool judge) {
    json item;
    item["unit"] = unit;
    item["judged"] = result.enough && judge;
    if (result.enough) {
        item["first"] = result.first;
        item["last"] = result.last;
        item["growth"] = result.growth;
        item["limit"] = result.limit;
        if (judge) {
            item["leak"] = result.leak;
        }
    }
    return item;
}

void noteUsage(const Composition& comp, std::set<std::string>& clips, std::set<std::string>& effects) {
    const std::vector<ClipDef>& library = clipLibrary();
    const std::vector<EffectDef>& fx = effectLibrary();
    const auto noteEffects = [&](const auto& slots) {
        for (const EffectSlot& slot : slots) {
            if (slot.effect >= 0 && static_cast<size_t>(slot.effect) < fx.size()) {
                effects.insert(fx[static_cast<size_t>(slot.effect)].name);
            }
        }
    };
    for (const Layer& layer : comp.layers) {
        for (const int cell : layer.cells) {
            if (cell >= 0 && static_cast<size_t>(cell) < library.size()) {
                clips.insert(library[static_cast<size_t>(cell)].name);
            }
        }
        noteEffects(layer.fx);
    }
    noteEffects(comp.master.fx);
}

constexpr int kScenarioWarmupFrames = 60;
constexpr int kScenarioLayers = 4;

int findScenarioClip(const char* name) {
    const int index = clipIndexByName(name);
    return index >= 0 ? index : 0;
}

bool buildScenario(SoakScenario scenario, int resolution, Composition& comp, std::string& error) {
    comp = Composition{};
    comp.name = std::string("Performance ") + soakScenarioName(scenario);
    comp.resolution = resolution;
    const char* const firstClips[kScenarioLayers] = {"Plasma", "Noise Flow", "Tunnel", "Kaleido"};
    const char* const secondClips[kScenarioLayers] = {"Bars", "Grid Pulse", "Pulse", "Synthwave"};
    const int blendModes[kScenarioLayers] = {BlendSoftLight, BlendOverlay, BlendColorDodge, BlendAdd};
    const bool transitions = scenario == SoakScenario::LayerTransition;
    const bool effects = scenario == SoakScenario::Effects || scenario == SoakScenario::EffectBlend;
    const bool blends = scenario == SoakScenario::EffectBlend;
    const bool feedback = scenario == SoakScenario::Feedback || scenario == SoakScenario::FeedbackByTime;
    const char* const feedbackEffects[kScenarioLayers] = {"Trails", "Hue Feedback", "Time Echo", "Trails"};
    for (int l = 0; l < kScenarioLayers; ++l) {
        Layer& layer = comp.layers[static_cast<size_t>(l)];
        layer.setCell(0, findScenarioClip(firstClips[l]));
        layer.setCell(1, findScenarioClip(secondClips[l]));
        layer.activeColumn = 0;
        layer.opacity = l == 0 ? 1.0f : 0.75f;
        if (transitions) {
            layer.transitionType = TransitionFade;
            layer.transitionSeconds = static_cast<float>(kSoakTransitionSeconds);
        }
        if (effects) {
            const int first = effectIndexByName("RGB Split");
            const int second = effectIndexByName("Glow");
            if (first < 0 || second < 0) {
                error = "the effects RGB Split and Glow are not in the library";
                return false;
            }
            setEffect(layer.fx[0], first);
            setEffect(layer.fx[1], second);
            if (blends) {
                layer.fx[0].blend = blendModes[l];
                layer.fx[0].opacity = 0.7f;
                layer.fx[1].blend = blendModes[(l + 1) % kScenarioLayers];
                layer.fx[1].opacity = 0.6f;
            }
        }
        if (feedback) {
            const int index = effectIndexByName(feedbackEffects[l]);
            if (index < 0) {
                error = std::string("the effect ") + feedbackEffects[l] + " is not in the library";
                return false;
            }
            setEffect(layer.fx[0], index);
            layer.fx[0].params[0] = 0.9f;
        }
    }
    return true;
}

std::string gSoakWatchSpec;
std::string gSoakFaultSpec;

void blackenTexture(GLuint texture, GLuint& framebuffer) {
    if (texture == 0) {
        return;
    }
    GLint previous = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previous);
    if (framebuffer == 0) {
        glGenFramebuffers(1, &framebuffer);
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previous));
}

void writeReport(const json& report, const std::string& outputPath) {
    if (outputPath.empty()) {
        return;
    }
    std::ofstream out(outputPath, std::ios::trunc);
    out << report.dump(2) << '\n';
}

}

void setSoakWatchOptions(const std::string& watchSpec, const std::string& faultSpec) {
    gSoakWatchSpec = watchSpec;
    gSoakFaultSpec = faultSpec;
}

const std::string& soakWatchSpec() {
    return gSoakWatchSpec;
}

const std::string& soakFaultSpec() {
    return gSoakFaultSpec;
}

int runSoakTest(Engine& engine, const std::string& spec, const std::string& outputPath, const std::string& mediaDirectory) {
    SoakPlan plan;
    std::string error;
    if (!parseSoakSpec(spec, plan, error)) {
        logLine("Soak test: " + error + " (use SECONDS or SECONDS,FPS)");
        return 1;
    }
    FrameWatchParams watchParams;
    bool watchEnabled = true;
    bool watchStrict = false;
    std::vector<SoakFault> faults;
    if (!parseFrameWatchSpec(gSoakWatchSpec, watchParams, watchEnabled, watchStrict, error) || !parseSoakFaults(gSoakFaultSpec, faults, error)) {
        logLine("Soak test: " + error);
        return 1;
    }
    const std::vector<Composition>& looks = factoryPresets();
    if (looks.empty()) {
        logLine("Soak test: no factory looks are available");
        return 1;
    }
    engine.setGpuTiming(false);
    const bool scenarioRun = soakScenarioIsMatrixCell(plan.scenario);
    if (scenarioRun && !mediaDirectory.empty()) {
        logLine("Soak test: the scenario '" + std::string(soakScenarioName(plan.scenario)) + "' does not combine with --soak-media");
        return 1;
    }
    plan.media = !mediaDirectory.empty();
    if (plan.media) {
        const char* dataOverride = std::getenv("NYREXVJ_DATA_DIR");
        if (dataOverride == nullptr || *dataOverride == '\0') {
            logLine("Soak test: --soak-media copies the files of the folder into the media and model folders of the data folder, so it needs NYREXVJ_DATA_DIR to point at a scratch folder and refuses to touch the real data folder");
            return 1;
        }
        logLine(std::string("Soak test: the files of '") + mediaDirectory + "' are copied into the data folder '" + dataOverride + "'");
    }

    std::vector<int> mediaClips;
    json mediaReport;
    if (plan.media) {
        namespace fs = std::filesystem;
        std::set<std::string> importedNames;
        int skipped = 0;
        std::vector<fs::path> files;
        std::error_code listError;
        for (const auto& entry : fs::directory_iterator(fs::path(std::u8string(mediaDirectory.begin(), mediaDirectory.end())), listError)) {
            if (entry.is_regular_file()) {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        for (const fs::path& file : files) {
            const std::u8string text = file.u8string();
            const ImportResult result = importAsset(std::string(text.begin(), text.end()));
            if (result.kind == ImportKind::Media || result.kind == ImportKind::Model) {
                importedNames.insert(result.name);
            } else {
                ++skipped;
            }
        }
        rescanLibrary();
        engine.syncLibrary();
        const std::vector<ClipDef>& library = clipLibrary();
        for (size_t i = 0; i < library.size(); ++i) {
            const ClipDef& clip = library[i];
            if ((clip.kind == ClipKind::ImageFile || clip.kind == ClipKind::VideoFile || clip.kind == ClipKind::ModelFile) && !clip.path.empty()) {
                const std::u8string name = fs::path(std::u8string(clip.path.begin(), clip.path.end())).filename().u8string();
                if (importedNames.count(std::string(name.begin(), name.end())) > 0) {
                    mediaClips.push_back(static_cast<int>(i));
                }
            }
        }
        if (mediaClips.size() < 2) {
            logLine("Soak test: the media folder '" + mediaDirectory + "' gave " + std::to_string(mediaClips.size()) + " usable clips, at least two are needed");
            return 1;
        }
        mediaReport["directory"] = mediaDirectory;
        mediaReport["filesSkipped"] = skipped;
        mediaReport["clipCount"] = mediaClips.size();
    }

    engine.setAsyncPrograms(!scenarioRun);
    FramePacer pacer;
    pacer.setTargetFps(plan.fps);
    const double period = pacer.period();
    const double periodMs = period * 1000.0;

    json report;
    const auto glText = [](GLenum name) {
        const GLubyte* value = glGetString(name);
        return value != nullptr ? std::string(reinterpret_cast<const char*>(value)) : std::string();
    };
    RunContext context;
    context.graphics = GraphicsInfo{glText(GL_VENDOR), glText(GL_RENDERER), glText(GL_VERSION), glText(GL_SHADING_LANGUAGE_VERSION)};
    context.width = engine.width();
    context.height = engine.height();
    context.quality = scenarioRun ? "full" : "cycled: automatic, high, low";
    context.targetFps = pacer.targetFps();
    context.scenario = scenarioRun ? std::string("performance matrix cell '") + soakScenarioName(plan.scenario) + "': four layers, " + (plan.scenario == SoakScenario::LayerTransition ? "all four layers change clip every " + std::to_string(static_cast<int>(kSoakTransitionEvery)) + " s with a transition of " + std::to_string(static_cast<int>(kSoakTransitionSeconds)) + " s" : std::string("no events")) + ", the first " + std::to_string(kScenarioWarmupFrames) + " frames are not counted" : plan.media ? "media churn: a clip launch every " + std::to_string(plan.mediaEvery) + " s on a rotating layer, a layer cleared every " + std::to_string(plan.clearEvery) + " s, deck switch every " + std::to_string(plan.deckEvery) + " s, quality change every " + std::to_string(plan.qualityEvery) + " s" : "factory looks: a look change every " + std::to_string(plan.lookEvery) + " s, deck switch every " + std::to_string(plan.deckEvery) + " s, quality change every " + std::to_string(plan.qualityEvery) + " s";
    context.durationSeconds = plan.seconds;
    report["schema"] = kRunReportSchema;
    report["schemaVersion"] = kRunReportSchemaVersion;
    report["kind"] = plan.media ? "soak-media" : scenarioRun ? "perf-cell" : "soak";
    report["scenario"] = soakScenarioName(plan.scenario);
    report["conditions"] = runConditionsJson(context);
    report["renderer"] = context.graphics.renderer;
    report["resolution"] = std::to_string(engine.width()) + "x" + std::to_string(engine.height());
    report["plannedSeconds"] = plan.seconds;
    if (scenarioRun) {
        report["requestedResolution"] = kResolutions[plan.resolution].label;
        report["warmupFrames"] = kScenarioWarmupFrames;
        report["feedbackRateIndependent"] = engine.feedbackRateIndependent();
    }
    report["targetFps"] = pacer.targetFps();
    report["sampleSeconds"] = plan.sampleSeconds;
    report["finished"] = false;
    json samples = json::array();

    size_t lookIndex = 0;
    int lookChanges = 0;
    int deckSwitches = 0;
    int qualityChanges = 0;
    int qualityMode = 0;

    std::set<std::string> usedClips;
    std::set<std::string> usedEffects;
    long long mediaLaunches = 0;
    long long mediaClears = 0;
    size_t mediaCursor = 0;
    size_t clearCursor = 0;
    int faultsMax = 0;

    const int soakResolution = scenarioRun ? plan.resolution : engine.comp.resolution;
    std::string scenarioError;
    const auto prepareLook = [&]() {
        if (scenarioRun) {
            Composition cell;
            if (!buildScenario(plan.scenario, plan.resolution, cell, scenarioError)) {
                return;
            }
            engine.applyComposition(cell);
            engine.setResolutionIndex(soakResolution);
            engine.setFeedbackRateIndependent(plan.scenario == SoakScenario::FeedbackByTime);
            for (int l = 0; l < kScenarioLayers; ++l) {
                engine.trigger(l, 0);
            }
            noteUsage(engine.comp, usedClips, usedEffects);
            return;
        }
        Composition emptyLook;
        emptyLook.name = "Empty";
        engine.applyComposition(plan.media ? emptyLook : looks[lookIndex % looks.size()]);
        engine.setResolutionIndex(soakResolution);
        engine.duplicateActiveDeckTo(1);
        engine.comp.deckSettings.syncBeats = false;
        engine.comp.deckSettings.seconds = 0.5f;
        noteUsage(engine.comp, usedClips, usedEffects);
        ++lookIndex;
    };
    prepareLook();
    if (!scenarioError.empty()) {
        logLine("Soak test: " + scenarioError);
        return 1;
    }
    if (scenarioRun && (engine.width() != kResolutions[plan.resolution].width || engine.height() != kResolutions[plan.resolution].height)) {
        logLine(std::string("Soak test: the resolution ") + kResolutions[plan.resolution].label + " could not be set, the picture is " + std::to_string(engine.width()) + "x" + std::to_string(engine.height()));
        return 1;
    }
    if (scenarioRun) {
        report["resolution"] = std::to_string(engine.width()) + "x" + std::to_string(engine.height());
    }
    engine.setQuality(0, periodMs);

    FrameGuard guard;
    bool guardStarted = false;
    if (watchEnabled) {
        guardStarted = guard.start(watchParams, true, [](double silent) { logLine("Soak test: the render loop has not finished a frame for " + std::to_string(silent) + " s"); });
        if (!guardStarted) {
            logLine("Soak test: the picture watch could not start: " + guard.error());
        }
    }
    std::vector<int> faultState(faults.size(), 0);
    std::vector<double> faultStarted(faults.size(), -1.0);
    float faultSavedLevel = 1.0f;
    bool faultSavedBlackout = false;
    bool faultSavedPaused = false;
    GLuint blackenFramebuffer = 0;

    FrameStats windowStats(static_cast<size_t>(plan.fps * plan.sampleSeconds) + 64u);
    LogHistogram runStats;
    Series series;
    long long frames = 0;
    long long windowFrames = 0;
    long long overBudget = 0;
    long long windowOverBudget = 0;
    long long longFrames = 0;
    long long missedFrames = 0;
    long long droppedFrames = 0;
    double worstIntervalMs = 0.0;
    LogHistogram intervalStats;
    LogHistogram gpuStats;
    LogHistogram workCounted;
    LogHistogram workActive;
    LogHistogram workIdle;
    LogHistogram gpuActive;
    LogHistogram gpuIdle;
    GLuint gpuQuery = 0;
    int gpuSamples = 0;
    long long countedFrames = 0;
    long long transitionLaunches = 0;
    double nextLaunch = 1.0;
    double lastLaunch = -1.0;
    int transitionColumn = 0;
    if (scenarioRun) {
        while (glGetError() != GL_NO_ERROR) {
        }
        glGenQueries(1, &gpuQuery);
        if (glGetError() != GL_NO_ERROR) {
            gpuQuery = 0;
        }
    }
    bool haveLastStart = false;
    Clock::time_point lastFrameStart;
    int lastSecond = 0;

    const auto start = Clock::now();
    const auto seconds = [&](Clock::time_point stamp) { return std::chrono::duration<double>(stamp - start).count(); };
    double windowStart = 0.0;
    double windowCpuStart = platform::processCpuSeconds();
    const size_t rssStart = platform::processMemoryBytes();
    const size_t gpuStart = engine.gpuMemory().total();
    const int threadsStart = platform::processThreadCount();
    const int handlesStart = platform::processHandleCount();
    report["start"] = {{"rssBytes", rssStart}, {"gpuEstimateBytes", gpuStart}, {"threads", threadsStart}, {"handles", handlesStart}};

    for (;;) {
        const double elapsed = seconds(Clock::now());
        if (elapsed >= plan.seconds) {
            break;
        }
        const int second = static_cast<int>(elapsed);
        while (lastSecond < second) {
            ++lastSecond;
            const SoakEvents events = soakEventsAt(plan, lastSecond);
            if (events.look) {
                prepareLook();
                ++lookChanges;
            }
            if (events.media) {
                const int layer = static_cast<int>(mediaCursor % static_cast<size_t>(kLayerCount));
                const int clip = mediaClips[mediaCursor % mediaClips.size()];
                engine.comp.layers[static_cast<size_t>(layer)].setCell(0, clip);
                engine.trigger(layer, 0);
                noteUsage(engine.comp, usedClips, usedEffects);
                ++mediaCursor;
                ++mediaLaunches;
            }
            if (events.clear) {
                engine.clearLayer(static_cast<int>(clearCursor % static_cast<size_t>(kLayerCount)));
                ++clearCursor;
                ++mediaClears;
            }
            if (events.deck) {
                engine.switchDeck(engine.comp.activeDeck == 0 ? 1 : 0);
                ++deckSwitches;
            }
            if (events.quality) {
                qualityMode = (qualityMode + 1) % 3;
                engine.setQuality(qualityMode, periodMs);
                ++qualityChanges;
            }
        }

        if (plan.scenario == SoakScenario::LayerTransition && elapsed >= nextLaunch) {
            transitionColumn = 1 - transitionColumn;
            for (int l = 0; l < kLayerCount; ++l) {
                engine.trigger(l, transitionColumn);
            }
            lastLaunch = elapsed;
            nextLaunch += kSoakTransitionEvery;
            ++transitionLaunches;
        }

        bool skipRender = false;
        bool darken = false;
        for (size_t f = 0; f < faults.size(); ++f) {
            const SoakFault& fault = faults[f];
            const bool active = soakFaultActive(fault, elapsed);
            if (faultState[f] == 0 && active) {
                faultState[f] = 1;
                faultStarted[f] = elapsed;
                logLine(std::string("Soak test: injected fault '") + soakFaultName(fault.kind) + "' starts at " + std::to_string(elapsed) + " s for " + std::to_string(fault.seconds) + " s");
                if (fault.kind == SoakFaultKind::Fade) {
                    faultSavedLevel = engine.comp.master.level;
                } else if (fault.kind == SoakFaultKind::Blackout) {
                    faultSavedBlackout = engine.blackout;
                } else if (fault.kind == SoakFaultKind::Still) {
                    faultSavedPaused = engine.paused;
                } else if (fault.kind == SoakFaultKind::Stall) {
                    platform::sleepPrecise(fault.seconds);
                    faultState[f] = 2;
                }
            }
            if (faultState[f] == 1 && !active) {
                faultState[f] = 2;
                if (fault.kind == SoakFaultKind::Fade) {
                    engine.comp.master.level = faultSavedLevel;
                } else if (fault.kind == SoakFaultKind::Blackout) {
                    engine.blackout = faultSavedBlackout;
                } else if (fault.kind == SoakFaultKind::Still) {
                    engine.paused = faultSavedPaused;
                }
            }
            if (faultState[f] == 1) {
                switch (fault.kind) {
                case SoakFaultKind::Black: darken = true; break;
                case SoakFaultKind::Freeze: skipRender = true; break;
                case SoakFaultKind::Blackout: engine.blackout = true; break;
                case SoakFaultKind::Fade: engine.comp.master.level = static_cast<float>(soakFaultFadeLevel(fault, elapsed)); break;
                case SoakFaultKind::Still: engine.paused = true; break;
                case SoakFaultKind::Stall: break;
                }
            }
        }

        const auto frameStart = Clock::now();
        if (haveLastStart) {
            const double intervalMs = std::chrono::duration<double, std::milli>(frameStart - lastFrameStart).count();
            intervalStats.add(intervalMs);
            worstIntervalMs = std::max(worstIntervalMs, intervalMs);
            if (intervalMs > periodMs * 1.5) {
                ++missedFrames;
                droppedFrames += static_cast<long long>(intervalMs / periodMs) - 1;
            }
        }
        lastFrameStart = frameStart;
        haveLastStart = true;
        engine.setAudio(virtualAudio(engine.beat(), engine.time()));
        engine.update(period);
        if (gpuQuery != 0) {
            glBeginQuery(GL_TIME_ELAPSED, gpuQuery);
        }
        if (!skipRender) {
            engine.render();
        }
        if (gpuQuery != 0) {
            glEndQuery(GL_TIME_ELAPSED);
        }
        glFinish();
        const auto frameEnd = Clock::now();
        const double workMs = std::chrono::duration<double, std::milli>(frameEnd - frameStart).count();
        windowStats.add(workMs);
        runStats.add(workMs);
        if (scenarioRun && frames >= kScenarioWarmupFrames) {
            const bool active = plan.scenario != SoakScenario::LayerTransition || soakTransitionActive(elapsed, lastLaunch);
            workCounted.add(workMs);
            (active ? workActive : workIdle).add(workMs);
            ++countedFrames;
            if (gpuQuery != 0) {
                GLuint64 nanoseconds = 0;
                glGetQueryObjectui64v(gpuQuery, GL_QUERY_RESULT, &nanoseconds);
                if (nanoseconds > 0) {
                    const double gpuMs = static_cast<double>(nanoseconds) / 1.0e6;
                    gpuStats.add(gpuMs);
                    (active ? gpuActive : gpuIdle).add(gpuMs);
                    ++gpuSamples;
                }
            }
        }
        ++frames;
        ++windowFrames;
        if (workMs > periodMs) {
            ++overBudget;
            ++windowOverBudget;
        }
        if (workMs > periodMs * 2.0) {
            ++longFrames;
        }
        if (guardStarted) {
            if (darken) {
                blackenTexture(engine.outputTexture(), blackenFramebuffer);
            }
            guard.afterRender(engine);
        }

        const double now = seconds(frameEnd);
        const double deadline = pacer.nextDeadline(now);
        if (deadline > now) {
            platform::sleepPrecise(deadline - now);
        }

        const double sinceWindow = seconds(Clock::now()) - windowStart;
        if (sinceWindow >= plan.sampleSeconds) {
            const double cpu = platform::processCpuSeconds();
            const size_t rss = platform::processMemoryBytes();
            const size_t gpu = engine.gpuMemory().total();
            const int threads = platform::processThreadCount();
            const int handles = platform::processHandleCount();
            json sample;
            sample["t"] = seconds(Clock::now());
            sample["frames"] = windowFrames;
            sample["width"] = engine.width();
            sample["height"] = engine.height();
            sample["driftSeconds"] = soakScheduleDrift(sample["t"].get<double>(), frames, period);
            sample["workMs"] = summaryJson(windowStats.summary());
            sample["overBudget"] = windowOverBudget;
            sample["cpuPercentOfOneCore"] = sinceWindow > 0.0 ? (cpu - windowCpuStart) / sinceWindow * 100.0 : 0.0;
            sample["rssBytes"] = rss;
            sample["gpuEstimateBytes"] = gpu;
            sample["threads"] = threads;
            sample["handles"] = handles;
            const int faults = engine.playingFaults();
            faultsMax = std::max(faultsMax, faults);
            sample["playingFaults"] = faults;
            sample["look"] = plan.media ? std::string("media churn") : looks[(lookIndex + looks.size() - 1) % looks.size()].name;
            samples.push_back(sample);
            series.rss.push_back(static_cast<double>(rss) / kMegabyte);
            series.gpu.push_back(static_cast<double>(gpu) / kMegabyte);
            series.threads.push_back(threads);
            series.handles.push_back(handles);
            logLine("Soak " + std::to_string(static_cast<int>(sample["t"].get<double>())) + " s: work p95 " + std::to_string(sample["workMs"]["p95"].get<double>()) + " ms, over budget " + std::to_string(windowOverBudget) + ", RSS " + std::to_string(rss / (1024 * 1024)) + " MiB, GPU estimate " + std::to_string(gpu / (1024 * 1024)) + " MiB, threads " + std::to_string(threads) + ", handles " + std::to_string(handles));
            windowStats.clear();
            windowFrames = 0;
            windowOverBudget = 0;
            windowStart = seconds(Clock::now());
            windowCpuStart = cpu;
            json partial = report;
            if (guardStarted) {
                partial["picture"] = guard.json();
            }
            partial["samples"] = samples;
            partial["frames"] = frames;
            writeReport(partial, outputPath);
        }
    }

    const double wall = seconds(Clock::now());
    const double cpuTotal = platform::processCpuSeconds();
    report["wallSeconds"] = wall;
    report["frames"] = frames;
    report["achievedFps"] = wall > 0.0 ? static_cast<double>(frames) / wall : 0.0;
    report["resolutionAtEnd"] = std::to_string(engine.width()) + "x" + std::to_string(engine.height());
    const double drift = soakScheduleDrift(wall, frames, period);
    report["scheduleDriftSeconds"] = drift;
    report["scheduleDriftSecondsPerHour"] = soakDriftPerHour(drift, wall);
    report["workMs"] = runSummaryJson(runStats);
    report["overBudgetFrames"] = overBudget;
    report["overBudgetFraction"] = frames > 0 ? static_cast<double>(overBudget) / static_cast<double>(frames) : 0.0;
    report["longFrames"] = longFrames;
    report["intervalMs"] = runSummaryJson(intervalStats);
    report["missedFrames"] = missedFrames;
    report["estimatedDroppedFrames"] = droppedFrames;
    report["worstIntervalMs"] = worstIntervalMs;
    report["events"] = {{"lookChanges", lookChanges}, {"deckSwitches", deckSwitches}, {"qualityChanges", qualityChanges}};
    if (scenarioRun) {
        json cell;
        cell["countedFrames"] = countedFrames;
        cell["budgetMs"] = periodMs;
        cell["workMs"] = runSummaryJson(workCounted);
        cell["gpuTimer"] = {{"method", "GL_TIME_ELAPSED around Engine::render, read after glFinish"}, {"available", gpuSamples > 0}, {"samples", gpuSamples}};
        if (gpuSamples > 0) {
            cell["gpuMs"] = runSummaryJson(gpuStats);
        }
        if (plan.scenario == SoakScenario::LayerTransition) {
            cell["transitions"] = {{"launches", transitionLaunches}, {"seconds", kSoakTransitionSeconds}, {"every", kSoakTransitionEvery}};
            cell["workMsInTransition"] = runSummaryJson(workActive);
            cell["workMsOutsideTransition"] = runSummaryJson(workIdle);
            if (gpuSamples > 0) {
                cell["gpuMsInTransition"] = runSummaryJson(gpuActive);
                cell["gpuMsOutsideTransition"] = runSummaryJson(gpuIdle);
            }
            cell["layerFadeBytes"] = engine.layerFadeBytes();
        }
        report["cell"] = std::move(cell);
    }
    report["playingFaultsMax"] = faultsMax;
    if (plan.media) {
        mediaReport["launches"] = mediaLaunches;
        mediaReport["clears"] = mediaClears;
        report["media"] = std::move(mediaReport);
    }
    context.durationSeconds = wall;
    context.clips.assign(usedClips.begin(), usedClips.end());
    context.effects.assign(usedEffects.begin(), usedEffects.end());
    report["conditions"] = runConditionsJson(context);
    report["cpuSecondsTotal"] = cpuTotal;
    report["samples"] = samples;

    const bool judge = plan.seconds >= kMinJudgedSoakSeconds;
    const GrowthResult rss = assessGrowth(series.rss, 0.25, GrowthLimits{64.0, 0.10});
    const GrowthResult gpu = assessGrowth(series.gpu, 0.25, GrowthLimits{16.0, 0.05});
    const GrowthResult threads = assessGrowth(series.threads, 0.25, GrowthLimits{2.0, 0.0});
    const GrowthResult handles = assessGrowth(series.handles, 0.25, GrowthLimits{16.0, 0.0});
    json growth;
    growth["rss"] = growthJson(rss, "MiB", judge);
    growth["gpuEstimate"] = growthJson(gpu, "MiB", judge);
    growth["threads"] = growthJson(threads, "count", judge);
    growth["handles"] = growthJson(handles, "count", judge);
    report["growth"] = std::move(growth);
    report["judged"] = judge && rss.enough && gpu.enough && threads.enough && handles.enough;

    if (gpuQuery != 0) {
        glDeleteQueries(1, &gpuQuery);
    }
    GLenum glError = GL_NO_ERROR;
    int glErrors = 0;
    for (GLenum value = glGetError(); value != GL_NO_ERROR && glErrors < 16; value = glGetError()) {
        glError = value;
        ++glErrors;
    }
    report["glErrors"] = glErrors;
    if (glErrors > 0) {
        report["lastGlError"] = static_cast<int>(glError);
    }

    json picture;
    picture["enabled"] = watchEnabled;
    picture["strict"] = watchStrict;
    bool pictureOk = true;
    if (watchEnabled) {
        picture["available"] = guardStarted;
        picture["method"] = "32x18 luma probe of the output texture (8x8 taps per cell), read back through 3 pixel buffers with fences, one capture per interval, collect never waits";
        if (guardStarted) {
            guard.finish();
            const json watched = guard.json();
            for (auto it = watched.begin(); it != watched.end(); ++it) {
                picture[it.key()] = it.value();
            }
            pictureOk = guard.watch().report().ok();
            picture["watchdogAlarms"] = guard.watchdog().alarms();
        } else {
            picture["error"] = guard.error();
        }
    }
    json injected = json::array();
    for (size_t f = 0; f < faults.size(); ++f) {
        injected.push_back({{"kind", soakFaultName(faults[f].kind)}, {"atSeconds", faults[f].at}, {"seconds", faults[f].seconds}, {"applied", faultState[f] != 0}, {"startedSeconds", faultStarted[f]}});
    }
    picture["injected"] = injected;
    picture["ok"] = pictureOk;
    report["picture"] = std::move(picture);
    report["pictureOk"] = pictureOk;
    if (guardStarted) {
        guard.stop();
    }
    if (blackenFramebuffer != 0) {
        glDeleteFramebuffers(1, &blackenFramebuffer);
    }

    const bool leak = judge && (rss.leak || gpu.leak || threads.leak || handles.leak);
    report["leak"] = leak;
    report["passed"] = !leak && glErrors == 0 && frames > 0 && (!plan.media || faultsMax == 0) && (!watchStrict || pictureOk);
    report["finished"] = true;
    logLine("Soak test: " + std::to_string(frames) + " frames in " + std::to_string(wall) + " s, " + std::to_string(overBudget) + " over budget, " + (judge ? (leak ? "growth detected" : "no growth detected") : "too short to judge growth"));
    writeReport(report, outputPath);
    return report["passed"].get<bool>() ? 0 : 2;
}

}
