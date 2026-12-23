#pragma once

#include <cstddef>

namespace nvj {

class AudioSink {
public:
    virtual ~AudioSink() = default;
    virtual void pushStereo(const float* stereo, size_t frames, int sampleRate) = 0;
};

}
