#pragma once

#include "core/record_plan.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nvj::offline {

constexpr int kQueueLimit = 64;
constexpr int64_t kFrameLimit = 1500000;
constexpr double kShortestSeconds = 0.05;
constexpr double kLongestSeconds = 21600.0;
constexpr double kLatestStartSeconds = 86400.0;
constexpr int kNameLimit = 120;
constexpr int kPathLimit = 1024;
constexpr int kWarmupLimit = 600;
constexpr size_t kShowLimitBytes = 4u * 1024u * 1024u;
constexpr size_t kQueueFileLimitBytes = 64u * 1024u * 1024u;
constexpr double kDefaultTickMilliseconds = 24.0;
constexpr double kShortestTickMilliseconds = 4.0;
constexpr double kLongestTickMilliseconds = 200.0;
constexpr int kDefaultMemoryLimitMb = 3072;
constexpr int kShortestMemoryLimitMb = 512;
constexpr int kLongestMemoryLimitMb = 65536;
constexpr uint64_t kReserveBytes = 512ull * 1024ull * 1024ull;

enum class AudioMode { Demo, Silent, File, Clips };

enum class JobState { Queued, Running, Paused, Done, Failed, Cancelled, Interrupted };

enum class Severity { Info, Warning, Blocking };

const char* audioModeName(AudioMode mode);
AudioMode audioModeFromName(const std::string& name);
const char* jobStateName(JobState state);
JobState jobStateFromName(const std::string& name, JobState fallback);
bool jobStateFinal(JobState state);
const char* severityName(Severity severity);

struct JobSpec {
    std::string name = "Offline render";
    std::string folder;
    RecordProfile profile = RecordProfile::H264Software;
    int width = 1920;
    int height = 1080;
    int fps = 30;
    int quality = 70;
    bool alpha = false;
    double startSeconds = 0.0;
    double durationSeconds = 10.0;
    AudioMode audio = AudioMode::Demo;
    std::string audioPath;
    bool clipSound = false;
    bool timeline = true;
    bool cues = true;
    bool timecode = false;
    bool vrslStrip = false;
    bool allowMissing = false;
    int warmupFrames = 0;
    int selectedLayer = 0;
    int selectedColumn = 0;
    std::string show;
    std::string timelineText;
};

struct SpecCheck {
    JobSpec spec;
    bool valid = false;
    std::string problem;
};

SpecCheck checkSpec(const JobSpec& requested);

int64_t jobFrames(const JobSpec& spec);
double frameTime(int64_t index, int fps);
double frameStep(int fps);
int64_t audioSamplesUpTo(int64_t frame, int fps, int sampleRate);
uint64_t estimateFileBytes(const JobSpec& spec);
RecordSettings recordSettingsFor(const JobSpec& spec);

struct Finding {
    Severity severity = Severity::Info;
    std::string area;
    std::string text;
};

struct AssetRef {
    std::string kind;
    std::string name;
    std::string path;
};

constexpr size_t kInventoryNames = 64;

struct TimelineInventory {
    bool used = false;
    bool loop = false;
    bool cues = false;
    std::vector<std::string> missingClips;
    std::vector<std::string> missingEffects;
    std::vector<std::string> emptyColumns;
    std::vector<std::string> lockedLayers;
    std::vector<std::string> liveCues;
    std::vector<std::string> unknownTargets;
};

struct ShowInventory {
    std::vector<AssetRef> assets;
    TimelineInventory timeline;
    int shaderClips = 0;
    int sceneClips = 0;
    int videoClips = 0;
    int imageClips = 0;
    int textClips = 0;
    int particleClips = 0;
    int liveClips = 0;
    int spoutClips = 0;
    int pluginClips = 0;
    int routeClips = 0;
    bool feedback = false;
    bool gpuParticles = false;
    bool opticalFlow = false;
    bool personTracking = false;
    bool plugins = false;
    bool liveAudio = false;
    bool controlInput = false;
    bool netSync = false;
    bool djShow = false;
    bool events = false;
    bool timecodeSource = false;
    bool soundPlugins = false;
    bool mouse = false;
    bool wallClock = false;
    bool liveNodes = false;
};

bool jobSound(const JobSpec& spec);
bool jobMixesClips(const JobSpec& spec);
std::string nameList(const std::vector<std::string>& names);
std::vector<Finding> auditShow(const ShowInventory& inventory, const JobSpec& spec, const std::function<bool(const std::string&)>& exists);
bool blocksStart(const std::vector<Finding>& findings);
int countFindings(const std::vector<Finding>& findings, Severity severity);

struct Job {
    uint32_t id = 0;
    JobSpec spec;
    JobState state = JobState::Queued;
    int64_t frames = 0;
    int64_t done = 0;
    double renderSeconds = 0.0;
    uint64_t bytes = 0;
    int attempts = 0;
    std::string path;
    std::string error;
    std::string detail;
    std::vector<Finding> findings;
};

double jobFraction(const Job& job);
double jobEtaSeconds(const Job& job);
std::string jobReport(const Job& job);

class Queue {
public:
    bool add(const JobSpec& requested, std::string& problem, uint32_t* id = nullptr);
    bool remove(uint32_t id);
    bool move(uint32_t id, int direction);
    Job* find(uint32_t id);
    const Job* find(uint32_t id) const;
    const std::vector<Job>& jobs() const { return jobs_; }
    uint32_t nextQueued() const;
    uint32_t running() const;
    bool start(uint32_t id);
    void progress(uint32_t id, int64_t done, double renderSeconds, uint64_t bytes);
    bool pause(uint32_t id);
    bool resume(uint32_t id);
    void finish(uint32_t id, const std::string& path, uint64_t bytes);
    void fail(uint32_t id, const std::string& error, const std::string& detail);
    bool cancel(uint32_t id);
    bool retry(uint32_t id);
    void recover();
    int clearFinished();
    int count(JobState state) const;
    bool holding() const { return holding_; }
    void setHolding(bool holding) { holding_ = holding; }
    void setFindings(uint32_t id, std::vector<Finding> findings);
    bool replace(std::vector<Job> jobs, uint32_t nextId, bool holding);
    uint32_t nextId() const { return nextId_; }

private:
    std::vector<Job> jobs_;
    uint32_t nextId_ = 1;
    bool holding_ = false;
};

std::string queueToJson(const Queue& queue);
bool queueFromJson(const std::string& text, Queue& queue, std::string& problem);
std::string specToJson(const JobSpec& spec);
bool specFromJson(const std::string& text, JobSpec& spec, std::string& problem);

}
