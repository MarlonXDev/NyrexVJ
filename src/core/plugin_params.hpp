#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr size_t kPluginMaxSourcesTyped = 32;
constexpr size_t kPluginMaxSourcesLegacy = 8;
constexpr size_t kPluginMaxParametersTyped = 16;
constexpr size_t kPluginMaxEnumOptions = 8;
constexpr size_t kPluginMaxStringValue = 63;
constexpr size_t kPluginMaxParamId = 32;
constexpr size_t kPluginMaxParamName = 40;
constexpr size_t kPluginMaxOptionName = 24;
constexpr size_t kPluginMaxParamUnit = 8;
constexpr size_t kPluginMaxParamDescription = 80;

enum class PluginParamType : uint32_t { Float = 1, Integer = 2, Boolean = 3, Enum = 4, String = 5 };

struct PluginParamDesc {
    std::string id;
    std::string name;
    PluginParamType type = PluginParamType::Float;
    double minimum = 0.0;
    double maximum = 1.0;
    double defaultNumber = 0.5;
    std::string defaultText;
    std::vector<std::string> options;
    std::string unit;
    std::string description;
};

struct PluginValue {
    double number = 0.0;
    std::string text;

    bool operator==(const PluginValue& other) const { return number == other.number && text == other.text; }
    bool operator!=(const PluginValue& other) const { return !(*this == other); }
};

bool validPluginParamType(uint32_t value);
const char* pluginParamTypeName(PluginParamType type);
bool validateParamDesc(const PluginParamDesc& desc, std::string& error);
PluginValue defaultParamValue(const PluginParamDesc& desc);
PluginValue normalizeParamValue(const PluginParamDesc& desc, const PluginValue& value);
std::string formatParamValue(const PluginParamDesc& desc, const PluginValue& value);
PluginParamDesc legacyParamDesc(int index, const std::string& name);

constexpr size_t kPluginEffectSlotParams = 4;

bool paramFitsEffectSlot(const PluginParamDesc& desc);
std::vector<int> effectSlotParams(const std::vector<PluginParamDesc>& params);
PluginValue valueFromEffectSlot(const PluginParamDesc& desc, float slot);
float effectSlotFromValue(const PluginParamDesc& desc, double number);

}
