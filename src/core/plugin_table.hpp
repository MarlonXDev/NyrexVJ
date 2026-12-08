#pragma once

#include "core/dynlib.hpp"
#include "core/plugin_config.hpp"
#include "core/plugin_host.hpp"
#include "core/plugin_manifest.hpp"

#include "nyrexvj_plugin.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nvj::plugintable {

constexpr size_t kGuardBytes = 64;
constexpr uint8_t kGuardByte = 0xA5;
constexpr size_t kMaxLogLength = 400;
constexpr const char* kCapabilityIsolationProcess = "isolation.process";

std::string boundedString(const char* text, size_t maxLength);
bool printable(const std::string& text, size_t maxLength);
std::string cleanText(const std::string& text);

struct SnapshotBox {
    std::mutex mutex;
    PluginHostSnapshot data;
};

struct ParamBlock {
    std::array<std::atomic<float>, kPluginParameters> values;

    ParamBlock();
};

constexpr double kPluginSyncBudget = 0.020;
constexpr double kPluginSyncRate = 100.0;
constexpr double kPluginSyncStale = 1.0;

struct TypedParams {
    struct Change {
        size_t index = 0;
        PluginValue value;
    };

    std::mutex mutex;
    std::vector<PluginParamDesc> descs;
    std::vector<PluginValue> values;
    std::vector<uint64_t> versions;
    uint64_t counter = 1;

    void init(const std::vector<PluginParamDesc>& list, const PluginConfig& config, const std::string& key);
    bool set(const std::string& id, const PluginValue& value);
    bool get(const std::string& id, PluginValue& out);
    void collect(std::vector<uint64_t>& applied, std::vector<Change>& out);
};

struct SyncChannel {
    std::mutex mutex;
    PluginSyncState state;
    double receivedAt = 0.0;
    unsigned long long sequence = 0;
    bool have = false;
    std::atomic<bool> tempoPending{false};
    std::atomic<double> tempoValue{0.0};
    std::atomic<bool> transportPending{false};
    std::atomic<bool> transportValue{false};
    std::atomic<double> quantum{4.0};
    std::atomic<unsigned long long> updates{0};
    std::atomic<unsigned long long> tempoSent{0};
    std::atomic<unsigned long long> transportSent{0};

    PluginSyncRequest buildRequest(double time, double delta, double hostBpm);
    void restoreRequest(const PluginSyncRequest& request);
    void publish(const PluginSyncState& value, double now);
    bool latest(PluginSyncState& out, double& at, unsigned long long& number);
};

bool sanitizeSyncState(PluginSyncState& state, std::string& problem);
void toRawSyncRequest(const PluginSyncRequest& request, NvjSyncRequest& out);
PluginSyncState fromRawSyncState(const NvjSyncState& state);

struct HostContext {
    std::string pluginId;
    int maxInstances = kPluginMaxInstancesPerPlugin;
    bool isolated = false;
    std::shared_ptr<SnapshotBox> snapshot;
    std::shared_ptr<ParamBlock> params;
    std::atomic<int> logBudget{kPluginLogsPerSecond};
    void (*logSink)(void* sinkContext, int level, const std::string& text) = nullptr;
    void* logSinkContext = nullptr;
    std::mutex errorMutex;
    std::string pluginError;

    void storeError(const std::string& text);
    std::string takeError();
};

template <typename T>
struct Guarded {
    T value{};
    uint8_t guard[kGuardBytes];

    Guarded() { std::memset(guard, kGuardByte, sizeof(guard)); }

    bool intact() const {
        for (size_t i = 0; i < kGuardBytes; ++i) {
            if (guard[i] != kGuardByte) {
                return false;
            }
        }
        return true;
    }
};

NvjHost makeHostTable(HostContext* context);

size_t effectPictureBytes(int width, int height);
bool effectPictureSizeValid(int width, int height);
void pictureToPlugin(const uint8_t* premultipliedBottomFirst, int width, int height, uint8_t* straightTopFirst);
void pictureFromPlugin(const uint8_t* straightTopFirst, int width, int height, uint8_t* premultipliedBottomFirst);

struct RawSource {
    std::string id;
    std::string name;
    uint32_t kind = 0;
    uint32_t parameterCount = 0;
    std::array<std::string, kPluginParameters> parameterNames;
    bool typed = false;
    std::vector<PluginParamDesc> params;
    std::vector<PluginGpuPass> gpuPasses;
    std::string gpuNote;
};

struct RawDescription {
    uint32_t apiMajor = 0;
    uint32_t apiMinor = 0;
    std::string id;
    std::string name;
    std::string version;
    std::vector<RawSource> sources;
};

bool matchesManifest(uint32_t apiMajor, uint32_t apiMinor, const std::string& id, const PluginManifest& manifest, std::string& error, PluginErrorKind& kind);

void fillValue(const PluginParamDesc& desc, const PluginValue& value, NvjValue& out);
bool readValue(const NvjValue& value, PluginValue& out);

bool openPlugin(const std::filesystem::path& path, NvjHost& table, DynamicLibrary& library, Guarded<NvjPlugin>& raw, std::string& error, PluginErrorKind& kind);

bool readPluginTable(const NvjPlugin& api, RawDescription& out, std::string& error, PluginErrorKind& kind, const PluginManifest* manifest = nullptr, bool readGpu = true);

bool checkDescription(const RawDescription& description, const PluginManifest& manifest, std::vector<PluginSourceDesc>& sources, std::string& error, PluginErrorKind& kind);

}
