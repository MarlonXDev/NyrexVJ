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
    status.headline = "No SDI output in this version";
    status.outputAvailable = false;
    if (!probe.ffmpegLoaded) {
        status.detail = "FFmpeg not found";
    } else if (probe.decklinkFormat) {
        status.detail = "This FFmpeg contains DeckLink support, but NyrexVJ has no SDI path and has not been tested with a DeckLink card.";
    } else {
        status.detail = "This FFmpeg has no DeckLink support. NyrexVJ does not include the Blackmagic SDK.";
    }
    return status;
}

}
