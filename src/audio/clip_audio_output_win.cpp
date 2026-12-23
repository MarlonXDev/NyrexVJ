#include "audio/clip_audio_output.hpp"

#include "core/guarded.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <future>
#include <memory>
#include <string>
#include <thread>

namespace nvj {

namespace {

const GUID kSubtypeFloat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};

const PROPERTYKEY kFriendlyNameKey = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};

template <class T>
class ComPtr {
public:
    ComPtr() = default;
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ~ComPtr() { reset(); }
    void reset() {
        if (ptr_) {
            ptr_->Release();
            ptr_ = nullptr;
        }
    }
    T** put() {
        reset();
        return &ptr_;
    }
    T* get() const { return ptr_; }
    T* operator->() const { return ptr_; }
    explicit operator bool() const { return ptr_ != nullptr; }

private:
    T* ptr_ = nullptr;
};

class ComScope {
public:
    ComScope() {
        HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        owned_ = result == S_OK || result == S_FALSE;
    }
    ~ComScope() {
        if (owned_) {
            CoUninitialize();
        }
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

private:
    bool owned_ = false;
};

std::string narrow(const std::wstring& text) {
    if (text.empty()) {
        return std::string();
    }
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}

std::wstring widen(const std::string& text) {
    if (text.empty()) {
        return std::wstring();
    }
    int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

std::string friendlyName(IMMDevice* device) {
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

std::string endpointId(IMMDevice* device) {
    LPWSTR raw = nullptr;
    if (FAILED(device->GetId(&raw)) || !raw) {
        return std::string();
    }
    std::string id = narrow(raw);
    CoTaskMemFree(raw);
    return id;
}

class WasapiOutput final : public AudioOutput {
public:
    ~WasapiOutput() override { stop(); }

    bool start(ClipAudioMixer& mixer, const std::string& deviceId, std::string& error) override {
        stop();
        mixer_ = &mixer;
        auto ready = std::make_shared<std::promise<std::string>>();
        std::future<std::string> result = ready->get_future();
        stopFlag_ = false;
        failed_ = false;
        faults_ = 0;
        thread_ = std::thread(guarded("Clip sound output", [this, deviceId, ready]() { render(widen(deviceId), ready); }));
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
        stopFlag_ = true;
        if (thread_.joinable()) {
            thread_.join();
        }
        running_ = false;
    }

    bool running() const override { return running_ && !failed_; }
    double latencySeconds() const override { return latency_.load(); }
    unsigned long long deviceFaults() const override { return faults_.load(); }
    std::string description() const override { return "Windows audio (WASAPI, shared mode)"; }

private:
    void render(const std::wstring& endpoint, std::shared_ptr<std::promise<std::string>> ready) {
        ComScope com;
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IMMDevice> device;
        ComPtr<IAudioClient> client;
        ComPtr<IAudioRenderClient> renderClient;

        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(enumerator.put())))) {
            ready->set_value("Could not open the audio system");
            return;
        }
        HRESULT found = endpoint.empty() ? enumerator->GetDefaultAudioEndpoint(eRender, eConsole, device.put()) : enumerator->GetDevice(endpoint.c_str(), device.put());
        if (FAILED(found)) {
            ready->set_value("Audio output device not found");
            return;
        }
        if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(client.put())))) {
            ready->set_value("Could not open the audio output device");
            return;
        }
        WAVEFORMATEXTENSIBLE extensible = {};
        WAVEFORMATEX& format = extensible.Format;
        const int channels = outputChannels();
        format.wFormatTag = channels > 2 ? WAVE_FORMAT_EXTENSIBLE : WAVE_FORMAT_IEEE_FLOAT;
        format.nChannels = static_cast<WORD>(channels);
        setDeviceRate(clipAudioDeviceRate());
        format.nSamplesPerSec = static_cast<DWORD>(deviceRate());
        format.wBitsPerSample = 32;
        format.nBlockAlign = static_cast<WORD>(format.nChannels * format.wBitsPerSample / 8);
        format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
        format.cbSize = channels > 2 ? static_cast<WORD>(sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) : 0;
        if (channels > 2) {
            extensible.Samples.wValidBitsPerSample = 32;
            extensible.dwChannelMask = 0;
            extensible.SubFormat = kSubtypeFloat;
        }
        const DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        if (FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 1000000, 0, &format, nullptr))) {
            if (channels > 2) {
                ready->set_value("This audio device does not take " + std::to_string(channels) + " channels");
                return;
            }
            ready->set_value("This audio device does not accept the sound format");
            return;
        }
        UINT32 bufferFrames = 0;
        if (FAILED(client->GetBufferSize(&bufferFrames)) || bufferFrames == 0) {
            ready->set_value("Could not read the audio buffer size");
            return;
        }
        if (FAILED(client->GetService(__uuidof(IAudioRenderClient), reinterpret_cast<void**>(renderClient.put())))) {
            ready->set_value("Could not start the audio output");
            return;
        }
        const int wantedMs = clipAudioBufferMs();
        const UINT32 target = std::min<UINT32>(bufferFrames, static_cast<UINT32>(wantedMs > 0 ? deviceRate() * wantedMs / 1000 : deviceRate() / 25));
        {
            BYTE* data = nullptr;
            if (SUCCEEDED(renderClient->GetBuffer(bufferFrames, &data)) && data) {
                renderClient->ReleaseBuffer(bufferFrames, AUDCLNT_BUFFERFLAGS_SILENT);
            }
        }
        if (FAILED(client->Start())) {
            ready->set_value("Could not start the audio output");
            return;
        }
        ready->set_value(std::string());
        latency_.store(static_cast<double>(bufferFrames) / static_cast<double>(deviceRate()));

        while (!stopFlag_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
            UINT32 padding = 0;
            if (FAILED(client->GetCurrentPadding(&padding))) {
                failed_ = true;
                break;
            }
            if (padding == 0) {
                faults_.fetch_add(1);
            }
            if (padding >= target) {
                continue;
            }
            const UINT32 frames = target - padding;
            BYTE* data = nullptr;
            if (FAILED(renderClient->GetBuffer(frames, &data)) || !data) {
                failed_ = true;
                break;
            }
            renderLayout(*mixer_, reinterpret_cast<float*>(data), frames);
            renderClient->ReleaseBuffer(frames, 0);
            latency_.store(static_cast<double>(padding + frames) / static_cast<double>(deviceRate()));
        }
        client->Stop();
    }

    ClipAudioMixer* mixer_ = nullptr;
    std::thread thread_;
    std::atomic<bool> stopFlag_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> failed_{false};
    std::atomic<double> latency_{0.04};
    std::atomic<unsigned long long> faults_{0};
};

}

std::vector<OutputDevice> listAudioOutputs() {
    std::vector<OutputDevice> list;
    ComScope com;
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(enumerator.put())))) {
        return list;
    }
    list.push_back({std::string(), "Default output"});
    ComPtr<IMMDeviceCollection> collection;
    if (FAILED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, collection.put()))) {
        return list;
    }
    UINT count = 0;
    collection->GetCount(&count);
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        if (FAILED(collection->Item(i, device.put()))) {
            continue;
        }
        const std::string id = endpointId(device.get());
        if (id.empty()) {
            continue;
        }
        list.push_back({id, friendlyName(device.get())});
    }
    return list;
}

int audioOutputChannelCount(const std::string& deviceId) {
    ComScope com;
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(enumerator.put())))) {
        return 0;
    }
    ComPtr<IMMDevice> device;
    const std::wstring endpoint = widen(deviceId);
    HRESULT found = endpoint.empty() ? enumerator->GetDefaultAudioEndpoint(eRender, eConsole, device.put()) : enumerator->GetDevice(endpoint.c_str(), device.put());
    if (FAILED(found)) {
        return 0;
    }
    ComPtr<IAudioClient> client;
    if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(client.put())))) {
        return 0;
    }
    WAVEFORMATEX* mix = nullptr;
    if (FAILED(client->GetMixFormat(&mix)) || mix == nullptr) {
        return 0;
    }
    const int channels = mix->nChannels;
    CoTaskMemFree(mix);
    return channels;
}

std::unique_ptr<AudioOutput> createAudioOutput() {
    return std::make_unique<WasapiOutput>();
}

}
