#pragma once

#include <cstddef>

namespace nvj {

class PowerSpectrum {
public:
    static constexpr std::size_t kSamples = 2048;
    static constexpr std::size_t kBins = kSamples / 2 + 1;

    static const float* measure(const float* ring, std::size_t oldest, float gain, std::size_t highestBin);
};

}
