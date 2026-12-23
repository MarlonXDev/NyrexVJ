#pragma once

#include "core/stream_output.hpp"

#include <cstdint>
#include <string>

namespace nvj {

enum class LinkState { Off, Connecting, Waiting, Connected, Retrying, Refused };

struct StreamTargetStatus {
    int slot = 0;
    streamout::Role role = streamout::Role::SrtCaller;
    std::string name;
    std::string display;
    LinkState link = LinkState::Off;
    std::string lastError;
    bool ending = false;
    double kilobits = 0.0;
    std::uint64_t bytes = 0;
    std::uint64_t packets = 0;
    std::uint64_t framesDropped = 0;
    std::uint64_t reconnects = 0;
    std::uint64_t connectAttempts = 0;
    std::uint64_t sendTimeouts = 0;
    double connectedSeconds = 0.0;
    double retryInSeconds = 0.0;
    double sendMsAverage = 0.0;
    double sendMsMax = 0.0;
    double queueSeconds = 0.0;
    double queueSecondsMax = 0.0;
};

}
