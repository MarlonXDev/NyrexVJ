#include "audio/clip_audio_output.hpp"

#include "core/guarded.hpp"
#include "core/log.hpp"

#include <dlfcn.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

constexpr int kSampleFloat32 = 5;
constexpr int kStreamPlayback = 1;
constexpr int kContextReady = 4;
constexpr int kContextFailed = 5;
constexpr int kContextTerminated = 6;
constexpr int kOperationRunning = 0;
constexpr int kListTimeoutMs = 2500;
constexpr size_t kBlockFrames = 480;
constexpr const char* kDefaultSink = "@DEFAULT_SINK@";

struct SampleSpec {
    int format;
    uint32_t rate;
    uint8_t channels;
};

constexpr int kPulseMaxChannels = 32;
constexpr int kPulseAux0 = 12;

struct ChannelMap {
    uint8_t channels;
    int map[kPulseMaxChannels];
};

struct BufferAttr {
    uint32_t maxlength;
    uint32_t tlength;
    uint32_t prebuf;
    uint32_t minreq;
    uint32_t fragsize;
};

struct SinkInfo {
    const char* name;
    uint32_t index;
    const char* description;
};

using SimpleNewFn = void* (*)(const char*, const char*, int, const char*, const char*, const SampleSpec*, const void*, const BufferAttr*, int*);
using SimpleWriteFn = int (*)(void*, const void*, size_t, int*);
using SimpleFreeFn = void (*)(void*);
using SimpleLatencyFn = uint64_t (*)(void*, int*);
using SimpleDrainFn = int (*)(void*, int*);
using StrErrorFn = const char* (*)(int);
using MainloopNewFn = void* (*)();
using MainloopFreeFn = void (*)(void*);
using MainloopApiFn = void* (*)(void*);
using MainloopIterateFn = int (*)(void*, int, int*);
using ContextNewFn = void* (*)(void*, const char*);
using ContextConnectFn = int (*)(void*, const char*, int, const void*);
using ContextStateFn = int (*)(void*);
using ContextDisconnectFn = void (*)(void*);
using ContextUnrefFn = void (*)(void*);
using SinkListCallback = void (*)(void*, const SinkInfo*, int, void*);
using SinkListFn = void* (*)(void*, SinkListCallback, void*);
using OperationStateFn = int (*)(void*);
using OperationUnrefFn = void (*)(void*);

struct PulseApi {
    void* simple = nullptr;
    void* core = nullptr;
    SimpleNewFn simpleNew = nullptr;
    SimpleWriteFn simpleWrite = nullptr;
    SimpleFreeFn simpleFree = nullptr;
    SimpleLatencyFn simpleLatency = nullptr;
    StrErrorFn strError = nullptr;
    MainloopNewFn mainloopNew = nullptr;
    MainloopFreeFn mainloopFree = nullptr;
    MainloopApiFn mainloopApi = nullptr;
    MainloopIterateFn mainloopIterate = nullptr;
    ContextNewFn contextNew = nullptr;
    ContextConnectFn contextConnect = nullptr;
    ContextStateFn contextState = nullptr;
    ContextDisconnectFn contextDisconnect = nullptr;
    ContextUnrefFn contextUnref = nullptr;
    SinkListFn sinkList = nullptr;
    OperationStateFn operationState = nullptr;
    OperationUnrefFn operationUnref = nullptr;

    PulseApi() = default;
    PulseApi(const PulseApi&) = delete;
    PulseApi& operator=(const PulseApi&) = delete;

    ~PulseApi() {
        if (core) {
            dlclose(core);
        }
        if (simple) {
            dlclose(simple);
        }
    }

    bool canList() const {
        return mainloopNew && mainloopFree && mainloopApi && mainloopIterate && contextNew && contextConnect && contextState && contextDisconnect && contextUnref && sinkList && operationState && operationUnref;
    }
};

template <class T>
T symbol(void* handle, const char* name) {
    return reinterpret_cast<T>(dlsym(handle, name));
}

bool loadApi(PulseApi& api, std::string& error) {
    const char* env = std::getenv("NYREXVJ_PULSE_LIB");
    const std::string override = env ? env : "";
    const std::string simpleName = override.empty() ? "libpulse-simple.so.0" : override;
    const std::string coreName = override.empty() ? "libpulse.so.0" : override;
    api.simple = dlopen(simpleName.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!api.simple) {
        error = "PulseAudio is not available (" + simpleName + " not found). Install PulseAudio or PipeWire with its PulseAudio server.";
        return false;
    }
    api.simpleNew = symbol<SimpleNewFn>(api.simple, "pa_simple_new");
    api.simpleWrite = symbol<SimpleWriteFn>(api.simple, "pa_simple_write");
    api.simpleFree = symbol<SimpleFreeFn>(api.simple, "pa_simple_free");
    api.simpleLatency = symbol<SimpleLatencyFn>(api.simple, "pa_simple_get_latency");
    api.strError = symbol<StrErrorFn>(api.simple, "pa_strerror");
    if (!api.simpleNew || !api.simpleWrite || !api.simpleFree) {
        error = simpleName + ": the playback functions are missing";
        return false;
    }
    api.core = dlopen(coreName.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (api.core) {
        api.mainloopNew = symbol<MainloopNewFn>(api.core, "pa_mainloop_new");
        api.mainloopFree = symbol<MainloopFreeFn>(api.core, "pa_mainloop_free");
        api.mainloopApi = symbol<MainloopApiFn>(api.core, "pa_mainloop_get_api");
        api.mainloopIterate = symbol<MainloopIterateFn>(api.core, "pa_mainloop_iterate");
        api.contextNew = symbol<ContextNewFn>(api.core, "pa_context_new");
        api.contextConnect = symbol<ContextConnectFn>(api.core, "pa_context_connect");
        api.contextState = symbol<ContextStateFn>(api.core, "pa_context_get_state");
        api.contextDisconnect = symbol<ContextDisconnectFn>(api.core, "pa_context_disconnect");
        api.contextUnref = symbol<ContextUnrefFn>(api.core, "pa_context_unref");
        api.sinkList = symbol<SinkListFn>(api.core, "pa_context_get_sink_info_list");
        api.operationState = symbol<OperationStateFn>(api.core, "pa_operation_get_state");
        api.operationUnref = symbol<OperationUnrefFn>(api.core, "pa_operation_unref");
    }
    return true;
}

void collectSink(void*, const SinkInfo* info, int eol, void* user) {
    if (eol != 0 || !info || !info->name) {
        return;
    }
    std::vector<OutputDevice>* list = static_cast<std::vector<OutputDevice>*>(user);
    OutputDevice device;
    device.id = info->name;
    device.name = info->description && *info->description ? info->description : info->name;
    list->push_back(device);
}

std::vector<OutputDevice> enumerateSinks(const PulseApi& api) {
    std::vector<OutputDevice> list;
    if (!api.canList()) {
        return list;
    }
    void* loop = api.mainloopNew();
    if (!loop) {
        return list;
    }
    void* context = api.contextNew(api.mainloopApi(loop), "NyrexVJ");
    if (!context) {
        api.mainloopFree(loop);
        return list;
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kListTimeoutMs);
    auto expired = [&]() { return std::chrono::steady_clock::now() > deadline; };
    auto pump = [&]() {
        int ret = 0;
        if (api.mainloopIterate(loop, 0, &ret) < 0) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        return true;
    };
    bool ready = false;
    if (api.contextConnect(context, nullptr, 0, nullptr) >= 0) {
        while (!expired()) {
            const int state = api.contextState(context);
            if (state == kContextReady) {
                ready = true;
                break;
            }
            if (state == kContextFailed || state == kContextTerminated) {
                break;
            }
            if (!pump()) {
                break;
            }
        }
    }
    if (ready) {
        void* operation = api.sinkList(context, collectSink, &list);
        if (operation) {
            while (!expired() && api.operationState(operation) == kOperationRunning) {
                if (!pump()) {
                    break;
                }
            }
            api.operationUnref(operation);
        }
    }
    api.contextDisconnect(context);
    api.contextUnref(context);
    api.mainloopFree(loop);
    return list;
}

class PulseOutput final : public AudioOutput {
public:
    ~PulseOutput() override { stop(); }

    bool start(ClipAudioMixer& mixer, const std::string& deviceId, std::string& error) override {
        stop();
        if (!loaded_) {
            if (!loadApi(api_, error)) {
                return false;
            }
            loaded_ = true;
        }
        mixer_ = &mixer;
        if (outputChannels() > kPulseMaxChannels) {
            error = "PulseAudio plays at most 32 channels; choose a lower channel";
            return false;
        }
        channels_ = outputChannels();
        setDeviceRate(clipAudioDeviceRate());
        const SampleSpec spec{kSampleFloat32, static_cast<uint32_t>(deviceRate()), static_cast<uint8_t>(channels_)};
        ChannelMap map{};
        map.channels = static_cast<uint8_t>(channels_);
        for (int c = 0; c < channels_; ++c) {
            map.map[c] = kPulseAux0 + c;
        }
        const uint32_t frameBytes = static_cast<uint32_t>(channels_) * static_cast<uint32_t>(sizeof(float));
        const uint32_t block = static_cast<uint32_t>(kBlockFrames) * frameBytes;
        const int wantedMs = clipAudioBufferMs();
        const uint32_t length = wantedMs > 0 ? std::max<uint32_t>(block * 2, static_cast<uint32_t>(deviceRate()) * static_cast<uint32_t>(wantedMs) / 1000u * frameBytes) : block * 6;
        const BufferAttr attr{UINT32_MAX, length, UINT32_MAX, block, UINT32_MAX};
        const char* device = (deviceId.empty() || deviceId == kDefaultSink) ? nullptr : deviceId.c_str();
        int code = 0;
        stream_ = api_.simpleNew(nullptr, "NyrexVJ", kStreamPlayback, device, "Clip sound", &spec, channels_ > 2 ? &map : nullptr, &attr, &code);
        if (!stream_) {
            const char* text = api_.strError ? api_.strError(code) : nullptr;
            error = std::string("Could not open the sound output: ") + (text ? text : "unknown error");
            return false;
        }
        stopFlag_.store(false);
        running_.store(true);
        faults_.store(0);
        latency_.store(0.06);
        thread_ = std::thread(guarded("Clip sound output", [this]() { run(); }));
        return true;
    }

    void stop() override {
        stopFlag_.store(true);
        if (thread_.joinable()) {
            thread_.join();
        }
        if (stream_) {
            api_.simpleFree(stream_);
            stream_ = nullptr;
        }
        running_.store(false);
    }

    bool running() const override { return running_.load(); }
    double latencySeconds() const override { return latency_.load(); }
    unsigned long long deviceFaults() const override { return faults_.load(); }
    std::string description() const override { return "PulseAudio / PipeWire"; }

private:
    void run() {
        std::vector<float> buffer(kBlockFrames * static_cast<size_t>(channels_));
        unsigned long long blocks = 0;
        while (!stopFlag_.load()) {
            renderLayout(*mixer_, buffer.data(), kBlockFrames);
            int code = 0;
            if (api_.simpleWrite(stream_, buffer.data(), buffer.size() * sizeof(float), &code) < 0) {
                const char* text = api_.strError ? api_.strError(code) : nullptr;
                logLine(std::string("Sound output stopped: ") + (text ? text : "write failed"));
                faults_.fetch_add(1);
                running_.store(false);
                return;
            }
            if (api_.simpleLatency && (++blocks % 50) == 1) {
                int latencyCode = 0;
                const uint64_t micros = api_.simpleLatency(stream_, &latencyCode);
                if (micros != static_cast<uint64_t>(-1) && micros < 2000000ull) {
                    latency_.store(static_cast<double>(micros) / 1.0e6);
                }
            }
        }
    }

    PulseApi api_;
    int channels_ = 2;
    bool loaded_ = false;
    void* stream_ = nullptr;
    ClipAudioMixer* mixer_ = nullptr;
    std::thread thread_;
    std::atomic<bool> stopFlag_{false};
    std::atomic<bool> running_{false};
    std::atomic<double> latency_{0.06};
    std::atomic<unsigned long long> faults_{0};
};

}

std::vector<OutputDevice> listAudioOutputs() {
    std::vector<OutputDevice> list;
    PulseApi api;
    std::string error;
    if (!loadApi(api, error)) {
        return list;
    }
    list.push_back({kDefaultSink, "Default output"});
    for (const OutputDevice& device : enumerateSinks(api)) {
        list.push_back(device);
    }
    return list;
}

int audioOutputChannelCount(const std::string&) {
    return 0;
}

std::unique_ptr<AudioOutput> createAudioOutput() {
    return std::make_unique<PulseOutput>();
}

}
