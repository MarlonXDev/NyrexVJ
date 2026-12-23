#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nvj::pulse {

constexpr int kSampleFloat32 = 5;
constexpr int kStreamRecord = 2;
constexpr int kContextReady = 4;
constexpr int kContextFailed = 5;
constexpr int kContextTerminated = 6;
constexpr int kStreamReady = 2;
constexpr int kStreamFailed = 3;
constexpr int kStreamTerminated = 4;
constexpr int kOperationRunning = 0;
constexpr int kSubscribeSinkInputs = 0x0004;
constexpr int kStreamDontMove = 0x0200;
constexpr int kStreamAdjustLatency = 0x2000;
constexpr int kMaxChannels = 32;

struct SampleSpec {
    int format;
    std::uint32_t rate;
    std::uint8_t channels;
};

struct ChannelMap {
    std::uint8_t channels;
    int map[kMaxChannels];
};

struct ChannelVolumes {
    std::uint8_t channels;
    std::uint32_t values[kMaxChannels];
};

struct BufferAttr {
    std::uint32_t maxlength;
    std::uint32_t tlength;
    std::uint32_t prebuf;
    std::uint32_t minreq;
    std::uint32_t fragsize;
};

struct SourceInfo {
    const char* name;
    std::uint32_t index;
    const char* description;
};

struct SinkInputInfo {
    std::uint32_t index;
    const char* name;
    std::uint32_t ownerModule;
    std::uint32_t client;
    std::uint32_t sink;
    SampleSpec sampleSpec;
    ChannelMap channelMap;
    ChannelVolumes volume;
    std::uint64_t bufferUsec;
    std::uint64_t sinkUsec;
    const char* resampleMethod;
    const char* driver;
    int mute;
    void* properties;
    int corked;
};

using SourceListCallback = void (*)(void*, const SourceInfo*, int, void*);
using SinkInputListCallback = void (*)(void*, const SinkInputInfo*, int, void*);
using SubscribeCallback = void (*)(void*, int, std::uint32_t, void*);

struct Api {
    void* simple = nullptr;
    void* core = nullptr;
    void* (*simpleNew)(const char*, const char*, int, const char*, const char*, const SampleSpec*, const void*, const BufferAttr*, int*) = nullptr;
    int (*simpleRead)(void*, void*, size_t, int*) = nullptr;
    void (*simpleFree)(void*) = nullptr;
    const char* (*strError)(int) = nullptr;
    void* (*mainloopNew)() = nullptr;
    void (*mainloopFree)(void*) = nullptr;
    void* (*mainloopApi)(void*) = nullptr;
    int (*mainloopIterate)(void*, int, int*) = nullptr;
    void* (*contextNew)(void*, const char*) = nullptr;
    int (*contextConnect)(void*, const char*, int, const void*) = nullptr;
    int (*contextState)(void*) = nullptr;
    void (*contextDisconnect)(void*) = nullptr;
    void (*contextUnref)(void*) = nullptr;
    void (*contextSetSubscribe)(void*, SubscribeCallback, void*) = nullptr;
    void* (*contextSubscribe)(void*, int, void*, void*) = nullptr;
    void* (*sourceList)(void*, SourceListCallback, void*) = nullptr;
    void* (*sinkInputList)(void*, SinkInputListCallback, void*) = nullptr;
    int (*operationState)(void*) = nullptr;
    void (*operationUnref)(void*) = nullptr;
    const char* (*propertyText)(void*, const char*) = nullptr;
    void* (*streamNew)(void*, const char*, const SampleSpec*, const void*) = nullptr;
    int (*streamMonitor)(void*, std::uint32_t) = nullptr;
    int (*streamConnectRecord)(void*, const char*, const BufferAttr*, int) = nullptr;
    int (*streamState)(void*) = nullptr;
    size_t (*streamReadable)(void*) = nullptr;
    int (*streamPeek)(void*, const void**, size_t*) = nullptr;
    int (*streamDrop)(void*) = nullptr;
    int (*streamDisconnect)(void*) = nullptr;
    void (*streamUnref)(void*) = nullptr;

    Api() = default;
    Api(const Api&) = delete;
    Api& operator=(const Api&) = delete;
    ~Api();

    bool load(std::string& error);
    bool canCapture() const { return simpleNew && simpleRead && simpleFree; }
    bool canList() const;
    bool canCapturePrograms() const;
    const char* text(int code) const;
};

class Session {
public:
    explicit Session(const Api& api) : api_(api) {}
    ~Session() { close(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    bool open(std::chrono::milliseconds timeout);
    void close();
    bool pump();
    bool alive() const;
    bool finish(void* operation, std::chrono::milliseconds timeout);
    void* context() const { return context_; }

private:
    const Api& api_;
    void* loop_ = nullptr;
    void* context_ = nullptr;
};

}
