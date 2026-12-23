#include "audio/audio_input.hpp"

#include "audio/program_capture_win.hpp"
#include "audio/wasapi_util.hpp"
#include "core/guarded.hpp"

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <mutex>
#include <thread>

namespace nvj {

namespace {

using wasapi::ComPtr;
using wasapi::ComScope;
using wasapi::narrow;
using wasapi::widen;

const PROPERTYKEY kFriendlyNameKey = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};

std::string deviceName(IMMDevice* device) {
    ComPtr<IPropertyStore> store;
    if (FAILED(device->OpenPropertyStore(STGM_READ, store.put()))) {
        return "Unknown device";
    }
    PROPVARIANT value;
    PropVariantInit(&value);
    std::string name = "Unknown device";
    if (SUCCEEDED(store->GetValue(kFriendlyNameKey, &value)) && value.vt == VT_LPWSTR && value.pwszVal) {
        name = narrow(value.pwszVal);
    }
    PropVariantClear(&value);
    return name;
}

std::string deviceId(IMMDevice* device) {
    LPWSTR raw = nullptr;
    if (FAILED(device->GetId(&raw)) || !raw) {
        return std::string();
    }
    std::string id = narrow(raw);
    CoTaskMemFree(raw);
    return id;
}

void collect(IMMDeviceEnumerator* enumerator, EDataFlow flow, std::vector<AudioDevice>& out) {
    ComPtr<IMMDeviceCollection> collection;
    if (FAILED(enumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, collection.put()))) {
        return;
    }
    UINT count = 0;
    collection->GetCount(&count);
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        if (FAILED(collection->Item(i, device.put()))) {
            continue;
        }
        std::string id = deviceId(device.get());
        if (id.empty()) {
            continue;
        }
        AudioDevice entry;
        entry.loopback = flow == eRender;
        entry.kind = entry.loopback ? AudioDeviceKind::System : AudioDeviceKind::Input;
        entry.id = std::string(entry.loopback ? "out:" : "in:") + id;
        entry.name = deviceName(device.get());
        out.push_back(entry);
    }
}

class WasapiInput final : public AudioInput {
public:
    ~WasapiInput() override { stop(); }

    std::vector<AudioDevice> listDevices() override {
        std::vector<AudioDevice> devices;
        ComScope com;
        ComPtr<IMMDeviceEnumerator> enumerator;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), enumerator.putVoid()))) {
            return devices;
        }
        collect(enumerator.get(), eRender, devices);
        collect(enumerator.get(), eCapture, devices);
        appendWindowsPrograms(enumerator.get(), devices);
        return devices;
    }

    ProgramSoundSupport programSupport() override { return windowsProgramSupport(); }

    bool start(const std::string& id, std::string& error) override {
        stop();
        const ProgramSource source = programSourceFromId(id);
        if (source.valid()) {
            return programs_.start(source, error);
        }
        bool loopback = false;
        std::string endpoint;
        if (id.rfind("out:", 0) == 0) {
            loopback = true;
            endpoint = id.substr(4);
        } else if (id.rfind("in:", 0) == 0) {
            endpoint = id.substr(3);
        } else {
            error = "Unknown audio device";
            return false;
        }
        auto ready = std::make_shared<std::promise<std::string>>();
        std::future<std::string> result = ready->get_future();
        stopRequested_ = false;
        failed_ = false;
        thread_ = std::thread(guarded("Audio input", [this, endpoint, loopback, ready]() { capture(widen(endpoint), loopback, ready); }));
        std::string message = result.get();
        if (!message.empty()) {
            if (thread_.joinable()) {
                thread_.join();
            }
            error = message;
            return false;
        }
        running_ = true;
        return true;
    }

    void stop() override {
        programs_.stop();
        stopRequested_ = true;
        if (thread_.joinable()) {
            thread_.join();
        }
        running_ = false;
        std::lock_guard<std::mutex> lock(mutex_);
        buffer_.clear();
    }

    bool running() const override { return programs_.running() || (running_ && !failed_); }
    bool waiting() const override { return programs_.running() && programs_.waiting(); }
    int sampleRate() const override { return programs_.running() ? WindowsProgramCapture::kSampleRate : sampleRate_.load(); }

    void drain(std::vector<float>& stereo) override {
        if (programs_.running()) {
            programs_.drain(stereo);
            return;
        }
        stereo.clear();
        std::lock_guard<std::mutex> lock(mutex_);
        stereo.swap(buffer_);
    }

private:
    void capture(const std::wstring& endpoint, bool loopback, std::shared_ptr<std::promise<std::string>> ready) {
        ComScope com;
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IMMDevice> device;
        ComPtr<IAudioClient> client;
        ComPtr<IAudioCaptureClient> capture;
        WAVEFORMATEX* format = nullptr;

        auto fail = [&](const char* message) {
            if (format) {
                CoTaskMemFree(format);
            }
            ready->set_value(message);
        };

        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), enumerator.putVoid()))) {
            fail("Could not open the audio system");
            return;
        }
        if (FAILED(enumerator->GetDevice(endpoint.c_str(), device.put()))) {
            fail("Audio device not found");
            return;
        }
        if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, client.putVoid()))) {
            fail("Could not open the audio device");
            return;
        }
        if (FAILED(client->GetMixFormat(&format)) || !format) {
            fail("Could not read the audio format");
            return;
        }
        DWORD flags = loopback ? AUDCLNT_STREAMFLAGS_LOOPBACK : 0;
        if (FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 2000000, 0, format, nullptr))) {
            fail("Could not start capturing from this device");
            return;
        }
        if (FAILED(client->GetService(__uuidof(IAudioCaptureClient), capture.putVoid()))) {
            fail("Could not start capturing from this device");
            return;
        }

        const wasapi::WaveLayout layout = wasapi::layoutOf(*format);
        sampleRate_ = layout.rate;
        CoTaskMemFree(format);
        format = nullptr;

        if (FAILED(client->Start())) {
            ready->set_value("Could not start capturing from this device");
            return;
        }
        ready->set_value(std::string());

        std::vector<float> interleaved;
        std::vector<float> stereo;
        while (!stopRequested_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
            UINT32 packet = 0;
            HRESULT status = capture->GetNextPacketSize(&packet);
            if (FAILED(status)) {
                failed_ = true;
                break;
            }
            while (packet > 0 && !stopRequested_) {
                BYTE* data = nullptr;
                UINT32 frames = 0;
                DWORD bufferFlags = 0;
                if (FAILED(capture->GetBuffer(&data, &frames, &bufferFlags, nullptr, nullptr))) {
                    failed_ = true;
                    break;
                }
                wasapi::readSamples(data, frames, (bufferFlags & AUDCLNT_BUFFERFLAGS_SILENT) != 0, layout, interleaved);
                capture->ReleaseBuffer(frames);
                stereo.clear();
                appendStereo(interleaved.data(), frames, layout.channels, loopback, stereo);
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    const size_t limit = static_cast<size_t>(sampleRate_) * 2 * 2;
                    if (buffer_.size() + stereo.size() > limit) {
                        buffer_.clear();
                    }
                    buffer_.insert(buffer_.end(), stereo.begin(), stereo.end());
                }
                if (FAILED(capture->GetNextPacketSize(&packet))) {
                    failed_ = true;
                    break;
                }
            }
            if (failed_) {
                break;
            }
        }
        client->Stop();
    }

    WindowsProgramCapture programs_;
    std::thread thread_;
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> failed_{false};
    std::atomic<int> sampleRate_{48000};
    std::mutex mutex_;
    std::vector<float> buffer_;
};

}

std::unique_ptr<AudioInput> createAudioInput() {
    return std::make_unique<WasapiInput>();
}

}
