#pragma once

#include "core/stage.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr int kStageProfileMax = 32;
constexpr size_t kStageProfileNameMax = 48;
constexpr size_t kStageProfileNoteMax = 160;
constexpr size_t kStageProfilesFileMax = 2u * 1024u * 1024u;
constexpr size_t kStageProfileOneMax = 256u * 1024u;
constexpr int kStageSectors = kVrslColumns;
constexpr int kArtPollSize = 14;
constexpr int kArtPollReplyMin = 207;
constexpr int kArtNetPort = 6454;
constexpr int kVrchatDefaultInPort = 9000;
constexpr int kVrchatDefaultOutPort = 9001;
constexpr const char* kStageProfileFormat = "nyrexvj-stage-profile";
constexpr const char* kStageProfilesFormat = "nyrexvj-stage-profiles";
constexpr int kStageProfileVersion = 1;

enum class StageLevel { Info = 0, Warning = 1, Problem = 2 };

struct ToolIssue {
    StageLevel level = StageLevel::Info;
    std::string text;
    std::string detail;
    int lane = -1;
};

struct StageMapRow {
    int lane = 0;
    std::string name;
    int universe = 1;
    int channel = 1;
    bool fine = false;
    int artnetUniverse = 0;
    int cell = -1;
    int column = -1;
    int row = -1;
    int fineCell = -1;
};

struct StageMapReport {
    std::vector<StageMapRow> rows;
    std::vector<ToolIssue> issues;
    std::vector<int> owner;
    int usedChannels = 0;
    int usedUniverses = 0;
    int usedCells = 0;
    bool padUniverses = false;

    int laneAtChannel(int universe, int channel) const;
};

StageMapReport buildStageMapReport(const DmxConfig& dmx);

struct StageCheckInput {
    const DmxConfig* dmx = nullptr;
    const VrchatConfig* vrchat = nullptr;
    const StageMapReport* map = nullptr;
    bool testRunning = false;
    int outputWidth = 1920;
    std::vector<std::string> pixelConflicts;
};

std::vector<ToolIssue> buildStageChecks(const StageCheckInput& input);

bool isLoopbackHost(const std::string& host);
bool isBroadcastHost(const std::string& host);

struct StageParamRow {
    std::string name;
    std::string address;
    std::string sent;
    VrchatType type = VrchatType::Float;
    float value = 0.0f;
};

std::vector<StageParamRow> previewVrchatParams(const VrchatConfig& config, const SourceFunction& source);

void fillDmxSingle(DmxUniverses& out, int universe, int channel, int value);
void fillDmxSector(DmxUniverses& out, int sector, bool padUniverses, int value);
void fillDmxCorners(DmxUniverses& out, bool padUniverses, int value);
std::array<int, 4> stripCornerCells();
int stripSectorChannels(int sector, bool padUniverses, int& firstUniverse, int& firstChannel, int& lastUniverse, int& lastChannel);

struct StageProfile {
    std::string name;
    std::string note;
    bool targets = false;
    DmxConfig dmx;
    VrchatConfig vrchat;

    bool operator==(const StageProfile& other) const = default;
};

struct StageProfileSet {
    std::vector<StageProfile> profiles;

    int find(const std::string& name) const;
    bool operator==(const StageProfileSet& other) const = default;
};

struct StageApplyReport {
    int lanesBefore = 0;
    int lanesAfter = 0;
    int paramsBefore = 0;
    int paramsAfter = 0;
    bool layoutChanged = false;
    bool targetsApplied = false;
    bool artnetSwitchedOff = false;
    bool vrchatSwitchedOff = false;
};

std::string cleanStageProfileName(const std::string& name);
std::string uniqueStageProfileName(const StageProfileSet& set, const std::string& base);
StageProfile captureStageProfile(const std::string& name, const std::string& note, const DmxConfig& dmx, const VrchatConfig& vrchat, bool targets);
void normalizeStageProfile(StageProfile& profile);
bool addStageProfile(StageProfileSet& set, const StageProfile& profile, bool replace);
bool removeStageProfile(StageProfileSet& set, const std::string& name);
bool renameStageProfile(StageProfileSet& set, const std::string& from, const std::string& to);
StageApplyReport applyStageProfile(const StageProfile& profile, DmxConfig& dmx, VrchatConfig& vrchat);

nlohmann::json stageProfileToJson(const StageProfile& profile);
bool stageProfileFromJson(const nlohmann::json& doc, StageProfile& profile);
std::string stageProfilesToJson(const StageProfileSet& set);
bool stageProfilesFromJson(const std::string& text, StageProfileSet& set);
std::string stageProfileExport(const StageProfile& profile);
bool stageProfileImport(const std::string& text, StageProfile& profile);

std::vector<std::uint8_t> artPollPacket();

struct ArtNodeInfo {
    std::string ip;
    int port = kArtNetPort;
    std::string shortName;
    std::string longName;
    std::string report;
    int net = 0;
    int sub = 0;
    int numPorts = 0;
    std::vector<int> outputs;
    std::vector<int> inputs;
    int status1 = 0;
};

bool parseArtPollReply(const unsigned char* data, size_t size, ArtNodeInfo& node);

}
