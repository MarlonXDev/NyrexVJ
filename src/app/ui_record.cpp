#include "app/app.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"
#include "core/record_name.hpp"
#include "core/record_plan.hpp"
#include "core/utf.hpp"
#include "media/video_decoder.hpp"
#include "media/video_recorder.hpp"
#include "platform/platform.hpp"
#include "scene3d/scene_pack.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <array>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);
const ImVec4 kRec(0.95f, 0.25f, 0.25f, 1.0f);

struct SizeChoice {
    int width;
    int height;
    const char* label;
};

constexpr SizeChoice kSizeChoices[] = {
    {1280, 720, "1280 x 720"},
    {1920, 1080, "1920 x 1080"},
    {2560, 1440, "2560 x 1440"},
    {3840, 2160, "3840 x 2160"},
};
constexpr int kSizeChoiceCount = 4;
constexpr int kSizeSameAsOutput = 0;
constexpr int kSizeCustom = kSizeChoiceCount + 1;

const char* profileLabel(RecordProfile profile) {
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

const char* profileHint(RecordProfile profile) {
    switch (profile) {
    case RecordProfile::H264Software:
        return tr("Plays almost everywhere and keeps files small. The processor does the work.");
    case RecordProfile::H264Hardware:
        return tr("Like H.264, but the graphics card does the work. Needs a supported graphics card.");
    case RecordProfile::HevcHardware:
        return tr("Smaller files than H.264 at the same quality. The graphics card does the work.");
    case RecordProfile::ProResHq:
        return tr("High quality for editing programs. Large files, easy on the processor.");
    case RecordProfile::ProRes4444:
        return tr("The best ProRes quality. Very large files.");
    case RecordProfile::Hap:
        return tr("Made for VJ programs. Large files that are very light to play back.");
    case RecordProfile::HapAlpha:
        return tr("Like HAP, and it can keep transparency.");
    case RecordProfile::HapQ:
        return tr("HAP with better colors. Larger files.");
    case RecordProfile::MotionJpeg:
        return tr("Simple and robust. Every picture stands alone. Large files.");
    case RecordProfile::Ffv1:
        return tr("Lossless. Very large files, meant for archives.");
    case RecordProfile::Vp9:
        return tr("Open format for the web. Slow to encode, so use smaller sizes.");
    }
    return "";
}

std::string bytesText(uint64_t bytes) {
    char text[48];
    const double value = static_cast<double>(bytes);
    if (bytes >= 1024ull * 1024ull * 1024ull) {
        std::snprintf(text, sizeof(text), "%.2f GB", value / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes >= 1024ull * 1024ull) {
        std::snprintf(text, sizeof(text), "%.1f MB", value / (1024.0 * 1024.0));
    } else {
        std::snprintf(text, sizeof(text), "%.0f KB", value / 1024.0);
    }
    return text;
}

std::string clockText(double seconds) {
    const long long total = static_cast<long long>(std::max(seconds, 0.0));
    char text[32];
    std::snprintf(text, sizeof(text), "%lld:%02lld:%02lld", total / 3600, (total / 60) % 60, total % 60);
    return text;
}

std::string defaultRecordFolder() {
    return userDataDir() + "/Recordings";
}

}

void App::startRecordProbe() {
    if (recordProbe_.valid()) {
        return;
    }
    recordCapsKnown_ = false;
    recordProbe_ = std::async(std::launch::async, [] { return probeRecordCapabilities(); });
}

RecordSettings App::recordSettingsFromConfig() const {
    RecordSettings settings;
    const RecordProfileInfo* info = findRecordProfile(settings_.recordProfile);
    settings.profile = info != nullptr ? info->profile : RecordProfile::H264Software;
    settings.width = settings_.recordWidth;
    settings.height = settings_.recordHeight;
    settings.fps = settings_.recordFps;
    settings.quality = settings_.recordQuality;
    settings.audio = settings_.recordAudio;
    settings.audioChannels = 2;
    settings.alpha = false;
    settings.crashSafe = settings_.recordCrashSafe;
    settings.folder = recordFolder_[0] != '\0' ? std::string(recordFolder_) : defaultRecordFolder();
    return settings;
}

std::string App::recordFileNameNow(const RecordSettings& settings) const {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    RecordNameParts parts;
    parts.year = local.tm_year + 1900;
    parts.month = local.tm_mon + 1;
    parts.day = local.tm_mday;
    parts.hour = local.tm_hour;
    parts.minute = local.tm_min;
    parts.second = local.tm_sec;
    parts.dj = playingDjName();
    parts.show = engine_.comp.name;
    return recordNameFromPattern(settings_.recordName, parts, recordProfileInfo(settings.profile).extension);
}

std::string App::recordPathFor(const RecordSettings& settings) const {
    return uniqueRecordPath(settings.folder, recordFileNameNow(settings), [](const std::string& candidate) {
        std::error_code exists;
        return std::filesystem::exists(pathFromUtf8(candidate), exists);
    });
}

bool App::splitRecording() {
    if (!recorder_.recording()) {
        return false;
    }
    const std::string path = recordPathFor(recordSettingsFromConfig());
    std::string error;
    std::string detail;
    if (path.empty() || !recorder_.split(path, error, detail)) {
        const std::string reason = path.empty() ? std::string(tr("No free file name was found in the recording folder")) : trMessage(error);
        warn(std::string(tr("No new recording file, the old one goes on")) + ". " + reason, "record-split");
        logLine("The recording was not split: " + (error.empty() ? std::string("no free name") : error) + (detail.empty() ? std::string() : " (" + detail + ")"));
        return false;
    }
    recordLastPath_ = path;
    logLine("The recording goes on in a new file: " + path);
    return true;
}

void App::serviceRecordParts() {
    RecordPart part;
    while (recorder_.takePart(part)) {
        const bool diskFull = part.event == RecordEvent::Finished && part.status.stop == RecordStop::DiskFull;
        if (part.event == RecordEvent::Finished && !diskFull) {
            toast(std::string(tr("Recording saved")) + ": " + pathToUtf8(pathFromUtf8(part.status.path).filename()));
            logLine("Recording finished: " + part.status.path + " (" + std::to_string(part.status.frames) + " frames, " + std::to_string(part.status.dropped()) + " dropped)");
        } else if (part.event == RecordEvent::Failed && part.neverStarted) {
            recordLastPath_ = recorder_.status().path;
            warn(std::string(tr("No new recording file, the old one goes on")) + ". " + trMessage(part.status.error), "record-split");
            logLine("The new recording file failed: " + part.status.error);
        } else if (part.event == RecordEvent::Failed || diskFull) {
            coverRun_.signals.push_back({EventKind::RecordFailed, {}});
            warn(std::string(tr("Recording failed")) + ". " + trMessage(part.status.error));
            logLine("Recording failed: " + part.status.error);
        }
    }
}

bool App::startRecording() {
    recordWatch_.fill(RecordWatch{});
    if (recorder_.active()) {
        return false;
    }
    RecordSettings settings = recordSettingsFromConfig();
    std::error_code ec;
    std::filesystem::create_directories(pathFromUtf8(settings.folder), ec);
    if (ec) {
        recordLastFailed_ = true;
        recordLastNote_ = tr("The recording folder cannot be created");
        warn(std::string(tr("Recording could not be started")) + ". " + recordLastNote_);
        logLine("Recording folder could not be created: " + settings.folder);
        return false;
    }
    const std::string path = recordPathFor(settings);
    if (path.empty()) {
        recordLastFailed_ = true;
        recordLastNote_ = tr("No free file name was found in the recording folder");
        warn(std::string(tr("Recording could not be started")) + ". " + recordLastNote_);
        return false;
    }
    const int audioRate = settings.audio ? audioHub_.recorderRate() : 0;
    std::string error;
    std::string detail;
    int pictureWidth = 0;
    int pictureHeight = 0;
    pictureSizeFrom(settings_.recordFrom, pictureWidth, pictureHeight);
    if (!recorder_.start(settings, pictureWidth, pictureHeight, audioRate, path, error, detail)) {
        recordLastFailed_ = true;
        recordLastNote_ = trMessage(error);
        if (!detail.empty()) {
            recordLastNote_ += ": " + trParts(detail);
        }
        warn(std::string(tr("Recording could not be started")) + ". " + recordLastNote_);
        logLine("Recording could not be started: " + error + (detail.empty() ? std::string() : " (" + detail + ")"));
        return false;
    }
    recordLastPath_ = path;
    recordLastFailed_ = false;
    recordLastNote_.clear();
    recordStarting_ = true;
    return true;
}

void App::requestRecording() {
    if (recorder_.active() || recordArmed_) {
        return;
    }
    const double beat = engine_.beat();
    if (settings_.recordStartAt == 3) {
        recordTriggerSum_ = triggerSum();
        recordArmBeat_ = -1.0;
        recordArmed_ = true;
        toast(tr("The recording starts when a clip starts"));
        return;
    }
    if (settings_.recordStartAt == 0) {
        if (startRecording() && settings_.recordLengthKind == 2) {
            recordStopBeat_ = beat + static_cast<double>(settings_.recordLength);
        }
        return;
    }
    const double bar = static_cast<double>(std::max(engine_.comp.beatsPerBar, 1));
    recordArmBeat_ = settings_.recordStartAt == 1 ? std::floor(beat) + 1.0 : (std::floor(beat / bar) + 1.0) * bar;
    recordArmed_ = true;
    toast(settings_.recordStartAt == 1 ? tr("The recording starts on the next beat") : tr("The recording starts on the next bar"));
}

std::uint64_t App::triggerSum() const {
    std::uint64_t sum = 0;
    for (int l = 0; l < kLayerCount; ++l) {
        sum += engine_.triggerCount(l);
    }
    return sum;
}

bool App::recordClipsDone() {
    bool anyWatched = false;
    bool allDone = true;
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = engine_.comp.layers[static_cast<size_t>(l)];
        RecordWatch& watch = recordWatch_[static_cast<size_t>(l)];
        const int clip = layer.activeColumn >= 0 && layer.activeColumn < kColumnCount ? layer.cells[static_cast<size_t>(layer.activeColumn)] : -1;
        MediaPlayer* player = clip >= 0 ? engine_.mediaPlayer(clip) : nullptr;
        const bool video = player != nullptr && player->controllable();
        if (watch.column == -2) {
            watch.column = video ? layer.activeColumn : -1;
            watch.position = video ? player->position() : 0.0;
            watch.done = !video;
        }
        if (watch.column < 0) {
            continue;
        }
        anyWatched = true;
        if (!watch.done) {
            if (!video || layer.activeColumn != watch.column) {
                watch.done = true;
            } else {
                const double now = player->position();
                const ClipPlayback& playback = layer.playback[static_cast<size_t>(watch.column)];
                const bool wrapped = playback.speed >= 0.0f ? now + 0.05 < watch.position : now > watch.position + 0.05;
                watch.done = wrapped;
                watch.position = now;
            }
        }
        allDone = allDone && watch.done;
    }
    return anyWatched ? allDone : layerNothingPlays();
}

bool App::layerNothingPlays() const {
    for (const Layer& layer : engine_.comp.layers) {
        if (layer.activeColumn >= 0) {
            return false;
        }
    }
    return true;
}

void App::stopRecording() {
    if (recorder_.status().state == RecordState::Starting) {
        cancelRecording();
        return;
    }
    if (!recorder_.recording()) {
        return;
    }
    recorder_.stop(steadyNowSeconds());
    toast(tr("Saving the recording..."));
}

void App::cancelRecording() {
    if (!recorder_.active()) {
        return;
    }
    recorder_.cancel();
}

void App::serviceRecording() {
    if (soundRecorder_.takeFailure()) {
        warn(std::string(tr("Recording failed")) + ". " + tr("The file could not be written, the disk may be full"));
    }
    if (recordProbe_.valid() && recordProbe_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        recordCaps_ = recordProbe_.get();
        recordCapsKnown_ = true;
    }
    const double beatNow = engine_.beat();
    if (recordStarting_ && recorder_.recording()) {
        recordStarting_ = false;
        if (settings_.recordStartAt == 0 && settings_.recordLengthKind == 2) {
            recordStopBeat_ = beatNow + static_cast<double>(settings_.recordLength);
        }
        toast(tr("Recording started"));
        logLine("Recording started: " + recordLastPath_);
    }
    if (recordArmed_ && !recorder_.active() && settings_.recordStartAt == 3) {
        if (triggerSum() != recordTriggerSum_) {
            recordArmed_ = false;
            if (startRecording() && settings_.recordLengthKind == 2) {
                recordStopBeat_ = beatNow + static_cast<double>(settings_.recordLength);
            }
        }
    } else if (recordArmed_ && !recorder_.active() && beatNow >= recordArmBeat_) {
        recordArmed_ = false;
        if (startRecording() && settings_.recordLengthKind == 2) {
            recordStopBeat_ = recordArmBeat_ + static_cast<double>(settings_.recordLength);
        }
    }
    if (recorder_.recording()) {
        const RecordStatus running = recorder_.status();
        const bool timeUp = settings_.recordLengthKind == 1 && running.seconds >= static_cast<double>(settings_.recordLength);
        const bool beatsUp = settings_.recordLengthKind == 2 && recordStopBeat_ >= 0.0 && beatNow >= recordStopBeat_;
        const bool clipsDone = settings_.recordLengthKind == 3 && running.seconds > 0.5 && recordClipsDone();
        if (timeUp || beatsUp || clipsDone) {
            recordStopBeat_ = -1.0;
            stopRecording();
        }
    } else {
        recordStopBeat_ = recordStopBeat_ >= 0.0 && recorder_.active() ? recordStopBeat_ : -1.0;
    }
    const RecordEvent event = recorder_.service();
    serviceRecordParts();
    if (const bool recording = recorder_.recording(); recording != coverRun_.wasRecording) {
        coverRun_.wasRecording = recording;
        if (recording) {
            coverRun_.signals.push_back({EventKind::RecordStarted, {}});
        }
    }
    if (event == RecordEvent::None) {
        return;
    }
    const RecordStatus status = recorder_.status();
    const bool broken = event == RecordEvent::Failed || (event == RecordEvent::Finished && status.stop == RecordStop::DiskFull);
    coverRun_.signals.push_back({broken ? EventKind::RecordFailed : EventKind::RecordStopped, {}});
    recordLastPath_ = status.path;
    const bool neverStarted = std::exchange(recordStarting_, false);
    if (event == RecordEvent::Finished) {
        recordLastFailed_ = false;
        recordLastNote_.clear();
        if (status.stop == RecordStop::DiskFull) {
            recordLastFailed_ = true;
            recordLastNote_ = trMessage(status.error);
            warn(recordLastNote_);
        } else {
            toast(tr("Recording saved"));
            if (settings_.recordIntoCell && !status.path.empty()) {
                snapshotName_ = pathToUtf8(pathFromUtf8(status.path).stem());
                snapshotLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
                placeIsRecording_ = true;
                queueDroppedFiles({status.path});
            }
        }
        logLine("Recording finished: " + status.path + " (" + std::to_string(status.frames) + " frames, " + std::to_string(status.dropped()) + " dropped)");
    } else if (event == RecordEvent::Failed) {
        recordLastFailed_ = true;
        recordLastNote_ = trMessage(status.error);
        if (!status.detail.empty()) {
            recordLastNote_ += ": " + trParts(status.detail);
        }
        warn(std::string(neverStarted ? tr("Recording could not be started") : tr("Recording failed")) + ". " + recordLastNote_);
        logLine("Recording failed: " + status.error + (status.detail.empty() ? std::string() : " (" + status.detail + ")"));
    } else {
        recordLastFailed_ = false;
        recordLastNote_.clear();
        recordLastPath_.clear();
        toast(tr("Recording cancelled"));
        logLine("Recording cancelled");
    }
}

void App::drawRecordNaming() {
    char pattern[kMaxRecordNamePattern + 1];
    utf::copyTo(pattern, settings_.recordName);
    ui::nextRowWide(ui::px(180.0f));
    if (ui::inputTextWithHint(trId("File name", "recName"), kDefaultRecordName, pattern, sizeof(pattern))) {
        settings_.recordName = pattern;
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings_.recordName = settings_.recordName.empty() ? std::string(kDefaultRecordName) : settings_.recordName;
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("{date} and {time} are the start of the file, {dj} is the DJ who plays, {show} is the name of the show. What is empty is left out."));
    ImGui::SameLine();
    if (ImGui::Button(trId("Default", "recNameDefault"))) {
        settings_.recordName = kDefaultRecordName;
        saveSettings(settings_);
    }
    ImGui::TextDisabled("%s", recordFileNameNow(recordSettingsFromConfig()).c_str());
    if (ImGui::Checkbox(trId("A new file for every DJ", "recPerDj"), &settings_.recordPerDj)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("When the line-up goes to the next DJ, the running recording ends and a new file with the name of this DJ starts. Both files overlap by one second, so nothing is lost."));
}

void App::drawRecordingStatusBar() {
    if (!recorder_.active()) {
        return;
    }
    const RecordStatus status = recorder_.status();
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    if (status.state == RecordState::Finishing) {
        ImGui::TextColored(kWarn, "%s", tr("Saving the recording..."));
        return;
    }
    if (status.state == RecordState::Starting) {
        ImGui::TextColored(kWarn, "REC %s...", tr("Starting"));
        return;
    }
    ImGui::TextColored(kRec, "REC %s", clockText(status.seconds).c_str());
    if (status.dropped() > 0) {
        ImGui::SameLine();
        ImGui::TextColored(kWarn, "%s: %llu", tr("Dropped frames"), static_cast<unsigned long long>(status.dropped()));
    }
}

void App::drawRecordingPage() {
    if (!recordCapsKnown_ && !recordProbe_.valid()) {
        startRecordProbe();
    }
    auto persist = [this]() {
        settings_.recordFolder = recordFolder_;
        saveSettings(settings_);
    };

    const bool running = recorder_.active();
    int pictureWidth = 0;
    int pictureHeight = 0;
    pictureSizeFrom(settings_.recordFrom, pictureWidth, pictureHeight);
    drawRecordingTransport();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(tr("Records the final picture, the same one that goes to the output windows, into a video file. The picture is read from the graphics card in the background, so the show keeps its frame rate."));
    ImGui::PopTextWrapPos();
    if (soundRecorder_.recording()) {
        char text[96];
        std::snprintf(text, sizeof(text), tr("Recording sound: %.1f s"), soundRecorder_.seconds());
        ImGui::TextColored(kWarn, "%s", text);
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Stop the sound recording", "recSoundStop"))) {
            soundRecorder_.stop();
            toast(std::string(tr("Sound saved: ")) + soundRecorder_.path());
        }
    } else if (ImGui::SmallButton(trId("Record only the sound", "recSoundStart"))) {
        const std::string folder = recordFolder_[0] != '\0' ? std::string(recordFolder_) : defaultRecordFolder();
        std::error_code ec;
        std::filesystem::create_directories(pathFromUtf8(folder), ec);
        char stamp[64];
        const std::time_t now = std::time(nullptr);
        std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H-%M-%S", std::localtime(&now));
        const std::string path = pathToUtf8(pathFromUtf8(folder) / pathFromUtf8(std::string("Sound ") + stamp + ".wav"));
        std::string error;
        if (!soundRecorder_.start(path, error)) {
            warn(trMessage(error));
        }
    }
    ImGui::SetItemTooltip("%s", tr("Writes the sound that goes to the recorder into a WAV file, without a picture. The sound source is chosen under Audio."));

    if (!recordCapsKnown_) {
        ImGui::Spacing();
        ImGui::TextDisabled("%s", tr("Checking which formats work on this computer..."));
        return;
    }

    if (!recordCaps_.ffmpegLoaded) {
        ImGui::Spacing();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kWarn, "%s", tr("FFmpeg is needed for recording and was not found."));
        ImGui::TextDisabled("%s", tr("Set it up in Settings, Video. Then check again."));
        ImGui::PopTextWrapPos();
        if (ImGui::Button(trId("Open Video settings", "recOpenPerformance"))) {
            openSettings(SettingsVideo);
        }
        ImGui::SameLine();
        if (ImGui::Button(trId("Check again", "recCheckAgain"))) {
            retryVideoSupport();
            recordCapsKnown_ = false;
            startRecordProbe();
        }
        return;
    }

    std::array<RecordProfile, kRecordProfileCount> available{};
    int availableCount = 0;
    for (int i = 0; i < kRecordProfileCount; ++i) {
        const RecordProfile profile = static_cast<RecordProfile>(i);
        if (recordCaps_.available(profile)) {
            available[static_cast<size_t>(availableCount++)] = profile;
        }
    }
    if (availableCount == 0) {
        ImGui::Spacing();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kWarn, "%s", tr("No video format works on this computer with this FFmpeg."));
        ImGui::PopTextWrapPos();
        if (ImGui::Button(trId("Check again", "recCheckAgain"))) {
            retryVideoSupport();
            recordCapsKnown_ = false;
            startRecordProbe();
        }
        return;
    }

    const RecordProfileInfo* storedInfo = findRecordProfile(settings_.recordProfile);
    RecordProfile current = storedInfo != nullptr ? storedInfo->profile : RecordProfile::H264Software;
    if (!recordCaps_.available(current)) {
        current = available[0];
    }
    const RecordProfileInfo& info = recordProfileInfo(current);
    if (storedInfo == nullptr || storedInfo->profile != current) {
        settings_.recordProfile = info.id;
    }

    if (ui::section(tr("Format"))) {
        ImGui::BeginDisabled(running);
        ImGui::SetNextItemWidth(ui::px(260.0f));
        if (ui::beginCombo(trId("Format", "recFormat"), profileLabel(current))) {
            for (int i = 0; i < availableCount; ++i) {
                const RecordProfile profile = available[static_cast<size_t>(i)];
                if (ImGui::Selectable(profileLabel(profile), profile == current)) {
                    settings_.recordProfile = recordProfileInfo(profile).id;
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", profileHint(current));
        const RecordProbe& probe = recordCaps_.profiles[static_cast<size_t>(current)];
        if (!probe.encoder.empty()) {
            ImGui::TextDisabled("%s: %s", tr("Encoder"), probe.encoder.c_str());
        }
        ImGui::PopTextWrapPos();
        ImGui::EndDisabled();
    }

    if (ui::section(tr("Picture"))) {
        ImGui::BeginDisabled(running);
        if (recordSizeChoice_ < 0) {
            recordSizeChoice_ = kSizeSameAsOutput;
            if (settings_.recordWidth > 0 && settings_.recordHeight > 0) {
                recordSizeChoice_ = kSizeCustom;
                for (int i = 0; i < kSizeChoiceCount; ++i) {
                    if (kSizeChoices[i].width == settings_.recordWidth && kSizeChoices[i].height == settings_.recordHeight) {
                        recordSizeChoice_ = i + 1;
                    }
                }
                recordCustomWidth_ = settings_.recordWidth;
                recordCustomHeight_ = settings_.recordHeight;
            }
        }
        char outputLabel[64];
        std::snprintf(outputLabel, sizeof(outputLabel), "%s (%d x %d)", tr("Same as output"), pictureWidth, pictureHeight);
        const char* sizeLabel = outputLabel;
        if (recordSizeChoice_ == kSizeCustom) {
            sizeLabel = tr("Custom");
        } else if (recordSizeChoice_ > 0) {
            sizeLabel = kSizeChoices[recordSizeChoice_ - 1].label;
        }
        ImGui::SetNextItemWidth(ui::px(260.0f));
        if (ui::beginCombo(trId("Size", "recSize"), sizeLabel)) {
            if (ImGui::Selectable(outputLabel, recordSizeChoice_ == kSizeSameAsOutput)) {
                recordSizeChoice_ = kSizeSameAsOutput;
                settings_.recordWidth = 0;
                settings_.recordHeight = 0;
                persist();
            }
            for (int i = 0; i < kSizeChoiceCount; ++i) {
                if (ImGui::Selectable(kSizeChoices[i].label, recordSizeChoice_ == i + 1)) {
                    recordSizeChoice_ = i + 1;
                    settings_.recordWidth = kSizeChoices[i].width;
                    settings_.recordHeight = kSizeChoices[i].height;
                    persist();
                }
            }
            if (ImGui::Selectable(tr("Custom"), recordSizeChoice_ == kSizeCustom)) {
                recordSizeChoice_ = kSizeCustom;
                settings_.recordWidth = recordCustomWidth_;
                settings_.recordHeight = recordCustomHeight_;
                persist();
            }
            ImGui::EndCombo();
        }
        if (recordSizeChoice_ == kSizeCustom) {
            ImGui::SetNextItemWidth(ui::px(120.0f));
            bool edited = ui::inputInt(trId("Width", "recWidth"), &recordCustomWidth_, 0, 0);
            ImGui::SetNextItemWidth(ui::px(120.0f));
            edited = ui::inputInt(trId("Height", "recHeight"), &recordCustomHeight_, 0, 0) || edited;
            if (edited) {
                recordCustomWidth_ = std::clamp(recordCustomWidth_, 0, kMaxRecordDimension);
                recordCustomHeight_ = std::clamp(recordCustomHeight_, 0, kMaxRecordDimension);
                settings_.recordWidth = recordCustomWidth_;
                settings_.recordHeight = recordCustomHeight_;
                persist();
            }
        }

        int fpsIndex = 0;
        for (int i = 0; i < kRecordFrameRateCount; ++i) {
            if (kRecordFrameRates[i] == settings_.recordFps) {
                fpsIndex = i;
            }
        }
        char fpsLabel[24];
        std::snprintf(fpsLabel, sizeof(fpsLabel), "%d", kRecordFrameRates[fpsIndex]);
        ImGui::SetNextItemWidth(ui::px(120.0f));
        if (ui::beginCombo(trId("Frame rate", "recFps"), fpsLabel)) {
            for (int i = 0; i < kRecordFrameRateCount; ++i) {
                std::snprintf(fpsLabel, sizeof(fpsLabel), "%d", kRecordFrameRates[i]);
                if (ImGui::Selectable(fpsLabel, i == fpsIndex)) {
                    settings_.recordFps = kRecordFrameRates[i];
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Pictures per second in the file. The show itself keeps running at its own speed."));

        if (info.usesQuality) {
            ImGui::SetNextItemWidth(ui::px(260.0f));
            ui::sliderInt(trId("Quality", "recQuality"), &settings_.recordQuality, 0, 100, "%d");
            if (ui::editCommitted()) {
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("Higher quality makes bigger files."));
        } else {
            ImGui::TextDisabled("%s", tr("This format has a fixed quality."));
        }
        ImGui::EndDisabled();
    }

    if (ui::section(tr("Sound"))) {
        ImGui::BeginDisabled(running);
        const bool deviceAudio = audioHub_.recorderRate() > 0;
        bool wantAudio = settings_.recordAudio && info.audio != RecordAudioCodec::None;
        ImGui::BeginDisabled(info.audio == RecordAudioCodec::None);
        if (ImGui::Checkbox(trId("Record sound", "recAudio"), &wantAudio)) {
            settings_.recordAudio = wantAudio;
            persist();
        }
        ImGui::EndDisabled();
        ImGui::PushTextWrapPos(0.0f);
        if (info.audio == RecordAudioCodec::None) {
            ImGui::TextDisabled("%s", tr("This format cannot hold sound."));
        } else if (wantAudio && !deviceAudio) {
            ImGui::TextColored(kWarn, "%s", audioHub_.recorderRoute() == kAudioRouteClips ? tr("The sound of the clips is off, so the file will have no sound. Turn on Play sound from clips in the window Clip sound.") : tr("No audio input is selected, so the file will have no sound. Choose an input in Settings, Audio. The demo signal is not recorded."));
        } else {
            ImGui::TextDisabled("%s", tr("The sound comes from the audio source in Settings, Audio."));
        }
        ImGui::PopTextWrapPos();
        ImGui::EndDisabled();
    }

    if (ui::section(tr("File"))) {
        ImGui::BeginDisabled(running);
        if (info.fragmentable) {
            bool safe = settings_.recordCrashSafe;
            if (ImGui::Checkbox(trId("Keep the file readable after a crash", "recCrashSafe"), &safe)) {
                settings_.recordCrashSafe = safe;
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("If the program or the computer stops during a recording, everything recorded so far can still be played. Some programs open such files a little slower."));
        }
        const std::string folderShown = recordFolder_[0] != '\0' ? std::string(recordFolder_) : defaultRecordFolder();
        ui::nextRowWide(ui::px(180.0f));
        if (ui::inputTextWithHint(trId("Folder", "recFolder"), defaultRecordFolder().c_str(), recordFolder_, sizeof(recordFolder_))) {
            settings_.recordFolder = recordFolder_;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            persist();
        }
        ImGui::SameLine();
        ImGui::EndDisabled();
        if (ImGui::Button(trId("Open folder", "recOpenFolder"))) {
            std::error_code ec;
            std::filesystem::create_directories(pathFromUtf8(folderShown), ec);
            platform::openFolder(folderShown);
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(running);
        if (ImGui::Button(trId("Default", "recFolderDefault"))) {
            recordFolder_[0] = '\0';
            persist();
        }
        ImGui::EndDisabled();
        {
            char snapshot[1024];
            utf::copyTo(snapshot, settings_.snapshotFolder);
            const std::string snapshotDefault = pathToUtf8(std::filesystem::path(userDataDir()) / "snapshots");
            ui::nextRowWide(ui::px(180.0f));
            if (ui::inputTextWithHint(trId("Snapshot folder", "snapFolder"), snapshotDefault.c_str(), snapshot, sizeof(snapshot))) {
                settings_.snapshotFolder = snapshot;
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("Where Snapshot into a clip and pasted pictures are saved. Empty uses the snapshots folder in the data folder."));
            ImGui::SameLine();
            if (ImGui::Button(trId("Default", "snapFolderDefault"))) {
                settings_.snapshotFolder.clear();
                persist();
            }
        }
        drawRecordNaming();
        {
            const PathFact fact = PathFacts::instance().look(pathFromUtf8(folderShown));
            if (fact.spaceKnown) {
                ImGui::TextDisabled("%s: %s", tr("Free space"), bytesText(fact.freeBytes).c_str());
            }
        }

        const RecordCheck check = checkRecordSettings(recordSettingsFromConfig(), pictureWidth, pictureHeight);
        RecordSettings effective = check.settings;
        effective.profile = current;
        if (check.valid) {
            const size_t frameBytes = recordFrameBytes(effective);
            const size_t memory = frameBytes * static_cast<size_t>(recordPoolSize(frameBytes) + 4);
            ImGui::TextDisabled("%s: %d x %d    %s: %s", tr("Picture in the file"), effective.width, effective.height, tr("Memory while recording"), bytesText(memory).c_str());
        } else {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kWarn, "%s", trMessage(check.problem).c_str());
            ImGui::PopTextWrapPos();
        }
    }

    const RecordCheck check = checkRecordSettings(recordSettingsFromConfig(), pictureWidth, pictureHeight);
    if (ui::section(tr("Recording"))) {
        ImGui::BeginDisabled(running || recordArmed_);
        {
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
            pictureFromCombo(trId("Picture from", "recFrom"), settings_.recordFrom, tr("As set in Video routing"));
        }
        const char* starts[] = {tr("Right away"), tr("On the next beat"), tr("On the next bar"), tr("When a clip starts")};
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
        ui::combo(trId("Start", "recStartAt"), &settings_.recordStartAt, starts, 4);
        const char* lengths[] = {tr("Until you stop it"), tr("Seconds"), tr("Beats"), tr("Until the clips have played once")};
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
        ui::combo(trId("Length", "recLengthKind"), &settings_.recordLengthKind, lengths, 4);
        if (settings_.recordLengthKind == 1 || settings_.recordLengthKind == 2) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ui::px(90.0f));
            ImGui::DragFloat("##recLength", &settings_.recordLength, settings_.recordLengthKind == 2 ? 0.25f : 0.5f, 0.25f, 36000.0f, settings_.recordLengthKind == 2 ? "%.2f" : "%.1f s");
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("With a length the recording stops by itself. Beats follow the beat clock, so a tempo change makes the file longer or shorter."));
        ImGui::Checkbox(trId("Put the recording into an empty cell of the selected layer", "recIntoCell"), &settings_.recordIntoCell);
        ImGui::SetItemTooltip("%s", tr("When the file is saved it is added to the library and put into the first empty cell of the layer that is selected then."));
        settings_.recordStartAt = std::clamp(settings_.recordStartAt, 0, 3);
        settings_.recordLengthKind = std::clamp(settings_.recordLengthKind, 0, 3);
        settings_.recordLength = std::clamp(settings_.recordLength, 0.25f, 36000.0f);
        if (!check.valid) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kWarn, "%s", trMessage(check.problem).c_str());
            ImGui::PopTextWrapPos();
        }

        const RecordStatus status = recorder_.status();
        if (running || status.state == RecordState::Finished || status.state == RecordState::Failed) {
            ImGui::Spacing();
            ImGui::PushTextWrapPos(0.0f);
            if (running) {
                ImGui::TextColored(kRec, "REC  %s", clockText(status.seconds).c_str());
                ImGui::SameLine();
                ImGui::TextDisabled("%d x %d, %d", status.width, status.height, status.fps);
            }
            ImGui::TextDisabled("%s: %s", tr("File"), status.path.c_str());
            ImGui::TextDisabled("%s: %llu    %s: %s", tr("Recorded frames"), static_cast<unsigned long long>(status.frames), tr("File size"), bytesText(status.bytes).c_str());
            if (!status.encoder.empty()) {
                ImGui::TextDisabled("%s: %s", tr("Encoder"), status.encoder.c_str());
            }
            if (running) {
                const float load = static_cast<float>(status.load());
                ImGui::TextDisabled("%s: %.0f %%    %s: %d / %d", tr("Encoder load"), load * 100.0f, tr("Queue"), status.queue, std::max(status.pool, 1));
                ImGui::TextDisabled("%s: %.2f ms", tr("Time in the render loop"), status.captureMs);
            }
            if (status.dropped() > 0) {
                ImGui::TextColored(kWarn, "%s: %llu", tr("Dropped frames"), static_cast<unsigned long long>(status.dropped()));
            } else {
                ImGui::TextColored(kGood, "%s", tr("No frames dropped"));
            }
            if (status.missedSlots > 0) {
                ImGui::TextDisabled("%s: %llu", tr("Repeated frames"), static_cast<unsigned long long>(status.missedSlots));
                ImGui::SetItemTooltip("%s", tr("The show ran slower than the frame rate of the file. The last picture stays on during the gap, so the video keeps its true speed."));
            }
            if (status.sizeChanges > 0) {
                ImGui::TextDisabled("%s: %llu", tr("Output size changed"), static_cast<unsigned long long>(status.sizeChanges));
            }
            if (status.audio) {
                ImGui::TextDisabled("%s: %.1f s", tr("Sound recorded"), status.audioSeconds);
                if (status.audioInsertedSeconds > 0.05 || status.audioDroppedSeconds > 0.05) {
                    ImGui::TextDisabled("%s: +%.2f s / -%.2f s", tr("Sound corrected"), status.audioInsertedSeconds, status.audioDroppedSeconds);
                }
            } else if (!status.audioNote.empty()) {
                ImGui::TextColored(kWarn, "%s", trMessage(status.audioNote).c_str());
            }
            ImGui::PopTextWrapPos();
        }
        if (!running && !recordLastNote_.empty()) {
            ImGui::Spacing();
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(recordLastFailed_ ? kWarn : kGood, "%s", recordLastNote_.c_str());
            ImGui::PopTextWrapPos();
        }
        if (!running && !recordLastPath_.empty() && !recordLastFailed_ && status.state == RecordState::Finished) {
            ImGui::TextDisabled("%s: %s", tr("Saved to"), recordLastPath_.c_str());
        }
    }
}

}
