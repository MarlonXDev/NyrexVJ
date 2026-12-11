#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj::ffgl {

constexpr int kMaxPlugins = 64;
constexpr int kMaxMappedParams = 16;

inline std::array<int, kMaxMappedParams> unmappedParams() {
    std::array<int, kMaxMappedParams> map{};
    map.fill(-1);
    return map;
}
constexpr std::uint32_t kTypeBoolean = 0;
constexpr std::uint32_t kTypeEvent = 1;
constexpr std::uint32_t kTypeStandard = 10;
constexpr std::uint32_t kTypeOption = 11;
constexpr std::uint32_t kTypeBuffer = 12;
constexpr std::uint32_t kTypeInteger = 13;
constexpr std::uint32_t kTypeFile = 14;
constexpr std::uint32_t kTypeText = 100;

struct ParamInfo {
    std::uint32_t index = 0;
    std::string name;
    std::uint32_t type = kTypeStandard;
    float defaultValue = 0.0f;
    float low = 0.0f;
    float high = 1.0f;
};

struct PluginInfo {
    std::string key;
    std::string name;
    std::string file;
    std::string id;
    std::uint32_t apiMajor = 0;
    std::uint32_t apiMinor = 0;
    bool effect = false;
    std::vector<ParamInfo> params;
    std::array<int, kMaxMappedParams> mapped = unmappedParams();
    std::string error;
};

bool isMappableType(std::uint32_t type);
std::array<int, kMaxMappedParams> mapParams(const std::vector<ParamInfo>& params);
float toPluginValue(const ParamInfo& param, float unit);
float toUnitValue(const ParamInfo& param, float value);
std::string cleanName(const char* text, size_t limit);
bool isPluginFileName(const std::string& name);

}
