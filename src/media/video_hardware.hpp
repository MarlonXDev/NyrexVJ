#pragma once

#include "media/gpu_adapters.hpp"

#include <array>
#include <string>
#include <vector>

namespace nvj {

enum class ProbeState { Untested, Supported, Unsupported, Failed };

constexpr size_t kProbeCodecCount = 3;
constexpr const char* kGpuAuto = "auto";

struct HardwareProbeCell {
    ProbeState state = ProbeState::Untested;
    std::string detail;
};

struct HardwareProbeRow {
    std::string backend;
    std::string label;
    bool deviceFound = false;
    std::string detail;
    std::array<HardwareProbeCell, kProbeCodecCount> codecs;
};

struct HardwareAttempt {
    std::string backend;
    std::string device;
    std::string card;
};

struct HardwarePlan {
    std::vector<HardwareAttempt> attempts;
    std::string note;
};

struct HardwareProbeReport {
    bool ffmpegAvailable = false;
    std::string problem;
    std::string note;
    std::vector<HardwareProbeRow> rows;
};

const char* probeCodecLabel(size_t index);
std::vector<std::string> hardwareBackendOrder();
std::string hardwareBackendLabel(const std::string& backend);
std::string softwareOnlyCodecLabel(const std::string& codecName);
std::string softwareOnlyReason(const std::string& codecName);
HardwarePlan planHardware(const std::vector<GpuAdapter>& adapters, const std::string& selected, const std::vector<std::string>& order);
HardwarePlan planHardware(const std::string& selected);
std::string hardwareAttemptLabel(const HardwareAttempt& attempt);
HardwareProbeReport probeHardwareDecoding(const std::string& selectedGpu = "auto");
std::vector<std::string> hardwareBackendLibraries(const std::string& backend);
std::string missingHardwareLibrary(const std::string& backend, bool (*canLoad)(const char*) = nullptr);

}
