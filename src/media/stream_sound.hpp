#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nvj {

class StereoSource {
public:
    virtual ~StereoSource() = default;
    virtual size_t read(float* stereo, size_t frames, int sampleRate) = 0;
};

class ToneSource final : public StereoSource {
public:
    explicit ToneSource(double leftHertz = 440.0, double rightHertz = 660.0, float level = 0.2f);
    size_t read(float* stereo, size_t frames, int sampleRate) override;

private:
    double leftHertz_;
    double rightHertz_;
    float level_;
    double leftPhase_ = 0.0;
    double rightPhase_ = 0.0;
};

struct StereoPeaks {
    float left = 0.0f;
    float right = 0.0f;
};

class SoundPump {
public:
    static constexpr double kMaxCatchUpSeconds = 1.0;

    void reset();
    const std::vector<float>& pull(StereoSource* source, double wallSeconds, int sampleRate);
    StereoPeaks takePeaks();
    std::uint64_t silentFrames() const { return silent_; }

private:
    std::vector<float> buffer_;
    bool started_ = false;
    std::int64_t given_ = 0;
    std::uint64_t silent_ = 0;
    StereoPeaks peaks_;
};

}
