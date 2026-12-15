#pragma once

#include <string>
#include <vector>

namespace nvj {

enum class KeyMode { Press = 0, Toggle, Hold, Value, MouseX, MouseY };
constexpr int kKeyModeCount = 6;
constexpr size_t kMaxKeyBindings = 512;
constexpr size_t kMaxKeyNameBytes = 32;

struct KeyBinding {
    std::string key;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
    std::string target;
    KeyMode mode = KeyMode::Press;
    float value = 1.0f;
    float low = 0.0f;
    float high = 1.0f;
    int page = 0;
    bool operator==(const KeyBinding&) const = default;
};

const char* keyModeName(KeyMode mode);
KeyMode keyModeFromName(const std::string& name);
std::string keyBindingsToJson(const std::vector<KeyBinding>& bindings);
std::vector<KeyBinding> keyBindingsFromJson(const std::string& text);

}
