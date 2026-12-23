#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "app/value_column.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/record_plan.hpp"
#include "core/utf.hpp"
#include "media/video_recorder.hpp"
#include "render/clip_library.hpp"
#include "render/media_player.hpp"

#include <memory>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <array>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <string>
#include <system_error>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

constexpr float kLabelColumn = 200.0f;

struct SizeChoice {
    int width;
    int height;
    const char* label;
};

constexpr SizeChoice kSizes[] = {
    {1280, 720, "1280 x 720"},
    {1920, 1080, "1920 x 1080"},
    {2560, 1440, "2560 x 1440"},
    {3840, 2160, "3840 x 2160"},
};
constexpr int kSizeCount = 4;
constexpr int kSizeCustom = kSizeCount;

bool offered(const PictureSize& show) {
    return std::any_of(std::begin(kSizes), std::end(kSizes), [&show](const SizeChoice& size) { return size.width == show.width && size.height == show.height; });
}

void useShowShape(const PictureSize& show, int& choice, int& width, int& height) {
    if (show.width * 9 != show.height * 16) {
        choice = kSizeCustom;
        width = show.width;
        height = show.height;
    }
}

std::string fixed(double value, int digits) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, value);
    return buffer;
}

std::string clockOf(double seconds) {
    const int total = static_cast<int>(std::max(seconds, 0.0));
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
    return buffer;
}

std::string sizeText(uint64_t bytes) {
    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    if (mb >= 1024.0) {
        return fixed(mb / 1024.0, 1) + " GB";
    }
    return fixed(mb, 0) + " MB";
}

void rowLabel(const char* label) {
    ImGui::TextDisabled("%s", label);
    ui::toValueColumn(kLabelColumn);
}

void valueRow(const char* label, const std::string& value, const ImVec4* color = nullptr) {
    rowLabel(label);
    if (color != nullptr) {
        ImGui::PushStyleColor(ImGuiCol_Text, *color);
    }
    ImGui::TextWrapped("%s", value.c_str());
    if (color != nullptr) {
        ImGui::PopStyleColor();
    }
}

const char* profileName(RecordProfile profile) {
    switch (profile) {
    case RecordProfile::H264Software:
        return "H.264, MP4";
    case RecordProfile::H264Hardware:
        return "H.264, MP4 (GPU)";
    case RecordProfile::HevcHardware:
        return "HEVC, MP4 (GPU)";
    case RecordProfile::ProResHq:
        return "ProRes 422 HQ, MOV";
    case RecordProfile::ProRes4444:
        return "ProRes 4444, MOV";
    case RecordProfile::Hap:
        return "HAP, MOV";
    case RecordProfile::HapAlpha:
        return "HAP Alpha, MOV";
    case RecordProfile::HapQ:
        return "HAP Q, MOV";
    case RecordProfile::MotionJpeg:
        return "Motion JPEG, MOV";
    case RecordProfile::Ffv1:
        return "FFV1, MKV";
    case RecordProfile::Vp9:
        return "VP9, MKV";
    }
    return "";
}

const char* stateLabel(offline::JobState state) {
    switch (state) {
    case offline::JobState::Queued:
        return tr("Waiting");
    case offline::JobState::Running:
        return tr("Rendering");
    case offline::JobState::Paused:
        return tr("Paused");
    case offline::JobState::Done:
        return tr("Done");
    case offline::JobState::Failed:
        return tr("Failed");
    case offline::JobState::Cancelled:
        return tr("Cancelled");
    case offline::JobState::Interrupted:
        return tr("Interrupted");
    }
    return "";
}

const ImVec4* stateColor(offline::JobState state) {
    switch (state) {
    case offline::JobState::Done:
        return &kGood;
    case offline::JobState::Failed:
        return &kBad;
    case offline::JobState::Cancelled:
    case offline::JobState::Interrupted:
    case offline::JobState::Paused:
        return &kWarn;
    default:
        return nullptr;
    }
}

std::string translateLines(const std::string& text) {
    std::string out;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = text.find('\n', start);
        const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (!out.empty()) {
            out += "\n";
        }
        out += trMessage(line);
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return out;
}

void drawFindings(const std::vector<offline::Finding>& findings) {
    for (const offline::Finding& finding : findings) {
        const ImVec4* color = finding.severity == offline::Severity::Blocking ? &kBad : (finding.severity == offline::Severity::Warning ? &kWarn : nullptr);
        if (color != nullptr) {
            ImGui::PushStyleColor(ImGuiCol_Text, *color);
        }
        ImGui::TextWrapped("%s: %s", trMessage(finding.area).c_str(), trMessage(finding.text).c_str());
        if (color != nullptr) {
            ImGui::PopStyleColor();
        }
    }
}

}

void App::configureOffline() {
    OfflineConfig config;
    config.enabled = settings_.offlineEnabled;
    config.tickSeconds = static_cast<double>(settings_.offlineTickMs) / 1000.0;
    config.memoryLimitMb = settings_.offlineMemoryMb;
    offline_.configure(config);
}

void App::drawOfflineStrip() {
    DmxConfig dmx = settings_.dmx;
    normalizeDmx(dmx);
    DmxUniverses universes{};
    computeDmx(dmx, [this](int id) { return engine_.sourceValue(id); }, universes, dmx.lightLevel);
    const StripShape shape = stripShape(dmx);
    offlineGrid_.resize(static_cast<size_t>(kVrslCells) * kVrslColors);
    renderStrip(universes, shape, offlineGrid_.data());
    engine_.setDmxStrip(true, shape, offlineGrid_.data());
    engine_.setDmxStripOnPicture(true);
}

OfflineContext App::offlineContext() const {
    OfflineContext context;
    context.liveAudio = audioHub_.anyLiveDevice();
    context.controlInput = settings_.oscEnabled || settings_.apiEnabled || !settings_.midiDevice.empty();
    context.netSync = settings_.netSyncRole != "off";
    context.djShow = settings_.djShowMode != "off";
    context.events = settings_.eventMode != "off";
    context.timecodeSource = settings_.timelineSource == "timecode" || settings_.syncMode == "timecode";
    context.plugins = plugins_ != nullptr && plugins_->runningInstances() > 0;
    context.personTracking = settings_.personMode != "off";
    context.opticalFlow = settings_.flowMode != "off";
    context.gpuParticles = settings_.gpuParticles;
    return context;
}

void App::renderClipToFile(int layerIndex, int column) {
    if (layerIndex < 0 || layerIndex >= kLayerCount || column < 0 || column >= kColumnCount) {
        return;
    }
    const Layer& source = engine_.comp.layers[static_cast<size_t>(layerIndex)];
    const int clip = source.cells[static_cast<size_t>(column)];
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
        toast(tr("The selected cell is empty"));
        return;
    }
    auto onlyStore = std::make_unique<Composition>(engine_.comp);
    Composition& only = *onlyStore;
    only.keptHome = noKeptLayers();
    for (int l = 0; l < kLayerCount; ++l) {
        Layer& layer = only.layers[static_cast<size_t>(l)];
        if (l != layerIndex) {
            layer.activeColumn = -1;
            layer.triggerFirst = false;
            continue;
        }
        layer.activeColumn = column;
        layer.opacity = 1.0f;
        layer.mix = 1.0f;
        layer.bypass = false;
        layer.solo = false;
        layer.maskMode = MaskOff;
        layer.bus = MixBus::Neutral;
        layer.group = 0;
    }
    only.master = Master{};
    only.crossfader = Crossfader{};
    only.deckUsed.fill(false);
    only.deckUsed[static_cast<size_t>(only.activeDeck)] = true;
    only.deckSettings.autoCycle = false;
    if (!offlineSoundKnown_) {
        useShowShape(pictureSizeOf(engine_.comp.resolution), offlineSizeChoice_, offlineWidth_, offlineHeight_);
    }
    offline::JobSpec spec = offlineSpecFromShow();
    spec.name = utf::cut(library[static_cast<size_t>(clip)].name, offline::kNameLimit);
    spec.timeline = false;
    spec.clipSound = settings_.clipAudio && (library[static_cast<size_t>(clip)].kind == ClipKind::VideoFile || library[static_cast<size_t>(clip)].isAudio());
    spec.startSeconds = 0.0;
    double seconds = 10.0;
    if (const MediaPlayer* player = engine_.mediaPlayer(clip)) {
        if (player->controllable()) {
            const double length = player->playhead().length();
            const double speed = std::fabs(static_cast<double>(source.playback[static_cast<size_t>(column)].speed));
            if (length > 0.05 && speed > 0.01) {
                seconds = std::clamp(length / speed, 0.5, 3600.0);
            }
        }
    }
    spec.durationSeconds = seconds;
    spec.show = compositionToJson(only);
    const offline::SpecCheck check = offline::checkSpec(spec);
    if (!check.valid) {
        warn(trMessage(check.problem));
        return;
    }
    std::string problem;
    uint32_t id = 0;
    if (offline_.enqueue(check.spec, offlineContext(), problem, &id)) {
        offlineOpen_ = true;
        offlineShowQueue_ = true;
        offlineSelected_ = id;
        offlineMessage_ = tr("The job was added to the queue.");
        toast(std::string(tr("Clip render added to the queue: ")) + spec.name);
    } else {
        warn(trMessage(problem));
    }
}

offline::JobSpec App::offlineSpecFromShow(bool withShow) const {
    offline::JobSpec spec;
    spec.name = offlineName_;
    spec.folder = offlineFolder_[0] != '\0' ? std::string(offlineFolder_) : settings_.offlineFolder;
    spec.profile = static_cast<RecordProfile>(std::clamp(offlineProfile_, 0, kRecordProfileCount - 1));
    spec.width = offlineWidth_;
    spec.height = offlineHeight_;
    spec.fps = offlineFps_;
    spec.quality = offlineQuality_;
    spec.alpha = offlineAlpha_;
    spec.startSeconds = offlineStart_;
    spec.durationSeconds = offlineLength_;
    spec.audio = static_cast<offline::AudioMode>(std::clamp(offlineAudioMode_, 0, 3));
    spec.audioPath = offlineAudioPath_;
    spec.clipSound = offlineClipSound_;
    spec.timeline = offlineTimeline_;
    spec.cues = settings_.cuesEnabled;
    spec.timecode = offlineTimecode_;
    spec.vrslStrip = offlineStrip_;
    spec.allowMissing = offlineAllowMissing_;
    spec.warmupFrames = offlineWarmup_;
    spec.selectedLayer = selectedLayer_;
    spec.selectedColumn = selectedColumn_;
    spec.show = withShow ? compositionToJson(engine_.comp) : std::string("{}");
    spec.timelineText = withShow ? offlineTimelineText(timeline_.capture(sync_)) : std::string();
    return spec;
}

void App::drawOfflineLive() {
    const std::string title = std::string(tr("Offline render running")) + "###offlineRunning";
    if (!ImGui::IsPopupOpen("###offlineRunning")) {
        ImGui::OpenPopup("###offlineRunning");
    }
    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(ui::px(560.0f), 0.0f), ImGuiCond_Always);
    if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        return;
    }
    const OfflineLive live = offline_.live();
    const offline::Job* job = offline_.queue().find(live.id);
    if (job != nullptr) {
        ImGui::TextUnformatted(job->spec.name.c_str());
    }
    ImGui::TextWrapped("%s", tr("The show is locked while this render runs, so nothing can change it. The output windows show the render. MIDI, OSC and the web interface wait until it is done."));
    const double fraction = live.total > 0 ? static_cast<double>(live.done) / static_cast<double>(live.total) : 0.0;
    char overlay[96];
    std::snprintf(overlay, sizeof(overlay), "%lld / %lld", static_cast<long long>(live.done), static_cast<long long>(live.total));
    ImGui::ProgressBar(static_cast<float>(std::clamp(fraction, 0.0, 1.0)), ImVec2(-1.0f, 0.0f), overlay);
    if (live.finishing) {
        valueRow(tr("State"), tr("Saving the file..."), &kWarn);
    } else {
        valueRow(tr("State"), live.state == offline::JobState::Paused ? tr("Paused") : tr("Rendering"), live.state == offline::JobState::Paused ? &kWarn : nullptr);
        if (live.before > 0) {
            valueRow(tr("Frames before the start"), std::to_string(live.before));
        }
        valueRow(tr("Speed"), fixed(live.framesPerSecond, 1) + " " + tr("frames per second"));
        valueRow(tr("Time left"), clockOf(live.etaSeconds));
    }
    valueRow(tr("Memory"), fixed(live.residentMb, 0) + " MB (" + tr("highest") + " " + fixed(live.residentPeakMb, 0) + " MB)");
    valueRow(tr("Waits for loading"), std::to_string(live.waits));
    if (live.timeouts > 0) {
        valueRow(tr("Loading timeouts"), std::to_string(live.timeouts), &kWarn);
    }
    if (live.skippedLive > 0) {
        valueRow(tr("Live clips skipped"), std::to_string(live.skippedLive), &kWarn);
    }
    if (live.videoMisses > 0) {
        valueRow(tr("Video frames not exact"), std::to_string(live.videoMisses), &kWarn);
    }
    ImGui::Spacing();
    ImGui::BeginDisabled(live.finishing);
    if (live.state == offline::JobState::Paused) {
        if (ImGui::Button(tr("Continue"))) {
            offline_.resume();
        }
    } else if (ImGui::Button(tr("Pause"))) {
        offline_.pause();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Cancel the render"))) {
        offline_.cancel();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::EndPopup();
}

void App::drawOfflineNewJob() {
    if (!recordCapsKnown_ && !recordProbe_.valid()) {
        startRecordProbe();
    }
    ImGui::TextWrapped("%s", tr("Renders the current show frame by frame into a video file. It does not run in real time. Every frame waits until its pictures are ready, so the same show gives the same file on the same computer."));
    if (!recordCapsKnown_) {
        ImGui::TextDisabled("%s", tr("Checking which formats work on this computer..."));
        return;
    }
    if (!recordCaps_.ffmpegLoaded) {
        ImGui::TextColored(kWarn, "%s", tr("FFmpeg is needed for rendering and was not found."));
        return;
    }
    std::array<RecordProfile, kRecordProfileCount> usable{};
    int usableCount = 0;
    for (int i = 0; i < kRecordProfileCount; ++i) {
        const RecordProfile profile = static_cast<RecordProfile>(i);
        if (recordCaps_.available(profile) && (!offlineAlpha_ || recordProfileInfo(profile).alphaCapable)) {
            usable[static_cast<size_t>(usableCount++)] = profile;
        }
    }

    if (ui::section(tr("Job"))) {
        ImGui::SetNextItemWidth(ui::px(320.0f));
        ImGui::InputText(tr("Name"), offlineName_, sizeof(offlineName_));
        ImGui::SetNextItemWidth(ui::px(420.0f));
        ImGui::InputText(tr("Folder"), offlineFolder_, sizeof(offlineFolder_));
        ImGui::SetItemTooltip("%s", tr("Leave this empty to use the offline folder inside the NyrexVJ data folder."));
    }

    if (usableCount > 0) {
        RecordProfile current = static_cast<RecordProfile>(std::clamp(offlineProfile_, 0, kRecordProfileCount - 1));
        bool listed = false;
        for (int i = 0; i < usableCount; ++i) {
            listed = listed || usable[static_cast<size_t>(i)] == current;
        }
        if (!listed) {
            current = usable[0];
            offlineProfile_ = static_cast<int>(current);
        }
    }

    if (ui::section(tr("Picture"))) {
        if (ImGui::Checkbox(tr("Transparent background"), &offlineAlpha_)) {
            const RecordProfile current = static_cast<RecordProfile>(std::clamp(offlineProfile_, 0, kRecordProfileCount - 1));
            if (offlineAlpha_ && !recordProfileInfo(current).alphaCapable) {
                for (int i = 0; i < kRecordProfileCount; ++i) {
                    const RecordProfile profile = static_cast<RecordProfile>(i);
                    if (recordCaps_.available(profile) && recordProfileInfo(profile).alphaCapable) {
                        offlineProfile_ = i;
                        break;
                    }
                }
            }
        }
        ImGui::SetItemTooltip("%s", tr("Keeps the transparency of layers that use the normal blend mode. It needs a format with transparency, such as ProRes 4444, HAP Alpha, FFV1 or VP9."));
        if (usableCount == 0) {
            ImGui::TextColored(kWarn, "%s", offlineAlpha_ ? tr("No format with transparency works on this computer.") : tr("No video format works on this computer with this FFmpeg."));
        } else {
            RecordProfile current = static_cast<RecordProfile>(std::clamp(offlineProfile_, 0, kRecordProfileCount - 1));
            ImGui::SetNextItemWidth(ui::px(260.0f));
            if (ui::beginCombo(tr("Format"), profileName(current))) {
                for (int i = 0; i < usableCount; ++i) {
                    const RecordProfile profile = usable[static_cast<size_t>(i)];
                    if (ImGui::Selectable(profileName(profile), profile == current)) {
                        offlineProfile_ = static_cast<int>(profile);
                        current = profile;
                    }
                }
                ImGui::EndCombo();
            }
            const char* sizeLabel = offlineSizeChoice_ == kSizeCustom ? tr("Custom") : kSizes[std::clamp(offlineSizeChoice_, 0, kSizeCount - 1)].label;
            ImGui::SetNextItemWidth(ui::px(260.0f));
            if (ui::beginCombo(tr("Size"), sizeLabel)) {
                for (int i = 0; i < kSizeCount; ++i) {
                    if (ImGui::Selectable(kSizes[i].label, offlineSizeChoice_ == i)) {
                        offlineSizeChoice_ = i;
                        offlineWidth_ = kSizes[i].width;
                        offlineHeight_ = kSizes[i].height;
                    }
                }
                const PictureSize show = pictureSizeOf(engine_.comp.resolution);
                if (!offered(show) && ImGui::Selectable(pictureSizeLabel(engine_.comp.resolution).c_str(), offlineSizeChoice_ == kSizeCustom && offlineWidth_ == show.width && offlineHeight_ == show.height)) {
                    offlineSizeChoice_ = kSizeCustom;
                    offlineWidth_ = show.width;
                    offlineHeight_ = show.height;
                }
                if (ImGui::Selectable(tr("Custom"), offlineSizeChoice_ == kSizeCustom)) {
                    offlineSizeChoice_ = kSizeCustom;
                }
                ImGui::EndCombo();
            }
            if (offlineSizeChoice_ == kSizeCustom) {
                ImGui::SetNextItemWidth(ui::px(120.0f));
                ImGui::InputInt(tr("Width"), &offlineWidth_, 0, 0);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(120.0f));
                ImGui::InputInt(tr("Height"), &offlineHeight_, 0, 0);
            }
            char fpsLabel[24];
            std::snprintf(fpsLabel, sizeof(fpsLabel), "%d", offlineFps_);
            ImGui::SetNextItemWidth(ui::px(120.0f));
            if (ui::beginCombo(tr("Frame rate"), fpsLabel)) {
                for (int i = 0; i < kRecordFrameRateCount; ++i) {
                    std::snprintf(fpsLabel, sizeof(fpsLabel), "%d", kRecordFrameRates[i]);
                    if (ImGui::Selectable(fpsLabel, kRecordFrameRates[i] == offlineFps_)) {
                        offlineFps_ = kRecordFrameRates[i];
                    }
                }
                ImGui::EndCombo();
            }
            if (recordProfileInfo(current).usesQuality) {
                ImGui::SetNextItemWidth(ui::px(260.0f));
                ui::sliderInt(tr("Quality"), &offlineQuality_, 0, 100, "%d");
            }
            ImGui::Checkbox(trId("VRSL strip", "offlineStrip"), &offlineStrip_);
            ImGui::SetItemTooltip("%s", tr("Draws the light channels into the picture as in the live output, so that the video carries its light into a VRChat world with VRSL."));
        }
    }
    if (usableCount == 0) {
        return;
    }
    if (!offlineSoundKnown_) {
        offlineSoundKnown_ = true;
        useShowShape(pictureSizeOf(engine_.comp.resolution), offlineSizeChoice_, offlineWidth_, offlineHeight_);
        offlineClipSound_ = settings_.clipAudio;
        offlineAudioMode_ = settings_.audioMain == "clips" ? static_cast<int>(offline::AudioMode::Clips) : offlineAudioMode_;
    }

    if (ui::section(tr("Time"))) {
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ImGui::InputDouble(tr("Start in seconds"), &offlineStart_, 0.5, 5.0, "%.2f");
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ImGui::InputDouble(tr("Length in seconds"), &offlineLength_, 0.5, 5.0, "%.2f");
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ImGui::InputInt(tr("Warm-up frames"), &offlineWarmup_, 1, 10);
        ImGui::SetItemTooltip("%s", tr("Frames that run before the start so feedback effects and particles are filled. They are not saved in the file. The warm-up cannot start before time zero."));
        ImGui::Checkbox(tr("Play the timeline"), &offlineTimeline_);
        ImGui::SetItemTooltip("%s", tr("Plays the blocks, cues and keyframes of the timeline. Cues and columns before the start time count too. A copy of the timeline is stored in the job."));
        ImGui::Checkbox(tr("Give shaders a timecode"), &offlineTimecode_);
    }

    if (ui::section(tr("Sound"))) {
        const char* audioNames[] = {tr("Demo signal"), tr("Silence"), tr("Audio file"), tr("Sound of the clips")};
        offlineAudioMode_ = std::clamp(offlineAudioMode_, 0, 3);
        ImGui::SetNextItemWidth(ui::px(260.0f));
        if (ui::beginCombo(tr("Audio source"), audioNames[offlineAudioMode_])) {
            for (int i = 0; i < 4; ++i) {
                if (ImGui::Selectable(audioNames[i], i == offlineAudioMode_)) {
                    offlineAudioMode_ = i;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("The live audio input is never used. The demo signal moves with the beat. An audio file must be a WAV file. It drives the audio reactive parts and becomes the sound of the video."));
        if (offlineAudioMode_ == 2) {
            ImGui::SetNextItemWidth(ui::px(420.0f));
            ImGui::InputText(tr("WAV file"), offlineAudioPath_, sizeof(offlineAudioPath_));
        }
        ImGui::Checkbox(trId("Clip sound", "offlineClipSound"), &offlineClipSound_);
        ImGui::SetItemTooltip("%s", tr("Writes the sound of the clips into the video, with the faders and sound effects of the show."));
        ImGui::Checkbox(tr("Render even when files are missing"), &offlineAllowMissing_);
        ImGui::SetItemTooltip("%s", tr("Missing images, videos and models then render as nothing. Without this the job does not start."));
    }

    const offline::SpecCheck check = offline::checkSpec(offlineSpecFromShow(false));
    if (ui::section(tr("Check"))) {
        if (!check.valid) {
            ImGui::TextColored(kBad, "%s", trMessage(check.problem).c_str());
        } else {
            const int64_t frames = offline::jobFrames(check.spec);
            valueRow(tr("Number of frames"), std::to_string(frames));
            valueRow(tr("File size about"), sizeText(offline::estimateFileBytes(check.spec)));
            std::string folder = check.spec.folder;
            if (!folder.empty()) {
                const PathFact fact = PathFacts::instance().look(std::filesystem::u8path(folder));
                if (fact.spaceKnown && fact.freeBytes < offline::estimateFileBytes(check.spec) + offline::kReserveBytes) {
                    ImGui::TextColored(kWarn, "%s", tr("There may not be enough free space in this folder."));
                }
            }
            static BackgroundValue<std::vector<offline::Finding>> findings;
            static double findingsAt = -10.0;
            if (ImGui::GetTime() - findingsAt > 1.0) {
                const TimelineDoc doc = timeline_.capture(sync_);
                findingsAt = ImGui::GetTime();
                findings.refresh(findingsAt, 0.0, [inventory = offlineInventory(engine_.comp, offlineContext(), {&doc, check.spec.startSeconds, check.spec.startSeconds + check.spec.durationSeconds}), spec = check.spec]() {
                    return offline::auditShow(inventory, spec, [](const std::string& path) {
                        std::error_code ec;
                        return std::filesystem::exists(std::filesystem::u8path(path), ec);
                    });
                });
            }
            drawFindings(findings.value());
        }
        ImGui::BeginDisabled(!check.valid);
        if (ui::accentButton(tr("Add to the queue"), false)) {
            std::string problem;
            uint32_t id = 0;
            if (offline_.enqueue(offlineSpecFromShow(), offlineContext(), problem, &id)) {
                offlineMessage_ = tr("The job was added to the queue.");
                offlineSelected_ = id;
            } else {
                offlineMessage_ = trMessage(problem);
            }
        }
        ImGui::EndDisabled();
        if (!offlineMessage_.empty()) {
            ImGui::SameLine();
            ImGui::TextWrapped("%s", offlineMessage_.c_str());
        }
    }
}

void App::drawOfflineQueue() {
    offline::Queue& queue = offline_.queue();
    bool run = !queue.holding();
    if (ImGui::Checkbox(tr("Run the queue one job after the other"), &run)) {
        offline_.runQueue(run);
    }
    ImGui::SetItemTooltip("%s", tr("Off when the program starts. A job only runs when you start it or switch this on."));
    ImGui::SameLine();
    if (ImGui::Button(tr("Clear finished jobs"))) {
        queue.clearFinished();
        offline_.markDirty();
    }
    if (!offline_.lastNote().empty()) {
        ImGui::TextWrapped("%s", trMessage(offline_.lastNote()).c_str());
    }
    if (queue.jobs().empty()) {
        ImGui::Spacing();
        ImGui::TextDisabled("%s", tr("The queue is empty. Add a job on the New job tab."));
        return;
    }
    std::vector<uint32_t> ids;
    for (const offline::Job& waiting : queue.jobs()) {
        ids.push_back(waiting.id);
    }
    for (const uint32_t id : ids) {
        const offline::Job* listed = queue.find(id);
        if (listed == nullptr) {
            continue;
        }
        const offline::Job& job = *listed;
        ImGui::PushID(static_cast<int>(id));
        ImGui::Separator();
        const bool selected = offlineSelected_ == job.id;
        if (ImGui::Selectable((std::to_string(job.id) + "  " + job.spec.name).c_str(), selected)) {
            offlineSelected_ = selected ? 0 : job.id;
        }
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, stateColor(job.state) != nullptr ? *stateColor(job.state) : ImGui::GetStyleColorVec4(ImGuiCol_Text));
        ImGui::TextUnformatted(stateLabel(job.state));
        ImGui::PopStyleColor();
        if (job.state == offline::JobState::Running || job.state == offline::JobState::Paused || job.state == offline::JobState::Done) {
            ImGui::ProgressBar(static_cast<float>(offline::jobFraction(job)), ImVec2(-1.0f, ui::px(8.0f)), "");
        }
        const bool busy = offline_.active();
        if (job.state == offline::JobState::Queued || job.state == offline::JobState::Interrupted) {
            ImGui::BeginDisabled(busy);
            if (ImGui::Button(tr("Start"))) {
                std::string problem;
                if (!offline_.start(job.id, problem)) {
                    offlineMessage_ = trMessage(problem);
                }
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button(tr("Up"))) {
                queue.move(job.id, -1);
                offline_.markDirty();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Down"))) {
                queue.move(job.id, 1);
                offline_.markDirty();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Remove"))) {
                queue.remove(job.id);
                offline_.markDirty();
                ImGui::PopID();
                break;
            }
        } else if (job.state == offline::JobState::Failed || job.state == offline::JobState::Cancelled || job.state == offline::JobState::Done) {
            if (job.state != offline::JobState::Done && ImGui::Button(tr("Try again"))) {
                queue.retry(job.id);
                offline_.markDirty();
            }
            if (job.state != offline::JobState::Done) {
                ImGui::SameLine();
            }
            if (ImGui::Button(tr("Remove"))) {
                queue.remove(job.id);
                offline_.markDirty();
                ImGui::PopID();
                break;
            }
        }
        if (selected) {
            ImGui::Indent();
            valueRow(tr("Format"), profileName(job.spec.profile));
            valueRow(tr("Size"), std::to_string(job.spec.width) + " x " + std::to_string(job.spec.height) + ", " + std::to_string(job.spec.fps) + " fps");
            valueRow(tr("Number of frames"), std::to_string(job.done) + " / " + std::to_string(job.frames));
            if (!job.path.empty()) {
                valueRow(tr("File"), job.path);
                valueRow(tr("File size"), sizeText(job.bytes));
            }
            if (!job.error.empty()) {
                valueRow(tr("Error"), trMessage(job.error), &kBad);
            }
            if (!job.detail.empty()) {
                valueRow(tr("Report"), translateLines(job.detail));
            }
            drawFindings(job.findings);
            ImGui::Unindent();
        }
        ImGui::PopID();
    }
}

void App::drawOfflineWindow() {
    if (offline_.active()) {
        drawOfflineLive();
    }
    if (!offlineOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(760.0f, 760.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Offline render")) + "###offlineWindow";
    if (!ui::beginTool(title.c_str(), &offlineOpen_)) {
        ImGui::End();
        return;
    }
    bool enabled = settings_.offlineEnabled;
    if (ImGui::Checkbox(tr("Allow offline rendering"), &enabled)) {
        settings_.offlineEnabled = enabled;
        configureOffline();
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Off by default. While it is off nothing in the live show changes and no job can start."));
    if (!settings_.offlineEnabled) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", tr("Offline rendering makes a video of the show at its own pace, frame by frame, instead of recording it live. It takes over the picture while a job runs, so do not use it during a performance."));
        ImGui::End();
        return;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(120.0f));
    if (ImGui::InputInt(tr("Memory limit in MB"), &settings_.offlineMemoryMb, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue)) {
        settings_.offlineMemoryMb = std::clamp(settings_.offlineMemoryMb, 512, 65536);
        configureOffline();
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("A job stops with an error when the whole program uses more memory than this."));
    if (ImGui::BeginTabBar("##offlineTabs")) {
        if (ImGui::BeginTabItem(tr("New job"))) {
            drawOfflineNewJob();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Queue"), nullptr, offlineShowQueue_ ? ImGuiTabItemFlags_SetSelected : 0)) {
            offlineShowQueue_ = false;
            drawOfflineQueue();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

}
