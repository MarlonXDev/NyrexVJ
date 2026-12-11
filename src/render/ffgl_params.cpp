#include "render/ffgl_params.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace nvj::ffgl {

bool isMappableType(std::uint32_t type) {
    return type != kTypeEvent && type != kTypeBuffer && type != kTypeFile && type != kTypeText;
}

std::array<int, kMaxMappedParams> mapParams(const std::vector<ParamInfo>& params) {
    std::array<int, kMaxMappedParams> map = unmappedParams();
    size_t next = 0;
    for (size_t i = 0; i < params.size() && next < map.size(); ++i) {
        if (isMappableType(params[i].type)) {
            map[next++] = static_cast<int>(i);
        }
    }
    return map;
}

float toPluginValue(const ParamInfo& param, float unit) {
    const float t = std::clamp(std::isfinite(unit) ? unit : 0.0f, 0.0f, 1.0f);
    if (param.type == kTypeBoolean) {
        return t >= 0.5f ? 1.0f : 0.0f;
    }
    if (param.type == kTypeOption || param.type == kTypeInteger) {
        const float value = param.low + (param.high - param.low) * t;
        return std::round(value);
    }
    return param.low + (param.high - param.low) * t;
}

float toUnitValue(const ParamInfo& param, float value) {
    if (!std::isfinite(value)) {
        return 0.0f;
    }
    const float span = param.high - param.low;
    if (std::fabs(span) < 1e-9f) {
        return 0.0f;
    }
    return std::clamp((value - param.low) / span, 0.0f, 1.0f);
}

std::string cleanName(const char* text, size_t limit) {
    if (text == nullptr) {
        return std::string();
    }
    std::string out;
    for (size_t i = 0; i < limit && text[i] != '\0'; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        out.push_back(c >= 32 && c < 127 ? static_cast<char>(c) : ' ');
    }
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    while (!out.empty() && out.front() == ' ') {
        out.erase(out.begin());
    }
    return out;
}

bool isPluginFileName(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
#if defined(_WIN32)
    return lower.size() > 4 && lower.compare(lower.size() - 4, 4, ".dll") == 0;
#elif defined(__APPLE__)
    return lower.size() > 6 && lower.compare(lower.size() - 6, 6, ".dylib") == 0;
#else
    return lower.size() > 3 && lower.compare(lower.size() - 3, 3, ".so") == 0;
#endif
}

}
