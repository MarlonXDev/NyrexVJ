#include "audio/audio_rows.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nvj {

namespace {

std::pair<int, int> blockOf(int column, int columns, int samples) {
    const int count = std::clamp(columns, 1, samples);
    const int index = std::clamp(column, 0, count - 1);
    const int first = index * samples / count;
    return {first, std::max((index + 1) * samples / count, first + 1)};
}

}

float spectrumColumn(const AudioFeatures& audio, int column, int columns) {
    const auto [first, last] = blockOf(column, columns, kSpectrumBins);
    float sum = 0.0f;
    for (int i = first; i < last; ++i) {
        sum += audio.spectrum[static_cast<size_t>(i)];
    }
    const float value = sum / static_cast<float>(last - first);
    return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
}

float waveColumn(const AudioFeatures& audio, int column, int columns) {
    if (columns <= 1) {
        return std::isfinite(audio.level) ? std::clamp(audio.level, 0.0f, 1.0f) : 0.0f;
    }
    const auto [first, last] = blockOf(column, columns, kWaveSamples);
    float widest = 0.5f;
    for (int i = first; i < last; ++i) {
        const float sample = audio.wave[static_cast<size_t>(i)];
        if (std::isfinite(sample) && std::fabs(sample - 0.5f) > std::fabs(widest - 0.5f)) {
            widest = sample;
        }
    }
    return std::clamp(widest, 0.0f, 1.0f);
}

}
