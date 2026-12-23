#pragma once

#include "app/settings_pages.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nvj {

struct SettingsEntry {
    int page;
    const char* section;
    const char* label;
    const char* words;
    bool always;
};

struct SettingsHit {
    int page = 0;
    std::string section;
    std::string label;
    int score = 0;
};

const std::vector<SettingsEntry>& settingsIndex();
std::vector<SettingsHit> searchSettings(const std::string& query, size_t limit);

}
