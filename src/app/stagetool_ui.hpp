#pragma once

#include "control/stage_probe.hpp"
#include "control/stage_profile_store.hpp"
#include "core/stage_toolkit.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

struct StageToolUi {
    bool active = false;
    bool startedTest = false;
    StageProbe probe;
    StageProfileStore profiles;
    bool profilesLoaded = false;
    StageMapReport report;
    DmxConfig reportFor;
    bool reportValid = false;
    std::vector<ToolIssue> checks;
    double checksClock = 0.0;
    double rateClock = 0.0;
    unsigned long long lastArtnet = 0;
    unsigned long long lastVrchat = 0;
    float artnetRate = 0.0f;
    float vrchatRate = 0.0f;
    std::vector<std::uint8_t> gridUsed = std::vector<std::uint8_t>(static_cast<size_t>(kVrslCells) * kVrslColors, 0);
    std::vector<std::uint8_t> gridOther = std::vector<std::uint8_t>(static_cast<size_t>(kVrslCells) * kVrslColors, 0);
    int highlightLane = -1;
    int listenPort = kVrchatDefaultOutPort;
    bool listenRemote = false;
    int listenSeconds = 10;
    bool onlyMine = false;
    char testName[72] = {};
    float testValue = 1.0f;
    std::string oscNote;
    bool oscNoteGood = false;
    std::string artnetNote;
    char discoveryAddress[32] = "255.255.255.255";
    int selected = -1;
    char profileName[64] = {};
    char profileNote[168] = {};
    bool withTargets = false;
    char path[512] = {};
    std::string profileMessage;
    bool profileMessageGood = false;
    int requestTab = -1;
    double drawMicros = 0.0;
    bool confirmDelete = false;
};

}
