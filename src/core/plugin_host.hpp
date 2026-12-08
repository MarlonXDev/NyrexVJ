#pragma once

#include "core/live_source.hpp"
#include "core/plugin_config.hpp"
#include "core/plugin_manifest.hpp"
#include "core/plugin_params.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

constexpr double kPluginModulationBudget = 0.020;
constexpr double kPluginFrameBudget = 0.100;
constexpr double kPluginCreateBudget = 0.500;
constexpr double kPluginLoadBudget = 1.000;
constexpr double kPluginIdleSeconds = 3.0;
constexpr double kModulationRate = 60.0;
constexpr int kPluginFrameFps = 30;
constexpr int kPluginFrameWidth = 1280;
constexpr int kPluginFrameHeight = 720;
constexpr int kPluginLogsPerSecond = 20;
constexpr int kPluginMaxInstancesPerPlugin = 12;
constexpr int kPluginMaxInstancesTotal = 24;
constexpr int kPluginMaxAbandoned = 16;
constexpr double kPluginMaxDuty = 0.8;
constexpr size_t kPluginMaxErrorText = 200;
constexpr int kPluginSourceKindModulation = 1;
constexpr int kPluginSourceKindFrame = 2;
constexpr int kPluginSourceKindSync = 3;
constexpr int kPluginSourceKindEffect = 4;
constexpr int kPluginEffectMaxWidth = 1920;
constexpr int kPluginEffectMaxHeight = 1080;
constexpr double kPluginEffectBudget = 0.100;
constexpr double kPluginIsolatedLoadBudget = 3.0;
constexpr double kPluginIsolatedSlack = 0.25;
constexpr unsigned kPluginWorkerMemoryMiB = 2048;
constexpr int kPluginWorkerRestarts = 3;
constexpr double kPluginWorkerRestartWindow = 60.0;
constexpr double kPluginWorkerBackoff = 0.25;

enum class PluginState { NotEnabled, SafeMode, Incompatible, Loading, Loaded, Failed };

enum class PluginErrorKind { None, Load, Incompatible, CallFailed, Exception, Timeout, BadOutput, Guard, Limit, Crash };

const char* pluginErrorKindName(PluginErrorKind kind);

struct PluginLimits {
    int instancesPerPlugin = kPluginMaxInstancesPerPlugin;
    int instancesTotal = kPluginMaxInstancesTotal;
    int abandoned = kPluginMaxAbandoned;
    double maxDuty = kPluginMaxDuty;
    std::filesystem::path workerExecutable;
    unsigned workerMemoryMiB = kPluginWorkerMemoryMiB;
    int workerRestarts = kPluginWorkerRestarts;
    double workerRestartWindow = kPluginWorkerRestartWindow;
    double workerBackoff = kPluginWorkerBackoff;
    double workerSlack = kPluginIsolatedSlack;
};

struct PluginGpuPass {
    std::string fragment;
    float scale = 1.0f;
    bool feedback = false;
};

bool validateGpuPasses(const std::vector<PluginGpuPass>& passes, std::string& problem);

struct PluginSourceDesc {
    std::string id;
    std::string name;
    std::string key;
    int kind = 0;
    int parameterCount = 0;
    std::array<std::string, kPluginParameters> parameterNames;
    bool typed = false;
    std::vector<PluginParamDesc> params;
    std::vector<PluginGpuPass> gpuPasses;
    std::string gpuNote;
};

struct PluginInfo {
    PluginEntry entry;
    PluginState state = PluginState::NotEnabled;
    PluginErrorKind errorKind = PluginErrorKind::None;
    std::string message;
    std::string safeReason;
    std::vector<PluginSourceDesc> sources;
};

struct PluginRunStats {
    bool running = false;
    bool failed = false;
    bool throttled = false;
    bool isolated = false;
    unsigned restarts = 0;
    double lastRoundTripMs = 0.0;
    double maxRoundTripMs = 0.0;
    PluginErrorKind errorKind = PluginErrorKind::None;
    std::string error;
    double duty = 0.0;
    unsigned long long calls = 0;
    unsigned long long frames = 0;
    double lastCallMs = 0.0;
    double maxCallMs = 0.0;
    double fps = 0.0;
    float value = 0.0f;
    double lastLatencyMs = 0.0;
    double maxLatencyMs = 0.0;
};

struct PluginSyncRequest {
    uint32_t flags = 0;
    double time = 0.0;
    double delta = 0.0;
    double hostBpm = 120.0;
    double quantum = 4.0;
    double setBpm = 0.0;
    uint32_t setPlaying = 0;
};

struct PluginSyncState {
    uint32_t status = 0;
    uint32_t flags = 0;
    uint32_t participants = 0;
    double bpm = 0.0;
    double beat = 0.0;
    double quantum = 0.0;
    double age = 0.0;
    uint32_t playing = 0;
};

class SyncProvider {
public:
    virtual ~SyncProvider() = default;
    virtual void stop() = 0;
    virtual bool running() const = 0;
    virtual bool failed() const = 0;
    virtual std::string error() const = 0;
    virtual bool latest(PluginSyncState& state, double& receivedAt, unsigned long long& sequence) const = 0;
    virtual void requestTempo(double bpm) = 0;
    virtual void requestPlaying(bool playing) = 0;
    virtual void setQuantum(double quantum) = 0;
    virtual unsigned long long tempoRequests() const = 0;
    virtual unsigned long long transportRequests() const = 0;
    virtual unsigned long long updates() const = 0;
    virtual unsigned restarts() const = 0;
    virtual bool isolated() const = 0;
    virtual double lastCallMs() const = 0;
};

struct PluginEffectResult {
    int width = 0;
    int height = 0;
    unsigned long long sequence = 0;
    std::vector<uint8_t> pixels;
};

class PluginEffect {
public:
    virtual ~PluginEffect() = default;
    virtual void stop() = 0;
    virtual bool running() const = 0;
    virtual bool failed() const = 0;
    virtual std::string error() const = 0;
    virtual PluginErrorKind errorKind() const = 0;
    virtual bool wantsInput() const = 0;
    virtual bool submit(const uint8_t* pixels, int width, int height) = 0;
    virtual bool take(PluginEffectResult& out) = 0;
    virtual void setParameters(const std::array<float, kPluginParameters>& values) = 0;
    virtual PluginRunStats stats() const = 0;
};

struct PluginHostSnapshot {
    float bass = 0.0f;
    float mid = 0.0f;
    float high = 0.0f;
    float level = 0.0f;
    float kick = 0.0f;
    double beat = 0.0;
    float bpm = 120.0f;
    unsigned beatsPerBar = 4;
};

class PluginHost {
public:
    PluginHost(std::filesystem::path dataDir, bool allowLoading = true, PluginLimits limits = PluginLimits());
    ~PluginHost();
    PluginHost(const PluginHost&) = delete;
    PluginHost& operator=(const PluginHost&) = delete;

    void rescan();
    void markCrashed(const std::vector<std::string>& ids, long long time);
    void setEnabled(const std::string& id, bool on);
    void clearSafeMode(const std::string& id);
    void setIsolated(const std::string& id, bool on);
    bool isolated(const std::string& id) const;
    bool isolationAvailable() const;

    const std::vector<PluginInfo>& plugins() const;
    const PluginInfo* find(const std::string& id) const;
    const PluginSourceDesc* findSource(const std::string& key) const;
    bool allowLoading() const;
    const PluginLimits& limits() const;
    bool loading() const;

    PluginConfig& config();
    const PluginConfig& config() const;
    bool saveConfig();
    void assignModulation(int slot, const std::string& key);
    void assignFrame(int slot, const std::string& key);
    void setParameter(const std::string& key, int index, float value);
    bool setTypedParameter(const std::string& key, const std::string& paramId, const PluginValue& value);
    bool typedParameter(const std::string& key, const std::string& paramId, PluginValue& out) const;
    bool setSyncChoice(const PluginSyncConfig& choice);
    std::shared_ptr<SyncProvider> openSyncProvider(const std::string& key, std::string& error);

    void publish(const PluginHostSnapshot& snapshot);
    void update();
    float modulation(int slot);
    PluginRunStats modulationStats(int slot) const;
    PluginRunStats runnerStats(const std::string& key) const;
    int liveInstancesOf(const std::string& id) const;
    std::unique_ptr<LiveSource> openFrameSource(const std::string& key, std::string& error);
    std::unique_ptr<PluginEffect> openEffect(const std::string& key, std::string& error);

    int runningInstances() const;
    int abandonedInstances() const;
    int waitForThreads(double seconds);
    void stopAll();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

std::string pluginEffectiveCategory(const PluginInfo& info);
std::vector<std::string> pluginUsedCapabilities(const PluginInfo& info);
const char* pluginSyncStatusName(uint32_t status);

struct PluginLeakCounts {
    int runnerThreads = 0;
    int workerProcesses = 0;
    int workerReaders = 0;

    int total() const { return runnerThreads + workerProcesses + workerReaders; }
};

PluginLeakCounts pluginLeakCounts();
int pluginThreadsAlive();
std::vector<std::string> recordPluginCrashes(const std::filesystem::path& dataDir, const std::string& report, long long time);

}
