#pragma once

#include "audio/background_scan.hpp"
#include "audio/clip_audio_output.hpp"

#include <mutex>
#include <string>
#include <vector>

namespace nvj {

struct OutputList {
    std::vector<OutputDevice> devices;
    std::string channelsOf;
    int channels = 0;
};

class OutputScanner {
public:
    OutputScanner();

    void request(const std::string& channelsOf);
    bool take(OutputList& list) { return scan_.take(list); }

private:
    bool look(OutputList& list);

    std::mutex mutex_;
    std::string channelsOf_;
    BackgroundScan<OutputList> scan_;
};

}
