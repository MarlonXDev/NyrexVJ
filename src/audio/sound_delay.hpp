#pragma once

#include <cstddef>
#include <vector>

namespace nvj {

class SoundDelay {
public:
    static constexpr double kMaxSeconds = 30.0;

    void configure(int sampleRate, double seconds);
    void reset();
    void process(std::vector<float>& stereo);

    bool active() const { return length_ > 0; }
    double seconds() const;
    size_t memoryBytes() const { return ring_.capacity() * sizeof(float); }

private:
    int sampleRate_ = 48000;
    size_t length_ = 0;
    size_t at_ = 0;
    std::vector<float> ring_;
};

}
