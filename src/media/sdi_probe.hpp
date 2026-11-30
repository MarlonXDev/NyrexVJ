#pragma once

#include <string>

namespace nvj {

struct SdiProbe {
    bool ffmpegLoaded = false;
    bool decklinkFormat = false;
    std::string problem;
};

SdiProbe probeSdi();

}
