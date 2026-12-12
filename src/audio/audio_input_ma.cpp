#include "audio/audio_input.hpp"

#include "audio/ma.hpp"
#include "core/log.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nvj {

namespace {

constexpr int kSampleRate = 48000;
constexpr ma_uint32 kPeriodFrames = 480;
constexpr size_t kMaxBuffered = static_cast<size_t>(kSampleRate) * 2;
constexpr const char* kDefaultInput = "default";

bool looksLikeLoopback(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const char* word : {"blackhole", "loopback", "soundflower", "background music", "monitor of"}) {
        if (lower.find(word) != std::string::npos) {
            return true;
        }
    }
    return false;
}

class MiniaudioInput final : public AudioInput {
public:
    ~MiniaudioInput() override {
        stop();
        if (contextReady_) {
            ma_context_uninit(&context_);
        }
    }

    std::vector<AudioDevice> listDevices() override {
        std::vector<AudioDevice> list;
        std::string error;
        if (!ensureContext(error)) {
            return list;
        }
        list.push_back({kDefaultInput, "Default input", false});
        ma_device_info* playback = nullptr;
        ma_uint32 playbackCount = 0;
        ma_device_info* capture = nullptr;
        ma_uint32 captureCount = 0;
        if (ma_context_get_devices(&context_, &playback, &playbackCount, &capture, &captureCount) != MA_SUCCESS) {
            return list;
        }
        for (ma_uint32 i = 0; i < captureCount; ++i) {
            const std::string key = ma::deviceKey(context_, capture[i].id);
            if (key.empty()) {
                continue;
            }
            const std::string name = ma::deviceName(capture[i]);
            list.push_back({key, name, looksLikeLoopback(name)});
        }
        return list;
    }

    bool start(const std::string& id, std::string& error) override {
        stop();
        if (!ensureContext(error)) {
            return false;
        }
        activeChannel_ = channel_.load();
        captureChannels_ = activeChannel_ == AudioChannel::Mix ? 1 : 2;
        ma_device_id chosen{};
        bool haveId = false;
        if (!id.empty() && id != kDefaultInput) {
            ma_device_info* playback = nullptr;
            ma_uint32 playbackCount = 0;
            ma_device_info* capture = nullptr;
            ma_uint32 captureCount = 0;
            if (ma_context_get_devices(&context_, &playback, &playbackCount, &capture, &captureCount) == MA_SUCCESS) {
                for (ma_uint32 i = 0; i < captureCount; ++i) {
                    if (ma::deviceKey(context_, capture[i].id) == id) {
                        chosen = capture[i].id;
                        haveId = true;
                        break;
                    }
                }
            }
            if (!haveId) {
                error = "Could not open the audio input: the device is not connected";
                return false;
            }
        }
        ma_device_config config = ma_device_config_init(ma_device_type_capture);
        config.capture.pDeviceID = haveId ? &chosen : nullptr;
        config.capture.format = ma_format_f32;
        config.capture.channels = static_cast<ma_uint32>(captureChannels_);
        config.sampleRate = kSampleRate;
        config.periodSizeInFrames = kPeriodFrames;
        config.dataCallback = &MiniaudioInput::onData;
        config.notificationCallback = &MiniaudioInput::onNotification;
        config.pUserData = this;
        device_ = std::make_unique<ma_device>();
        if (ma_device_init(&context_, &config, device_.get()) != MA_SUCCESS) {
            device_.reset();
            error = "Could not open the audio input: the device did not start";
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            samples_.clear();
        }
        if (ma_device_start(device_.get()) != MA_SUCCESS) {
            ma_device_uninit(device_.get());
            device_.reset();
            error = "Could not open the audio input: the device did not start";
            return false;
        }
        running_.store(true);
        logLine(std::string("Audio input started on ") + device_->capture.name);
        return true;
    }

    void stop() override {
        if (device_) {
            ma_device_uninit(device_.get());
            device_.reset();
        }
        running_.store(false);
        std::lock_guard<std::mutex> lock(mutex_);
        samples_.clear();
    }

    bool running() const override { return running_.load(); }

    int sampleRate() const override { return kSampleRate; }

    bool supportsChannel() const override { return true; }

    void setChannel(AudioChannel channel) override { channel_.store(channel); }

    void drain(std::vector<float>& mono) override {
        mono.clear();
        std::lock_guard<std::mutex> lock(mutex_);
        mono.swap(samples_);
    }

private:
    bool ensureContext(std::string& error) {
        if (contextReady_) {
            return true;
        }
        ma_context_config config = ma_context_config_init();
        config.threadPriority = ma_thread_priority_highest;
        if (ma_context_init(nullptr, 0, &config, &context_) != MA_SUCCESS) {
            error = "Could not open the audio input: the sound system is not available";
            return false;
        }
        contextReady_ = true;
        return true;
    }

    static void onData(ma_device* device, void*, const void* input, ma_uint32 frames) {
        auto* self = static_cast<MiniaudioInput*>(device->pUserData);
        if (self == nullptr || input == nullptr || frames == 0) {
            return;
        }
        self->push(static_cast<const float*>(input), frames);
    }

    static void onNotification(const ma_device_notification* notification) {
        if (notification == nullptr || notification->pDevice == nullptr) {
            return;
        }
        auto* self = static_cast<MiniaudioInput*>(notification->pDevice->pUserData);
        if (self != nullptr && notification->type == ma_device_notification_type_stopped) {
            self->running_.store(false);
        }
    }

    void push(const float* data, ma_uint32 frames) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (captureChannels_ > 1) {
            scratch_.clear();
            appendChannel(data, frames, captureChannels_, activeChannel_, scratch_);
            if (samples_.size() + scratch_.size() > kMaxBuffered) {
                samples_.clear();
            }
            samples_.insert(samples_.end(), scratch_.begin(), scratch_.end());
            return;
        }
        if (samples_.size() + frames > kMaxBuffered) {
            samples_.clear();
        }
        samples_.insert(samples_.end(), data, data + frames);
    }

    ma_context context_{};
    bool contextReady_ = false;
    std::unique_ptr<ma_device> device_;
    std::atomic<bool> running_{false};
    std::atomic<AudioChannel> channel_{AudioChannel::Mix};
    AudioChannel activeChannel_ = AudioChannel::Mix;
    int captureChannels_ = 1;
    std::mutex mutex_;
    std::vector<float> samples_;
    std::vector<float> scratch_;
};

}

std::unique_ptr<AudioInput> createAudioInput() {
    return std::make_unique<MiniaudioInput>();
}

}
