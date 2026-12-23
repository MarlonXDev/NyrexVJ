#include "audio/clip_audio_output.hpp"

#include "core/guarded.hpp"
#include "audio/audio_routing.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

namespace nvj {

void AudioOutput::setChannelLayout(int channels, int first) {
    channels_ = std::clamp(channels, 2, kMaxOutputChannels);
    first_ = std::clamp(first, 0, channels_ - 1);
    stereo_.assign(ClipAudioMixer::kMaxBlock * 2, 0.0f);
}

void AudioOutput::setDeviceRate(int rate) {
    deviceRate_ = rate == 44100 ? 44100 : kClipAudioRate;
    source_.assign(ClipAudioMixer::kMaxBlock * 2, 0.0f);
    sourcePos_ = 0;
    sourceCount_ = 0;
    phase_ = 1.0;
    previous_[0] = previous_[1] = current_[0] = current_[1] = 0.0f;
}

void AudioOutput::renderStereo(ClipAudioMixer& mixer, float* out, size_t frames) {
    if (deviceRate_ == kClipAudioRate || source_.size() < 2) {
        mixer.render(out, frames);
        return;
    }
    const double step = static_cast<double>(kClipAudioRate) / static_cast<double>(deviceRate_);
    for (size_t i = 0; i < frames; ++i) {
        while (phase_ >= 1.0) {
            if (sourcePos_ >= sourceCount_) {
                sourceCount_ = ClipAudioMixer::kMaxBlock;
                mixer.render(source_.data(), sourceCount_);
                sourcePos_ = 0;
            }
            previous_[0] = current_[0];
            previous_[1] = current_[1];
            current_[0] = source_[sourcePos_ * 2];
            current_[1] = source_[sourcePos_ * 2 + 1];
            ++sourcePos_;
            phase_ -= 1.0;
        }
        const float t = static_cast<float>(phase_);
        out[i * 2] = previous_[0] + (current_[0] - previous_[0]) * t;
        out[i * 2 + 1] = previous_[1] + (current_[1] - previous_[1]) * t;
        phase_ += step;
    }
}

void AudioOutput::renderLayout(ClipAudioMixer& mixer, float* out, size_t frames) {
    if (channels_ == 2 && first_ == 0) {
        renderStereo(mixer, out, frames);
        return;
    }
    if (stereo_.size() < ClipAudioMixer::kMaxBlock * 2) {
        std::fill(out, out + frames * static_cast<size_t>(channels_), 0.0f);
        return;
    }
    size_t done = 0;
    while (done < frames) {
        const size_t chunk = std::min(frames - done, ClipAudioMixer::kMaxBlock);
        renderStereo(mixer, stereo_.data(), chunk);
        expandStereo(stereo_.data(), out + done * static_cast<size_t>(channels_), chunk, channels_, first_);
        done += chunk;
    }
}

namespace {

class SimulatedOutput final : public AudioOutput {
public:
    SimulatedOutput(double skew, double latency) : skew_(skew), latency_(latency) {}
    ~SimulatedOutput() override { stop(); }

    bool start(ClipAudioMixer& mixer, const std::string&, std::string&) override {
        stop();
        mixer_ = &mixer;
        stopFlag_.store(false);
        running_.store(true);
        thread_ = std::thread(guarded("Clip sound output", [this]() { run(); }));
        return true;
    }

    void stop() override {
        stopFlag_.store(true);
        if (thread_.joinable()) {
            thread_.join();
        }
        running_.store(false);
    }

    bool running() const override { return running_.load(); }
    double latencySeconds() const override { return latency_; }
    std::string description() const override { return "Simulated output (no sound device)"; }

private:
    void run() {
        constexpr size_t block = 480;
        std::vector<float> buffer(block * 2);
        const double perBlock = static_cast<double>(block) / static_cast<double>(kClipAudioRate) / (1.0 + skew_);
        auto next = std::chrono::steady_clock::now();
        while (!stopFlag_.load()) {
            mixer_->render(buffer.data(), block);
            next += std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(perBlock));
            std::this_thread::sleep_until(next);
        }
    }

    ClipAudioMixer* mixer_ = nullptr;
    double skew_ = 0.0;
    double latency_ = 0.04;
    std::thread thread_;
    std::atomic<bool> stopFlag_{false};
    std::atomic<bool> running_{false};
};

}

namespace {

std::atomic<int>& bufferMs() {
    static std::atomic<int> value{0};
    return value;
}

}

std::atomic<int>& deviceRateSetting() {
    static std::atomic<int> value{kClipAudioRate};
    return value;
}

void setClipAudioDeviceRate(int rate) {
    deviceRateSetting().store(rate == 44100 ? 44100 : kClipAudioRate);
}

int clipAudioDeviceRate() {
    return deviceRateSetting().load();
}

void setClipAudioBufferMs(int milliseconds) {
    bufferMs().store(std::clamp(milliseconds, 0, 200));
}

int clipAudioBufferMs() {
    return bufferMs().load();
}

std::unique_ptr<AudioOutput> createSimulatedOutput(double clockSkew, double latencySeconds) {
    return std::make_unique<SimulatedOutput>(clockSkew, latencySeconds);
}

bool outputFeedsInput(const std::string& outputId, const std::string& inputId, bool inputIsLoopback) {
    if (!inputIsLoopback || inputId.empty() || outputId == "simulated") {
        return false;
    }
    if (outputId.empty() || outputId == "@DEFAULT_SINK@") {
        return true;
    }
    return inputId == outputId + ".monitor" || inputId == "out:" + outputId;
}

}
