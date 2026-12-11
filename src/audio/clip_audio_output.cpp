#include "audio/clip_audio_output.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

namespace nvj {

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
        thread_ = std::thread([this]() { run(); });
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
