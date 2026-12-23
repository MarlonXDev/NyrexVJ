#pragma once

#include <nlohmann/json.hpp>

#include <algorithm>
#include <string>

namespace nvj::field {

inline std::string text(const nlohmann::json& node, const char* key) {
    const auto found = node.find(key);
    return found != node.end() && found->is_string() ? found->get<std::string>() : std::string();
}

inline bool flag(const nlohmann::json& node, const char* key, bool fallback) {
    const auto found = node.find(key);
    return found != node.end() && found->is_boolean() ? found->get<bool>() : fallback;
}

inline int whole(const nlohmann::json& node, const char* key, int fallback) {
    const auto found = node.find(key);
    return found != node.end() && found->is_number() ? static_cast<int>(std::clamp(found->get<double>(), -1.0e9, 1.0e9)) : fallback;
}

}
