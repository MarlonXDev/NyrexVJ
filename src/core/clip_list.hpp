#pragma once

#include "core/composition.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace nvj::cliplist {

constexpr const char* kFormat = "nyrexvj-cliplist";
constexpr int kVersion = 1;
constexpr const char* kExtension = ".nyxlist";
constexpr const char* kFolder = "cliplists";
constexpr int kMaxItems = 16;
constexpr float kMaxItemBeats = 1024.0f;

enum class Mode { Sequence, Stack };

struct Item {
    std::string clip;
    float beats = 16.0f;
    float opacity = 1.0f;
    int blend = BlendNormal;
    bool operator==(const Item&) const = default;
};

struct Doc {
    Mode mode = Mode::Sequence;
    std::vector<Item> items;
    bool operator==(const Doc&) const = default;
};

struct Pick {
    int item = -1;
    double localBeats = 0.0;
    double itemBeats = 0.0;
};

std::string toJson(const Doc& doc);
bool fromJson(const std::string& text, Doc& doc, std::string& error);
std::string directory();
std::filesystem::path pathOf(const std::string& name);
std::vector<std::string> list(Mode mode);
bool save(const std::string& name, const Doc& doc, std::string& error);
bool load(const std::string& name, Doc& doc, std::string& error);
bool remove(const std::string& name);
Pick pickSequence(const std::vector<double>& lengths, double elapsedBeats);
std::string clipName(Mode mode, const std::string& stem);

}
