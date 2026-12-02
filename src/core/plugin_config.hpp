#pragma once

#include "core/plugin_manifest.hpp"
#include "core/plugin_params.hpp"

#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace nvj {

constexpr size_t kMaxPluginConfigEntries = 128;

constexpr size_t kMaxPluginValueEntries = 64;
constexpr int kPluginSyncQuantumMin = 1;
constexpr int kPluginSyncQuantumMax = 16;
constexpr int kPluginSyncQuantumDefault = 4;

struct PluginSyncConfig {
    std::string source;
    int quantum = kPluginSyncQuantumDefault;
    bool sendTempo = false;
    bool transport = false;

    bool operator==(const PluginSyncConfig& other) const { return source == other.source && quantum == other.quantum && sendTempo == other.sendTempo && transport == other.transport; }
};

struct PluginConfig {
    std::vector<std::string> enabled;
    std::vector<std::string> isolated;
    std::array<std::string, kPluginModulationSlots> modulation;
    std::array<std::string, kPluginFrameSlots> frames;
    std::map<std::string, std::array<float, kPluginParameters>> parameters;
    std::map<std::string, std::map<std::string, PluginValue>> values;
    PluginSyncConfig sync;

    bool isEnabled(const std::string& id) const;
    void setEnabled(const std::string& id, bool on);
    bool isIsolated(const std::string& id) const;
    void setIsolated(const std::string& id, bool on);
    std::array<float, kPluginParameters> parametersFor(const std::string& key) const;
    PluginValue valueFor(const std::string& key, const PluginParamDesc& desc) const;
    void setValue(const std::string& key, const std::string& paramId, const PluginValue& value);
};

struct PluginSafeEntry {
    std::string id;
    std::string reason;
    long long time = 0;
};

std::string pluginSourceKey(const std::string& pluginId, const std::string& sourceId);
bool splitPluginSourceKey(const std::string& key, std::string& pluginId, std::string& sourceId);

std::filesystem::path pluginConfigPath(const std::filesystem::path& dataDir);
std::filesystem::path pluginSafeListPath(const std::filesystem::path& dataDir);

PluginConfig pluginConfigFromJson(const std::string& text);
std::string pluginConfigToJson(const PluginConfig& config);
PluginConfig readPluginConfig(const std::filesystem::path& dataDir);
bool writePluginConfig(const std::filesystem::path& dataDir, const PluginConfig& config);

std::vector<PluginSafeEntry> pluginSafeListFromJson(const std::string& text);
std::string pluginSafeListToJson(const std::vector<PluginSafeEntry>& entries);
std::vector<PluginSafeEntry> readPluginSafeList(const std::filesystem::path& dataDir);
bool addToPluginSafeList(const std::filesystem::path& dataDir, const std::vector<std::string>& ids, const std::string& reason, long long time);
bool removeFromPluginSafeList(const std::filesystem::path& dataDir, const std::string& id);
bool inPluginSafeList(const std::vector<PluginSafeEntry>& entries, const std::string& id);

}
