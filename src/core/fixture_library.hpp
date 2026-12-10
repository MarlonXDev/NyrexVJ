#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace nvj {

constexpr int kPersonalityMaxChannels = 16;
constexpr size_t kPersonalityMaxNameLength = 48;
constexpr size_t kPersonalityMaxPerMap = 32;
constexpr size_t kLibraryMaxPersonalities = 128;
constexpr size_t kLibraryMaxFileBytes = 256u * 1024u;
constexpr int kLibraryVersion = 1;
constexpr const char* kLibraryFormat = "nyrexvj-fixtures";

enum class ChannelRole { Red = 0, Green, Blue, White, Intensity, Fixed, Off, Cyan, Magenta, Yellow, Amber, Luminance };

constexpr int kChannelRoleCount = 12;
constexpr float kMinFixtureGamma = 0.2f;
constexpr float kMaxFixtureGamma = 4.0f;

bool roleCarriesPicture(ChannelRole role);

struct PersonalityChannel {
    ChannelRole role = ChannelRole::Red;
    int value = 0;
    bool operator==(const PersonalityChannel&) const = default;
};

struct Personality {
    std::string name;
    std::vector<PersonalityChannel> channels;
    float gamma = 1.0f;
    bool operator==(const Personality&) const = default;
};

struct PersonalityShape {
    int colour = 0;
    bool white = false;
    bool intensity = false;
};

const char* channelRoleName(ChannelRole role);
bool channelRoleFromName(const std::string& name, ChannelRole& role);
bool personalityNameValid(const std::string& name);
void normalizePersonality(Personality& personality);
bool personalityValid(const Personality& personality, std::string& why);
PersonalityShape personalityShape(const Personality& personality);

const std::vector<Personality>& builtinPersonalities();
const Personality* findBuiltinPersonality(const std::string& name);
bool isBuiltinPersonalityName(const std::string& name);
std::string uniquePersonalityName(const std::vector<Personality>& existing, const std::string& wanted);

nlohmann::json personalityToJson(const Personality& personality);
bool personalityFromJson(const nlohmann::json& item, Personality& personality);

std::string libraryToJson(const std::vector<Personality>& personalities);
bool libraryFromJson(const std::string& text, std::vector<Personality>& personalities, int& skipped, std::string& error);

std::filesystem::path fixtureLibraryPath();
bool loadFixtureLibrary(std::vector<Personality>& personalities, int& skipped, bool& damaged);
bool saveFixtureLibrary(const std::vector<Personality>& personalities);

}
