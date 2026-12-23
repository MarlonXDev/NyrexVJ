#pragma once

#include "core/composition.hpp"

#include <string>
#include <vector>

namespace nvj {

std::string audioBusName(int bus);
std::string audioFxSettingsText(const AudioFxSettings& fx);
bool audioFxSettingsFromText(const std::string& text, AudioFxSettings& fx);
int audioBusFromName(const std::string& name);
int legacyAudioBus(int bus);
std::string compositionToJson(const Composition& comp);
bool compositionFromJson(const std::string& text, Composition& comp, std::string& error, std::vector<std::string>* warnings = nullptr);

const std::vector<Composition>& factoryPresets();
int factoryPresetIndex(const std::string& name);
const std::vector<int>& factoryBank();
Composition defaultComposition();

std::string sanitizePresetName(const std::string& name);
std::string presetsDirectory();
std::vector<std::string> listUserPresets();
std::vector<std::string> listUserPresetsNewestFirst();
bool saveUserPreset(const Composition& comp, const std::string& name, std::string& error);
bool readUserPresetText(const std::string& name, std::string& text, std::string& error);
bool parseUserPreset(const std::string& name, const std::string& text, Composition& comp, std::string& error, std::vector<std::string>* warnings = nullptr);
bool loadUserPreset(const std::string& name, Composition& comp, std::string& error, std::vector<std::string>* warnings = nullptr);
bool deleteUserPreset(const std::string& name);
bool userPresetExists(const std::string& name);
std::vector<std::string> listTrashedPresets();
bool restoreTrashedPreset(const std::string& name, std::string& restored);
bool saveUserPresetText(const std::string& name, const std::string& text, std::string& error);

bool saveSession(const Composition& comp);
bool saveSessionText(const std::string& text);
bool loadSession(Composition& comp);

}
