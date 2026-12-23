#pragma once

#include "audio/clip_audio_mixer.hpp"
#include "core/composition.hpp"

#include <string>
#include <vector>

namespace nvj {

void syncAudioPlugins(const Composition& comp, ClipAudioMixer& mixer, bool running);
void followAudioPlugins(const std::vector<int>& layers, ClipAudioMixer& mixer);
const std::string& audioPluginError(int bus);
std::string& audioPluginMessage();

}
