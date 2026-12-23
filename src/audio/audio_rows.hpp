#pragma once

#include "audio/audio_features.hpp"

namespace nvj {

float spectrumColumn(const AudioFeatures& audio, int column, int columns);
float waveColumn(const AudioFeatures& audio, int column, int columns);

}
