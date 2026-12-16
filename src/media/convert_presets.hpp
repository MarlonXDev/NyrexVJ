#pragma once

#include <string>
#include <vector>

namespace nvj::convertpreset {

enum class FolderMode { NextToSource = 0, Fixed = 1, PresetSubfolder = 2 };

struct Preset {
    std::string name;
    int size = 0;
    int width = 1920;
    int height = 1080;
    int fit = 0;
    int format = 0;
    float trimIn = 0.0f;
    float trimOut = 0.0f;
    FolderMode folderMode = FolderMode::NextToSource;
    std::string folder;
    std::string pattern = "{name}_hap";
    float sequenceFps = 25.0f;
    bool operator==(const Preset&) const = default;
};

std::string presetsToJson(const std::vector<Preset>& presets);
std::vector<Preset> presetsFromJson(const std::string& text);

std::string outputName(const std::string& pattern, const std::string& sourceStem, const std::string& presetName, int width, int height);
std::string targetPath(const Preset& preset, const std::string& source);

struct Sequence {
    std::string pattern;
    int first = 0;
    int count = 0;
    std::string name;
};

bool findImageSequence(const std::vector<std::string>& fileNames, Sequence& out);

}
