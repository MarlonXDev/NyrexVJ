#include "check.hpp"

#include "audio/offline_audio.hpp"
#include "core/offline_render.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace nvj;
using namespace nvj::offline;

JobSpec goodSpec() {
    JobSpec spec;
    spec.name = "Test";
    spec.show = "{\"name\":\"x\"}";
    spec.durationSeconds = 2.0;
    spec.fps = 30;
    spec.width = 1920;
    spec.height = 1080;
    return spec;
}

bool exists(const std::string&) {
    return true;
}

void testClock() {
    CHECK(frameTime(0, 30) == 0.0);
    CHECK(frameTime(30, 30) == 1.0);
    CHECK(frameTime(3, 24) == 0.125);
    CHECK(frameStep(25) == 0.04);
    CHECK(frameTime(10, 0) == 10.0);
    double sum = 0.0;
    for (int i = 0; i < 1000; ++i) {
        sum += frameStep(60);
    }
    CHECK(std::fabs(sum - frameTime(1000, 60)) < 1.0e-9);
    JobSpec spec = goodSpec();
    CHECK(jobFrames(spec) == 60);
    spec.durationSeconds = 0.05;
    spec.fps = 24;
    CHECK(jobFrames(spec) == 1);
    spec.durationSeconds = 10.0;
    spec.fps = 60;
    CHECK(jobFrames(spec) == 600);
    spec.durationSeconds = 1.0 / 3.0;
    spec.fps = 30;
    CHECK(jobFrames(spec) == 10);
    spec.durationSeconds = 0.125;
    spec.fps = 30;
    CHECK(jobFrames(spec) == 4);
    spec.durationSeconds = 0.1;
    spec.fps = 24;
    CHECK(jobFrames(spec) == 2);
    spec.durationSeconds = 0.0417;
    spec.fps = 24;
    CHECK(jobFrames(spec) == 1);
    CHECK(audioSamplesUpTo(0, 30, 48000) == 0);
    CHECK(audioSamplesUpTo(30, 30, 48000) == 48000);
    CHECK(audioSamplesUpTo(1, 30, 48000) == 1600);
    CHECK(audioSamplesUpTo(1, 24, 44100) == 1838);
    CHECK(audioSamplesUpTo(-5, 30, 48000) == 0);
    int64_t previous = 0;
    bool steady = true;
    for (int64_t frame = 1; frame <= 5000; ++frame) {
        const int64_t now = audioSamplesUpTo(frame, 29, 44100);
        const int64_t length = now - previous;
        steady = steady && (length == 1520 || length == 1521 || length == 1522);
        previous = now;
    }
    CHECK(steady);
    CHECK(audioSamplesUpTo(29 * 3600, 29, 44100) == 44100ll * 3600ll);
}

void testNames() {
    for (const AudioMode mode : {AudioMode::Demo, AudioMode::Silent, AudioMode::File}) {
        CHECK(audioModeFromName(audioModeName(mode)) == mode);
    }
    CHECK(audioModeFromName("nonsense") == AudioMode::Demo);
    for (int i = 0; i < 7; ++i) {
        const JobState state = static_cast<JobState>(i);
        CHECK(jobStateFromName(jobStateName(state), JobState::Failed) == state);
    }
    CHECK(jobStateFromName("x", JobState::Paused) == JobState::Paused);
    CHECK(jobStateFinal(JobState::Done) && jobStateFinal(JobState::Failed) && jobStateFinal(JobState::Cancelled));
    CHECK(!jobStateFinal(JobState::Queued) && !jobStateFinal(JobState::Running) && !jobStateFinal(JobState::Paused) && !jobStateFinal(JobState::Interrupted));
    CHECK(std::string(severityName(Severity::Blocking)) == "blocking" && std::string(severityName(Severity::Warning)) == "warning" && std::string(severityName(Severity::Info)) == "info");
}

void testSpecCheck() {
    SpecCheck check = checkSpec(goodSpec());
    CHECK(check.valid && check.problem.empty());
    CHECK(check.spec.width == 1920 && check.spec.height == 1080);

    JobSpec spec = goodSpec();
    spec.name.clear();
    CHECK(!checkSpec(spec).valid);
    spec = goodSpec();
    spec.name = std::string(121, 'a');
    CHECK(!checkSpec(spec).valid);
    spec = goodSpec();
    spec.name = std::string(120, 'a');
    CHECK(checkSpec(spec).valid);
    spec = goodSpec();
    spec.name = "bad\x01name";
    CHECK(!checkSpec(spec).valid);
    spec = goodSpec();
    spec.show.clear();
    CHECK(!checkSpec(spec).valid);
    spec = goodSpec();
    spec.show.assign(kShowLimitBytes + 1, 'x');
    CHECK(!checkSpec(spec).valid);
    spec = goodSpec();
    spec.show.assign(kShowLimitBytes, 'x');
    CHECK(checkSpec(spec).valid);
    spec = goodSpec();
    spec.timelineText.assign(kShowLimitBytes + 1, 'x');
    CHECK(!checkSpec(spec).valid);
    spec = goodSpec();
    spec.folder = std::string(kPathLimit + 1, 'a');
    CHECK(!checkSpec(spec).valid);
    spec = goodSpec();
    spec.audioPath = std::string(kPathLimit + 1, 'a');
    CHECK(!checkSpec(spec).valid);

    spec = goodSpec();
    spec.durationSeconds = 0.04;
    CHECK(!checkSpec(spec).valid);
    spec.durationSeconds = 0.05;
    CHECK(checkSpec(spec).valid);
    spec.durationSeconds = kLongestSeconds;
    spec.fps = 24;
    CHECK(checkSpec(spec).valid);
    spec.durationSeconds = kLongestSeconds + 1.0;
    CHECK(!checkSpec(spec).valid);
    spec.durationSeconds = std::numeric_limits<double>::quiet_NaN();
    CHECK(!checkSpec(spec).valid);
    spec.durationSeconds = std::numeric_limits<double>::infinity();
    CHECK(!checkSpec(spec).valid);

    spec = goodSpec();
    spec.startSeconds = -0.001;
    CHECK(!checkSpec(spec).valid);
    spec.startSeconds = kLatestStartSeconds;
    CHECK(checkSpec(spec).valid);
    spec.startSeconds = kLatestStartSeconds + 1.0;
    CHECK(!checkSpec(spec).valid);
    spec.startSeconds = std::numeric_limits<double>::quiet_NaN();
    CHECK(!checkSpec(spec).valid);

    spec = goodSpec();
    spec.warmupFrames = -1;
    CHECK(!checkSpec(spec).valid);
    spec.warmupFrames = kWarmupLimit;
    CHECK(checkSpec(spec).valid);
    spec.warmupFrames = kWarmupLimit + 1;
    CHECK(!checkSpec(spec).valid);

    spec = goodSpec();
    spec.audio = AudioMode::File;
    CHECK(!checkSpec(spec).valid);
    spec.audioPath = "a.wav";
    CHECK(checkSpec(spec).valid);

    spec = goodSpec();
    spec.width = 3840;
    spec.height = 2160;
    CHECK(checkSpec(spec).valid);
    spec.width = 3842;
    CHECK(!checkSpec(spec).valid);
    spec = goodSpec();
    spec.width = 8;
    CHECK(!checkSpec(spec).valid);
    spec = goodSpec();
    spec.width = 7680;
    spec.height = 16;
    CHECK(checkSpec(spec).valid);
    spec.width = 7682;
    CHECK(!checkSpec(spec).valid);

    spec = goodSpec();
    spec.profile = RecordProfile::Hap;
    spec.width = 1922;
    spec.height = 1082;
    check = checkSpec(spec);
    CHECK(check.valid && check.spec.width == 1920 && check.spec.height == 1080);

    spec = goodSpec();
    spec.fps = 29;
    check = checkSpec(spec);
    CHECK(check.valid && check.spec.fps == 30);
    spec.fps = 1000;
    check = checkSpec(spec);
    CHECK(check.valid && check.spec.fps == 120);
    spec.fps = 0;
    check = checkSpec(spec);
    CHECK(check.valid && check.spec.fps == 24);

    spec = goodSpec();
    spec.quality = 500;
    CHECK(checkSpec(spec).spec.quality == 100);
    spec.quality = -4;
    CHECK(checkSpec(spec).spec.quality == 0);

    spec = goodSpec();
    spec.alpha = true;
    CHECK(!checkSpec(spec).valid);
    for (const RecordProfile profile : {RecordProfile::ProRes4444, RecordProfile::HapAlpha, RecordProfile::Ffv1, RecordProfile::Vp9}) {
        spec.profile = profile;
        CHECK(checkSpec(spec).valid);
    }
    for (const RecordProfile profile : {RecordProfile::H264Software, RecordProfile::ProResHq, RecordProfile::Hap, RecordProfile::HapQ, RecordProfile::MotionJpeg, RecordProfile::H264Hardware, RecordProfile::HevcHardware}) {
        spec.profile = profile;
        CHECK(!checkSpec(spec).valid);
    }

    spec = goodSpec();
    spec.profile = RecordProfile::ProResHq;
    spec.fps = 120;
    spec.durationSeconds = 12501.0;
    CHECK(!checkSpec(spec).valid);
    spec.durationSeconds = 12000.0;
    CHECK(checkSpec(spec).valid);
}

void testRecordSettings() {
    JobSpec spec = goodSpec();
    spec.audio = AudioMode::File;
    spec.alpha = false;
    RecordSettings settings = recordSettingsFor(spec);
    CHECK(settings.audio && settings.audioChannels == 2 && settings.crashSafe && settings.width == 1920 && settings.fps == 30);
    spec.audio = AudioMode::Demo;
    CHECK(!recordSettingsFor(spec).audio);
    spec.audio = AudioMode::Silent;
    CHECK(!recordSettingsFor(spec).audio);
    spec.profile = RecordProfile::ProRes4444;
    spec.alpha = true;
    CHECK(recordSettingsFor(spec).alpha && recordSettingsFor(spec).profile == RecordProfile::ProRes4444);
}

void testEstimate() {
    JobSpec spec = goodSpec();
    const uint64_t base = estimateFileBytes(spec);
    CHECK(base > 100000 && base < 100000000);
    spec.durationSeconds = 4.0;
    CHECK(estimateFileBytes(spec) > base * 19 / 10 && estimateFileBytes(spec) < base * 21 / 10);
    spec = goodSpec();
    spec.quality = 100;
    CHECK(estimateFileBytes(spec) > base);
    spec.quality = 0;
    CHECK(estimateFileBytes(spec) < base);
    spec = goodSpec();
    spec.profile = RecordProfile::HevcHardware;
    CHECK(estimateFileBytes(spec) < base);
    spec.profile = RecordProfile::Vp9;
    CHECK(estimateFileBytes(spec) < base);
    spec = goodSpec();
    spec.profile = RecordProfile::Ffv1;
    CHECK(estimateFileBytes(spec) > base);
    spec.profile = RecordProfile::ProRes4444;
    const uint64_t prores = estimateFileBytes(spec);
    spec.width = 3840;
    spec.height = 2160;
    CHECK(estimateFileBytes(spec) > prores * 3);
    spec = goodSpec();
    spec.audio = AudioMode::File;
    CHECK(estimateFileBytes(spec) > base);
    spec = goodSpec();
    spec.profile = RecordProfile::MotionJpeg;
    CHECK(estimateFileBytes(spec) > 0);
    spec = goodSpec();
    spec.width = 3840;
    spec.height = 2160;
    spec.fps = 120;
    spec.quality = 100;
    spec.durationSeconds = 1.0;
    const double wanted = 8294400.0 * 120.0 * 0.22 / 8.0;
    CHECK(std::fabs(static_cast<double>(estimateFileBytes(spec)) - wanted) < 10.0);
}

void testAudit() {
    JobSpec spec = goodSpec();
    ShowInventory inv;
    std::vector<Finding> findings = auditShow(inv, spec, exists);
    CHECK(countFindings(findings, Severity::Blocking) == 0);
    CHECK(countFindings(findings, Severity::Warning) == 0);
    CHECK(countFindings(findings, Severity::Info) >= 1);
    CHECK(!blocksStart(findings));

    inv.assets.push_back({"Video", "a.mp4", "/x/a.mp4"});
    inv.assets.push_back({"Image", "b.png", ""});
    const auto missing = [](const std::string& path) { return path != "/x/a.mp4"; };
    findings = auditShow(inv, spec, missing);
    CHECK(countFindings(findings, Severity::Blocking) == 1);
    CHECK(blocksStart(findings));
    CHECK(findings[0].area == "Missing file" && findings[0].text.find("a.mp4") != std::string::npos);
    spec.allowMissing = true;
    findings = auditShow(inv, spec, missing);
    CHECK(countFindings(findings, Severity::Blocking) == 0 && countFindings(findings, Severity::Warning) == 1 && !blocksStart(findings));
    spec.allowMissing = false;
    inv.assets.pop_back();
    findings = auditShow(inv, spec, exists);
    CHECK(countFindings(findings, Severity::Blocking) == 0);

    auto has = [&](const ShowInventory& i, const JobSpec& s, const char* area, Severity severity) {
        for (const Finding& finding : auditShow(i, s, exists)) {
            if (finding.area == area && finding.severity == severity) {
                return true;
            }
        }
        return false;
    };
    spec = goodSpec();
    ShowInventory other;
    other.liveClips = 2;
    CHECK(has(other, spec, "Not reproducible", Severity::Warning));
    other = ShowInventory{};
    other.spoutClips = 1;
    CHECK(has(other, spec, "Not reproducible", Severity::Warning));
    other = ShowInventory{};
    other.pluginClips = 1;
    CHECK(has(other, spec, "Not reproducible", Severity::Warning));
    other = ShowInventory{};
    other.plugins = true;
    CHECK(has(other, spec, "Not reproducible", Severity::Warning));
    other = ShowInventory{};
    other.personTracking = true;
    CHECK(has(other, spec, "Not reproducible", Severity::Warning));
    other = ShowInventory{};
    other.opticalFlow = true;
    CHECK(has(other, spec, "Not reproducible", Severity::Warning));
    other = ShowInventory{};
    other.gpuParticles = true;
    CHECK(has(other, spec, "Same computer only", Severity::Warning));
    other = ShowInventory{};
    other.liveAudio = true;
    CHECK(has(other, spec, "Audio", Severity::Info));
    spec.audio = AudioMode::Silent;
    CHECK(has(ShowInventory{}, spec, "Audio", Severity::Info));
    spec.audio = AudioMode::File;
    CHECK(has(ShowInventory{}, spec, "Audio", Severity::Info));
    spec = goodSpec();
    other = ShowInventory{};
    other.controlInput = true;
    CHECK(has(other, spec, "Live control", Severity::Info));
    other = ShowInventory{};
    other.netSync = true;
    CHECK(has(other, spec, "Automation", Severity::Info));
    other = ShowInventory{};
    other.djShow = true;
    CHECK(has(other, spec, "Automation", Severity::Info));
    other = ShowInventory{};
    other.events = true;
    CHECK(has(other, spec, "Automation", Severity::Info));
    other = ShowInventory{};
    other.timecodeSource = true;
    CHECK(has(other, spec, "Timecode", Severity::Info));
    spec.timecode = true;
    CHECK(!has(other, spec, "Timecode", Severity::Info));
    spec = goodSpec();
    other = ShowInventory{};
    other.videoClips = 1;
    CHECK(has(other, goodSpec(), "Video clips", Severity::Info));
    other = ShowInventory{};
    other.textClips = 1;
    CHECK(has(other, goodSpec(), "Loading", Severity::Info));
    other = ShowInventory{};
    other.sceneClips = 1;
    CHECK(has(other, goodSpec(), "Loading", Severity::Info));
    other = ShowInventory{};
    other.imageClips = 1;
    CHECK(has(other, goodSpec(), "Loading", Severity::Info));
    other = ShowInventory{};
    other.feedback = true;
    CHECK(has(other, goodSpec(), "Feedback", Severity::Info));
    spec = goodSpec();
    spec.profile = RecordProfile::ProRes4444;
    spec.alpha = true;
    CHECK(has(ShowInventory{}, spec, "Transparency", Severity::Info));
    spec = goodSpec();
    spec.profile = RecordProfile::H264Hardware;
    CHECK(has(ShowInventory{}, spec, "Encoder", Severity::Info));
    CHECK(!has(ShowInventory{}, goodSpec(), "Encoder", Severity::Info));
    CHECK(has(ShowInventory{}, goodSpec(), "Same computer", Severity::Info));
    CHECK(!has(ShowInventory{}, goodSpec(), "Transparency", Severity::Info));
}

void testQueue() {
    Queue queue;
    std::string problem;
    uint32_t a = 0;
    uint32_t b = 0;
    uint32_t c = 0;
    CHECK(queue.add(goodSpec(), problem, &a) && a == 1);
    CHECK(queue.add(goodSpec(), problem, &b) && b == 2);
    CHECK(queue.add(goodSpec(), problem, &c) && c == 3);
    JobSpec bad = goodSpec();
    bad.show.clear();
    CHECK(!queue.add(bad, problem) && !problem.empty());
    CHECK(queue.jobs().size() == 3);
    CHECK(queue.jobs()[0].frames == 60 && queue.jobs()[0].state == JobState::Queued);
    CHECK(queue.nextQueued() == a);
    CHECK(queue.running() == 0);

    CHECK(queue.move(c, -1));
    CHECK(queue.jobs()[1].id == c && queue.jobs()[2].id == b);
    CHECK(!queue.move(a, -1));
    CHECK(!queue.move(b, 1));
    CHECK(!queue.move(99, 1));
    CHECK(queue.move(c, 1));
    CHECK(queue.jobs()[1].id == b && queue.jobs()[2].id == c);

    CHECK(queue.start(a));
    CHECK(queue.running() == a);
    CHECK(queue.nextQueued() == 0);
    CHECK(!queue.start(b));
    CHECK(!queue.start(a));
    CHECK(queue.find(a)->attempts == 1 && queue.find(a)->state == JobState::Running);
    CHECK(!queue.remove(a));
    CHECK(!queue.retry(a));
    CHECK(!queue.resume(a));

    queue.progress(a, 20, 4.0, 1000);
    CHECK(queue.find(a)->done == 20 && queue.find(a)->bytes == 1000);
    CHECK(std::fabs(jobFraction(*queue.find(a)) - 20.0 / 60.0) < 1.0e-12);
    CHECK(std::fabs(jobEtaSeconds(*queue.find(a)) - 8.0) < 1.0e-9);
    queue.progress(a, 999, 5.0, 1);
    CHECK(queue.find(a)->done == 60);
    queue.progress(a, -4, -1.0, 1);
    CHECK(queue.find(a)->done == 0 && queue.find(a)->renderSeconds == 0.0);
    queue.progress(b, 5, 1.0, 1);
    CHECK(queue.find(b)->done == 0);
    queue.progress(a, 30, 3.0, 5);

    CHECK(queue.pause(a));
    CHECK(queue.find(a)->state == JobState::Paused);
    CHECK(queue.running() == a);
    CHECK(!queue.remove(a));
    CHECK(queue.find(a) != nullptr);
    CHECK(!queue.pause(a));
    CHECK(!queue.start(b));
    CHECK(queue.resume(a));
    CHECK(queue.find(a)->state == JobState::Running);
    CHECK(!queue.pause(b));

    queue.finish(a, "/out/a.mp4", 4242);
    CHECK(queue.find(a)->state == JobState::Done && queue.find(a)->done == 60 && queue.find(a)->path == "/out/a.mp4" && queue.find(a)->bytes == 4242);
    CHECK(queue.nextQueued() == b);
    CHECK(queue.start(b));
    queue.fail(b, "The encoder stopped", "disk");
    CHECK(queue.find(b)->state == JobState::Failed && queue.find(b)->error == "The encoder stopped" && queue.find(b)->detail == "disk");
    CHECK(queue.retry(b));
    CHECK(queue.find(b)->state == JobState::Queued && queue.find(b)->error.empty() && queue.find(b)->done == 0);
    CHECK(queue.start(b));
    CHECK(queue.find(b)->attempts == 2);
    CHECK(queue.cancel(b));
    CHECK(queue.find(b)->state == JobState::Cancelled);
    CHECK(!queue.cancel(b));
    CHECK(!queue.cancel(a));
    CHECK(queue.cancel(c));
    CHECK(queue.retry(a));
    CHECK(queue.find(a)->state == JobState::Queued);
    CHECK(!queue.retry(99));

    CHECK(queue.count(JobState::Cancelled) == 2 && queue.count(JobState::Queued) == 1);
    CHECK(queue.clearFinished() == 2);
    CHECK(queue.jobs().size() == 1 && queue.jobs()[0].id == a);
    CHECK(queue.remove(a));
    CHECK(queue.jobs().empty());
    CHECK(queue.add(goodSpec(), problem, &a) && a == 4);

    queue.setHolding(true);
    CHECK(queue.nextQueued() == 0 && queue.holding());
    queue.setHolding(false);
    CHECK(queue.nextQueued() == a);

    CHECK(queue.start(a));
    queue.progress(a, 10, 1.0, 1);
    queue.recover();
    CHECK(queue.find(a)->state == JobState::Interrupted && !queue.find(a)->error.empty());
    CHECK(queue.running() == 0);
    CHECK(queue.start(a));
    CHECK(queue.find(a)->done == 0 && queue.find(a)->error.empty() && queue.find(a)->attempts == 2);
    queue.fail(a, "x", "");
    queue.recover();
    CHECK(queue.find(a)->state == JobState::Failed);
    CHECK(queue.retry(a) && queue.start(a));
    CHECK(queue.pause(a));
    queue.recover();
    CHECK(queue.find(a)->state == JobState::Interrupted);
    CHECK(queue.retry(a));
    CHECK(queue.find(a)->state == JobState::Queued);

    queue.setFindings(a, {{Severity::Warning, "x", "y"}});
    CHECK(queue.find(a)->findings.size() == 1);
    queue.setFindings(77, {});
}

void testQueueLimit() {
    Queue queue;
    std::string problem;
    for (int i = 0; i < kQueueLimit; ++i) {
        CHECK(queue.add(goodSpec(), problem));
    }
    CHECK(!queue.add(goodSpec(), problem));
    CHECK(queue.remove(1));
    CHECK(queue.add(goodSpec(), problem));
    std::set<uint32_t> ids;
    for (const Job& job : queue.jobs()) {
        ids.insert(job.id);
    }
    CHECK(static_cast<int>(ids.size()) == kQueueLimit);
    CHECK(queue.replace(std::vector<Job>(static_cast<size_t>(kQueueLimit + 1)), 1, false) == false);
    CHECK(static_cast<int>(queue.jobs().size()) == kQueueLimit);
}

void testReport() {
    Job job;
    job.id = 7;
    job.spec = goodSpec();
    job.frames = 60;
    job.done = 12;
    job.renderSeconds = 3.25;
    job.state = JobState::Failed;
    job.error = "The encoder stopped";
    job.detail = "no space";
    job.path = "/o/x.mp4";
    job.bytes = 99;
    job.findings.push_back({Severity::Blocking, "Missing file", "gone"});
    job.findings.push_back({Severity::Warning, "Not reproducible", "live"});
    job.findings.push_back({Severity::Info, "Audio", "quiet"});
    const std::string text = jobReport(job);
    CHECK(text.find("Job 7") != std::string::npos);
    CHECK(text.find("failed") != std::string::npos);
    CHECK(text.find("12 of 60") != std::string::npos);
    CHECK(text.find("3.2 seconds") != std::string::npos || text.find("3.3 seconds") != std::string::npos);
    CHECK(text.find("The encoder stopped") != std::string::npos && text.find("no space") != std::string::npos);
    CHECK(text.find("/o/x.mp4") != std::string::npos && text.find("Bytes: 99") != std::string::npos);
    CHECK(text.find("Blocking (Missing file): gone") != std::string::npos && text.find("Warning (Not reproducible): live") != std::string::npos);
    CHECK(text.find("quiet") == std::string::npos);
    Job empty;
    CHECK(jobFraction(empty) == 0.0 && jobEtaSeconds(empty) == 0.0);
    empty.frames = 10;
    empty.done = 10;
    empty.renderSeconds = 5.0;
    CHECK(jobEtaSeconds(empty) == 0.0 && jobFraction(empty) == 1.0);
}

Queue sampleQueue() {
    Queue queue;
    std::string problem;
    JobSpec spec = goodSpec();
    spec.name = "One";
    spec.audio = AudioMode::File;
    spec.audioPath = "a.wav";
    spec.profile = RecordProfile::ProRes4444;
    spec.alpha = true;
    spec.startSeconds = 12.5;
    spec.timecode = true;
    spec.timeline = false;
    spec.allowMissing = true;
    spec.warmupFrames = 30;
    spec.timelineText = "{\"t\":1}";
    queue.add(spec, problem);
    spec = goodSpec();
    spec.name = "Two";
    queue.add(spec, problem);
    queue.start(1);
    queue.progress(1, 7, 2.5, 777);
    queue.fail(1, "boom", "detail");
    queue.setFindings(1, {{Severity::Warning, "A", "b"}, {Severity::Blocking, "C", "d"}, {Severity::Info, "E", "f"}});
    queue.setHolding(true);
    return queue;
}

void testJson() {
    const Queue queue = sampleQueue();
    const std::string text = queueToJson(queue);
    Queue loaded;
    std::string problem;
    CHECK(queueFromJson(text, loaded, problem));
    CHECK(loaded.jobs().size() == 2 && loaded.holding() && loaded.nextId() == queue.nextId());
    const Job& one = loaded.jobs()[0];
    CHECK(one.id == 1 && one.state == JobState::Failed && one.done == 7 && one.attempts == 1 && one.bytes == 777);
    CHECK(one.spec.name == "One" && one.spec.audio == AudioMode::File && one.spec.audioPath == "a.wav" && one.spec.profile == RecordProfile::ProRes4444 && one.spec.alpha);
    CHECK(one.spec.startSeconds == 12.5 && one.spec.timecode && !one.spec.timeline && one.spec.allowMissing && one.spec.warmupFrames == 30);
    CHECK(one.spec.timelineText == "{\"t\":1}" && one.spec.show == "{\"name\":\"x\"}");
    CHECK(one.error == "boom" && one.detail == "detail" && std::fabs(one.renderSeconds - 2.5) < 1.0e-12);
    CHECK(one.findings.size() == 2 && one.findings[0].area == "A" && one.findings[1].severity == Severity::Blocking);
    CHECK(loaded.jobs()[1].spec.name == "Two" && loaded.jobs()[1].state == JobState::Queued);
    CHECK(queueToJson(loaded) == text);

    Queue replaced;
    std::string ignored;
    replaced.add(goodSpec(), ignored);
    CHECK(queueFromJson(text, replaced, problem) && replaced.jobs().size() == 2);

    JobSpec spec;
    CHECK(specFromJson(specToJson(queue.jobs()[0].spec), spec, problem));
    CHECK(spec.name == "One" && spec.profile == RecordProfile::ProRes4444 && spec.startSeconds == 12.5);
    CHECK(!specFromJson("not json", spec, problem));
    CHECK(!specFromJson("[1]", spec, problem));
    CHECK(specFromJson("{}", spec, problem));
}

void testLongTextsStayReadable() {
    Queue queue;
    std::string problem;
    uint32_t id = 0;
    CHECK(queue.add(goodSpec(), problem, &id));
    CHECK(queue.add(goodSpec(), problem));
    CHECK(queue.start(id));
    std::string umlauts;
    for (int i = 0; i < 3000; ++i) {
        umlauts += "\xC3\xA4";
    }
    queue.fail(id, "The show does not match the library: x" + umlauts, umlauts + "\xFF\xFE");
    std::vector<Finding> findings;
    for (int i = 0; i < 200; ++i) {
        findings.push_back({Severity::Blocking, "Missing file", "The file is missing: " + std::to_string(i) + umlauts});
    }
    queue.setFindings(id, findings);
    Queue loaded;
    problem.clear();
    CHECK(queueFromJson(queueToJson(queue), loaded, problem));
    CHECK(problem.empty());
    CHECK(loaded.jobs().size() == 2);
    if (loaded.jobs().size() == 2) {
        const Job& job = loaded.jobs()[0];
        CHECK(job.state == JobState::Failed && job.spec.show == goodSpec().show);
        CHECK(job.error.size() > 700 && nvj::utf::valid(job.error) && job.error.rfind("The show does not match", 0) == 0);
        CHECK(job.detail.size() > 1900 && nvj::utf::valid(job.detail));
        CHECK(job.findings.size() == 64 && job.findings[1].text.rfind("The file is missing: 1", 0) == 0);
    }
    CHECK(queueToJson(loaded) == queueToJson(queue));
}

nlohmann::json parsed(const std::string& text) {
    return nlohmann::json::parse(text);
}

bool rejects(const nlohmann::json& root) {
    Queue queue;
    std::string problem;
    const bool ok = queueFromJson(root.dump(), queue, problem);
    return !ok && !problem.empty();
}

void testTimelineAudit() {
    JobSpec spec = goodSpec();
    ShowInventory inv;
    const auto texts = [&](Severity severity) {
        std::string all;
        for (const Finding& finding : auditShow(inv, spec, exists)) {
            if (finding.severity == severity && (finding.area == "Timeline" || finding.area == "VRSL strip" || finding.area == "Audio" || finding.area == "Not reproducible")) {
                all += finding.text + "\n";
            }
        }
        return all;
    };
    CHECK(texts(Severity::Warning).empty());
    inv.timeline.used = true;
    inv.timeline.missingClips = {"Gone"};
    inv.timeline.missingEffects = {"No Effect"};
    inv.timeline.emptyColumns = {"4"};
    inv.timeline.lockedLayers = {"2"};
    inv.timeline.unknownTargets = {"nothing/here"};
    inv.timeline.liveCues = {"record/start"};
    inv.timeline.cues = true;
    inv.timeline.loop = true;
    const std::string warnings = texts(Severity::Warning);
    for (const char* part : {"Gone", "No Effect", ": 4", ": 2", "nothing/here", "record/start"}) {
        CHECK(warnings.find(part) != std::string::npos);
    }
    CHECK(texts(Severity::Info).find("loop") != std::string::npos);
    CHECK(!blocksStart(auditShow(inv, spec, exists)));
    spec.cues = false;
    CHECK(texts(Severity::Warning).find("record/start") == std::string::npos);
    CHECK(texts(Severity::Info).find("The cues are switched off") != std::string::npos);
    spec.timeline = false;
    CHECK(texts(Severity::Warning).empty());
    CHECK(texts(Severity::Info).find("not played") != std::string::npos);

    inv = ShowInventory{};
    spec = goodSpec();
    spec.vrslStrip = true;
    CHECK(texts(Severity::Warning).empty());
    spec.width = 1280;
    spec.height = 720;
    CHECK(texts(Severity::Warning).empty());
    spec.height = 1024;
    CHECK(texts(Severity::Warning).find("16:9") != std::string::npos);
    spec = goodSpec();
    inv.soundPlugins = true;
    CHECK(texts(Severity::Warning).empty());
    spec.clipSound = true;
    CHECK(texts(Severity::Warning).find("Audio plugins") != std::string::npos);
    inv.mouse = true;
    CHECK(texts(Severity::Warning).find("mouse") != std::string::npos);
    CHECK(texts(Severity::Warning).find("time of day") == std::string::npos && texts(Severity::Warning).find("MIDI and OSC nodes") == std::string::npos);
    inv.wallClock = true;
    inv.liveNodes = true;
    CHECK(texts(Severity::Warning).find("time of day") != std::string::npos && texts(Severity::Warning).find("MIDI and OSC nodes") != std::string::npos);

    CHECK(nameList({}).empty() && nameList({"a"}) == "a" && nameList({"a", "b"}) == "a, b");
    CHECK(nameList({"a", "b", "c", "d", "e", "f", "g"}) == "a, b, c, d, e, +2");
}

void testSoundOfTheClips() {
    JobSpec spec = goodSpec();
    CHECK(!jobSound(spec) && !jobMixesClips(spec) && !recordSettingsFor(spec).audio);
    spec.clipSound = true;
    CHECK(jobSound(spec) && jobMixesClips(spec) && recordSettingsFor(spec).audio);
    spec = goodSpec();
    spec.audio = AudioMode::Clips;
    CHECK(!jobSound(spec) && jobMixesClips(spec));
    spec.audio = AudioMode::File;
    CHECK(jobSound(spec) && !jobMixesClips(spec));

    spec = goodSpec();
    spec.audio = AudioMode::Clips;
    spec.clipSound = true;
    spec.vrslStrip = true;
    spec.cues = false;
    spec.selectedLayer = 5;
    spec.selectedColumn = 7;
    JobSpec back;
    std::string problem;
    const std::string text = specToJson(spec);
    CHECK(specFromJson(text, back, problem));
    CHECK(back.audio == AudioMode::Clips && back.clipSound && back.vrslStrip && !back.cues && back.selectedLayer == 5 && back.selectedColumn == 7);
    nlohmann::json node = nlohmann::json::parse(text);
    CHECK(node["audio"] == "demo");
    for (const char* key : {"clipsDrive", "clipSound", "vrslStrip", "cues", "layer", "column"}) {
        node.erase(key);
    }
    CHECK(specFromJson(node.dump(), back, problem));
    CHECK(back.audio == AudioMode::Demo && !back.clipSound && !back.vrslStrip && back.cues && back.selectedLayer == 0 && back.selectedColumn == 0);
    node["layer"] = 4000;
    CHECK(!specFromJson(node.dump(), back, problem));
    node["layer"] = 1;
    node["clipSound"] = "yes";
    CHECK(!specFromJson(node.dump(), back, problem));
}

void testJsonStrict() {
    const std::string text = queueToJson(sampleQueue());
    Queue queue;
    std::string problem;
    CHECK(!queueFromJson("", queue, problem));
    CHECK(!queueFromJson("{", queue, problem));
    CHECK(!queueFromJson("[]", queue, problem));
    CHECK(!queueFromJson("{}", queue, problem));
    CHECK(!queueFromJson(std::string(kQueueFileLimitBytes + 1, ' '), queue, problem));
    problem.clear();
    CHECK(!queueFromJson(text + std::string(kQueueFileLimitBytes, ' '), queue, problem));
    CHECK(problem == "The queue file is too large");
    problem.clear();
    CHECK(queueFromJson(text, queue, problem));

    auto root = parsed(text);
    root["format"] = "other";
    CHECK(rejects(root));
    root = parsed(text);
    root.erase("format");
    CHECK(rejects(root));
    root = parsed(text);
    root["format"] = 3;
    CHECK(rejects(root));
    root = parsed(text);
    root["version"] = 2;
    CHECK(rejects(root));
    root = parsed(text);
    root["version"] = "1";
    CHECK(rejects(root));
    root = parsed(text);
    root.erase("version");
    CHECK(rejects(root));
    root = parsed(text);
    root["holding"] = 1;
    CHECK(rejects(root));
    root = parsed(text);
    root["nextId"] = 0;
    CHECK(rejects(root));
    root = parsed(text);
    root["nextId"] = 1.5;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"] = 5;
    CHECK(rejects(root));
    root = parsed(text);
    root.erase("jobs");
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"] = nlohmann::json::array();
    for (int i = 0; i <= kQueueLimit; ++i) {
        root["jobs"].push_back(parsed(text)["jobs"][1]);
        root["jobs"].back()["id"] = i + 1;
    }
    CHECK(rejects(root));
    {
        Queue tooMany;
        std::string reason;
        CHECK(!queueFromJson(root.dump(), tooMany, reason));
        CHECK(reason == "The queue file has no job list or too many jobs");
        CHECK(tooMany.jobs().empty());
    }

    const char* jobKeys[] = {"id", "frames", "done", "attempts", "state", "renderSeconds", "bytes", "path", "error", "detail"};
    for (const char* key : jobKeys) {
        root = parsed(text);
        root["jobs"][0][key] = nlohmann::json::array();
        CHECK(rejects(root));
    }
    root = parsed(text);
    root["jobs"][0]["id"] = 0;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["id"] = -4;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][1]["id"] = 1;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["state"] = "flying";
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["frames"] = kFrameLimit + 1;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["done"] = -1;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["renderSeconds"] = -1.0;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["bytes"] = 2.0e15;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["error"] = std::string(801, 'e');
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["path"] = std::string(kPathLimit + 1, 'p');
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0].erase("spec");
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"] = 4;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0] = 4;
    CHECK(rejects(root));

    const char* specKeys[] = {"name", "folder", "format", "width", "height", "fps", "quality", "alpha", "start", "length", "audio", "audioFile", "timeline", "timecode", "allowMissing", "warmup", "show", "timelineText"};
    for (const char* key : specKeys) {
        root = parsed(text);
        root["jobs"][0]["spec"][key] = nlohmann::json::array();
        CHECK(rejects(root));
    }
    root = parsed(text);
    root["jobs"][0]["spec"]["format"] = "nonsense";
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["audio"] = "nonsense";
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["width"] = 8;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["width"] = 7682;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["fps"] = 0;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["quality"] = 101;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["length"] = 0.0;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["length"] = kLongestSeconds + 1;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["start"] = -1.0;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["warmup"] = kWarmupLimit + 1;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["show"] = "";
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["show"] = std::string(kShowLimitBytes + 1, 'x');
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["spec"]["alpha"] = true;
    root["jobs"][0]["spec"]["format"] = "h264";
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["findings"] = 4;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["findings"] = nlohmann::json::array();
    for (int i = 0; i < 65; ++i) {
        root["jobs"][0]["findings"].push_back({{"severity", "warning"}, {"area", "a"}, {"text", "t"}});
    }
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["findings"][0] = 5;
    CHECK(rejects(root));
    root = parsed(text);
    root["jobs"][0]["findings"][0]["text"] = std::string(801, 't');
    CHECK(rejects(root));

    root = parsed(text);
    root["jobs"][0]["done"] = 5000;
    Queue loaded;
    CHECK(queueFromJson(root.dump(), loaded, problem));
    CHECK(loaded.jobs()[0].done == loaded.jobs()[0].frames);
    root = parsed(text);
    root["jobs"][0]["frames"] = 5;
    CHECK(queueFromJson(root.dump(), loaded, problem));
    CHECK(loaded.jobs()[0].frames == jobFrames(loaded.jobs()[0].spec));
    root = parsed(text);
    root["jobs"][0].erase("findings");
    CHECK(queueFromJson(root.dump(), loaded, problem));
    root = parsed(text);
    root["unknown"] = 1;
    CHECK(queueFromJson(root.dump(), loaded, problem));
    root = parsed(text);
    root["jobs"] = nlohmann::json::array();
    CHECK(queueFromJson(root.dump(), loaded, problem) && loaded.jobs().empty());
}

void testJsonFuzz() {
    const std::string text = queueToJson(sampleQueue());
    uint32_t state = 12345u;
    auto next = [&state]() {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    };
    int accepted = 0;
    for (int round = 0; round < 3000; ++round) {
        std::string mutated = text;
        const int edits = 1 + static_cast<int>(next() % 4);
        for (int e = 0; e < edits && !mutated.empty(); ++e) {
            const size_t at = next() % mutated.size();
            switch (next() % 4) {
            case 0:
                mutated[at] = static_cast<char>(next() & 0x7F);
                break;
            case 1:
                mutated.erase(at, 1 + next() % 5);
                break;
            case 2:
                mutated.insert(at, 1, static_cast<char>(' ' + next() % 90));
                break;
            default:
                mutated.resize(at);
                break;
            }
        }
        Queue queue;
        std::string problem;
        if (queueFromJson(mutated, queue, problem)) {
            ++accepted;
            bool consistent = static_cast<int>(queue.jobs().size()) <= kQueueLimit;
            for (const Job& job : queue.jobs()) {
                consistent = consistent && job.id > 0 && job.done >= 0 && job.done <= job.frames && job.frames == jobFrames(job.spec) && checkSpec(job.spec).valid;
            }
            CHECK(consistent);
        } else {
            CHECK(!problem.empty());
        }
    }
    CHECK(accepted >= 0);
}


void put16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 255));
    out.push_back(static_cast<uint8_t>(v >> 8));
}

void put32(std::vector<uint8_t>& out, uint32_t v) {
    put16(out, static_cast<uint16_t>(v & 0xFFFF));
    put16(out, static_cast<uint16_t>(v >> 16));
}

std::vector<uint8_t> makeWav(int rate, int channels, int bits, bool isFloat, const std::vector<float>& interleaved, bool extensible = false) {
    std::vector<uint8_t> data;
    for (const float value : interleaved) {
        if (isFloat && bits == 32) {
            uint8_t raw[4];
            std::memcpy(raw, &value, 4);
            data.insert(data.end(), raw, raw + 4);
        } else if (isFloat) {
            const double wide = value;
            uint8_t raw[8];
            std::memcpy(raw, &wide, 8);
            data.insert(data.end(), raw, raw + 8);
        } else if (bits == 8) {
            data.push_back(static_cast<uint8_t>(std::lround(value * 127.0f) + 128));
        } else if (bits == 16) {
            put16(data, static_cast<uint16_t>(static_cast<int16_t>(std::lround(value * 32767.0f))));
        } else if (bits == 24) {
            const int32_t v = static_cast<int32_t>(std::lround(value * 8388607.0f));
            data.push_back(static_cast<uint8_t>(v & 255));
            data.push_back(static_cast<uint8_t>((v >> 8) & 255));
            data.push_back(static_cast<uint8_t>((v >> 16) & 255));
        } else {
            put32(data, static_cast<uint32_t>(static_cast<int32_t>(std::llround(static_cast<double>(value) * 2147483647.0))));
        }
    }
    std::vector<uint8_t> out;
    out.insert(out.end(), {'R', 'I', 'F', 'F'});
    put32(out, 0);
    out.insert(out.end(), {'W', 'A', 'V', 'E'});
    out.insert(out.end(), {'f', 'm', 't', ' '});
    put32(out, extensible ? 40 : 16);
    put16(out, extensible ? 0xFFFE : (isFloat ? 3 : 1));
    put16(out, static_cast<uint16_t>(channels));
    put32(out, static_cast<uint32_t>(rate));
    put32(out, static_cast<uint32_t>(rate * channels * bits / 8));
    put16(out, static_cast<uint16_t>(channels * bits / 8));
    put16(out, static_cast<uint16_t>(bits));
    if (extensible) {
        put16(out, 22);
        put16(out, static_cast<uint16_t>(bits));
        put32(out, 3);
        put16(out, isFloat ? 3 : 1);
        for (int i = 0; i < 14; ++i) {
            out.push_back(0);
        }
    }
    out.insert(out.end(), {'d', 'a', 't', 'a'});
    put32(out, static_cast<uint32_t>(data.size()));
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

std::vector<float> tone(int rate, double seconds, double hz, int channels = 1) {
    std::vector<float> out;
    const size_t frames = static_cast<size_t>(seconds * rate);
    for (size_t i = 0; i < frames; ++i) {
        const float value = 0.5f * static_cast<float>(std::sin(6.283185307179586 * hz * static_cast<double>(i) / rate));
        for (int c = 0; c < channels; ++c) {
            out.push_back(c == 0 ? value : -value);
        }
    }
    return out;
}

void testWav() {
    WavData wav;
    std::string error;
    const std::vector<float> mono = tone(48000, 0.1, 440.0);
    for (const int bits : {8, 16, 24, 32}) {
        const std::vector<uint8_t> file = makeWav(48000, 1, bits, false, mono);
        CHECK(parseWav(file.data(), file.size(), wav, error));
        CHECK(wav.sampleRate == 48000 && wav.channels == 1 && wav.bits == bits && wav.mono.size() == mono.size());
        double worst = 0.0;
        for (size_t i = 0; i < mono.size(); ++i) {
            worst = std::max(worst, static_cast<double>(std::fabs(wav.mono[i] - mono[i])));
        }
        CHECK(worst < (bits == 8 ? 0.02 : 0.001));
        CHECK(std::fabs(wav.seconds() - 0.1) < 1.0e-9);
    }
    for (const int bits : {32, 64}) {
        const std::vector<uint8_t> file = makeWav(44100, 1, bits, true, tone(44100, 0.05, 220.0));
        CHECK(parseWav(file.data(), file.size(), wav, error) && wav.sampleRate == 44100 && wav.bits == bits);
    }
    std::vector<uint8_t> file = makeWav(48000, 2, 16, false, tone(48000, 0.05, 440.0, 2));
    CHECK(parseWav(file.data(), file.size(), wav, error));
    bool silent = true;
    for (const float value : wav.mono) {
        silent = silent && std::fabs(value) < 0.001f;
    }
    CHECK(silent && wav.channels == 2);
    file = makeWav(48000, 2, 16, false, {0.5f, 0.5f, 0.25f, 0.25f});
    CHECK(parseWav(file.data(), file.size(), wav, error) && wav.mono.size() == 2 && std::fabs(wav.mono[0] - 0.5f) < 0.001f);
    file = makeWav(48000, 1, 16, false, mono, true);
    CHECK(parseWav(file.data(), file.size(), wav, error) && wav.mono.size() == mono.size());
    file = makeWav(48000, 1, 32, true, mono, true);
    CHECK(parseWav(file.data(), file.size(), wav, error) && wav.bits == 32);

    file = makeWav(48000, 1, 16, false, mono);
    std::vector<uint8_t> broken(file.begin(), file.begin() + 30);
    CHECK(!parseWav(broken.data(), broken.size(), wav, error) && !error.empty());
    CHECK(!parseWav(nullptr, 0, wav, error));
    {
        std::vector<uint8_t> padded(file.begin(), file.begin() + 36);
        padded.insert(padded.end(), {'L', 'I', 'S', 'T', 3, 0, 0, 0, 'a', 'b', 'c', 0});
        padded.insert(padded.end(), file.begin() + 36, file.end());
        CHECK(parseWav(padded.data(), padded.size(), wav, error) && wav.mono.size() == mono.size());
        std::vector<uint8_t> oddOnly(file.begin(), file.begin() + 36);
        oddOnly.insert(oddOnly.end(), {'L', 'I', 'S', 'T', 2, 0, 0, 0, 'a', 'b'});
        oddOnly.insert(oddOnly.end(), file.begin() + 36, file.end());
        CHECK(parseWav(oddOnly.data(), oddOnly.size(), wav, error) && wav.mono.size() == mono.size());
    }
    broken = file;
    broken[0] = 'X';
    CHECK(!parseWav(broken.data(), broken.size(), wav, error));
    broken = file;
    broken[8] = 'X';
    CHECK(!parseWav(broken.data(), broken.size(), wav, error));
    broken = file;
    broken[20] = 2;
    CHECK(!parseWav(broken.data(), broken.size(), wav, error));
    broken = file;
    broken[22] = 0;
    CHECK(!parseWav(broken.data(), broken.size(), wav, error));
    broken = file;
    broken[22] = 17;
    CHECK(!parseWav(broken.data(), broken.size(), wav, error));
    broken = file;
    broken[24] = 1;
    broken[25] = 0;
    broken[26] = 0;
    broken[27] = 0;
    CHECK(!parseWav(broken.data(), broken.size(), wav, error));
    broken = file;
    broken[34] = 12;
    CHECK(!parseWav(broken.data(), broken.size(), wav, error));
    broken = file;
    broken[36] = 'x';
    CHECK(!parseWav(broken.data(), broken.size(), wav, error));
    file = makeWav(48000, 1, 16, false, {});
    CHECK(!parseWav(file.data(), file.size(), wav, error));
    file = makeWav(48000, 1, 16, false, mono);
    broken = file;
    broken[40] = 0xFF;
    broken[41] = 0xFF;
    broken[42] = 0xFF;
    broken[43] = 0x7F;
    CHECK(parseWav(broken.data(), broken.size(), wav, error) && wav.mono.size() == mono.size());
    broken = file;
    broken.resize(file.size() - 1);
    CHECK(parseWav(broken.data(), broken.size(), wav, error) && wav.mono.size() == mono.size() - 1);

    std::vector<float> loud(100, 4.0f);
    file = makeWav(48000, 1, 32, true, loud);
    CHECK(parseWav(file.data(), file.size(), wav, error) && std::fabs(wav.mono[0] - 1.0f) < 1.0e-6f);
    float nan = std::numeric_limits<float>::quiet_NaN();
    file = makeWav(48000, 1, 32, true, {nan, 0.5f});
    CHECK(parseWav(file.data(), file.size(), wav, error) && wav.mono[0] == 0.0f);

    CHECK(!loadWav("/this/does/not/exist.wav", wav, error) && !error.empty());
}

void testOfflineAudio() {
    WavData wav;
    std::string error;
    const std::vector<uint8_t> file = makeWav(44100, 1, 16, false, tone(44100, 3.0, 110.0));
    CHECK(parseWav(file.data(), file.size(), wav, error));
    auto run = [&](int fps, double start, int frames, std::vector<float>& bass, std::vector<float>& level, size_t& samples) {
        OfflineAudio audio;
        audio.begin(&wav, fps, start);
        samples = 0;
        for (int i = 0; i < frames; ++i) {
            audio.step(i);
            bass.push_back(audio.features().bass);
            level.push_back(audio.features().level);
            samples += audio.sampleCount();
            CHECK(audio.features().active);
        }
        return audio.exhausted();
    };
    std::vector<float> bassA;
    std::vector<float> levelA;
    std::vector<float> bassB;
    std::vector<float> levelB;
    size_t samplesA = 0;
    size_t samplesB = 0;
    CHECK(!run(30, 0.0, 60, bassA, levelA, samplesA));
    CHECK(!run(30, 0.0, 60, bassB, levelB, samplesB));
    CHECK(bassA == bassB && levelA == levelB && samplesA == samplesB);
    CHECK(samplesA == 88200);
    CHECK(levelA.back() > 0.2f);
    std::vector<float> bassC;
    std::vector<float> levelC;
    size_t samplesC = 0;
    CHECK(run(30, 2.5, 60, bassC, levelC, samplesC));
    CHECK(levelC.back() < 0.05f && samplesC == 88200);
    std::vector<float> bassD;
    std::vector<float> levelD;
    size_t samplesD = 0;
    CHECK(!run(24, 0.0, 24, bassD, levelD, samplesD));
    CHECK(samplesD == 44100);
    OfflineAudio none;
    none.begin(nullptr, 30, 0.0);
    none.step(0);
    CHECK(none.sampleCount() == 1600 && none.features().level < 0.01f && !none.exhausted());
    CHECK(none.sampleRate() == 48000);
}

void testNoCrashOnRecover() {
    Queue queue;
    std::string problem;
    for (int i = 0; i < 5; ++i) {
        queue.add(goodSpec(), problem);
    }
    queue.start(1);
    queue.finish(1, "a", 1);
    queue.start(2);
    queue.pause(2);
    queue.recover();
    CHECK(queue.count(JobState::Interrupted) == 1 && queue.count(JobState::Done) == 1 && queue.count(JobState::Queued) == 3);
    const std::string text = queueToJson(queue);
    Queue loaded;
    CHECK(queueFromJson(text, loaded, problem));
    loaded.recover();
    CHECK(loaded.count(JobState::Interrupted) == 1);
    CHECK(loaded.nextQueued() == 3);
}

}

int main() {
    testClock();
    testNames();
    testSpecCheck();
    testRecordSettings();
    testEstimate();
    testAudit();
    testTimelineAudit();
    testSoundOfTheClips();
    testQueue();
    testQueueLimit();
    testReport();
    testJson();
    testLongTextsStayReadable();
    testJsonStrict();
    testJsonFuzz();
    testNoCrashOnRecover();
    testWav();
    testOfflineAudio();
    return testing::finish();
}
