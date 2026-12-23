#include "app/offline_system.hpp"

#include "app/offline_controls.hpp"
#include "app/offline_sound.hpp"
#include "app/target_writer.hpp"
#include "control/timeline_system.hpp"
#include "core/cue_list.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <memory>
#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace nvj {

namespace {

using json = nlohmann::json;
using Steady = std::chrono::steady_clock;

constexpr double kIoTimeout = 60.0;
constexpr double kSaveEvery = 5.0;
constexpr int kMemoryCheckEvery = 12;

std::filesystem::path queuePath() {
    return std::filesystem::path(userDataDir()) / "offline_queue.json";
}

bool fileExists(const std::string& path) {
    std::error_code ec;
    return std::filesystem::exists(std::filesystem::u8path(path), ec);
}

void collectCells(const std::array<Layer, kLayerCount>& layers, std::set<int>& out) {
    for (const Layer& layer : layers) {
        for (int cell : layer.cells) {
            if (cell >= 0) {
                out.insert(cell);
            }
        }
    }
}

void note(std::vector<std::string>& names, const std::string& name) {
    if (!name.empty() && names.size() < offline::kInventoryNames && std::find(names.begin(), names.end(), name) == names.end()) {
        names.push_back(name);
    }
}

bool mouseIn(const EffectChain& chain) {
    for (const EffectSlot& slot : chain) {
        if (slot.effect < 0 || !slot.enabled) {
            continue;
        }
        for (const ParamAnimation& anim : slot.animations) {
            if (anim.source == AnimMouseX || anim.source == AnimMouseY) {
                return true;
            }
        }
    }
    return false;
}

bool followsMouse(const Composition& comp) {
    const bool layers = std::any_of(comp.layers.begin(), comp.layers.end(), [](const Layer& layer) { return mouseIn(layer.fx); });
    const bool groups = std::any_of(comp.groups.begin(), comp.groups.end(), [](const LayerGroup& group) { return mouseIn(group.fx); });
    const bool targets = std::any_of(comp.animations.begin(), comp.animations.end(), [](const TargetAnimation& item) { return item.anim.source == AnimMouseX || item.anim.source == AnimMouseY; });
    return layers || groups || targets || mouseIn(comp.master.fx);
}

bool namesClock(const std::string& code) {
    return code.find("iDate") != std::string::npos || code.find("uDate") != std::string::npos || code.find("uWallClock") != std::string::npos;
}

void surveyInputs(const NodeInputs& inputs, offline::ShowInventory& inv) {
    for (const NodeSignal& signal : inputs.signals) {
        inv.wallClock = inv.wallClock || signal.kind == NodeSignalKind::Clock || signal.kind == NodeSignalKind::Date;
        inv.liveNodes = inv.liveNodes || (signal.kind >= NodeSignalKind::MidiController && signal.kind <= NodeSignalKind::OscAddress);
    }
    for (const NodePicture& picture : inputs.pictures) {
        for (const char* token : {"{time}", "{seconds}", "{date}", "{countdown "}) {
            inv.wallClock = inv.wallClock || (picture.kind == NodePictureKind::Text && picture.name.find(token) != std::string::npos);
        }
    }
}

void surveyPlan(const std::shared_ptr<const ShaderPlan>& plan, offline::ShowInventory& inv) {
    if (!plan) {
        return;
    }
    inv.feedback = inv.feedback || plan->keepsState();
    inv.wallClock = inv.wallClock || namesClock(plan->common) || std::any_of(plan->passes.begin(), plan->passes.end(), [](const ShaderPassSource& pass) { return namesClock(pass.code); });
    surveyInputs(plan->node, inv);
}

void surveyEffect(const EffectDef& effect, offline::ShowInventory& inv) {
    inv.feedback = inv.feedback || effect.usesPrevious;
    surveyPlan(effect.plan, inv);
    surveyInputs(effect.node, inv);
}

void surveyTimeline(const Composition& comp, const OfflineTimeline& view, offline::ShowInventory& inv, std::set<int>& used) {
    const ShowTimeline& timeline = view.doc->timeline;
    offline::TimelineInventory& found = inv.timeline;
    found.loop = timeline.loop.usable() && timeline.loop.start < view.end && timeline.loop.end > view.start;
    found.cues = !view.doc->cues.empty();
    found.used = found.cues || !timeline.lanes.empty();
    for (const Cue& cue : view.doc->cues) {
        if (cue.seconds >= view.end) {
            continue;
        }
        if (!offlineCueAllowed(cue.target)) {
            note(found.liveCues, cue.target);
        } else if (controlTargetIndex(cue.target) < 0) {
            note(found.unknownTargets, cue.target);
        }
    }
    for (const Lane& lane : timeline.lanes) {
        if (!lane.muted && controlLaneKind(lane.target) == LaneKind::Refused) {
            note(found.unknownTargets, lane.target);
        }
    }
    for (const TimelineTrack& track : timeline.tracks) {
        found.used = found.used || !track.blocks.empty();
        if (track.muted) {
            continue;
        }
        for (const TimelineBlock& block : track.blocks) {
            const bool before = block.end() <= view.start;
            if (block.start >= view.end || (before && track.kind != TrackKind::Column)) {
                continue;
            }
            if (track.kind == TrackKind::Effect) {
                const int effect = effectIndexByName(block.source);
                if (effect < 0) {
                    note(found.missingEffects, block.source);
                } else {
                    surveyEffect(effectLibrary()[static_cast<size_t>(effect)], inv);
                }
                continue;
            }
            if (track.kind == TrackKind::Column) {
                const int column = std::atoi(block.source.c_str()) - 1;
                const bool filled = column >= 0 && column < comp.columnCount && std::any_of(comp.layers.begin(), comp.layers.end(), [column](const Layer& layer) { return layer.cells[static_cast<size_t>(column)] >= 0; });
                if (!filled) {
                    note(found.emptyColumns, block.source);
                }
                continue;
            }
            const int clip = clipIndexByName(block.source);
            if (clip < 0) {
                note(found.missingClips, block.source);
            } else {
                used.insert(clip);
            }
            const size_t layer = static_cast<size_t>(std::clamp(track.target, 1, kLayerCount) - 1);
            if (comp.layers[layer].locked) {
                note(found.lockedLayers, comp.layers[layer].name.empty() ? std::to_string(layer + 1) : comp.layers[layer].name);
            }
        }
    }
}

std::string describeTimes(double seconds) {
    const int total = static_cast<int>(std::max(seconds, 0.0));
    char text[32];
    std::snprintf(text, sizeof(text), "%d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
    return text;
}

}

std::string offlineTimelineText(const TimelineDoc& doc) {
    json node;
    node["timeline"] = timelineToJson(doc.timeline);
    node["cues"] = cuesToJson(doc.cues);
    return node.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool offlineTimelineFromText(const std::string& text, TimelineDoc& doc) {
    doc = TimelineDoc{};
    if (text.empty()) {
        return true;
    }
    const json node = json::parse(text, nullptr, false);
    if (node.is_discarded() || !node.is_object()) {
        return false;
    }
    const auto timeline = node.find("timeline");
    const auto cues = node.find("cues");
    if (timeline != node.end() && timeline->is_string() && !timelineFromJson(timeline->get<std::string>(), doc.timeline)) {
        return false;
    }
    if (cues != node.end() && cues->is_string() && !cuesFromJson(cues->get<std::string>(), doc.cues)) {
        return false;
    }
    return true;
}

std::string offlineSafeStem(const std::string& name) {
    std::string out;
    for (const char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isalnum(u) != 0 || c == '-' || c == '_') {
            out += c;
        } else if (c == ' ' || c == '.') {
            out += '_';
        }
        if (out.size() >= 48) {
            break;
        }
    }
    return out.empty() ? std::string("offline") : out;
}

double offlineRunStart(const TimelineDoc& doc, const offline::JobSpec& spec) {
    const double fps = static_cast<double>(std::max(spec.fps, 1));
    const double available = std::floor(spec.startSeconds * fps + 1.0e-6);
    const double warmup = std::clamp(static_cast<double>(spec.warmupFrames), 0.0, available);
    const double first = spec.startSeconds - warmup / fps;
    if (!spec.timeline) {
        return first;
    }
    const auto early = [first](double seconds) { return seconds < first - 1.0e-9; };
    const bool cue = spec.cues && std::any_of(doc.cues.begin(), doc.cues.end(), [&](const Cue& item) { return early(item.seconds); });
    const bool column = std::any_of(doc.timeline.tracks.begin(), doc.timeline.tracks.end(), [&](const TimelineTrack& track) {
        return track.kind == TrackKind::Column && !track.muted && std::any_of(track.blocks.begin(), track.blocks.end(), [&](const TimelineBlock& block) { return early(block.start); });
    });
    return cue || column ? 0.0 : first;
}

offline::ShowInventory offlineInventory(const Composition& comp, const OfflineContext& context, const OfflineTimeline& timeline) {
    offline::ShowInventory inv;
    std::set<int> used;
    collectCells(comp.layers, used);
    if (hasKeptLayers(comp)) {
        collectCells(captureDeck(comp).layers, used);
    }
    if (timeline.doc != nullptr) {
        surveyTimeline(comp, timeline, inv, used);
    }
    for (int d = 0; d < kDeckCount; ++d) {
        if (d != comp.activeDeck && comp.deckUsed[static_cast<size_t>(d)]) {
            collectCells(comp.decks[static_cast<size_t>(d)].layers, used);
        }
    }
    const std::vector<ClipDef>& library = clipLibrary();
    for (const int index : used) {
        if (index < 0 || static_cast<size_t>(index) >= library.size()) {
            continue;
        }
        const ClipDef& clip = library[static_cast<size_t>(index)];
        switch (clip.kind) {
        case ClipKind::Shader:
        case ClipKind::ShaderFile:
            ++inv.shaderClips;
            inv.wallClock = inv.wallClock || namesClock(clip.body);
            surveyPlan(clip.plan, inv);
            break;
        case ClipKind::BuiltinScene:
            ++inv.sceneClips;
            break;
        case ClipKind::ModelFile:
        case ClipKind::ScenePack:
            ++inv.sceneClips;
            inv.assets.push_back({"3D scene", clip.name, clip.path});
            break;
        case ClipKind::ImageFile:
            ++inv.imageClips;
            inv.assets.push_back({"Image", clip.name, clip.isFilePlaceholder() ? std::string("(no file)") : clip.path});
            break;
        case ClipKind::VideoFile:
            ++inv.videoClips;
            inv.assets.push_back({"Video", clip.name, clip.isFilePlaceholder() ? std::string("(no file)") : clip.path});
            break;
        case ClipKind::TextFile:
            ++inv.textClips;
            if (!clip.path.empty()) {
                inv.assets.push_back({"Text", clip.name, clip.path});
            }
            break;
        case ClipKind::ParticleClip:
            ++inv.particleClips;
            break;
        case ClipKind::SpoutSource:
            ++inv.spoutClips;
            break;
        case ClipKind::NdiSource:
        case ClipKind::CameraSource:
        case ClipKind::StreamSource:
            ++inv.liveClips;
            break;
        case ClipKind::PluginSource:
            ++inv.pluginClips;
            break;
        case ClipKind::RouteSource:
            ++inv.routeClips;
            break;
        case ClipKind::LineUpSource:
            ++inv.liveClips;
            break;
        case ClipKind::AudioFile:
            inv.assets.push_back({"Audio", clip.name, clip.isFilePlaceholder() ? std::string("(no file)") : clip.path});
            break;
        case ClipKind::Sequence:
        case ClipKind::Stack:
            inv.assets.push_back({"Clip list", clip.name, clip.path});
            break;
        }
    }
    const auto scanFx = [&](const EffectChain& slots) {
        const std::vector<EffectDef>& effects = effectLibrary();
        for (const EffectSlot& slot : slots) {
            if (slot.effect >= 0 && static_cast<size_t>(slot.effect) < effects.size() && slot.enabled) {
                surveyEffect(effects[static_cast<size_t>(slot.effect)], inv);
            }
        }
    };
    scanFx(comp.master.fx);
    for (const Layer& layer : comp.layers) {
        scanFx(layer.fx);
    }
    for (const LayerGroup& group : comp.groups) {
        scanFx(group.fx);
    }
    for (int d = 0; d < kDeckCount; ++d) {
        if (d != comp.activeDeck && comp.deckUsed[static_cast<size_t>(d)]) {
            scanFx(comp.decks[static_cast<size_t>(d)].master.fx);
            for (const Layer& layer : comp.decks[static_cast<size_t>(d)].layers) {
                scanFx(layer.fx);
            }
            for (const LayerGroup& group : comp.decks[static_cast<size_t>(d)].groups) {
                scanFx(group.fx);
            }
        }
    }
    inv.gpuParticles = context.gpuParticles && inv.particleClips > 0;
    inv.opticalFlow = context.opticalFlow;
    inv.personTracking = context.personTracking;
    inv.plugins = context.plugins;
    inv.liveAudio = context.liveAudio;
    inv.controlInput = context.controlInput;
    inv.netSync = context.netSync;
    inv.djShow = context.djShow;
    inv.events = context.events;
    inv.timecodeSource = context.timecodeSource;
    inv.soundPlugins = std::any_of(comp.audioPlugins.begin(), comp.audioPlugins.end(), [](const AudioPluginSlot& slot) { return !slot.plugin.empty() && !slot.bypass; });
    inv.mouse = followsMouse(comp);
    return inv;
}

struct OfflineSystem::Run {
    uint32_t id = 0;
    offline::JobSpec spec;
    Composition show;
    TimelineDoc doc;
    TimelineRunner runner;
    KnobRunner knobs;
    std::unique_ptr<OfflineControls> controls;
    WavData wav;
    bool hasWav = false;
    OfflineAudio audio;
    OfflineSound sound;
    std::array<float, 8> groupLevels{};
    int64_t total = 0;
    int64_t preroll = 0;
    int64_t ahead = 0;
    int64_t cursor = 0;
    double step = 0.0;
    double t0 = 0.0;
    double clock = 0.0;
    std::string path;
    std::string warnings;
    bool finishing = false;
    bool paused = false;
    Steady::time_point began;
    double renderSeconds = 0.0;
    double pausedSeconds = 0.0;
    size_t residentPeak = 0;
    int sinceMemory = 0;

    int64_t first() const { return ahead + preroll; }
    int64_t end() const { return ahead + preroll + total; }
};

OfflineSystem::OfflineSystem(Engine& engine) : engine_(engine) {}

OfflineSystem::~OfflineSystem() {
    shutdown();
}

void OfflineSystem::configure(const OfflineConfig& config) {
    config_ = config;
    config_.tickSeconds = std::clamp(config_.tickSeconds, offline::kShortestTickMilliseconds / 1000.0, offline::kLongestTickMilliseconds / 1000.0);
    config_.memoryLimitMb = std::clamp(config_.memoryLimitMb, offline::kShortestMemoryLimitMb, offline::kLongestMemoryLimitMb);
}

bool OfflineSystem::active() const {
    return run_ != nullptr;
}

uint32_t OfflineSystem::activeId() const {
    return run_ ? run_->id : 0;
}

bool OfflineSystem::enqueue(const offline::JobSpec& spec, const OfflineContext& context, std::string& problem, uint32_t* id) {
    if (!config_.enabled) {
        problem = "Offline rendering is switched off in the settings";
        return false;
    }
    uint32_t created = 0;
    if (!queue_.add(spec, problem, &created)) {
        return false;
    }
    auto compStore = std::make_unique<Composition>();
    Composition& comp = *compStore;
    std::string error;
    std::vector<offline::Finding> findings;
    if (compositionFromJson(spec.show, comp, error, nullptr)) {
        const offline::JobSpec& stored = queue_.find(created)->spec;
        TimelineDoc doc;
        if (!offlineTimelineFromText(stored.timelineText, doc)) {
            findings.push_back({offline::Severity::Blocking, "Timeline", "The timeline of this job cannot be read"});
        }
        const offline::ShowInventory inventory = offlineInventory(comp, context, {&doc, stored.startSeconds, stored.startSeconds + stored.durationSeconds});
        const std::vector<offline::Finding> checked = offline::auditShow(inventory, stored, fileExists);
        findings.insert(findings.end(), checked.begin(), checked.end());
    } else {
        findings.push_back({offline::Severity::Blocking, "Show", "The show of this job cannot be read: " + error});
    }
    queue_.setFindings(created, findings);
    dirty_ = true;
    if (id != nullptr) {
        *id = created;
    }
    return true;
}

void OfflineSystem::runQueue(bool run) {
    queue_.setHolding(!run);
    dirty_ = true;
}

bool OfflineSystem::start(uint32_t id, std::string& problem) {
    if (!config_.enabled) {
        problem = "Offline rendering is switched off in the settings";
        return false;
    }
    if (run_) {
        problem = "A job is already rendering";
        return false;
    }
    if (blocker_) {
        const std::string reason = blocker_();
        if (!reason.empty()) {
            problem = reason;
            return false;
        }
    }
    const offline::Job* job = queue_.find(id);
    if (job == nullptr) {
        problem = "The job does not exist";
        return false;
    }
    if (!queue_.start(id)) {
        problem = "The job cannot start from its current state";
        return false;
    }
    if (!begin(id, problem)) {
        queue_.fail(id, problem, std::string());
        dirty_ = true;
        run_.reset();
        return false;
    }
    dirty_ = true;
    return true;
}

bool OfflineSystem::begin(uint32_t id, std::string& problem) {
    const offline::Job* job = queue_.find(id);
    auto run = std::make_unique<Run>();
    run->id = id;
    run->spec = job->spec;
    const offline::JobSpec& spec = run->spec;
    run->total = offline::jobFrames(spec);
    run->step = offline::frameStep(spec.fps);

    if (spec.show.empty()) {
        problem = "The job has no show";
        return false;
    }
    std::vector<std::string> warnings;
    std::string error;
    if (!compositionFromJson(spec.show, run->show, error, &warnings)) {
        problem = "The show of this job cannot be read: " + error;
        return false;
    }
    if (!warnings.empty()) {
        std::string joined;
        for (size_t i = 0; i < warnings.size() && i < 6; ++i) {
            joined += (i == 0 ? "" : "; ") + warnings[i];
        }
        run->warnings = joined;
        if (!spec.allowMissing) {
            problem = "The show does not match the library: " + joined;
            return false;
        }
    }
    if (!offlineTimelineFromText(spec.timelineText, run->doc)) {
        problem = "The timeline of this job cannot be read";
        return false;
    }
    const std::vector<offline::Finding> findings = [&]() {
        const offline::ShowInventory inventory = offlineInventory(run->show, OfflineContext{}, {&run->doc, spec.startSeconds, spec.startSeconds + spec.durationSeconds});
        return offline::auditShow(inventory, spec, fileExists);
    }();
    for (const offline::Finding& finding : findings) {
        if (finding.severity == offline::Severity::Blocking) {
            problem = finding.area + ": " + finding.text;
            return false;
        }
    }
    if (spec.audio == offline::AudioMode::File) {
        if (!loadWav(spec.audioPath, run->wav, error)) {
            problem = "The audio file cannot be used: " + error;
            return false;
        }
        run->hasWav = true;
        if (offline::jobMixesClips(spec)) {
            run->wav = wavAtRate(run->wav, OfflineSound::kRate);
        }
    }

    const int fps = std::max(spec.fps, 1);
    const int64_t available = static_cast<int64_t>(std::floor(spec.startSeconds * static_cast<double>(fps) + 1.0e-6));
    run->preroll = std::clamp<int64_t>(spec.warmupFrames, 0, std::max<int64_t>(available, 0));
    run->t0 = spec.startSeconds - static_cast<double>(run->preroll) / static_cast<double>(fps);
    if (offlineRunStart(run->doc, spec) < run->t0) {
        run->ahead = std::max<int64_t>(available, 0) - run->preroll;
        run->t0 = std::max(spec.startSeconds - static_cast<double>(available) / static_cast<double>(fps), 0.0);
    }
    const double soundStart = spec.startSeconds - static_cast<double>(run->preroll) / static_cast<double>(fps);

    std::string folder = spec.folder;
    if (folder.empty()) {
        folder = (std::filesystem::path(userDataDir()) / "offline").string();
    }
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(folder), ec);
    if (ec) {
        problem = "The output folder cannot be created";
        return false;
    }
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::string fileName = recordFileName(spec.profile, local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec);
    const std::string stem = offlineSafeStem(spec.name) + "_job" + std::to_string(id);
    fileName = stem + fileName.substr(fileName.rfind('.'));
    run->path = uniqueRecordPath(folder, fileName, fileExists);
    if (run->path.empty()) {
        problem = "No free file name in the output folder";
        return false;
    }

    if (starting_) {
        starting_();
    }
    Engine::OfflineOptions options;
    options.width = spec.width;
    options.height = spec.height;
    options.alpha = spec.alpha;
    options.startSeconds = run->ahead > 0 ? 0.0 : run->t0;
    if (!engine_.beginOffline(run->show, options, error)) {
        problem = error;
        return false;
    }

    const RecordSettings settings = offline::recordSettingsFor(spec);
    std::string detail;
    const int audioRate = run->hasWav ? run->wav.sampleRate : OfflineSound::kRate;
    if (!recorder_.startExact(settings, spec.width, spec.height, offline::jobSound(spec) ? audioRate : 0, run->path, error, detail)) {
        engine_.endOffline();
        problem = error + (detail.empty() ? std::string() : " (" + detail + ")");
        return false;
    }

    run->audio.begin(run->hasWav ? &run->wav : nullptr, spec.fps, run->t0);
    if (offline::jobMixesClips(spec)) {
        run->sound.begin(spec.fps, soundStart, spec.clipSound && run->hasWav ? &run->wav : nullptr);
    }

    TimelineConfig timeline;
    timeline.enabled = spec.timeline;
    timeline.source = TimelineSourceChoice::Transport;
    timeline.lost = LostPolicy::Hold;
    timeline.override = OverridePolicy::NextSegment;
    timeline.cues = spec.cues;
    run->doc.timeline.loop.enabled = false;
    run->runner.configure(timeline);
    run->runner.seek(options.startSeconds);
    run->runner.play();
    run->controls = std::make_unique<OfflineControls>(engine_, spec.selectedLayer, spec.selectedColumn);
    if (spec.timeline) {
        const Run* running = run.get();
        run->controls->setHeld([running](const std::string& id) { return timelineHolds(running->runner, running->doc.timeline, id); });
    }
    engine_.autopilotSuspended = false;
    engine_.selectedLayer = run->controls->selectedLayer();

    run->began = Steady::now();
    run_ = std::move(run);
    note_.clear();
    logLine("Offline render " + std::to_string(id) + " started: " + run_->path);
    return true;
}

bool OfflineSystem::pause() {
    if (!run_ || run_->finishing || run_->paused) {
        return false;
    }
    if (!queue_.pause(run_->id)) {
        return false;
    }
    run_->paused = true;
    run_->renderSeconds += std::chrono::duration<double>(Steady::now() - run_->began).count();
    dirty_ = true;
    return true;
}

bool OfflineSystem::resume() {
    if (!run_ || !run_->paused) {
        return false;
    }
    if (!queue_.resume(run_->id)) {
        return false;
    }
    run_->paused = false;
    run_->began = Steady::now();
    dirty_ = true;
    return true;
}

bool OfflineSystem::cancel() {
    if (!run_) {
        return false;
    }
    const uint32_t id = run_->id;
    recorder_.cancel();
    recorder_.shutdown(10.0);
    engine_.endOffline();
    queue_.cancel(id);
    run_.reset();
    dirty_ = true;
    note_ = "The render was cancelled.";
    logLine("Offline render " + std::to_string(id) + " cancelled");
    return true;
}

void OfflineSystem::abort(const std::string& error, const std::string& detail) {
    if (!run_) {
        return;
    }
    const uint32_t id = run_->id;
    const std::string report = reportNote(*run_);
    recorder_.cancel();
    recorder_.shutdown(10.0);
    engine_.endOffline();
    queue_.fail(id, error, detail.empty() ? report : detail + "\n" + report);
    run_.reset();
    dirty_ = true;
    note_ = error;
    logLine("Offline render " + std::to_string(id) + " failed: " + error);
}

void OfflineSystem::conclude(offline::JobState state, const std::string& error, const std::string& detail) {
    if (!run_) {
        return;
    }
    const uint32_t id = run_->id;
    const RecordStatus status = recorder_.status();
    lastStatus_ = status;
    const std::string report = reportNote(*run_);
    engine_.endOffline();
    if (state == offline::JobState::Done) {
        queue_.progress(id, run_->total, run_->renderSeconds, status.bytes);
        queue_.finish(id, run_->path, status.bytes);
        if (offline::Job* job = queue_.find(id)) {
            job->detail = detail.empty() ? report : detail + "\n" + report;
        }
        note_ = "Finished: " + run_->path;
    } else {
        queue_.fail(id, error, detail.empty() ? report : detail + "\n" + report);
        note_ = error;
    }
    recorder_.shutdown(10.0);
    run_.reset();
    dirty_ = true;
}

std::string OfflineSystem::reportNote(const Run& run) const {
    std::ostringstream out;
    out << "Frames written: " << std::max<int64_t>(run.cursor - run.first(), 0) << " of " << run.total;
    if (run.preroll > 0) {
        out << "\nWarm-up frames: " << run.preroll;
    }
    out << "\nWaits for loading: " << engine_.offlineWaits() << "\nLoading timeouts: " << engine_.offlineTimeouts() << "\nLive clips skipped: " << engine_.offlineSkippedLive() << "\nVideo frames not exact: " << engine_.offlineVideoMisses();
    if (run.sound.underruns() > 0) {
        out << "\nSound gaps: " << run.sound.underruns();
    }
    if (!run.warnings.empty()) {
        out << "\nLibrary: " << run.warnings;
    }
    return out.str();
}

void OfflineSystem::playShow(double seconds, double dt) {
    Run& run = *run_;
    OfflineControls& controls = *run.controls;
    engine_.mouseX = 0.5f;
    engine_.mouseY = 0.5f;
    engine_.setDrawingOverlay(0);
    engine_.setAudioInputs(AudioInputBands{});
    engine_.setMixxx(MixxxSignals{});
    engine_.setTimecode(run.spec.timecode, seconds);
    controls.beginStep(dt);
    if (run.spec.timeline) {
        TimelineInputs inputs;
        inputs.clock = seconds;
        run.runner.update(inputs, run.doc.timeline, run.doc.cues, controls);
        FollowTick tick;
        tick.position = run.runner.position();
        tick.wall = seconds;
        tick.advancing = true;
        tick.exact = true;
        if (controls.blocks().update(run.doc.timeline, tick, true)) {
            run.runner.writeAgain(run.doc.timeline, controls);
        }
    }
    if (knobsInUse(engine_.comp.modulators.knobs)) {
        run.knobs.update(engine_.comp.modulators.knobs, engine_.comp.activeDeck, true, controls);
    }
    controls.finishStep();
    writeTargetAnimations(engine_, controls.router(), controls.selectedLayer());
    engine_.update(dt);
}

bool OfflineSystem::renderFrame(std::string& error) {
    Run& run = *run_;
    const int64_t n = run.cursor;
    const double now = run.t0 + offline::frameTime(n, run.spec.fps);
    const bool drawn = n >= run.ahead;
    const int64_t shown = n - run.ahead;
    const bool mixes = offline::jobMixesClips(run.spec);
    if (n == 0 && run.ahead > 0 && now > 1.0e-9) {
        engine_.setAudio(run.audio.features());
        playShow(0.0, 0.0);
    }
    if (drawn || run.spec.audio == offline::AudioMode::File) {
        run.audio.step(n);
    }
    if (run.spec.audio == offline::AudioMode::Demo) {
        engine_.setAudio(AudioFeatures{});
    } else {
        engine_.setAudio(run.spec.audio == offline::AudioMode::Clips && drawn ? run.sound.features() : run.audio.features());
    }
    playShow(now, n == 0 && run.ahead == 0 ? 0.0 : now - run.clock);
    run.clock = now;
    if (!drawn) {
        ++run.cursor;
        return true;
    }
    if (prepare_) {
        prepare_();
    }
    if (run.spec.vrslStrip && strip_) {
        strip_();
    }
    engine_.render();
    if (mixes) {
        run.sound.render(engine_, shown);
        const float keep = std::exp(-static_cast<float>(run.step) / 0.12f);
        const std::array<float, 8> heard = run.sound.groupLevels();
        for (size_t g = 0; g < heard.size(); ++g) {
            run.groupLevels[g] = std::max(heard[g], run.groupLevels[g] * keep);
        }
        engine_.setGroupSound(run.groupLevels);
    }

    if (n >= run.first()) {
        const int64_t index = n - run.first();
        const GLuint texture = engine_.routedTexture(routing::SenderKind::Recording);
        if (!recorder_.captureExact(texture, engine_.width(), engine_.height(), index, kIoTimeout, error)) {
            return false;
        }
        if (offline::jobSound(run.spec)) {
            const double wall = offline::frameTime(index + 1, run.spec.fps);
            const float* sound = run.spec.clipSound ? run.sound.stereo().data() : run.audio.stereo();
            const size_t frames = run.spec.clipSound ? run.sound.stereo().size() / 2 : run.audio.sampleCount();
            if (!recorder_.pushStereoExact(sound, frames, wall, kIoTimeout)) {
                error = "The encoder did not take the sound in time";
                return false;
            }
        }
    }
    ++run.cursor;
    return true;
}

void OfflineSystem::pollFinish() {
    const RecordEvent event = recorder_.service();
    if (event == RecordEvent::None) {
        return;
    }
    const RecordStatus status = recorder_.status();
    if (event == RecordEvent::Finished) {
        std::string detail = status.audioNote;
        if (status.dropped() > 0 || status.missedSlots > 0 || status.surplusFrames > 0) {
            detail += std::string(detail.empty() ? "" : "\n") + "The encoder reported dropped or repeated frames. The file is not exact.";
        }
        if (status.audioOverruns > 0) {
            detail += std::string(detail.empty() ? "" : "\n") + "The sound buffer overflowed. Number of times: " + std::to_string(status.audioOverruns);
        }
        conclude(offline::JobState::Done, std::string(), detail);
    } else if (event == RecordEvent::Failed) {
        conclude(offline::JobState::Failed, status.error.empty() ? std::string("The encoder failed") : status.error, status.detail);
    } else {
        conclude(offline::JobState::Failed, "The encoder was cancelled", std::string());
    }
}

void OfflineSystem::service() {
    if (run_ && !run_->paused) {
        Run& run = *run_;
        if (run.finishing) {
            pollFinish();
        } else {
            const auto began = Steady::now();
            const double budget = config_.tickSeconds;
            std::string error;
            bool failed = false;
            const int64_t last = run.end();
            while (run.cursor < last) {
                if (!renderFrame(error)) {
                    failed = true;
                    break;
                }
                if (++run.sinceMemory >= kMemoryCheckEvery) {
                    run.sinceMemory = 0;
                    const size_t resident = platform::processMemoryBytes();
                    run.residentPeak = std::max(run.residentPeak, resident);
                    const size_t limit = static_cast<size_t>(config_.memoryLimitMb) * 1024u * 1024u;
                    if (resident > limit) {
                        error = "The memory limit was reached. Limit in MB: " + std::to_string(config_.memoryLimitMb);
                        failed = true;
                        break;
                    }
                }
                if (std::chrono::duration<double>(Steady::now() - began).count() >= budget) {
                    break;
                }
            }
            if (failed) {
                abort(error, std::string());
            } else if (run.cursor >= last) {
                std::string finishError;
                if (recorder_.finishExact(offline::frameTime(run.total, run.spec.fps), finishError)) {
                    run.finishing = true;
                    run.renderSeconds += std::chrono::duration<double>(Steady::now() - run.began).count();
                    run.began = Steady::now();
                } else {
                    abort(finishError, std::string());
                }
            }
            if (run_) {
                const double seconds = run_->renderSeconds + (run_->paused ? 0.0 : std::chrono::duration<double>(Steady::now() - run_->began).count());
                const RecordStatus status = recorder_.status();
                queue_.progress(run_->id, std::max<int64_t>(run_->cursor - run_->first(), 0), seconds, status.bytes);
            }
        }
    } else if (!run_ && !queue_.holding() && config_.enabled) {
        const uint32_t next = queue_.nextQueued();
        if (next != 0) {
            std::string problem;
            if (!start(next, problem)) {
                note_ = problem;
                queue_.setHolding(true);
            }
        }
    }
    saveClock_ += 1.0 / 60.0;
    if (dirty_ && saveClock_ >= kSaveEvery) {
        saveClock_ = 0.0;
        save();
    }
}

void OfflineSystem::shutdown() {
    if (run_) {
        const uint32_t id = run_->id;
        recorder_.cancel();
        recorder_.shutdown(10.0);
        engine_.endOffline();
        run_.reset();
        if (offline::Job* job = queue_.find(id)) {
            if (job->state == offline::JobState::Running || job->state == offline::JobState::Paused) {
                job->state = offline::JobState::Interrupted;
            }
        }
        dirty_ = true;
    }
    recorder_.shutdown(10.0);
    if (dirty_) {
        save();
    }
}

OfflineLive OfflineSystem::live() const {
    OfflineLive out;
    if (!run_) {
        out.note = note_;
        return out;
    }
    const Run& run = *run_;
    out.id = run.id;
    out.state = run.paused ? offline::JobState::Paused : offline::JobState::Running;
    out.done = std::max<int64_t>(run.cursor - run.first(), 0);
    out.total = run.total;
    out.before = std::max<int64_t>(run.first() - run.cursor, 0);
    out.finishing = run.finishing;
    const double elapsed = run.renderSeconds + (run.paused ? 0.0 : std::chrono::duration<double>(Steady::now() - run.began).count());
    out.framesPerSecond = elapsed > 0.05 ? static_cast<double>(run.cursor) / elapsed : 0.0;
    const int64_t left = run.end() - run.cursor;
    out.etaSeconds = out.framesPerSecond > 0.0 ? static_cast<double>(std::max<int64_t>(left, 0)) / out.framesPerSecond : 0.0;
    out.residentMb = static_cast<double>(platform::processMemoryBytes()) / (1024.0 * 1024.0);
    out.residentPeakMb = static_cast<double>(run.residentPeak) / (1024.0 * 1024.0);
    out.waits = engine_.offlineWaits();
    out.timeouts = engine_.offlineTimeouts();
    out.skippedLive = engine_.offlineSkippedLive();
    out.videoMisses = engine_.offlineVideoMisses();
    out.note = describeTimes(out.etaSeconds);
    return out;
}

bool OfflineSystem::load() {
    std::ifstream file(queuePath(), std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    offline::Queue loaded;
    std::string problem;
    if (!offline::queueFromJson(buffer.str(), loaded, problem)) {
        std::error_code ec;
        std::filesystem::path damaged = queuePath();
        damaged += ".damaged";
        std::filesystem::copy_file(queuePath(), damaged, std::filesystem::copy_options::overwrite_existing, ec);
        logLine("The offline render queue could not be read. A copy was kept as offline_queue.json.damaged");
        return false;
    }
    loaded.recover();
    loaded.setHolding(true);
    queue_ = loaded;
    return true;
}

bool OfflineSystem::save() {
    std::error_code ec;
    std::filesystem::create_directories(queuePath().parent_path(), ec);
    std::filesystem::path temporary = queuePath();
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file << offline::queueToJson(queue_);
        if (!file) {
            return false;
        }
    }
    std::filesystem::rename(temporary, queuePath(), ec);
    if (ec) {
        std::filesystem::remove(queuePath(), ec);
        std::filesystem::rename(temporary, queuePath(), ec);
    }
    dirty_ = ec ? true : false;
    return !ec;
}

}
