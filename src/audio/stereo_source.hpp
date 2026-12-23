#pragma once

#include <cstddef>

namespace nvj {

class StereoSource {
public:
    virtual ~StereoSource() = default;
    virtual size_t read(float* stereo, size_t frames, int sampleRate) = 0;
};

}
