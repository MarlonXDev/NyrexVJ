#pragma once

#include <string>

namespace nvj {

struct SdiProbe {
    bool ffmpegLoaded = false;
    bool decklinkFormat = false;
    std::string problem;
};

struct SdiStatus {
    const char* headline = "";
    const char* detail = "";
    bool outputAvailable = false;
};

SdiProbe probeSdi();

inline SdiStatus describeSdi(const SdiProbe& probe) {
    SdiStatus status;
    status.outputAvailable = false;
    if (!probe.ffmpegLoaded) {
        status.headline = "No SDI output: FFmpeg not found";
        status.detail = "FFmpeg not found";
    } else if (probe.decklinkFormat) {
        status.headline = "SDI output through DeckLink can be started";
        status.detail = "This FFmpeg contains DeckLink support and NyrexVJ sends the picture through it. It has not been tested with a DeckLink card, and the sound is not sent over SDI.";
        status.outputAvailable = true;
    } else {
        status.headline = "No SDI output with this FFmpeg";
        status.detail = "This FFmpeg has no DeckLink support. NyrexVJ does not include the Blackmagic SDK.";
    }
    return status;
}

}
