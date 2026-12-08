#include "NyrexContract.h"

#include <cstddef>

namespace NyrexCore {

namespace {

bool readNumber(const std::string& text, std::size_t& at, int& value) {
    const std::size_t start = at;
    long long number = 0;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
        number = number * 10 + (text[at] - '0');
        if (number > 1000000) {
            return false;
        }
        ++at;
    }
    value = static_cast<int>(number);
    return at > start;
}

}

HostVersion parseHostVersion(const std::string& text) {
    HostVersion out;
    std::size_t at = 0;
    if (!readNumber(text, at, out.major) || at >= text.size() || text[at] != '.') {
        return HostVersion{};
    }
    ++at;
    if (!readNumber(text, at, out.minor)) {
        return HostVersion{};
    }
    if (at < text.size() && text[at] == '.') {
        ++at;
        if (!readNumber(text, at, out.patch)) {
            return HostVersion{};
        }
    }
    if (at < text.size() && text[at] != '-' && text[at] != '+' && text[at] != ' ') {
        return HostVersion{};
    }
    out.valid = true;
    return out;
}

bool hostAnswersPing(const std::string& version) {
    const HostVersion host = parseHostVersion(version);
    if (!host.valid) {
        return true;
    }
    if (host.major != kFirstPongMajor) {
        return host.major > kFirstPongMajor;
    }
    if (host.minor != kFirstPongMinor) {
        return host.minor > kFirstPongMinor;
    }
    return host.patch >= kFirstPongPatch;
}

Availability decideAvailability(bool dedicatedServer, bool runOnDedicatedServer, bool haveSocketSubsystem) {
    if (dedicatedServer && !runOnDedicatedServer) {
        return Availability::DedicatedServer;
    }
    if (!haveSocketSubsystem) {
        return Availability::NoSocketSubsystem;
    }
    return Availability::Available;
}

const char* availabilityText(Availability availability) {
    switch (availability) {
    case Availability::DedicatedServer:
        return "Not available: this is a dedicated server, where the plugin does not listen unless Run On Dedicated Server is on.";
    case Availability::NoSocketSubsystem:
        return "Not available: this platform has no socket subsystem, so the plugin cannot open a UDP port.";
    default:
        return "Available.";
    }
}

}
