#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace nvj::effectpresets {

constexpr size_t kMaxPresetName = 40;
constexpr size_t kMaxPresetBytes = 64 * 1024;
constexpr size_t kMaxPresets = 200;

std::string folderName(const std::string& effectName);
bool validName(const std::string& name);
std::vector<std::string> list(const std::filesystem::path& root, const std::string& effectName);
bool save(const std::filesystem::path& root, const std::string& effectName, const std::string& presetName, const std::string& text, std::string& error);
bool load(const std::filesystem::path& root, const std::string& effectName, const std::string& presetName, std::string& text);
bool remove(const std::filesystem::path& root, const std::string& effectName, const std::string& presetName);

}
