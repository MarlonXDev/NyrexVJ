#pragma once

#include "core/transform.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace nvj::videotrans {

constexpr const char* kFormat = "nyrexvj-video-transition";
constexpr int kVersion = 1;
constexpr const char* kExtension = ".nyxwipe";
constexpr float kMaxSoftCut = 0.5f;
constexpr double kMinLength = 0.1;
constexpr double kMaxLength = 60.0;
constexpr float kMinSoundDb = -60.0f;
constexpr float kMaxSoundDb = 12.0f;

enum class Kind { Stinger = 0, Matte };
enum class Reveal { Brightness = 0, Picture };

struct Doc {
    Kind kind = Kind::Stinger;
    std::string clip;
    float cut = 0.5f;
    float softCut = 0.0f;
    bool blackIsClear = false;
    Reveal reveal = Reveal::Brightness;
    float edge = 0.08f;
    bool invert = false;
    FitMode fit = FitMode::Fill;
    bool ownLength = true;
    bool sound = false;
    float soundDb = 0.0f;
    bool operator==(const Doc&) const = default;
};

void clampDoc(Doc& doc);
std::string toJson(const Doc& doc);
bool fromJson(const std::string& text, Doc& doc, std::string& error);

double lengthOf(const Doc& doc, double clipSeconds, double wantedSeconds);
double playSpeed(const Doc& doc, double clipSeconds, double wantedSeconds);
float shareOfNew(const Doc& doc, float progress);
float matteShare(const Doc& doc, float brightness, float progress);

bool saveDoc(const std::filesystem::path& folder, const std::string& name, const Doc& doc, std::string& error);

}
