#include "audio/clip_audio_output.hpp"

namespace nvj {

std::vector<OutputDevice> listAudioOutputs() {
    return {};
}

int audioOutputChannelCount(const std::string&) {
    return 0;
}

std::unique_ptr<AudioOutput> createAudioOutput() {
    return nullptr;
}

}
