#include "audio/audio_input.hpp"

#include "audio/program_capture_linux.hpp"
#include "audio/pulse_api.hpp"
#include "core/guarded.hpp"
#include "core/log.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

constexpr int kSampleRate = 48000;
constexpr size_t kChunkFrames = 480;
constexpr size_t kMaxBuffered = static_cast<size_t>(kSampleRate) * 2 * 2;
constexpr auto kListTime = std::chrono::milliseconds(2500);
constexpr const char* kDefaultSource = "@DEFAULT_SOURCE@";
constexpr const char* kDefaultMonitor = "@DEFAULT_MONITOR@";

bool endsWith(const std::string& text, const std::string& suffix) {
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

AudioDevice deviceEntry(const std::string& id, const std::string& name, bool loopback) {
    AudioDevice device;
    device.id = id;
    device.name = name;
    device.loopback = loopback;
    device.kind = loopback ? AudioDeviceKind::System : AudioDeviceKind::Input;
    return device;
}

void collectSource(void*, const pulse::SourceInfo* info, int end, void* user) {
    if (end != 0 || info == nullptr || info->name == nullptr) {
        return;
    }
    const std::string id = info->name;
    if (id == kDefaultSource || id == kDefaultMonitor) {
        return;
    }
    const std::string name = info->description != nullptr && *info->description != '\0' ? info->description : info->name;
    static_cast<std::vector<AudioDevice>*>(user)->push_back(deviceEntry(id, name, endsWith(id, ".monitor")));
}

class PulseInput final : public AudioInput {
public:
    ~PulseInput() override { stop(); }

    std::vector<AudioDevice> listDevices() override {
        std::string error;
        if (!api_.load(error)) {
            return {};
        }
        std::vector<AudioDevice> list;
        list.push_back(deviceEntry(kDefaultSource, "Default input", false));
        list.push_back(deviceEntry(kDefaultMonitor, "System audio (default output)", true));
        if (!api_.canList()) {
            return list;
        }
        std::vector<AudioDevice> sources;
        pulse::Session session(api_);
        if (session.open(kListTime) && session.finish(api_.sourceList(session.context(), &collectSource, &sources), kListTime)) {
            list.insert(list.end(), sources.begin(), sources.end());
            if (session.alive()) {
                appendPrograms(listPulsePrograms(api_, session), list);
            }
        }
        session.close();
        return list;
    }

    ProgramSoundSupport programSupport() override {
        std::string error;
        return api_.load(error) && api_.canCapturePrograms() ? ProgramSoundSupport::Available : ProgramSoundSupport::NoServer;
    }

    bool start(const std::string& id, std::string& error) override {
        stop();
        if (!api_.load(error)) {
            return false;
        }
        const ProgramSource source = programSourceFromId(id);
        if (source.valid()) {
            return programs_.start(source, error);
        }
        const pulse::SampleSpec spec{pulse::kSampleFloat32, static_cast<std::uint32_t>(kSampleRate), 2};
        const pulse::BufferAttr attributes{UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, static_cast<std::uint32_t>(kChunkFrames * 2 * sizeof(float))};
        const char* device = (id.empty() || id == kDefaultSource) ? nullptr : id.c_str();
        int code = 0;
        stream_ = api_.simpleNew(nullptr, "NyrexVJ", pulse::kStreamRecord, device, "Audio analysis", &spec, nullptr, &attributes, &code);
        if (stream_ == nullptr) {
            error = std::string("Could not open the audio device: ") + api_.text(code);
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            samples_.clear();
        }
        stopFlag_.store(false);
        running_.store(true);
        thread_ = std::thread(guarded("Audio input", [this]() { run(); }));
        return true;
    }

    void stop() override {
        programs_.stop();
        stopFlag_.store(true);
        if (thread_.joinable()) {
            thread_.join();
        }
        if (stream_ != nullptr) {
            api_.simpleFree(stream_);
            stream_ = nullptr;
        }
        running_.store(false);
        std::lock_guard<std::mutex> lock(mutex_);
        samples_.clear();
    }

    bool running() const override { return running_.load() || programs_.running(); }

    bool waiting() const override { return programs_.running() && programs_.waiting(); }

    int sampleRate() const override { return kSampleRate; }

    void drain(std::vector<float>& stereo) override {
        if (programs_.running()) {
            programs_.drain(stereo);
            return;
        }
        stereo.clear();
        std::lock_guard<std::mutex> lock(mutex_);
        stereo.swap(samples_);
    }

private:
    void run() {
        std::vector<float> chunk(kChunkFrames * 2);
        while (!stopFlag_.load()) {
            int code = 0;
            if (api_.simpleRead(stream_, chunk.data(), chunk.size() * sizeof(float), &code) < 0) {
                logLine(std::string("Audio input stopped: ") + api_.text(code));
                running_.store(false);
                return;
            }
            std::lock_guard<std::mutex> lock(mutex_);
            if (samples_.size() + chunk.size() > kMaxBuffered) {
                samples_.clear();
            }
            samples_.insert(samples_.end(), chunk.begin(), chunk.end());
        }
    }

    pulse::Api api_;
    PulseProgramCapture programs_{api_};
    void* stream_ = nullptr;
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopFlag_{false};
    std::mutex mutex_;
    std::vector<float> samples_;
};

}

std::unique_ptr<AudioInput> createAudioInput() {
    return std::make_unique<PulseInput>();
}

}
