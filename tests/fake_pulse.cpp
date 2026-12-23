#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <map>
#include <string>
#include <thread>
#include <vector>

#define FAKE_EXPORT extern "C" __attribute__((visibility("default")))

namespace {

struct SampleSpec {
    int format;
    uint32_t rate;
    uint8_t channels;
};

struct BufferAttr {
    uint32_t maxlength;
    uint32_t tlength;
    uint32_t prebuf;
    uint32_t minreq;
    uint32_t fragsize;
};

struct SourceInfo {
    const char* name;
    uint32_t index;
    const char* description;
};

struct Stream {
    double phase = 0.0;
    int reads = 0;
};

std::mutex lockState;
std::string lastDevice;
bool lastDeviceNull = false;
int lastRate = 0;
int lastChannels = 0;
int lastFormat = 0;
uint32_t lastFragsize = 0;
int opened = 0;
int freed = 0;
bool failOpen = false;
int failReadAfter = -1;
bool failContext = false;

struct Context {
    int polls = 0;
};

struct ChannelMap {
    uint8_t channels;
    int map[32];
};

struct ChannelVolumes {
    uint8_t channels;
    uint32_t values[32];
};

struct SinkInputInfo {
    uint32_t index;
    const char* name;
    uint32_t ownerModule;
    uint32_t client;
    uint32_t sink;
    SampleSpec sampleSpec;
    ChannelMap channelMap;
    ChannelVolumes volume;
    uint64_t bufferUsec;
    uint64_t sinkUsec;
    const char* resampleMethod;
    const char* driver;
    int mute;
    void* properties;
    int corked;
    int hasVolume;
    int volumeWritable;
    void* format;
};

using Properties = std::map<std::string, std::string>;

struct Program {
    uint32_t index = 0;
    std::string binary;
    std::string name;
    double hertz = 440.0;
    bool corked = false;
    int process = 1;
};

struct ProgramStream {
    uint32_t monitored = 0;
    bool connected = false;
    double phase = 0.0;
    std::chrono::steady_clock::time_point began;
    size_t sent = 0;
    std::vector<float> chunk;
};

std::vector<Program> programs;
int programStreams = 0;
int programStreamsOpened = 0;
bool serverGone = false;

}

FAKE_EXPORT void fake_pulse_reset() {
    std::lock_guard<std::mutex> lock(lockState);
    lastDevice.clear();
    lastDeviceNull = false;
    lastRate = 0;
    lastChannels = 0;
    lastFormat = 0;
    lastFragsize = 0;
    opened = 0;
    freed = 0;
    failOpen = false;
    failReadAfter = -1;
    failContext = false;
    programs.clear();
    programStreamsOpened = 0;
    serverGone = false;
}

FAKE_EXPORT void fake_pulse_program(uint32_t index, const char* binary, const char* name, double hertz, int corked, int process) {
    std::lock_guard<std::mutex> lock(lockState);
    std::erase_if(programs, [&](const Program& program) { return program.index == index; });
    if (binary != nullptr) {
        programs.push_back({index, binary, name, hertz, corked != 0, process});
    }
}

FAKE_EXPORT void fake_pulse_server_gone(int value) {
    std::lock_guard<std::mutex> lock(lockState);
    serverGone = value != 0;
}

FAKE_EXPORT int fake_pulse_program_streams() {
    std::lock_guard<std::mutex> lock(lockState);
    return programStreams;
}

FAKE_EXPORT int fake_pulse_program_streams_opened() {
    std::lock_guard<std::mutex> lock(lockState);
    return programStreamsOpened;
}

FAKE_EXPORT void fake_pulse_fail_open(int value) {
    std::lock_guard<std::mutex> lock(lockState);
    failOpen = value != 0;
}

FAKE_EXPORT void fake_pulse_fail_read_after(int reads) {
    std::lock_guard<std::mutex> lock(lockState);
    failReadAfter = reads;
}

FAKE_EXPORT void fake_pulse_fail_context(int value) {
    std::lock_guard<std::mutex> lock(lockState);
    failContext = value != 0;
}

FAKE_EXPORT int fake_pulse_opened() {
    std::lock_guard<std::mutex> lock(lockState);
    return opened;
}

FAKE_EXPORT int fake_pulse_freed() {
    std::lock_guard<std::mutex> lock(lockState);
    return freed;
}

FAKE_EXPORT int fake_pulse_device_is_null() {
    std::lock_guard<std::mutex> lock(lockState);
    return lastDeviceNull ? 1 : 0;
}

FAKE_EXPORT const char* fake_pulse_device() {
    std::lock_guard<std::mutex> lock(lockState);
    return lastDevice.c_str();
}

FAKE_EXPORT int fake_pulse_rate() {
    std::lock_guard<std::mutex> lock(lockState);
    return lastRate;
}

FAKE_EXPORT int fake_pulse_channels() {
    std::lock_guard<std::mutex> lock(lockState);
    return lastChannels;
}

FAKE_EXPORT int fake_pulse_format() {
    std::lock_guard<std::mutex> lock(lockState);
    return lastFormat;
}

FAKE_EXPORT uint32_t fake_pulse_fragsize() {
    std::lock_guard<std::mutex> lock(lockState);
    return lastFragsize;
}

FAKE_EXPORT const char* pa_strerror(int code) {
    return code == 7 ? "Connection refused" : (code == 9 ? "Connection terminated" : "Unknown error");
}

FAKE_EXPORT void* pa_simple_new(const char*, const char*, int, const char* device, const char*, const SampleSpec* spec, const void*, const BufferAttr* attr, int* error) {
    std::lock_guard<std::mutex> lock(lockState);
    if (failOpen) {
        if (error) {
            *error = 7;
        }
        return nullptr;
    }
    lastDeviceNull = device == nullptr;
    lastDevice = device ? device : "";
    lastRate = spec ? static_cast<int>(spec->rate) : 0;
    lastChannels = spec ? spec->channels : 0;
    lastFormat = spec ? spec->format : 0;
    lastFragsize = attr ? attr->fragsize : 0;
    ++opened;
    return new Stream();
}

FAKE_EXPORT int pa_simple_read(void* handle, void* data, size_t bytes, int* error) {
    Stream* stream = static_cast<Stream*>(handle);
    int limit;
    {
        std::lock_guard<std::mutex> lock(lockState);
        limit = failReadAfter;
    }
    if (limit >= 0 && stream->reads >= limit) {
        if (error) {
            *error = 9;
        }
        return -1;
    }
    ++stream->reads;
    float* out = static_cast<float*>(data);
    const size_t frames = bytes / sizeof(float) / 2;
    for (size_t i = 0; i < frames; ++i) {
        out[2 * i] = static_cast<float>(0.5 * std::sin(stream->phase));
        out[2 * i + 1] = 0.25f;
        stream->phase += 2.0 * 3.14159265358979 * 440.0 / 48000.0;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return 0;
}

FAKE_EXPORT void pa_simple_free(void* handle) {
    delete static_cast<Stream*>(handle);
    std::lock_guard<std::mutex> lock(lockState);
    ++freed;
}

FAKE_EXPORT void* pa_mainloop_new() {
    return new Context();
}

FAKE_EXPORT void pa_mainloop_free(void* loop) {
    delete static_cast<Context*>(loop);
}

FAKE_EXPORT void* pa_mainloop_get_api(void* loop) {
    return loop;
}

FAKE_EXPORT int pa_mainloop_iterate(void* loop, int, int*) {
    ++static_cast<Context*>(loop)->polls;
    return static_cast<Context*>(loop)->polls % 2;
}

FAKE_EXPORT void* pa_context_new(void* api, const char*) {
    return api;
}

FAKE_EXPORT int pa_context_connect(void*, const char*, int, const void*) {
    return 0;
}

FAKE_EXPORT int pa_context_get_state(void* context) {
    std::lock_guard<std::mutex> lock(lockState);
    if (failContext || serverGone) {
        return 5;
    }
    return static_cast<Context*>(context)->polls >= 1 ? 4 : 1;
}

FAKE_EXPORT void pa_context_disconnect(void*) {}

FAKE_EXPORT void pa_context_unref(void*) {}

FAKE_EXPORT void* pa_context_get_source_info_list(void* context, void (*callback)(void*, const SourceInfo*, int, void*), void* user) {
    static const SourceInfo sources[] = {
        {"alsa_input.pci-0000_00_1f.3.analog-stereo", 1, "Built-in Audio Analog Stereo"},
        {"alsa_output.pci-0000_00_1f.3.analog-stereo.monitor", 2, "Monitor of Built-in Audio Analog Stereo"},
        {"alsa_input.usb-Test_Interface.analog-stereo", 3, nullptr},
    };
    for (const SourceInfo& info : sources) {
        callback(context, &info, 0, user);
    }
    callback(context, nullptr, 1, user);
    static int operation = 0;
    return &operation;
}

FAKE_EXPORT int pa_operation_get_state(void*) {
    return 1;
}

FAKE_EXPORT void pa_operation_unref(void*) {}

FAKE_EXPORT const char* pa_proplist_gets(void* properties, const char* key) {
    const Properties& list = *static_cast<Properties*>(properties);
    const auto found = list.find(key);
    return found != list.end() ? found->second.c_str() : nullptr;
}

FAKE_EXPORT void* pa_context_get_sink_input_info_list(void* context, void (*callback)(void*, const SinkInputInfo*, int, void*), void* user) {
    std::vector<Program> now;
    {
        std::lock_guard<std::mutex> lock(lockState);
        now = programs;
    }
    for (const Program& program : now) {
        Properties properties;
        properties["application.process.binary"] = program.binary;
        properties["application.name"] = program.name;
        properties["application.process.id"] = std::to_string(program.process);
        SinkInputInfo info{};
        info.index = program.index;
        info.name = "Playback";
        info.properties = &properties;
        info.corked = program.corked ? 1 : 0;
        callback(context, &info, 0, user);
    }
    callback(context, nullptr, 1, user);
    static int operation = 0;
    return &operation;
}

FAKE_EXPORT void* pa_stream_new(void*, const char*, const SampleSpec*, const void*) {
    std::lock_guard<std::mutex> lock(lockState);
    ++programStreams;
    ++programStreamsOpened;
    return new ProgramStream();
}

FAKE_EXPORT int pa_stream_set_monitor_stream(void* stream, uint32_t index) {
    static_cast<ProgramStream*>(stream)->monitored = index;
    return 0;
}

FAKE_EXPORT int pa_stream_connect_record(void* handle, const char*, const BufferAttr*, int) {
    ProgramStream* stream = static_cast<ProgramStream*>(handle);
    stream->connected = true;
    stream->began = std::chrono::steady_clock::now();
    return 0;
}

FAKE_EXPORT int pa_stream_get_state(void* handle) {
    const ProgramStream* stream = static_cast<ProgramStream*>(handle);
    std::lock_guard<std::mutex> lock(lockState);
    const bool known = std::any_of(programs.begin(), programs.end(), [&](const Program& program) { return program.index == stream->monitored; });
    return !stream->connected ? 0 : (known ? 2 : 4);
}

FAKE_EXPORT size_t pa_stream_readable_size(void* handle) {
    ProgramStream* stream = static_cast<ProgramStream*>(handle);
    const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - stream->began).count();
    const size_t due = static_cast<size_t>(elapsed * 48000.0);
    return due >= stream->sent + 480 ? 480 * 2 * sizeof(float) : 0;
}

FAKE_EXPORT int pa_stream_peek(void* handle, const void** data, size_t* bytes) {
    ProgramStream* stream = static_cast<ProgramStream*>(handle);
    Program source;
    {
        std::lock_guard<std::mutex> lock(lockState);
        for (const Program& program : programs) {
            if (program.index == stream->monitored) {
                source = program;
            }
        }
    }
    stream->chunk.assign(480 * 2, 0.0f);
    for (size_t i = 0; i < 480 && !source.corked; ++i) {
        stream->chunk[2 * i] = static_cast<float>(0.4 * std::sin(stream->phase));
        stream->phase += 2.0 * 3.14159265358979 * source.hertz / 48000.0;
    }
    *data = stream->chunk.data();
    *bytes = stream->chunk.size() * sizeof(float);
    return 0;
}

FAKE_EXPORT int pa_stream_drop(void* handle) {
    static_cast<ProgramStream*>(handle)->sent += 480;
    return 0;
}

FAKE_EXPORT int pa_stream_disconnect(void*) {
    return 0;
}

FAKE_EXPORT void pa_stream_unref(void* handle) {
    delete static_cast<ProgramStream*>(handle);
    std::lock_guard<std::mutex> lock(lockState);
    --programStreams;
}
