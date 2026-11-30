#pragma once

#include "core/dynlib.hpp"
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

struct RawSource {
    std::string id;
    std::string name;
    uint32_t kind = 0;
    uint32_t parameterCount = 0;
    std::array<std::string, kPluginParameters> parameterNames;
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

bool openPlugin(const std::filesystem::path& path, NvjHost& table, DynamicLibrary& library, Guarded<NvjPlugin>& raw, std::string& error, PluginErrorKind& kind);

bool readPluginTable(const NvjPlugin& api, RawDescription& out, std::string& error, PluginErrorKind& kind, const PluginManifest* manifest = nullptr);

bool checkDescription(const RawDescription& description, const PluginManifest& manifest, std::vector<PluginSourceDesc>& sources, std::string& error, PluginErrorKind& kind);

}
