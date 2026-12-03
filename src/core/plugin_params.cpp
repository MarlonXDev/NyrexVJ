#include "core/plugin_params.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace nvj {

namespace {

bool printableText(const std::string& text, size_t maxLength, bool allowEmpty) {
    if ((text.empty() && !allowEmpty) || text.size() > maxLength) {
        return false;
    }
    for (unsigned char c : text) {
        if (c < 0x20 || c == 0x7f) {
            return false;
        }
    }
    return true;
}

bool validId(const std::string& id) {
    if (id.empty() || id.size() > kPluginMaxParamId) {
        return false;
    }
    for (size_t i = 0; i < id.size(); ++i) {
        const char c = id[i];
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        const bool joiner = c == '-' || c == '_' || c == '.';
        if (!alnum && !(joiner && i > 0)) {
            return false;
        }
    }
    return true;
}

std::string cleanString(const std::string& text) {
    std::string out;
    for (unsigned char c : text) {
        if (out.size() >= kPluginMaxStringValue) {
            break;
        }
        out.push_back(c < 0x20 || c == 0x7f ? ' ' : static_cast<char>(c));
    }
    return out;
}

}

bool validPluginParamType(uint32_t value) {
    return value >= static_cast<uint32_t>(PluginParamType::Float) && value <= static_cast<uint32_t>(PluginParamType::String);
}

const char* pluginParamTypeName(PluginParamType type) {
    switch (type) {
    case PluginParamType::Float:
        return "float";
    case PluginParamType::Integer:
        return "integer";
    case PluginParamType::Boolean:
        return "boolean";
    case PluginParamType::Enum:
        return "enum";
    case PluginParamType::String:
        return "string";
    }
    return "unknown";
}

bool validateParamDesc(const PluginParamDesc& desc, std::string& error) {
    if (!validId(desc.id)) {
        error = "a parameter has an invalid id";
        return false;
    }
    const std::string label = "parameter " + desc.id;
    if (!printableText(desc.name, kPluginMaxParamName, false)) {
        error = label + " has an invalid name";
        return false;
    }
    if (!validPluginParamType(static_cast<uint32_t>(desc.type))) {
        error = label + " has an unknown type";
        return false;
    }
    if (!printableText(desc.unit, kPluginMaxParamUnit, true) || !printableText(desc.description, kPluginMaxParamDescription, true)) {
        error = label + " has an invalid unit or description";
        return false;
    }
    switch (desc.type) {
    case PluginParamType::Float:
    case PluginParamType::Integer:
        if (!std::isfinite(desc.minimum) || !std::isfinite(desc.maximum) || !std::isfinite(desc.defaultNumber) || desc.minimum >= desc.maximum) {
            error = label + " has an invalid range";
            return false;
        }
        if (desc.defaultNumber < desc.minimum || desc.defaultNumber > desc.maximum) {
            error = label + " has a default outside of its range";
            return false;
        }
        if (desc.type == PluginParamType::Integer && (std::fabs(desc.minimum) > 2147483647.0 || std::fabs(desc.maximum) > 2147483647.0)) {
            error = label + " has an integer range that is too large";
            return false;
        }
        break;
    case PluginParamType::Boolean:
        break;
    case PluginParamType::Enum:
        if (desc.options.empty() || desc.options.size() > kPluginMaxEnumOptions) {
            error = label + " needs 1 to " + std::to_string(kPluginMaxEnumOptions) + " options";
            return false;
        }
        for (const std::string& option : desc.options) {
            if (!printableText(option, kPluginMaxOptionName, false)) {
                error = label + " has an invalid option name";
                return false;
            }
        }
        if (!std::isfinite(desc.defaultNumber) || desc.defaultNumber < 0.0 || desc.defaultNumber > static_cast<double>(desc.options.size() - 1)) {
            error = label + " has a default outside of its options";
            return false;
        }
        break;
    case PluginParamType::String:
        if (!printableText(desc.defaultText, kPluginMaxStringValue, true)) {
            error = label + " has an invalid default text";
            return false;
        }
        break;
    }
    return true;
}

PluginValue defaultParamValue(const PluginParamDesc& desc) {
    PluginValue value;
    if (desc.type == PluginParamType::String) {
        value.text = cleanString(desc.defaultText);
        return value;
    }
    return normalizeParamValue(desc, PluginValue{desc.defaultNumber, std::string()});
}

PluginValue normalizeParamValue(const PluginParamDesc& desc, const PluginValue& value) {
    PluginValue out;
    switch (desc.type) {
    case PluginParamType::Float: {
        const double number = std::isfinite(value.number) ? value.number : desc.defaultNumber;
        out.number = std::clamp(number, desc.minimum, desc.maximum);
        break;
    }
    case PluginParamType::Integer: {
        const double number = std::isfinite(value.number) ? value.number : desc.defaultNumber;
        out.number = std::clamp(std::round(number), std::ceil(desc.minimum), std::floor(desc.maximum));
        break;
    }
    case PluginParamType::Boolean:
        out.number = std::isfinite(value.number) && value.number >= 0.5 ? 1.0 : 0.0;
        break;
    case PluginParamType::Enum: {
        const double top = static_cast<double>(desc.options.empty() ? 0 : desc.options.size() - 1);
        const double number = std::isfinite(value.number) ? value.number : desc.defaultNumber;
        out.number = std::clamp(std::round(number), 0.0, top);
        break;
    }
    case PluginParamType::String:
        out.text = cleanString(value.text);
        break;
    }
    return out;
}

std::string formatParamValue(const PluginParamDesc& desc, const PluginValue& value) {
    char buffer[64];
    switch (desc.type) {
    case PluginParamType::Float:
        std::snprintf(buffer, sizeof(buffer), "%.2f", value.number);
        return std::string(buffer) + (desc.unit.empty() ? std::string() : " " + desc.unit);
    case PluginParamType::Integer:
        std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(value.number));
        return std::string(buffer) + (desc.unit.empty() ? std::string() : " " + desc.unit);
    case PluginParamType::Boolean:
        return value.number >= 0.5 ? "on" : "off";
    case PluginParamType::Enum: {
        const size_t index = static_cast<size_t>(std::clamp(value.number, 0.0, 1000.0));
        return index < desc.options.size() ? desc.options[index] : std::string();
    }
    case PluginParamType::String:
        return value.text;
    }
    return std::string();
}

PluginParamDesc legacyParamDesc(int index, const std::string& name) {
    PluginParamDesc desc;
    desc.id = "p" + std::to_string(index + 1);
    desc.name = name.empty() ? "Parameter " + std::to_string(index + 1) : name;
    desc.type = PluginParamType::Float;
    desc.minimum = 0.0;
    desc.maximum = 1.0;
    desc.defaultNumber = 0.5;
    return desc;
}

bool paramFitsEffectSlot(const PluginParamDesc& desc) {
    return desc.type == PluginParamType::Float || desc.type == PluginParamType::Integer || desc.type == PluginParamType::Boolean;
}

std::vector<int> effectSlotParams(const std::vector<PluginParamDesc>& params) {
    std::vector<int> map(kPluginEffectSlotParams, -1);
    size_t next = 0;
    for (size_t i = 0; i < params.size() && next < kPluginEffectSlotParams; ++i) {
        if (paramFitsEffectSlot(params[i])) {
            map[next++] = static_cast<int>(i);
        }
    }
    return map;
}

PluginValue valueFromEffectSlot(const PluginParamDesc& desc, float slot) {
    const double position = std::isfinite(slot) ? std::clamp(static_cast<double>(slot), 0.0, 1.0) : 0.0;
    PluginValue value;
    if (desc.type == PluginParamType::Boolean) {
        value.number = position >= 0.5 ? 1.0 : 0.0;
        return value;
    }
    value.number = desc.minimum + position * (desc.maximum - desc.minimum);
    return normalizeParamValue(desc, value);
}

float effectSlotFromValue(const PluginParamDesc& desc, double number) {
    if (desc.type == PluginParamType::Boolean) {
        return number >= 0.5 ? 1.0f : 0.0f;
    }
    const double span = desc.maximum - desc.minimum;
    if (!std::isfinite(number) || !(span > 0.0)) {
        return 0.5f;
    }
    return static_cast<float>(std::clamp((number - desc.minimum) / span, 0.0, 1.0));
}

}
