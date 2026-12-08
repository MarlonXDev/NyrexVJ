#pragma once

#include <cstdint>
#include <string>

namespace NyrexCore {

constexpr std::int32_t kContractVersion = 1;
constexpr int kFirstPongMajor = 0;
constexpr int kFirstPongMinor = 58;
constexpr int kFirstPongPatch = 0;

struct HostVersion {
    bool valid = false;
    int major = 0;
    int minor = 0;
    int patch = 0;
};

HostVersion parseHostVersion(const std::string& text);
bool hostAnswersPing(const std::string& version);

enum class Availability : std::uint8_t { Available, DedicatedServer, NoSocketSubsystem };

Availability decideAvailability(bool dedicatedServer, bool runOnDedicatedServer, bool haveSocketSubsystem);
const char* availabilityText(Availability availability);

}
