#include "app/offline_selftest.hpp"

#include "app/app.hpp"
#include "app/offline_show_selftest.hpp"
#include "app/offline_system.hpp"
#include "core/composition.hpp"
#include "core/log.hpp"
#include "core/offline_render.hpp"
#include "core/preset.hpp"
#include "core/record_plan.hpp"
#include "media/video_recorder.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/engine.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

constexpr double kStep = 1.0 / 60.0;
constexpr double kJobCap = 300.0;

class Report {
public:
    void check(bool ok, const std::string& name, const std::string& detail = std::string()) {
        json item;
        item["name"] = name;
        item["ok"] = ok;
        if (!detail.empty()) {
            item["detail"] = detail;
        }
        items_.push_back(item);
        if (!ok) {
            ++failed_;
            logLine("Offline self test failed: " + name + (detail.empty() ? std::string() : " (" + detail + ")"));
        } else {
            ++passed_;
        }
    }
    int failed() const { return failed_; }
    int passed() const { return passed_; }
    const json& items() const { return items_; }

private:
    json items_ = json::array();
    int failed_ = 0;
    int passed_ = 0;
};

struct Tap {
    std::mutex mutex;
    std::vector<std::vector<uint8_t>> frames;
    std::vector<int64_t> indices;
    std::vector<uint64_t> hashes;
    bool keep = true;
    int width = 0;
    int height = 0;

    void clear() {
        std::lock_guard<std::mutex> lock(mutex);
        frames.clear();
        indices.clear();
        hashes.clear();
    }
    size_t count() {
        std::lock_guard<std::mutex> lock(mutex);
        return hashes.size();
    }
};

uint64_t fnv(const uint8_t* data, size_t size) {
    uint64_t hash = 1469598103934665603ull;
    for (size_t i = 0; i < size; ++i) {
        hash ^= data[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

void tapFrame(void* user, const uint8_t* rgba, int width, int height, int64_t index) {
    Tap* tap = static_cast<Tap*>(user);
    const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
    std::lock_guard<std::mutex> lock(tap->mutex);
    tap->width = width;
    tap->height = height;
    tap->indices.push_back(index);
    tap->hashes.push_back(fnv(rgba, size));
    if (tap->keep) {
        tap->frames.emplace_back(rgba, rgba + size);
    }
}

struct Outcome {
    bool started = false;
    bool finished = false;
    offline::JobState state = offline::JobState::Queued;
    std::string error;
    std::string detail;
    std::string path;
    uint64_t bytes = 0;
    double seconds = 0.0;
    double peakMb = 0.0;
    OfflineLive lastLive;
    RecordStatus status;
    std::string problem;
};

struct Plan {
    int pauseAt = -1;
    int pauseFrames = 0;
    int cancelAt = -1;
    int failWritesAfter = -1;
    int encodeDelayMs = 0;
    double cap = kJobCap;
};

double diffMax(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.size() != b.size()) {
        return 255.0;
    }
    int worst = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        worst = std::max(worst, std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i])));
    }
    return static_cast<double>(worst);
}

double diffMean(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.size() != b.size() || a.empty()) {
        return 255.0;
    }
    double total = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        total += std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i]));
    }
    return total / static_cast<double>(a.size());
}

bool sameHashes(Tap& a, Tap& b) {
    std::lock_guard<std::mutex> la(a.mutex);
    std::lock_guard<std::mutex> lb(b.mutex);
    return !a.hashes.empty() && a.hashes == b.hashes;
}

std::string firstMismatch(Tap& a, Tap& b) {
    std::lock_guard<std::mutex> la(a.mutex);
    std::lock_guard<std::mutex> lb(b.mutex);
    const size_t common = std::min(a.hashes.size(), b.hashes.size());
    for (size_t i = 0; i < common; ++i) {
        if (a.hashes[i] != b.hashes[i]) {
            std::string text = "frame " + std::to_string(i);
            if (i < a.frames.size() && i < b.frames.size()) {
                text += ", mean difference " + std::to_string(diffMean(a.frames[i], b.frames[i])) + ", largest " + std::to_string(diffMax(a.frames[i], b.frames[i]));
            }
            size_t differing = 0;
            std::string which;
            for (size_t k = i; k < common; ++k) {
                if (a.hashes[k] != b.hashes[k]) {
                    ++differing;
                    if (which.size() < 60) {
                        which += " " + std::to_string(k);
                    }
                }
            }
            text += ", " + std::to_string(differing) + " of " + std::to_string(common) + " frames differ:" + which;
            return text;
        }
    }
    return a.hashes.size() == b.hashes.size() ? std::string("identical") : "counts " + std::to_string(a.hashes.size()) + " and " + std::to_string(b.hashes.size());
}

bool distinctFrames(Tap& tap) {
    std::lock_guard<std::mutex> lock(tap.mutex);
    for (size_t i = 1; i < tap.hashes.size(); ++i) {
        if (tap.hashes[i] != tap.hashes[i - 1]) {
            return true;
        }
    }
    return false;
}

bool indicesSequential(Tap& tap, int64_t count) {
    std::lock_guard<std::mutex> lock(tap.mutex);
    if (static_cast<int64_t>(tap.indices.size()) != count) {
        return false;
    }
    for (int64_t i = 0; i < count; ++i) {
        if (tap.indices[static_cast<size_t>(i)] != i) {
            return false;
        }
    }
    return true;
}

void writeWave(const fs::path& path, int rate, double seconds, double frequency, double amplitude) {
    const int count = static_cast<int>(seconds * rate);
    std::vector<int16_t> samples(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        samples[static_cast<size_t>(i)] = static_cast<int16_t>(std::lround(std::sin(2.0 * 3.14159265358979 * frequency * static_cast<double>(i) / static_cast<double>(rate)) * amplitude * 32767.0));
    }
    const uint32_t dataBytes = static_cast<uint32_t>(samples.size() * 2u);
    std::ofstream file(path, std::ios::binary);
    const auto put32 = [&file](uint32_t value) { file.write(reinterpret_cast<const char*>(&value), 4); };
    const auto put16 = [&file](uint16_t value) { file.write(reinterpret_cast<const char*>(&value), 2); };
    file.write("RIFF", 4);
    put32(36u + dataBytes);
    file.write("WAVEfmt ", 8);
    put32(16u);
    put16(1);
    put16(1);
    put32(static_cast<uint32_t>(rate));
    put32(static_cast<uint32_t>(rate) * 2u);
    put16(2);
    put16(16);
    file.write("data", 4);
    put32(dataBytes);
    file.write(reinterpret_cast<const char*>(samples.data()), static_cast<std::streamsize>(dataBytes));
}

struct HookReset {
    OfflineSystem& off;
    ~HookReset() { off.recorder().setTestHooks(RecorderTestHooks()); }
};

struct Rig {
    App& app;
    Engine& engine;
    OfflineSystem& off;
    fs::path directory;
    RecordProfile lossless = RecordProfile::Ffv1;
    RecordProfile lossy = RecordProfile::H264Software;
    RecordProfile alpha = RecordProfile::Ffv1;
    bool haveLossless = false;
    bool haveLossy = false;
    bool haveAlpha = false;
    int shaderA = -1;
    int shaderB = -1;
    int sceneClip = -1;
    int particleClip = -1;
    int ndiClip = -1;
    int trails = -1;

    explicit Rig(App& a) : app(a), engine(a.engine()), off(a.offline()) {}

    void pick(const RecordCapabilities& caps) {
        haveLossless = false;
        for (const RecordProfile profile : {RecordProfile::Ffv1, RecordProfile::MotionJpeg, RecordProfile::ProResHq, RecordProfile::H264Software}) {
            if (caps.available(profile)) {
                lossless = profile;
                haveLossless = true;
                break;
            }
        }
        haveLossy = caps.available(RecordProfile::H264Software);
        lossy = haveLossy ? RecordProfile::H264Software : lossless;
        haveAlpha = false;
        for (const RecordProfile profile : {RecordProfile::Ffv1, RecordProfile::ProRes4444, RecordProfile::Vp9, RecordProfile::HapAlpha}) {
            if (caps.available(profile)) {
                alpha = profile;
                haveAlpha = true;
                break;
            }
        }
        const std::vector<ClipDef>& library = clipLibrary();
        for (size_t i = 0; i < library.size(); ++i) {
            const ClipDef& clip = library[i];
            if (clip.kind == ClipKind::Shader && !clip.is3d) {
                if (shaderA < 0) {
                    shaderA = static_cast<int>(i);
                } else if (shaderB < 0) {
                    shaderB = static_cast<int>(i);
                }
            }
            if (clip.kind == ClipKind::BuiltinScene && sceneClip < 0) {
                sceneClip = static_cast<int>(i);
            }
            if (clip.kind == ClipKind::ParticleClip && particleClip < 0) {
                particleClip = static_cast<int>(i);
            }
            if (clip.kind == ClipKind::NdiSource && ndiClip < 0) {
                ndiClip = static_cast<int>(i);
            }
        }
        trails = effectIndexByName("Trails");
    }

    Composition show(bool feedback, bool particles, bool scene) const {
        Composition comp = engine.comp;
        for (Layer& layer : comp.layers) {
            layer = Layer{};
        }
        comp.master = Master{};
        comp.bpm = 120.0f;
        comp.layers[0].setCell(0, shaderA);
        comp.layers[0].activeColumn = 0;
        comp.layers[1].setCell(0, shaderB >= 0 ? shaderB : shaderA);
        comp.layers[1].activeColumn = 0;
        comp.layers[1].opacity = 0.7f;
        comp.layers[1].blend = BlendAdd;
        if (feedback && trails >= 0) {
            setEffect(comp.layers[1].fx[0], trails);
            comp.layers[1].fx[0].enabled = true;
        }
        if (particles && particleClip >= 0) {
            comp.layers[2].setCell(0, particleClip);
            comp.layers[2].activeColumn = 0;
        }
        if (scene && sceneClip >= 0) {
            comp.layers[3].setCell(0, sceneClip);
            comp.layers[3].activeColumn = 0;
            comp.layers[3].opacity = 0.5f;
        }
        return comp;
    }

    offline::JobSpec spec(const Composition& comp, const std::string& name, RecordProfile profile, int width, int height, int fps, double seconds) const {
        offline::JobSpec result;
        result.name = name;
        result.folder = directory.string();
        result.profile = profile;
        result.width = width;
        result.height = height;
        result.fps = fps;
        result.durationSeconds = seconds;
        result.audio = offline::AudioMode::Demo;
        result.timeline = false;
        result.show = compositionToJson(comp);
        return result;
    }

    Outcome run(const offline::JobSpec& job, Tap& tap, const Plan& plan = Plan()) {
        Outcome outcome;
        tap.clear();
        const HookReset reset{off};
        RecorderTestHooks hooks;
        hooks.frameTap = &tapFrame;
        hooks.tapUser = &tap;
        hooks.failWritesAfter = plan.failWritesAfter;
        hooks.encodeDelayMs = plan.encodeDelayMs;
        off.recorder().setTestHooks(hooks);
        uint32_t id = 0;
        if (!off.enqueue(job, app.offlineContext(), outcome.problem, &id)) {
            return outcome;
        }
        if (!off.start(id, outcome.problem)) {
            return outcome;
        }
        outcome.started = true;
        const auto began = Clock::now();
        bool paused = false;
        int heldFrames = 0;
        while (off.active()) {
            app.frame(kStep, false);
            const OfflineLive live = off.live();
            if (live.id != 0) {
                outcome.lastLive = live;
                outcome.peakMb = std::max(outcome.peakMb, live.residentMb);
            }
            if (plan.pauseAt >= 0 && !paused && live.done >= plan.pauseAt && live.id != 0 && heldFrames == 0) {
                off.pause();
                paused = true;
            }
            if (paused) {
                ++heldFrames;
                if (heldFrames > plan.pauseFrames) {
                    off.resume();
                    paused = false;
                    heldFrames = -1000000;
                }
            }
            if (plan.cancelAt >= 0 && live.id != 0 && live.done >= plan.cancelAt) {
                off.cancel();
                break;
            }
            if (std::chrono::duration<double>(Clock::now() - began).count() > plan.cap) {
                off.cancel();
                outcome.problem = "The job did not finish in time";
                break;
            }
        }
        outcome.seconds = std::chrono::duration<double>(Clock::now() - began).count();
        for (int i = 0; i < 4; ++i) {
            app.frame(kStep, false);
        }
        if (const offline::Job* done = off.queue().find(id)) {
            outcome.state = done->state;
            outcome.error = done->error;
            outcome.detail = done->detail;
            outcome.path = done->path;
            outcome.bytes = done->bytes;
            outcome.finished = true;
        }
        outcome.status = off.lastStatus();
        off.queue().remove(id);
        return outcome;
    }
};

std::string stateText(const Outcome& outcome) {
    return std::string(offline::jobStateName(outcome.state)) + (outcome.error.empty() ? std::string() : ": " + outcome.error) + (outcome.problem.empty() ? std::string() : " / " + outcome.problem);
}

std::string number(double value, int digits = 2) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", digits, value);
    return text;
}

void testOffByDefault(Rig& rig, Report& report, json& out) {
    rig.app.setOfflineEnabled(false);
    offline::JobSpec spec = rig.spec(rig.engine.comp, "off", rig.lossless, 320, 180, 24, 1.0);
    std::string problem;
    const bool refused = !rig.off.enqueue(spec, rig.app.offlineContext(), problem, nullptr);
    report.check(refused, "A job cannot be added while the feature is off", problem);
    report.check(!rig.off.active(), "Nothing renders while the feature is off");
    const std::string before = compositionToJson(rig.engine.comp);
    for (int i = 0; i < 20; ++i) {
        rig.app.frame(kStep, false);
    }
    report.check(!rig.engine.offline() && rig.engine.width() > 0, "The live engine is not in offline mode");
    out["offByDefault"] = {{"refused", refused}, {"message", problem}};
    report.check(compositionToJson(rig.engine.comp) == before, "The live show is untouched while the feature is off");
    rig.app.setOfflineEnabled(true);
}

void testDeterminism(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        report.check(false, "Determinism test needs a lossless format and a shader clip");
        return;
    }
    const Composition comp = rig.show(true, rig.particleClip >= 0, rig.sceneClip >= 0);
    const offline::JobSpec spec = rig.spec(comp, "determinism", rig.lossless, 320, 180, 24, 1.0);
    const std::string liveBefore = compositionToJson(rig.engine.comp);
    const int widthBefore = rig.engine.width();
    const int heightBefore = rig.engine.height();
    Tap a;
    Tap b;
    const Outcome first = rig.run(spec, a);
    const Outcome second = rig.run(spec, b);
    report.check(first.state == offline::JobState::Done, "First render finishes", stateText(first));
    report.check(second.state == offline::JobState::Done, "Second render finishes", stateText(second));
    report.check(indicesSequential(a, 24), "All 24 frames reach the encoder in order", std::to_string(a.count()));
    report.check(sameHashes(a, b), "The same show twice gives identical frames", firstMismatch(a, b));
    report.check(distinctFrames(a), "The frames change over time");
    report.check(first.bytes > 0 && fs::exists(fs::u8path(first.path)), "The file exists and has content", first.path);
    report.check(first.status.frames == 24, "The encoder wrote 24 frames", std::to_string(first.status.frames));
    report.check(first.status.dropped() == 0 && first.status.missedSlots == 0 && first.status.surplusFrames == 0, "No frame was dropped or repeated");
    report.check(compositionToJson(rig.engine.comp) == liveBefore, "The live show is back as it was");
    report.check(rig.engine.width() == widthBefore && rig.engine.height() == heightBefore, "The output size is back as it was");
    report.check(!rig.engine.offline(), "The engine left offline mode");
    out["determinism"] = {{"frames", a.count()}, {"seconds", first.seconds}, {"waits", first.lastLive.waits}, {"timeouts", first.lastLive.timeouts}, {"profile", recordProfileInfo(rig.lossless).id}, {"bytes", first.bytes}};
}

void testDeterminismParts(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    json parts = json::object();
    const struct {
        const char* label;
        bool feedback;
        bool particles;
        bool scene;
    } cases[] = {
        {"shaders", false, false, false},
        {"feedback", true, false, false},
        {"particles", false, true, false},
        {"scene", false, false, true},
    };
    std::vector<uint64_t> baseHashes;
    for (const auto& item : cases) {
        if ((item.particles && rig.particleClip < 0) || (item.scene && rig.sceneClip < 0)) {
            continue;
        }
        const offline::JobSpec spec = rig.spec(rig.show(item.feedback, item.particles, item.scene), std::string("part ") + item.label, rig.lossless, 320, 180, 24, 0.5);
        Tap a;
        Tap b;
        rig.run(spec, a);
        rig.run(spec, b);
        const bool same = sameHashes(a, b);
        report.check(same, std::string("Identical frames twice with ") + item.label, firstMismatch(a, b));
        {
            std::lock_guard<std::mutex> lock(a.mutex);
            if (baseHashes.empty()) {
                baseHashes = a.hashes;
            } else {
                report.check(!a.hashes.empty() && a.hashes != baseHashes, std::string("Adding ") + item.label + " changes the picture");
            }
        }
        parts[item.label] = same;
    }
    out["determinismParts"] = parts;
}

void testSlowEncoderAndPause(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    const Composition comp = rig.show(true, rig.particleClip >= 0, rig.sceneClip >= 0);
    const offline::JobSpec spec = rig.spec(comp, "slow", rig.lossless, 320, 180, 24, 1.0);
    Tap reference;
    Tap slow;
    Tap paused;
    rig.run(spec, reference);
    Plan slowPlan;
    slowPlan.encodeDelayMs = 25;
    const Outcome slowRun = rig.run(spec, slow, slowPlan);
    report.check(slowRun.state == offline::JobState::Done, "A slow encoder still finishes", stateText(slowRun));
    report.check(sameHashes(reference, slow), "A slow encoder does not change a single frame");
    Plan pausePlan;
    pausePlan.pauseAt = 8;
    pausePlan.pauseFrames = 40;
    const Outcome pausedRun = rig.run(spec, paused, pausePlan);
    report.check(pausedRun.state == offline::JobState::Done, "A paused and continued job finishes", stateText(pausedRun));
    report.check(sameHashes(reference, paused), "Pausing and continuing does not change a single frame");
    out["slowEncoder"] = {{"seconds", slowRun.seconds}, {"pausedSeconds", pausedRun.seconds}};
}

void testCancelAndFailure(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    const Composition comp = rig.show(true, false, false);
    offline::JobSpec spec = rig.spec(comp, "cancel", rig.lossless, 320, 180, 24, 2.0);
    const std::string liveBefore = compositionToJson(rig.engine.comp);
    Tap cancelTap;
    Plan cancelPlan;
    cancelPlan.cancelAt = 10;
    const Outcome cancelled = rig.run(spec, cancelTap, cancelPlan);
    report.check(cancelled.state == offline::JobState::Cancelled, "A cancelled job is marked cancelled", stateText(cancelled));
    report.check(!rig.off.active() && !rig.engine.offline(), "Cancelling gives the engine back");
    report.check(compositionToJson(rig.engine.comp) == liveBefore, "Cancelling restores the live show");
    report.check(cancelTap.count() < 48, "Cancelling stops the frames", std::to_string(cancelTap.count()));

    Tap failTap;
    Plan failPlan;
    failPlan.failWritesAfter = 2;
    spec.name = "failure";
    const Outcome failed = rig.run(spec, failTap, failPlan);
    report.check(failed.state == offline::JobState::Failed, "An encoder failure fails the job", stateText(failed));
    report.check(!failed.error.empty(), "The failure carries an error message", failed.error);
    report.check(!rig.engine.offline() && compositionToJson(rig.engine.comp) == liveBefore, "An encoder failure restores the live show");

    Tap afterTap;
    spec.name = "after";
    spec.durationSeconds = 0.5;
    const Outcome after = rig.run(spec, afterTap);
    report.check(after.state == offline::JobState::Done, "A new job works after a failure and a cancel", stateText(after));
    out["cancelAndFailure"] = {{"cancelFrames", cancelTap.count()}, {"failError", failed.error}};
}

void testTimeline(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    const Composition comp = rig.show(false, false, false);
    offline::JobSpec plain = rig.spec(comp, "plain", rig.lossless, 320, 180, 24, 1.0);
    offline::JobSpec driven = plain;
    driven.name = "driven";
    driven.timeline = true;
    TimelineDoc doc;
    Lane lane;
    lane.target = "layer/1/opacity";
    lane.keys.push_back({0.0, 0.0f, KeyShape::Linear});
    lane.keys.push_back({1.0, 1.0f, KeyShape::Linear});
    doc.timeline.lanes.push_back(lane);
    driven.timelineText = offlineTimelineText(doc);
    Tap plainTap;
    Tap drivenA;
    Tap drivenB;
    const Outcome p = rig.run(plain, plainTap);
    const Outcome a = rig.run(driven, drivenA);
    const Outcome b = rig.run(driven, drivenB);
    report.check(p.state == offline::JobState::Done && a.state == offline::JobState::Done && b.state == offline::JobState::Done, "Timeline jobs finish", stateText(a));
    report.check(sameHashes(drivenA, drivenB), "The timeline gives identical frames twice");
    bool differs = false;
    {
        std::lock_guard<std::mutex> la(plainTap.mutex);
        std::lock_guard<std::mutex> lb(drivenA.mutex);
        if (!plainTap.frames.empty() && plainTap.frames.size() == drivenA.frames.size()) {
            differs = diffMean(plainTap.frames.back(), drivenA.frames.back()) > 0.5;
        }
    }
    report.check(differs, "The timeline changes the picture");
    out["timeline"] = {{"differs", differs}};
}

void testStartOffset(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    const Composition comp = rig.show(false, false, false);
    offline::JobSpec whole = rig.spec(comp, "whole", rig.lossless, 320, 180, 24, 2.0);
    offline::JobSpec later = whole;
    later.name = "later";
    later.startSeconds = 0.5;
    later.durationSeconds = 1.0;
    Tap wholeTap;
    Tap laterTap;
    const Outcome w = rig.run(whole, wholeTap);
    const Outcome l = rig.run(later, laterTap);
    report.check(w.state == offline::JobState::Done && l.state == offline::JobState::Done, "Start offset jobs finish", stateText(l));
    double worst = 255.0;
    {
        std::lock_guard<std::mutex> la(wholeTap.mutex);
        std::lock_guard<std::mutex> lb(laterTap.mutex);
        if (wholeTap.frames.size() >= 13 && !laterTap.frames.empty()) {
            worst = diffMax(wholeTap.frames[12], laterTap.frames[0]);
        }
    }
    report.check(worst <= 2.0, "A start offset gives the frame the full render has at that time", "largest difference " + number(worst, 0));
    out["startOffset"] = {{"largestDifference", worst}};
}

void testWarmup(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    const Composition comp = rig.show(true, false, false);
    offline::JobSpec cold = rig.spec(comp, "cold", rig.lossless, 320, 180, 24, 0.5);
    cold.startSeconds = 1.0;
    offline::JobSpec warm = cold;
    warm.name = "warm";
    warm.warmupFrames = 12;
    Tap coldTap;
    Tap warmA;
    Tap warmB;
    const Outcome c = rig.run(cold, coldTap);
    const Outcome a = rig.run(warm, warmA);
    const Outcome b = rig.run(warm, warmB);
    report.check(c.state == offline::JobState::Done && a.state == offline::JobState::Done && b.state == offline::JobState::Done, "Warm-up jobs finish", stateText(a));
    report.check(indicesSequential(warmA, 12), "The warm-up frames are not written to the file", std::to_string(warmA.count()));
    report.check(sameHashes(warmA, warmB), "A warm-up gives identical frames twice");
    report.check(!sameHashes(coldTap, warmA), "A warm-up changes a feedback picture");
    out["warmup"] = {{"frames", warmA.count()}};
}

void testAudio(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    const fs::path wave = rig.directory / "tone.wav";
    writeWave(wave, 48000, 3.0, 60.0, 0.9);
    Composition comp = rig.show(false, false, false);
    comp.layers[0].opacity = 0.3f;
    comp.layers[0].mods[0].band = BandBass;
    comp.layers[0].mods[0].target = TargetOpacity;
    comp.layers[0].mods[0].amount = 1.0f;
    offline::JobSpec silent = rig.spec(comp, "silent", rig.lossy, 320, 180, 24, 1.0);
    silent.audio = offline::AudioMode::Silent;
    offline::JobSpec tone = silent;
    tone.name = "tone";
    tone.audio = offline::AudioMode::File;
    tone.audioPath = wave.string();
    Tap silentTap;
    Tap toneA;
    Tap toneB;
    const Outcome s = rig.run(silent, silentTap);
    const Outcome a = rig.run(tone, toneA);
    const OfflineLive liveA = a.lastLive;
    const RecordStatus statusA = a.status;
    const Outcome b = rig.run(tone, toneB);
    report.check(s.state == offline::JobState::Done, "A silent job finishes", stateText(s));
    report.check(a.state == offline::JobState::Done && b.state == offline::JobState::Done, "An audio file job finishes", stateText(a));
    report.check(sameHashes(toneA, toneB), "The audio file gives identical frames twice", firstMismatch(toneA, toneB));
    report.check(!sameHashes(silentTap, toneA), "The audio file moves audio reactive parts, silence does not", firstMismatch(silentTap, toneA));
    report.check(std::fabs(statusA.audioSeconds - 1.0) < 0.05, "The sound is as long as the picture", number(statusA.audioSeconds, 3));
    report.check(statusA.audioOverruns == 0, "The sound buffer never overflowed");
    const double drift = std::fabs(statusA.audioInsertedSeconds) + std::fabs(statusA.audioDroppedSeconds);
    report.check(drift < 0.02, "The sound needed no correction", number(drift, 4));
    out["audio"] = {{"audioSeconds", statusA.audioSeconds}, {"inserted", statusA.audioInsertedSeconds}, {"dropped", statusA.audioDroppedSeconds}, {"liveFrames", liveA.total}};

    offline::JobSpec bad = tone;
    bad.name = "missing audio";
    bad.audioPath = (rig.directory / "nothing.wav").string();
    Tap badTap;
    const Outcome m = rig.run(bad, badTap);
    report.check(m.state == offline::JobState::Failed || !m.started, "A missing audio file stops the job", stateText(m) + m.problem);
}

void testAlpha(Rig& rig, Report& report, json& out) {
    if (!rig.haveAlpha || rig.shaderA < 0) {
        report.check(false, "The alpha test needs a format with transparency");
        return;
    }
    Composition empty = rig.engine.comp;
    for (Layer& layer : empty.layers) {
        layer = Layer{};
    }
    offline::JobSpec spec = rig.spec(empty, "alpha empty", rig.alpha, 160, 90, 24, 0.25);
    spec.alpha = true;
    Tap emptyTap;
    const Outcome e = rig.run(spec, emptyTap);
    report.check(e.state == offline::JobState::Done, "A transparent job finishes", stateText(e));
    bool allClear = false;
    {
        std::lock_guard<std::mutex> lock(emptyTap.mutex);
        allClear = !emptyTap.frames.empty();
        for (const std::vector<uint8_t>& frame : emptyTap.frames) {
            for (size_t i = 3; i < frame.size(); i += 4) {
                if (frame[i] != 0) {
                    allClear = false;
                    break;
                }
            }
        }
    }
    report.check(allClear, "An empty show is fully transparent");

    Composition full = rig.show(false, false, false);
    full.layers[1] = Layer{};
    full.layers[0].blend = BlendNormal;
    spec = rig.spec(full, "alpha shader", rig.alpha, 160, 90, 24, 0.25);
    spec.alpha = true;
    Tap fullTap;
    const Outcome f = rig.run(spec, fullTap);
    report.check(f.state == offline::JobState::Done, "A transparent job with a clip finishes", stateText(f));
    int covered = 0;
    int total = 0;
    {
        std::lock_guard<std::mutex> lock(fullTap.mutex);
        if (!fullTap.frames.empty()) {
            const std::vector<uint8_t>& frame = fullTap.frames.back();
            for (size_t i = 3; i < frame.size(); i += 4) {
                ++total;
                covered += frame[i] > 240 ? 1 : 0;
            }
        }
    }
    report.check(total > 0 && covered * 10 > total * 9, "A clip that fills the picture is opaque", std::to_string(covered) + " of " + std::to_string(total));

    Tap opaqueTap;
    spec.alpha = false;
    spec.name = "opaque";
    spec.profile = rig.lossless;
    const Outcome o = rig.run(spec, opaqueTap);
    bool allOpaque = false;
    {
        std::lock_guard<std::mutex> lock(opaqueTap.mutex);
        allOpaque = !opaqueTap.frames.empty();
        for (const std::vector<uint8_t>& frame : opaqueTap.frames) {
            for (size_t i = 3; i < frame.size(); i += 4) {
                if (frame[i] != 255) {
                    allOpaque = false;
                    break;
                }
            }
        }
    }
    report.check(o.state == offline::JobState::Done && allOpaque, "Without transparency every pixel is opaque");

    Composition half = full;
    half.layers[0].opacity = 0.5f;
    spec = rig.spec(half, "alpha half", rig.alpha, 160, 90, 24, 0.25);
    spec.alpha = true;
    Tap halfTap;
    const Outcome h = rig.run(spec, halfTap);
    int mid = 0;
    int halfTotal = 0;
    {
        std::lock_guard<std::mutex> lock(halfTap.mutex);
        if (!halfTap.frames.empty()) {
            const std::vector<uint8_t>& frame = halfTap.frames.back();
            for (size_t i = 3; i < frame.size(); i += 4) {
                ++halfTotal;
                mid += (frame[i] > 100 && frame[i] < 156) ? 1 : 0;
            }
        }
    }
    std::string histogram;
    {
        std::lock_guard<std::mutex> lock(halfTap.mutex);
        if (!halfTap.frames.empty()) {
            std::array<int, 8> buckets{};
            const std::vector<uint8_t>& frame = halfTap.frames.back();
            for (size_t i = 3; i < frame.size(); i += 4) {
                ++buckets[frame[i] / 32];
            }
            for (const int count : buckets) {
                histogram += std::to_string(count) + " ";
            }
        }
    }
    report.check(h.state == offline::JobState::Done && halfTotal > 0 && mid * 10 > halfTotal * 8, "A layer at half opacity is half transparent", std::to_string(mid) + " of " + std::to_string(halfTotal) + ", alpha in eight steps: " + histogram);
    json samples = json::array();
    for (Tap* sampleTap : {&fullTap, &halfTap}) {
        std::lock_guard<std::mutex> lock(sampleTap->mutex);
        if (sampleTap->frames.empty()) {
            continue;
        }
        const std::vector<uint8_t>& frame = sampleTap->frames.back();
        json row = json::array();
        for (int k = 1; k <= 3; ++k) {
            const size_t offset = (static_cast<size_t>(sampleTap->height * k / 4) * static_cast<size_t>(sampleTap->width) + static_cast<size_t>(sampleTap->width * k / 4)) * 4u;
            row.push_back(json::array({frame[offset], frame[offset + 1], frame[offset + 2], frame[offset + 3]}));
        }
        samples.push_back(row);
    }
    out["alphaSamples"] = samples;
    out["alpha"] = {{"profile", recordProfileInfo(rig.alpha).id}, {"emptyClear", allClear}, {"coveredPixels", covered}, {"halfPixels", mid}, {"pixels", total}};
}

void testLiveSkip(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0 || rig.ndiClip < 0) {
        report.check(false, "The live clip test needs an NDI clip in the library");
        return;
    }
    Composition comp = rig.show(false, false, false);
    comp.layers[2].setCell(0, rig.ndiClip);
    comp.layers[2].activeColumn = 0;
    offline::JobSpec spec = rig.spec(comp, "live", rig.lossless, 320, 180, 24, 0.5);
    Tap tap;
    const Outcome o = rig.run(spec, tap);
    report.check(o.state == offline::JobState::Done, "A show with a live clip still renders", stateText(o));
    report.check(o.lastLive.skippedLive > 0, "The live clip is skipped and counted", std::to_string(o.lastLive.skippedLive));
    bool warned = false;
    std::string problem;
    uint32_t id = 0;
    if (rig.off.enqueue(spec, rig.app.offlineContext(), problem, &id)) {
        if (const offline::Job* job = rig.off.queue().find(id)) {
            for (const offline::Finding& finding : job->findings) {
                warned = warned || (finding.severity == offline::Severity::Warning && finding.area == "Not reproducible");
            }
        }
        rig.off.queue().remove(id);
    }
    report.check(warned, "The audit marks the live clip as not reproducible");
    out["liveSkip"] = {{"skipped", o.lastLive.skippedLive}};
}

void testMissingAsset(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    const Composition comp = rig.show(false, false, false);
    offline::JobSpec spec = rig.spec(comp, "missing clip", rig.lossless, 160, 90, 24, 0.25);
    const std::string name = clipLibrary()[static_cast<size_t>(rig.shaderB >= 0 ? rig.shaderB : rig.shaderA)].name;
    const size_t at = spec.show.find("\"" + name + "\"");
    report.check(at != std::string::npos, "The show text names its clips", name);
    if (at == std::string::npos) {
        return;
    }
    spec.show.replace(at + 1, name.size(), "Clip That Does Not Exist");
    Tap strictTap;
    const Outcome strict = rig.run(spec, strictTap);
    report.check(strict.state == offline::JobState::Failed || !strict.started, "A clip that is not in the library stops the job", stateText(strict) + strict.problem);
    spec.allowMissing = true;
    spec.name = "missing clip allowed";
    Tap allowedTap;
    const Outcome allowed = rig.run(spec, allowedTap);
    report.check(allowed.state == offline::JobState::Done, "With missing files allowed the job renders the rest", stateText(allowed));
    report.check(allowed.detail.find("Unknown clip") != std::string::npos, "The report names the missing clip", allowed.detail);
    out["missingClip"] = {{"strict", offline::jobStateName(strict.state)}, {"allowed", offline::jobStateName(allowed.state)}, {"strictMessage", strict.problem.empty() ? strict.error : strict.problem}};
}

void testResolutions(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossy || rig.shaderA < 0) {
        report.check(false, "The size test needs H.264");
        return;
    }
    const Composition comp = rig.show(true, false, false);
    json sizes = json::array();
    const struct {
        int width;
        int height;
        int fps;
        double seconds;
        const char* label;
    } cases[] = {
        {1920, 1080, 24, 0.25, "1080p"},
        {3840, 2160, 24, 0.125, "4K"},
    };
    for (const auto& item : cases) {
        offline::JobSpec spec = rig.spec(comp, item.label, rig.lossy, item.width, item.height, item.fps, item.seconds);
        Tap tap;
        tap.keep = false;
        const size_t before = platform::processMemoryBytes();
        const Outcome o = rig.run(spec, tap);
        const size_t after = platform::processMemoryBytes();
        const int64_t frames = offline::jobFrames(spec);
        report.check(o.state == offline::JobState::Done, std::string(item.label) + " renders", stateText(o));
        report.check(static_cast<int64_t>(tap.count()) == frames && tap.width == item.width && tap.height == item.height, std::string(item.label) + " writes every frame at the right size", std::to_string(tap.count()) + " of " + std::to_string(frames));
        json row;
        row["label"] = item.label;
        row["frames"] = frames;
        row["seconds"] = o.seconds;
        row["framesPerSecond"] = o.seconds > 0.0 ? static_cast<double>(frames) / o.seconds : 0.0;
        row["peakMb"] = o.peakMb;
        row["residentGrowthMb"] = (static_cast<double>(after) - static_cast<double>(before)) / (1024.0 * 1024.0);
        row["bytes"] = o.bytes;
        sizes.push_back(row);
    }
    report.check(rig.engine.width() > 0 && !rig.engine.offline(), "The output size is restored after the large jobs");
    out["sizes"] = sizes;
}

void testMemory(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    const Composition comp = rig.show(true, rig.particleClip >= 0, false);
    offline::JobSpec spec = rig.spec(comp, "memory", rig.lossless, 320, 180, 24, 1.0);
    Tap tap;
    tap.keep = false;
    rig.run(spec, tap);
    const size_t start = platform::processMemoryBytes();
    double peak = 0.0;
    for (int i = 0; i < 4; ++i) {
        const Outcome o = rig.run(spec, tap);
        peak = std::max(peak, o.peakMb);
    }
    const size_t end = platform::processMemoryBytes();
    const double growth = (static_cast<double>(end) - static_cast<double>(start)) / (1024.0 * 1024.0);
    report.check(growth < 200.0, "Four more jobs in a row do not grow the memory", number(growth, 1) + " MB");

    offline::JobSpec limited = spec;
    limited.name = "limit";
    limited.durationSeconds = 4.0;
    OfflineConfig config = rig.off.config();
    const OfflineConfig saved = config;
    config.memoryLimitMb = 512;
    rig.off.configure(config);
    const size_t limitBytes = static_cast<size_t>(512) * 1024u * 1024u;
    const size_t wanted = limitBytes + static_cast<size_t>(160) * 1024u * 1024u;
    const size_t now = platform::processMemoryBytes();
    std::vector<uint8_t> ballast;
    if (now < wanted) {
        ballast.assign(wanted - now, 1);
    }
    const bool forced = platform::processMemoryBytes() > limitBytes;
    const Outcome o = rig.run(limited, tap);
    const volatile uint8_t held = ballast.empty() ? 0 : ballast.back();
    (void)held;
    ballast = std::vector<uint8_t>();
    ballast.shrink_to_fit();
    report.check(forced, "The test holds more memory than the limit");
    report.check(forced && o.state == offline::JobState::Failed, "A job stops when it passes the memory limit", stateText(o));
    report.check(forced && o.error.find("memory limit") != std::string::npos, "The error names the memory limit", o.error);
    rig.off.configure(saved);
    const Outcome again = rig.run(limited, tap);
    report.check(again.state == offline::JobState::Done, "The same job finishes when the memory is free again", stateText(again));
    out["memory"] = {{"growthMb", growth}, {"peakMb", peak}, {"limitTestForced", forced}};
}

void testQueue(Rig& rig, Report& report, json& out) {
    if (!rig.haveLossless || rig.shaderA < 0) {
        return;
    }
    const Composition comp = rig.show(false, false, false);
    offline::JobSpec one = rig.spec(comp, "queue one", rig.lossless, 160, 90, 24, 0.25);
    offline::JobSpec two = rig.spec(comp, "queue two", rig.lossless, 160, 90, 24, 0.25);
    std::string problem;
    uint32_t first = 0;
    uint32_t second = 0;
    const bool added = rig.off.enqueue(one, rig.app.offlineContext(), problem, &first) && rig.off.enqueue(two, rig.app.offlineContext(), problem, &second);
    report.check(added, "Two jobs can be queued", problem);
    rig.off.runQueue(true);
    const auto began = Clock::now();
    while (std::chrono::duration<double>(Clock::now() - began).count() < 120.0) {
        rig.app.frame(kStep, false);
        const offline::Job* a = rig.off.queue().find(first);
        const offline::Job* b = rig.off.queue().find(second);
        if (a != nullptr && b != nullptr && offline::jobStateFinal(a->state) && offline::jobStateFinal(b->state)) {
            break;
        }
    }
    rig.off.runQueue(false);
    const offline::Job* a = rig.off.queue().find(first);
    const offline::Job* b = rig.off.queue().find(second);
    report.check(a != nullptr && b != nullptr && a->state == offline::JobState::Done && b->state == offline::JobState::Done, "The queue renders its jobs one after the other");
    const bool saved = rig.off.save();
    report.check(saved, "The queue is saved");
    offline::Queue copy = rig.off.queue();
    OfflineConfig config = rig.off.config();
    const bool loaded = rig.off.load();
    report.check(loaded && rig.off.queue().jobs().size() == copy.jobs().size(), "The queue loads again with the same jobs");
    report.check(rig.off.queue().holding(), "A loaded queue does not start by itself");
    rig.off.configure(config);
    rig.off.queue().clearFinished();
    out["queue"] = {{"saved", saved}, {"loaded", loaded}};
}

void testNoLeak(Rig& rig, Report& report, const std::string& before) {
    report.check(compositionToJson(rig.engine.comp) == before, "After all jobs the live show is as it was");
    report.check(!rig.engine.offline() && !rig.off.active(), "After all jobs the engine is live again");
}

}

int runOfflineSelfTest(App& app, const std::string& outputPath) {
    Report report;
    json out;
    out["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    Rig rig(app);
    const Composition saved = rig.engine.comp;
    const std::string savedText = compositionToJson(saved);
    rig.directory = fs::temp_directory_path() / "nvj-offline-selftest";
    std::error_code ec;
    fs::remove_all(rig.directory, ec);
    fs::create_directories(rig.directory, ec);
    const RecordCapabilities caps = probeRecordCapabilities();
    out["ffmpeg"] = caps.ffmpegLoaded;
    report.check(caps.ffmpegLoaded, "FFmpeg is available", caps.problem);
    json formats = json::object();
    for (int i = 0; i < kRecordProfileCount; ++i) {
        formats[recordProfileInfo(static_cast<RecordProfile>(i)).id] = caps.available(static_cast<RecordProfile>(i));
    }
    out["formats"] = formats;
    const char* part = std::getenv("NYREXVJ_OFFLINE_SELFTEST_PART");
    const auto showTest = [&]() {
        runOfflineShowTest(app, rig.directory.string(), [&report](bool ok, const std::string& name, const std::string& detail) { report.check(ok, name, detail); }, out);
    };
    if (caps.ffmpegLoaded && part != nullptr && std::string(part) == "show") {
        app.setOfflineEnabled(true);
        showTest();
    } else if (caps.ffmpegLoaded) {
        rig.pick(caps);
        report.check(rig.haveLossless && rig.shaderA >= 0, "The test has a format and a clip to work with");
        testOffByDefault(rig, report, out);
        testDeterminismParts(rig, report, out);
        testDeterminism(rig, report, out);
        testSlowEncoderAndPause(rig, report, out);
        testCancelAndFailure(rig, report, out);
        testTimeline(rig, report, out);
        testStartOffset(rig, report, out);
        testWarmup(rig, report, out);
        testAudio(rig, report, out);
        testAlpha(rig, report, out);
        testLiveSkip(rig, report, out);
        testMissingAsset(rig, report, out);
        testResolutions(rig, report, out);
        testMemory(rig, report, out);
        testQueue(rig, report, out);
        testNoLeak(rig, report, savedText);
        showTest();
    }
    app.setOfflineEnabled(false);
    rig.engine.applyComposition(saved);
    out["checks"] = report.items();
    out["passed"] = report.passed();
    out["failed"] = report.failed();
    fs::remove_all(rig.directory, ec);
    out["notTested"] = json::array({"a real graphics card or a hardware encoder", "Windows", "a run next to VRChat", "4K on real hardware with a long show", "NDI, camera, stream and Spout clips with a real source", "plugin sources"});
    const std::string text = out.dump(2);
    logLine("Offline self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream file(outputPath);
        file << text << '\n';
    }
    return report.failed() == 0 ? 0 : 1;
}

}
