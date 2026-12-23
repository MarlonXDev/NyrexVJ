#pragma once

#include <cstddef>

namespace nvj {

class GapFiller {
public:
    void reset();
    size_t advance(double dt, size_t arrivedFrames, int sampleRate);
    bool filling() const { return filling_; }

private:
    double quiet_ = 0.0;
    double longest_ = 0.0;
    double carry_ = 0.0;
    bool filling_ = false;
};

}
