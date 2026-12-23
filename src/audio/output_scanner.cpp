#include "audio/output_scanner.hpp"

namespace nvj {

OutputScanner::OutputScanner() : scan_([this](OutputList& list) { return look(list); }) {}

void OutputScanner::request(const std::string& channelsOf) {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        channelsOf_ = channelsOf;
    }
    scan_.request();
}

bool OutputScanner::look(OutputList& list) {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        list.channelsOf = channelsOf_;
    }
    list.devices = listAudioOutputs();
    list.channels = audioOutputChannelCount(list.channelsOf);
    return true;
}

}
