#include "audio/clip_audio_output.hpp"

#include "audio/ma.hpp"
#include "core/log.hpp"

#include <algorithm>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

namespace {

constexpr ma_uint32 kDefaultPeriodFrames = 480;
constexpr const char* kDefaultOutput = "default";

struct Context {
    ma_context context{};
    bool ready = false;

    ~Context() {
        if (ready) {
            ma_context_uninit(&context);
        }
    }

    bool open() {
        if (ready) {
            return true;
        }
        ma_context_config config = ma_context_config_init();
        config.threadPriority = ma_thread_priority_highest;
        ready = ma_context_init(nullptr, 0, &config, &context) == MA_SUCCESS;
        return ready;
    }
};

bool findPlayback(Context& context, const std::string& key, ma_device_id& id) {
    ma_device_info* playback = nullptr;
    ma_uint32 playbackCount = 0;
    ma_device_info* capture = nullptr;
    ma_uint32 captureCount = 0;
    if (ma_context_get_devices(&context.context, &playback, &playbackCount, &capture, &captureCount) != MA_SUCCESS) {
        return false;
    }
    for (ma_uint32 i = 0; i < playbackCount; ++i) {
        if (ma::deviceKey(context.context, playback[i].id) == key) {
            id = playback[i].id;
            return true;
        }
    }
    return false;
}

class MiniaudioOutput final : public AudioOutput {
public:
    ~MiniaudioOutput() override { stop(); }

    bool start(ClipAudioMixer& mixer, const std::string& deviceId, std::string& error) override {
        stop();
        if (!context_.open()) {
            error = "Could not open the sound output: the sound system is not available";
            return false;
        }
        ma_device_id chosen{};
        bool haveId = false;
        if (!deviceId.empty() && deviceId != kDefaultOutput) {
            haveId = findPlayback(context_, deviceId, chosen);
            if (!haveId) {
                error = "Could not open the sound output: the device is not connected";
                return false;
            }
        }
        mixer_ = &mixer;
        const int wantedMs = clipAudioBufferMs();
        ma_device_config config = ma_device_config_init(ma_device_type_playback);
        config.playback.pDeviceID = haveId ? &chosen : nullptr;
        config.playback.format = ma_format_f32;
        config.playback.channels = static_cast<ma_uint32>(outputChannels());
        setDeviceRate(clipAudioDeviceRate());
        config.sampleRate = static_cast<ma_uint32>(deviceRate());
        if (wantedMs > 0) {
            config.periodSizeInMilliseconds = static_cast<ma_uint32>(std::max(5, wantedMs / 2));
            config.periods = 2;
        } else {
            config.periodSizeInFrames = kDefaultPeriodFrames;
        }
        config.noPreSilencedOutputBuffer = MA_TRUE;
        config.dataCallback = &MiniaudioOutput::onData;
        config.notificationCallback = &MiniaudioOutput::onNotification;
        config.pUserData = this;
        device_ = std::make_unique<ma_device>();
        if (ma_device_init(&context_.context, &config, device_.get()) != MA_SUCCESS) {
            device_.reset();
            error = "Could not open the sound output: the device did not start";
            return false;
        }
        const ma_uint32 rate = device_->playback.internalSampleRate > 0 ? device_->playback.internalSampleRate : static_cast<ma_uint32>(deviceRate());
        const double buffered = static_cast<double>(device_->playback.internalPeriodSizeInFrames) * static_cast<double>(std::max<ma_uint32>(device_->playback.internalPeriods, 1));
        latency_.store(std::clamp(buffered / static_cast<double>(rate), 0.002, 0.5));
        faults_.store(0);
        if (ma_device_start(device_.get()) != MA_SUCCESS) {
            ma_device_uninit(device_.get());
            device_.reset();
            error = "Could not open the sound output: the device did not start";
            return false;
        }
        running_.store(true);
        logLine(std::string("Sound output started on ") + device_->playback.name);
        return true;
    }

    void stop() override {
        if (device_) {
            ma_device_uninit(device_.get());
            device_.reset();
        }
        running_.store(false);
    }

    bool running() const override { return running_.load(); }
    double latencySeconds() const override { return latency_.load(); }
    unsigned long long deviceFaults() const override { return faults_.load(); }
    std::string description() const override { return context_.ready ? std::string(ma_get_backend_name(context_.context.backend)) : std::string("Core Audio"); }

private:
    static void onData(ma_device* device, void* output, const void*, ma_uint32 frames) {
        auto* self = static_cast<MiniaudioOutput*>(device->pUserData);
        if (self == nullptr || output == nullptr) {
            return;
        }
        float* samples = static_cast<float*>(output);
        if (self->mixer_ == nullptr) {
            std::fill(samples, samples + static_cast<size_t>(frames) * static_cast<size_t>(self->outputChannels()), 0.0f);
            return;
        }
        self->renderLayout(*self->mixer_, samples, frames);
    }

    static void onNotification(const ma_device_notification* notification) {
        if (notification == nullptr || notification->pDevice == nullptr) {
            return;
        }
        auto* self = static_cast<MiniaudioOutput*>(notification->pDevice->pUserData);
        if (self == nullptr) {
            return;
        }
        if (notification->type == ma_device_notification_type_stopped) {
            self->running_.store(false);
        } else if (notification->type == ma_device_notification_type_interruption_began) {
            self->faults_.fetch_add(1);
        }
    }

    Context context_;
    std::unique_ptr<ma_device> device_;
    ClipAudioMixer* mixer_ = nullptr;
    std::atomic<bool> running_{false};
    std::atomic<double> latency_{0.02};
    std::atomic<unsigned long long> faults_{0};
};

}

std::vector<OutputDevice> listAudioOutputs() {
    std::vector<OutputDevice> list;
    Context context;
    if (!context.open()) {
        return list;
    }
    list.push_back({kDefaultOutput, "Default output"});
    ma_device_info* playback = nullptr;
    ma_uint32 playbackCount = 0;
    ma_device_info* capture = nullptr;
    ma_uint32 captureCount = 0;
    if (ma_context_get_devices(&context.context, &playback, &playbackCount, &capture, &captureCount) != MA_SUCCESS) {
        return list;
    }
    for (ma_uint32 i = 0; i < playbackCount; ++i) {
        const std::string key = ma::deviceKey(context.context, playback[i].id);
        if (!key.empty()) {
            list.push_back({key, ma::deviceName(playback[i])});
        }
    }
    return list;
}

int audioOutputChannelCount(const std::string&) {
    return 0;
}

std::unique_ptr<AudioOutput> createAudioOutput() {
    return std::make_unique<MiniaudioOutput>();
}

}
