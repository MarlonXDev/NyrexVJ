#include "audio/clip_audio_output.hpp"

namespace nvj {

std::vector<OutputDevice> listAudioOutputs() {
    return {};
}

std::unique_ptr<AudioOutput> createAudioOutput() {
    return nullptr;
}

}
