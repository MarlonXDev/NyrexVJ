#pragma once

#include "audio/offline_audio.hpp"
#include "core/composition.hpp"
#include "core/offline_render.hpp"
#include "core/show_timeline.hpp"
#include "render/engine.hpp"
#include "render/recorder.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

struct OfflineConfig {
    bool enabled = false;
    double tickSeconds = 0.024;
    int memoryLimitMb = 3072;
};

struct OfflineContext {
    bool liveAudio = false;
    bool controlInput = false;
    bool netSync = false;
    bool djShow = false;
    bool events = false;
    bool timecodeSource = false;
    bool plugins = false;
    bool personTracking = false;
    bool opticalFlow = false;
    bool gpuParticles = false;
};

struct OfflineLive {
    uint32_t id = 0;
    offline::JobState state = offline::JobState::Queued;
    int64_t done = 0;
    int64_t total = 0;
    int64_t before = 0;
    double framesPerSecond = 0.0;
    double etaSeconds = 0.0;
    double residentMb = 0.0;
    double residentPeakMb = 0.0;
    uint64_t waits = 0;
    uint64_t timeouts = 0;
    uint64_t skippedLive = 0;
    uint64_t videoMisses = 0;
    bool finishing = false;
    std::string note;
};

struct OfflineTimeline {
    const TimelineDoc* doc = nullptr;
    double start = 0.0;
    double end = 0.0;
};

std::string offlineTimelineText(const TimelineDoc& doc);
bool offlineTimelineFromText(const std::string& text, TimelineDoc& doc);
offline::ShowInventory offlineInventory(const Composition& comp, const OfflineContext& context, const OfflineTimeline& timeline);
double offlineRunStart(const TimelineDoc& doc, const offline::JobSpec& spec);
std::string offlineSafeStem(const std::string& name);

class OfflineSystem {
public:
    explicit OfflineSystem(Engine& engine);
    ~OfflineSystem();
    OfflineSystem(const OfflineSystem&) = delete;
    OfflineSystem& operator=(const OfflineSystem&) = delete;

    void configure(const OfflineConfig& config);
    const OfflineConfig& config() const { return config_; }
    bool enabled() const { return config_.enabled; }

    offline::Queue& queue() { return queue_; }
    const offline::Queue& queue() const { return queue_; }

    bool enqueue(const offline::JobSpec& spec, const OfflineContext& context, std::string& problem, uint32_t* id);
    bool start(uint32_t id, std::string& problem);
    void runQueue(bool run);
    void service();
    bool pause();
    bool resume();
    bool cancel();
    void shutdown();

    bool active() const;
    uint32_t activeId() const;
    OfflineLive live() const;
    std::string lastNote() const { return note_; }
    Recorder& recorder() { return recorder_; }
    const RecordStatus& lastStatus() const { return lastStatus_; }

    bool load();
    bool save();
    void markDirty() { dirty_ = true; }

    void setBlocker(std::function<std::string()> blocker) { blocker_ = std::move(blocker); }
    void setStarting(std::function<void()> starting) { starting_ = std::move(starting); }
    void setPrepare(std::function<void()> prepare) { prepare_ = std::move(prepare); }
    void setStrip(std::function<void()> strip) { strip_ = std::move(strip); }

private:
    struct Run;

    bool begin(uint32_t id, std::string& problem);
    void playShow(double seconds, double dt);
    bool renderFrame(std::string& error);
    void conclude(offline::JobState state, const std::string& error, const std::string& detail);
    void abort(const std::string& error, const std::string& detail);
    void pollFinish();
    std::string reportNote(const Run& run) const;

    Engine& engine_;
    OfflineConfig config_;
    offline::Queue queue_;
    Recorder recorder_;
    std::unique_ptr<Run> run_;
    std::function<std::string()> blocker_;
    std::function<void()> starting_;
    std::function<void()> prepare_;
    std::function<void()> strip_;
    std::string note_;
    RecordStatus lastStatus_;
    bool dirty_ = false;
    double saveClock_ = 0.0;
};

}
