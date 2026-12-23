#pragma once

#include <cstddef>
#include <vector>

namespace nvj {

enum class AudioChannel { Mix = 0, Left, Right };

constexpr int kAudioChannelCount = 3;

const char* audioChannelName(AudioChannel channel);
AudioChannel audioChannelFromName(const char* name);

void appendChannel(const float* interleaved, size_t frames, int channels, AudioChannel mode, std::vector<float>& out);
void appendStereo(const float* interleaved, size_t frames, int channels, bool speakers, std::vector<float>& stereo);
void monoToStereo(const float* mono, size_t frames, std::vector<float>& stereo);
void stereoToMono(const float* stereo, size_t frames, AudioChannel mode, std::vector<float>& mono);

}
