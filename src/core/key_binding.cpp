#include "core/key_binding.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

const char* const kNames[kKeyModeCount] = {"press", "toggle", "hold", "value", "mouse-x", "mouse-y"};

float unit(const nlohmann::json& entry, const char* key, float fallback) {
    const auto it = entry.find(key);
    if (it == entry.end() || !it->is_number()) {
        return fallback;
    }
    const float value = it->get<float>();
    return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : fallback;
}

bool flag(const nlohmann::json& entry, const char* key) {
    const auto it = entry.find(key);
    return it != entry.end() && it->is_boolean() && it->get<bool>();
}

}

const char* keyModeName(KeyMode mode) {
    const int index = static_cast<int>(mode);
    return index >= 0 && index < kKeyModeCount ? kNames[index] : kNames[0];
}

KeyMode keyModeFromName(const std::string& name) {
    for (int i = 0; i < kKeyModeCount; ++i) {
        if (name == kNames[i]) {
            return static_cast<KeyMode>(i);
        }
    }
    return KeyMode::Press;
}

std::string keyBindingsToJson(const std::vector<KeyBinding>& bindings) {
    nlohmann::json list = nlohmann::json::array();
    for (const KeyBinding& binding : bindings) {
        nlohmann::json entry;
        entry["key"] = binding.key;
        if (binding.ctrl) {
            entry["ctrl"] = true;
        }
        if (binding.shift) {
            entry["shift"] = true;
        }
        if (binding.alt) {
            entry["alt"] = true;
        }
        entry["target"] = binding.target;
        entry["mode"] = keyModeName(binding.mode);
        entry["value"] = binding.value;
        entry["low"] = binding.low;
        entry["high"] = binding.high;
        if (binding.page > 0) {
            entry["page"] = binding.page;
        }
        list.push_back(entry);
    }
    return list.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::vector<KeyBinding> keyBindingsFromJson(const std::string& text) {
    std::vector<KeyBinding> result;
    const nlohmann::json node = nlohmann::json::parse(text, nullptr, false);
    if (!node.is_array()) {
        return result;
    }
    for (const nlohmann::json& entry : node) {
        if (!entry.is_object() || result.size() >= kMaxKeyBindings) {
            continue;
        }
        const auto key = entry.find("key");
        const auto target = entry.find("target");
        if (key == entry.end() || !key->is_string() || target == entry.end() || !target->is_string()) {
            continue;
        }
        KeyBinding binding;
        binding.key = key->get<std::string>();
        binding.target = target->get<std::string>();
        if (binding.key.empty() || binding.key.size() > kMaxKeyNameBytes || binding.target.empty() || binding.target.size() > 128) {
            continue;
        }
        binding.ctrl = flag(entry, "ctrl");
        binding.shift = flag(entry, "shift");
        binding.alt = flag(entry, "alt");
        const auto mode = entry.find("mode");
        binding.mode = mode != entry.end() && mode->is_string() ? keyModeFromName(mode->get<std::string>()) : KeyMode::Press;
        binding.value = unit(entry, "value", 1.0f);
        binding.low = unit(entry, "low", 0.0f);
        binding.high = unit(entry, "high", 1.0f);
        const auto page = entry.find("page");
        binding.page = page != entry.end() && page->is_number_integer() ? std::clamp(page->get<int>(), 0, 8) : 0;
        result.push_back(binding);
    }
    return result;
}

}
