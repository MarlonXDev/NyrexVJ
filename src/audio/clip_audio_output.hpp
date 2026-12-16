#pragma once

#include "audio/clip_audio_mixer.hpp"

#include <memory>
#include <string>
#include <vector>

namespace nvj {

struct OutputDevice {
    std::string id;
    std::string name;
};

class AudioOutput {
public:
    virtual ~AudioOutput() = default;
    virtual bool start(ClipAudioMixer& mixer, const std::string& deviceId, std::string& error) = 0;
    virtual void stop() = 0;
    virtual bool running() const = 0;
    virtual double latencySeconds() const = 0;
    virtual unsigned long long deviceFaults() const { return 0; }
    virtual std::string description() const = 0;
    void setChannelLayout(int channels, int first);
    int outputChannels() const { return channels_; }
    int firstChannel() const { return first_; }

protected:
    void renderLayout(ClipAudioMixer& mixer, float* out, size_t frames);

private:
    int channels_ = 2;
    int first_ = 0;
    std::vector<float> stereo_;
};

std::vector<OutputDevice> listAudioOutputs();
int audioOutputChannelCount(const std::string& deviceId);
void setClipAudioBufferMs(int milliseconds);
int clipAudioBufferMs();
std::unique_ptr<AudioOutput> createAudioOutput();
std::unique_ptr<AudioOutput> createSimulatedOutput(double clockSkew = 0.0, double latencySeconds = 0.04);

bool outputFeedsInput(const std::string& outputId, const std::string& inputId, bool inputIsLoopback);

}
