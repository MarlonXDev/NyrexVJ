#pragma once

#include "audio/audio_features.hpp"
#include "core/composition.hpp"

namespace nvj {

float lfoCycleBeats(const Lfo& lfo);
float lfoValue(const Lfo& lfo, int index, double beat);
float delayedLfoValue(int source, const Modulators& modulators, double beat, float delay);
float modulationSource(int source, const AudioFeatures& audio, const Modulators& modulators, double beat, int beatsPerBar, double timecode = -1.0, const AudioInputBands* inputs = nullptr);
bool isAudioInputSource(int source);
bool isAudioSource(int source);
int clampBeatsPerBar(int beats);
void setRemoteBandMask(unsigned mask);
bool remoteBandVisible(int band, int current);

}
