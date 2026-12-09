#pragma once

#include "audio/clip_audio_mixer.hpp"
#include "core/composition.hpp"

#include <string>

namespace nvj {

void syncAudioPlugins(const Composition& comp, ClipAudioMixer& mixer, bool running);
const std::string& audioPluginError(int bus);
std::string& audioPluginMessage();

}
