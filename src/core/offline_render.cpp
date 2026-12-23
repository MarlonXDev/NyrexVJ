#include "core/offline_render.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace nvj::offline {

namespace {

bool validText(const std::string& text, size_t limit) {
    if (text.size() > limit) {
        return false;
    }
    for (const char c : text) {
        if (static_cast<unsigned char>(c) < 0x20 && c != '\n' && c != '\t') {
            return false;
        }
    }
    return true;
}

double bitsPerPixel(RecordProfile profile) {
    switch (profile) {
    case RecordProfile::ProResHq:
        return 1.2;
    case RecordProfile::ProRes4444:
        return 1.8;
    case RecordProfile::Hap:
        return 4.0;
    case RecordProfile::HapAlpha:
    case RecordProfile::HapQ:
        return 8.0;
    case RecordProfile::MotionJpeg:
        return 1.6;
    case RecordProfile::Ffv1:
        return 8.0;
    default:
        return 0.0;
    }
}

}

const char* audioModeName(AudioMode mode) {
    switch (mode) {
    case AudioMode::Silent:
        return "silent";
    case AudioMode::File:
        return "file";
    case AudioMode::Clips:
        return "clips";
    default:
        return "demo";
    }
}

AudioMode audioModeFromName(const std::string& name) {
    if (name == "silent") {
        return AudioMode::Silent;
    }
    if (name == "file") {
        return AudioMode::File;
    }
    if (name == "clips") {
        return AudioMode::Clips;
    }
    return AudioMode::Demo;
}

const char* jobStateName(JobState state) {
    switch (state) {
    case JobState::Queued:
        return "queued";
    case JobState::Running:
        return "running";
    case JobState::Paused:
        return "paused";
    case JobState::Done:
        return "done";
    case JobState::Failed:
        return "failed";
    case JobState::Cancelled:
        return "cancelled";
    case JobState::Interrupted:
        return "interrupted";
    }
    return "queued";
}

JobState jobStateFromName(const std::string& name, JobState fallback) {
    for (const JobState state : {JobState::Queued, JobState::Running, JobState::Paused, JobState::Done, JobState::Failed, JobState::Cancelled, JobState::Interrupted}) {
        if (name == jobStateName(state)) {
            return state;
        }
    }
    return fallback;
}

bool jobStateFinal(JobState state) {
    return state == JobState::Done || state == JobState::Failed || state == JobState::Cancelled;
}

const char* severityName(Severity severity) {
    switch (severity) {
    case Severity::Warning:
        return "warning";
    case Severity::Blocking:
        return "blocking";
    default:
        return "info";
    }
}

SpecCheck checkSpec(const JobSpec& requested) {
    SpecCheck check;
    check.spec = requested;
    JobSpec& spec = check.spec;
    if (!validText(spec.name, kNameLimit) || spec.name.empty()) {
        check.problem = "The job name is empty or too long";
        return check;
    }
    if (!validText(spec.folder, kPathLimit) || !validText(spec.audioPath, kPathLimit)) {
        check.problem = "A path is too long";
        return check;
    }
    if (spec.show.empty()) {
        check.problem = "The job has no show to render";
        return check;
    }
    if (spec.show.size() > kShowLimitBytes || spec.timelineText.size() > kShowLimitBytes) {
        check.problem = "The saved show is too large for a job";
        return check;
    }
    if (!std::isfinite(spec.durationSeconds) || spec.durationSeconds < kShortestSeconds || spec.durationSeconds > kLongestSeconds) {
        check.problem = "The length must be between 0.05 seconds and 6 hours";
        return check;
    }
    if (!std::isfinite(spec.startSeconds) || spec.startSeconds < 0.0 || spec.startSeconds > kLatestStartSeconds) {
        check.problem = "The start must be between 0 and 24 hours";
        return check;
    }
    if (spec.warmupFrames < 0 || spec.warmupFrames > kWarmupLimit) {
        check.problem = "The warm-up must be between 0 and 600 frames";
        return check;
    }
    if (spec.audio == AudioMode::File && spec.audioPath.empty()) {
        check.problem = "No audio file is chosen";
        return check;
    }
    RecordSettings settings = recordSettingsFor(spec);
    const RecordCheck sized = checkRecordSettings(settings, spec.width, spec.height);
    if (!sized.valid) {
        check.problem = sized.problem;
        return check;
    }
    if (spec.alpha && !recordProfileInfo(spec.profile).alphaCapable) {
        check.problem = "This format cannot hold transparency";
        return check;
    }
    spec.width = sized.settings.width;
    spec.height = sized.settings.height;
    spec.fps = sized.settings.fps;
    spec.quality = sized.settings.quality;
    if (jobFrames(spec) > kFrameLimit) {
        check.problem = "The job has more than 1,500,000 frames";
        return check;
    }
    check.valid = true;
    return check;
}

int64_t jobFrames(const JobSpec& spec) {
    const int fps = std::max(spec.fps, 1);
    const double exact = spec.durationSeconds * static_cast<double>(fps);
    return std::max<int64_t>(1, static_cast<int64_t>(std::llround(exact)));
}

double frameTime(int64_t index, int fps) {
    return static_cast<double>(index) / static_cast<double>(std::max(fps, 1));
}

double frameStep(int fps) {
    return 1.0 / static_cast<double>(std::max(fps, 1));
}

int64_t audioSamplesUpTo(int64_t frame, int fps, int sampleRate) {
    const int64_t rate = std::max(sampleRate, 1);
    const int64_t denominator = std::max(fps, 1);
    if (frame <= 0) {
        return 0;
    }
    return (frame * rate + denominator / 2) / denominator;
}

RecordSettings recordSettingsFor(const JobSpec& spec) {
    RecordSettings settings;
    settings.profile = spec.profile;
    settings.width = spec.width;
    settings.height = spec.height;
    settings.fps = spec.fps;
    settings.quality = spec.quality;
    settings.audio = jobSound(spec);
    settings.audioChannels = 2;
    settings.alpha = spec.alpha;
    settings.crashSafe = true;
    settings.folder = spec.folder;
    return settings;
}

uint64_t estimateFileBytes(const JobSpec& spec) {
    const double pixels = static_cast<double>(spec.width) * static_cast<double>(spec.height);
    const double seconds = spec.durationSeconds;
    const RecordProfileInfo& info = recordProfileInfo(spec.profile);
    double bitsPerSecond = 0.0;
    if (info.usesQuality && spec.profile != RecordProfile::MotionJpeg) {
        double rate = pixels * static_cast<double>(spec.fps) * (0.02 + 0.20 * static_cast<double>(spec.quality) / 100.0);
        if (spec.profile == RecordProfile::HevcHardware) {
            rate *= 0.7;
        } else if (spec.profile == RecordProfile::Vp9) {
            rate *= 0.8;
        }
        bitsPerSecond = std::clamp(rate, 1.0e6, 400.0e6);
    } else {
        const double bpp = bitsPerPixel(spec.profile);
        bitsPerSecond = pixels * static_cast<double>(spec.fps) * (bpp > 0.0 ? bpp : 1.6);
    }
    double bytes = bitsPerSecond * seconds / 8.0;
    if (jobSound(spec)) {
        bytes += 48000.0 * 2.0 * seconds;
    }
    return static_cast<uint64_t>(std::min(bytes, 1.0e15));
}

bool jobSound(const JobSpec& spec) {
    return spec.audio == AudioMode::File || spec.clipSound;
}

bool jobMixesClips(const JobSpec& spec) {
    return spec.clipSound || spec.audio == AudioMode::Clips;
}

std::string nameList(const std::vector<std::string>& names) {
    constexpr size_t kShown = 5;
    std::string text;
    for (size_t i = 0; i < names.size() && i < kShown; ++i) {
        text += (i == 0 ? "" : ", ") + names[i];
    }
    return names.size() > kShown ? text + ", +" + std::to_string(names.size() - kShown) : text;
}

namespace {

void auditTimeline(const ShowInventory& inv, const JobSpec& spec, std::vector<Finding>& out) {
    const TimelineInventory& timeline = inv.timeline;
    if (!timeline.used) {
        return;
    }
    if (!spec.timeline) {
        out.push_back({Severity::Info, "Timeline", "The show has a timeline. It is not played because the timeline is off for this job."});
        return;
    }
    const auto warn = [&out](const std::vector<std::string>& names, const char* text) {
        if (!names.empty()) {
            out.push_back({Severity::Warning, "Timeline", text + nameList(names)});
        }
    };
    warn(timeline.missingClips, "Clips that are not in the library render as nothing: ");
    warn(timeline.missingEffects, "Effects that do not exist are left out: ");
    warn(timeline.emptyColumns, "Columns without clips start nothing: ");
    warn(timeline.lockedLayers, "Clips do not start on locked layers: ");
    warn(timeline.unknownTargets, "Controls that do not exist are left out: ");
    if (spec.cues) {
        warn(timeline.liveCues, "Cues that only work live are left out: ");
    } else if (timeline.cues) {
        out.push_back({Severity::Info, "Timeline", "The cues are switched off and are left out."});
    }
    if (timeline.loop) {
        out.push_back({Severity::Info, "Timeline", "The loop of the timeline is not repeated in the file."});
    }
}

}

std::vector<Finding> auditShow(const ShowInventory& inv, const JobSpec& spec, const std::function<bool(const std::string&)>& exists) {
    std::vector<Finding> out;
    const Severity missingSeverity = spec.allowMissing ? Severity::Warning : Severity::Blocking;
    for (const AssetRef& asset : inv.assets) {
        if (asset.path.empty() || exists(asset.path)) {
            continue;
        }
        out.push_back({missingSeverity, "Missing file", std::string(spec.allowMissing ? "The file is missing and renders as nothing: " : "The file is missing and the job does not start until it is back or missing files are allowed: ") + asset.kind + " '" + asset.name + "' at " + asset.path});
    }
    if (inv.liveClips > 0 || inv.spoutClips > 0) {
        out.push_back({Severity::Warning, "Not reproducible", "Clips from live sources (NDI, camera, stream or Spout) render as nothing in an offline render. Number of clips: " + std::to_string(inv.liveClips + inv.spoutClips)});
    }
    if (inv.pluginClips > 0 || inv.plugins) {
        out.push_back({Severity::Warning, "Not reproducible", "Plugin sources and plugin modulation are not driven by the offline clock. Their output is not part of the guarantee."});
    }
    if (inv.personTracking) {
        out.push_back({Severity::Warning, "Not reproducible", "Person tracking needs a live camera picture. It is switched off during an offline render."});
    }
    if (inv.opticalFlow) {
        out.push_back({Severity::Warning, "Not reproducible", "Optical flow interpolation runs on a worker thread and is switched off during an offline render."});
    }
    if (inv.gpuParticles) {
        out.push_back({Severity::Warning, "Same computer only", "Particles on the graphics card may round differently on another graphics card or driver."});
    }
    if (inv.liveAudio && spec.audio == AudioMode::Demo) {
        out.push_back({Severity::Info, "Audio", "The live audio input is not used. The demo signal of the engine drives the audio reactive parts."});
    }
    if (spec.audio == AudioMode::Silent) {
        out.push_back({Severity::Info, "Audio", "The audio reactive parts see silence."});
    }
    if (spec.audio == AudioMode::File) {
        out.push_back({Severity::Info, "Audio", "The audio file is analysed in steps of one frame and also becomes the sound of the file."});
    }
    if (spec.audio == AudioMode::Clips) {
        out.push_back({Severity::Info, "Audio", "The sound of the clips drives the audio reactive parts."});
    }
    if (inv.soundPlugins && jobMixesClips(spec)) {
        out.push_back({Severity::Warning, "Audio", "Audio plugins are not used in an offline render."});
    }
    if (inv.mouse) {
        out.push_back({Severity::Warning, "Not reproducible", "Animations that follow the mouse stand still in the middle."});
    }
    if (inv.wallClock) {
        out.push_back({Severity::Warning, "Not reproducible", "The time of day and the date in nodes and shaders count from the moment the job starts, so two files are not the same."});
    }
    if (inv.liveNodes) {
        out.push_back({Severity::Warning, "Not reproducible", "MIDI and OSC nodes keep the values they have when the job starts."});
    }
    if (spec.vrslStrip && spec.width * 9 != spec.height * 16) {
        out.push_back({Severity::Warning, "VRSL strip", "The VRSL strip needs a picture in 16:9."});
    }
    if (spec.vrslStrip && spec.alpha) {
        out.push_back({Severity::Warning, "VRSL strip", "The VRSL strip is not transparent."});
    }
    auditTimeline(inv, spec, out);
    if (inv.controlInput) {
        out.push_back({Severity::Info, "Live control", "MIDI, OSC and the web interface are ignored while the job runs, so nobody can change the show during the render."});
    }
    if (inv.netSync || inv.djShow || inv.events) {
        out.push_back({Severity::Info, "Automation", "Network sync, the DJ show and event rules that listen to live inputs do not run during an offline render."});
    }
    if (inv.timecodeSource && !spec.timecode) {
        out.push_back({Severity::Info, "Timecode", "The show can follow incoming timecode. The job uses its own start time. Switch on timecode for the job to give shaders a timecode."});
    }
    if (inv.videoClips > 0) {
        out.push_back({Severity::Info, "Video clips", "Every frame waits for the exact picture of the clip. A clip with a variable frame rate or a damaged index can still land on a neighbouring frame."});
    }
    if (inv.textClips > 0 || inv.sceneClips > 0 || inv.imageClips > 0) {
        out.push_back({Severity::Info, "Loading", "The render waits for text, images and 3D scenes to finish loading before a frame is taken."});
    }
    if (inv.feedback) {
        out.push_back({Severity::Info, "Feedback", "Feedback effects start from an empty picture at the first frame, and the warm-up frames can fill them first."});
    }
    if (spec.alpha) {
        out.push_back({Severity::Info, "Transparency", "Layers in normal blend mode keep their transparency. Other blend modes, deck transitions and the master grade write opaque pixels."});
    }
    if (recordProfileInfo(spec.profile).hardware) {
        out.push_back({Severity::Info, "Encoder", "A hardware encoder may write a different file for the same pictures. The pictures before the encoder stay the same."});
    }
    out.push_back({Severity::Info, "Same computer", "The pictures are the same on the same computer, graphics card and driver. Another card or driver can round colours differently."});
    return out;
}

bool blocksStart(const std::vector<Finding>& findings) {
    return countFindings(findings, Severity::Blocking) > 0;
}

int countFindings(const std::vector<Finding>& findings, Severity severity) {
    return static_cast<int>(std::count_if(findings.begin(), findings.end(), [severity](const Finding& f) { return f.severity == severity; }));
}

double jobFraction(const Job& job) {
    if (job.frames <= 0) {
        return 0.0;
    }
    return std::clamp(static_cast<double>(job.done) / static_cast<double>(job.frames), 0.0, 1.0);
}

double jobEtaSeconds(const Job& job) {
    if (job.done <= 0 || job.frames <= job.done || job.renderSeconds <= 0.0) {
        return 0.0;
    }
    return job.renderSeconds / static_cast<double>(job.done) * static_cast<double>(job.frames - job.done);
}

std::string jobReport(const Job& job) {
    std::string text;
    text += "Job " + std::to_string(job.id) + ": " + job.spec.name + "\n";
    text += std::string("State: ") + jobStateName(job.state) + "\n";
    text += "Size: " + std::to_string(job.spec.width) + " x " + std::to_string(job.spec.height) + " at " + std::to_string(job.spec.fps) + " frames per second, " + recordProfileInfo(job.spec.profile).id + "\n";
    text += "Frames: " + std::to_string(job.done) + " of " + std::to_string(job.frames) + "\n";
    char seconds[64];
    std::snprintf(seconds, sizeof(seconds), "%.1f", job.renderSeconds);
    text += std::string("Render time: ") + seconds + " seconds\n";
    if (!job.path.empty()) {
        text += "File: " + job.path + "\n";
    }
    if (job.bytes > 0) {
        text += "Bytes: " + std::to_string(job.bytes) + "\n";
    }
    if (!job.error.empty()) {
        text += "Error: " + job.error + "\n";
    }
    if (!job.detail.empty()) {
        text += "Detail: " + job.detail + "\n";
    }
    for (const Finding& finding : job.findings) {
        if (finding.severity == Severity::Info) {
            continue;
        }
        text += std::string(finding.severity == Severity::Blocking ? "Blocking" : "Warning") + " (" + finding.area + "): " + finding.text + "\n";
    }
    return text;
}

bool Queue::add(const JobSpec& requested, std::string& problem, uint32_t* id) {
    if (static_cast<int>(jobs_.size()) >= kQueueLimit) {
        problem = "The queue is full";
        return false;
    }
    const SpecCheck check = checkSpec(requested);
    if (!check.valid) {
        problem = check.problem;
        return false;
    }
    Job job;
    job.id = nextId_++;
    job.spec = check.spec;
    job.frames = jobFrames(check.spec);
    jobs_.push_back(std::move(job));
    if (id != nullptr) {
        *id = jobs_.back().id;
    }
    return true;
}

bool Queue::remove(uint32_t id) {
    for (auto it = jobs_.begin(); it != jobs_.end(); ++it) {
        if (it->id == id) {
            if (it->state == JobState::Running || it->state == JobState::Paused) {
                return false;
            }
            jobs_.erase(it);
            return true;
        }
    }
    return false;
}

bool Queue::move(uint32_t id, int direction) {
    for (size_t i = 0; i < jobs_.size(); ++i) {
        if (jobs_[i].id != id) {
            continue;
        }
        const int target = static_cast<int>(i) + (direction < 0 ? -1 : 1);
        if (target < 0 || target >= static_cast<int>(jobs_.size())) {
            return false;
        }
        std::swap(jobs_[i], jobs_[static_cast<size_t>(target)]);
        return true;
    }
    return false;
}

Job* Queue::find(uint32_t id) {
    for (Job& job : jobs_) {
        if (job.id == id) {
            return &job;
        }
    }
    return nullptr;
}

const Job* Queue::find(uint32_t id) const {
    for (const Job& job : jobs_) {
        if (job.id == id) {
            return &job;
        }
    }
    return nullptr;
}

uint32_t Queue::nextQueued() const {
    if (holding_ || running() != 0) {
        return 0;
    }
    for (const Job& job : jobs_) {
        if (job.state == JobState::Queued) {
            return job.id;
        }
    }
    return 0;
}

uint32_t Queue::running() const {
    for (const Job& job : jobs_) {
        if (job.state == JobState::Running || job.state == JobState::Paused) {
            return job.id;
        }
    }
    return 0;
}

bool Queue::start(uint32_t id) {
    Job* job = find(id);
    if (job == nullptr || running() != 0) {
        return false;
    }
    if (job->state != JobState::Queued && job->state != JobState::Interrupted) {
        return false;
    }
    job->state = JobState::Running;
    job->done = 0;
    job->renderSeconds = 0.0;
    job->bytes = 0;
    job->error.clear();
    job->detail.clear();
    job->path.clear();
    ++job->attempts;
    return true;
}

void Queue::progress(uint32_t id, int64_t done, double renderSeconds, uint64_t bytes) {
    Job* job = find(id);
    if (job == nullptr || (job->state != JobState::Running && job->state != JobState::Paused)) {
        return;
    }
    job->done = std::clamp<int64_t>(done, 0, job->frames);
    job->renderSeconds = std::max(renderSeconds, 0.0);
    job->bytes = bytes;
}

bool Queue::pause(uint32_t id) {
    Job* job = find(id);
    if (job == nullptr || job->state != JobState::Running) {
        return false;
    }
    job->state = JobState::Paused;
    return true;
}

bool Queue::resume(uint32_t id) {
    Job* job = find(id);
    if (job == nullptr || job->state != JobState::Paused) {
        return false;
    }
    job->state = JobState::Running;
    return true;
}

void Queue::finish(uint32_t id, const std::string& path, uint64_t bytes) {
    Job* job = find(id);
    if (job == nullptr) {
        return;
    }
    job->state = JobState::Done;
    job->done = job->frames;
    job->path = path;
    job->bytes = bytes;
    job->error.clear();
}

void Queue::fail(uint32_t id, const std::string& error, const std::string& detail) {
    Job* job = find(id);
    if (job == nullptr) {
        return;
    }
    job->state = JobState::Failed;
    job->error = error;
    job->detail = detail;
}

bool Queue::cancel(uint32_t id) {
    Job* job = find(id);
    if (job == nullptr || jobStateFinal(job->state)) {
        return false;
    }
    job->state = JobState::Cancelled;
    return true;
}

bool Queue::retry(uint32_t id) {
    Job* job = find(id);
    if (job == nullptr) {
        return false;
    }
    if (job->state != JobState::Failed && job->state != JobState::Cancelled && job->state != JobState::Interrupted && job->state != JobState::Done) {
        return false;
    }
    job->state = JobState::Queued;
    job->done = 0;
    job->renderSeconds = 0.0;
    job->bytes = 0;
    job->error.clear();
    job->detail.clear();
    job->path.clear();
    return true;
}

void Queue::recover() {
    for (Job& job : jobs_) {
        if (job.state == JobState::Running || job.state == JobState::Paused) {
            job.state = JobState::Interrupted;
            job.error = "The program stopped while this job was running";
        }
    }
}

int Queue::clearFinished() {
    const size_t before = jobs_.size();
    jobs_.erase(std::remove_if(jobs_.begin(), jobs_.end(), [](const Job& job) { return jobStateFinal(job.state); }), jobs_.end());
    return static_cast<int>(before - jobs_.size());
}

int Queue::count(JobState state) const {
    return static_cast<int>(std::count_if(jobs_.begin(), jobs_.end(), [state](const Job& job) { return job.state == state; }));
}

void Queue::setFindings(uint32_t id, std::vector<Finding> findings) {
    if (Job* job = find(id)) {
        job->findings = std::move(findings);
    }
}

bool Queue::replace(std::vector<Job> jobs, uint32_t nextId, bool holding) {
    if (static_cast<int>(jobs.size()) > kQueueLimit) {
        return false;
    }
    jobs_ = std::move(jobs);
    uint32_t highest = 0;
    for (const Job& job : jobs_) {
        highest = std::max(highest, job.id);
    }
    nextId_ = std::max(nextId, highest + 1);
    holding_ = holding;
    return true;
}

}
