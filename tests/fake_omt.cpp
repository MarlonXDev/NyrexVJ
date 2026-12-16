#include <chrono>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#define FAKE_EXPORT extern "C" __declspec(dllexport)
#else
#define FAKE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {

struct Frame {
    int type;
    int64_t timestamp;
    int codec;
    int width;
    int height;
    int stride;
    int flags;
    int frameRateN;
    int frameRateD;
    float aspectRatio;
    int colorSpace;
    int sampleRate;
    int channels;
    int samplesPerChannel;
    void* data;
    int dataLength;
    void* compressedData;
    int compressedLength;
    void* frameMetadata;
    int frameMetadataLength;
};

struct Info {
    char productName[1024];
    char manufacturer[1024];
    char version[1024];
    char reserved1[1024];
    char reserved2[1024];
    char reserved3[1024];
};

std::mutex lock;
int connections = 1;
int sendersCreated = 0;
int sendersDestroyed = 0;
int framesSent = 0;
int receiversCreated = 0;
int receiversDestroyed = 0;
int receiveCodec = 0x41524742;
std::string senderName;
std::string receiveAddress;
std::string product;
Frame lastSent{};
std::vector<uint8_t> lastData;
std::vector<uint8_t> outgoing;
Frame outgoingFrame{};
long long handle = 0;
std::vector<std::string> discovered = {"STUDIO (Camera)", "STUDIO (Screen)"};
std::vector<char*> discoveredPointers;

}

FAKE_EXPORT char** omt_discovery_getaddresses(int* count) {
    std::lock_guard<std::mutex> guard(lock);
    discoveredPointers.clear();
    for (std::string& text : discovered) {
        discoveredPointers.push_back(text.data());
    }
    *count = static_cast<int>(discoveredPointers.size());
    return discoveredPointers.data();
}

FAKE_EXPORT long long* omt_send_create(const char* name, int) {
    std::lock_guard<std::mutex> guard(lock);
    ++sendersCreated;
    senderName = name != nullptr ? name : "";
    return &handle;
}

FAKE_EXPORT void omt_send_setsenderinformation(long long*, Info* info) {
    std::lock_guard<std::mutex> guard(lock);
    product = info != nullptr ? info->productName : "";
}

FAKE_EXPORT int omt_send_getaddress(long long*, char* address, int maxLength) {
    std::lock_guard<std::mutex> guard(lock);
    const std::string text = "FAKEHOST (" + senderName + ")";
    if (maxLength <= static_cast<int>(text.size())) {
        return 0;
    }
    std::memcpy(address, text.c_str(), text.size() + 1);
    return static_cast<int>(text.size()) + 1;
}

FAKE_EXPORT void omt_send_destroy(long long*) {
    std::lock_guard<std::mutex> guard(lock);
    ++sendersDestroyed;
}

FAKE_EXPORT int omt_send(long long*, Frame* frame) {
    std::lock_guard<std::mutex> guard(lock);
    ++framesSent;
    lastSent = *frame;
    const uint8_t* bytes = static_cast<const uint8_t*>(frame->data);
    lastData.assign(bytes, bytes + frame->dataLength);
    return frame->dataLength;
}

FAKE_EXPORT int omt_send_connections(long long*) {
    std::lock_guard<std::mutex> guard(lock);
    return connections;
}

FAKE_EXPORT long long* omt_receive_create(const char* address, int, int, int) {
    std::lock_guard<std::mutex> guard(lock);
    ++receiversCreated;
    receiveAddress = address != nullptr ? address : "";
    return &handle;
}

FAKE_EXPORT void omt_receive_destroy(long long*) {
    std::lock_guard<std::mutex> guard(lock);
    ++receiversDestroyed;
}

FAKE_EXPORT Frame* omt_receive(long long*, int, int) {
    {
        std::lock_guard<std::mutex> guard(lock);
        const int width = 4;
        const int height = 2;
        outgoingFrame = Frame{};
        outgoingFrame.type = 2;
        outgoingFrame.codec = receiveCodec;
        outgoingFrame.width = width;
        outgoingFrame.height = height;
        if (receiveCodec == 0x59565955) {
            outgoingFrame.stride = width * 2 + 8;
            outgoing.assign(static_cast<size_t>(outgoingFrame.stride * height), 0);
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width * 2; ++x) {
                    outgoing[static_cast<size_t>(y * outgoingFrame.stride + x)] = static_cast<uint8_t>(16 + y * 10 + x);
                }
            }
        } else {
            outgoingFrame.stride = width * 4;
            outgoing.assign(static_cast<size_t>(outgoingFrame.stride * height), 0);
            for (int i = 0; i < width * height; ++i) {
                outgoing[static_cast<size_t>(4 * i)] = 10;
                outgoing[static_cast<size_t>(4 * i + 1)] = 20;
                outgoing[static_cast<size_t>(4 * i + 2)] = 30;
                outgoing[static_cast<size_t>(4 * i + 3)] = 255;
            }
        }
        outgoingFrame.data = outgoing.data();
        outgoingFrame.dataLength = static_cast<int>(outgoing.size());
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
    return &outgoingFrame;
}

FAKE_EXPORT void omt_shutdown() {}

FAKE_EXPORT void fake_omt_set_connections(int value) {
    std::lock_guard<std::mutex> guard(lock);
    connections = value;
}

FAKE_EXPORT void fake_omt_set_receive_codec(int codec) {
    std::lock_guard<std::mutex> guard(lock);
    receiveCodec = codec;
}

FAKE_EXPORT int fake_omt_frames() {
    std::lock_guard<std::mutex> guard(lock);
    return framesSent;
}

FAKE_EXPORT int fake_omt_senders_created() {
    std::lock_guard<std::mutex> guard(lock);
    return sendersCreated;
}

FAKE_EXPORT int fake_omt_senders_destroyed() {
    std::lock_guard<std::mutex> guard(lock);
    return sendersDestroyed;
}

FAKE_EXPORT int fake_omt_receivers_created() {
    std::lock_guard<std::mutex> guard(lock);
    return receiversCreated;
}

FAKE_EXPORT int fake_omt_receivers_destroyed() {
    std::lock_guard<std::mutex> guard(lock);
    return receiversDestroyed;
}

FAKE_EXPORT const char* fake_omt_sender_name() {
    std::lock_guard<std::mutex> guard(lock);
    return senderName.c_str();
}

FAKE_EXPORT const char* fake_omt_product() {
    std::lock_guard<std::mutex> guard(lock);
    return product.c_str();
}

FAKE_EXPORT const char* fake_omt_receive_address() {
    std::lock_guard<std::mutex> guard(lock);
    return receiveAddress.c_str();
}

FAKE_EXPORT int fake_omt_last_field(int which) {
    std::lock_guard<std::mutex> guard(lock);
    switch (which) {
    case 0:
        return lastSent.codec;
    case 1:
        return lastSent.width;
    case 2:
        return lastSent.height;
    case 3:
        return lastSent.stride;
    case 4:
        return lastSent.flags;
    case 5:
        return lastSent.frameRateN;
    case 6:
        return static_cast<int>(lastSent.timestamp);
    case 7:
        return lastSent.dataLength;
    default:
        return lastSent.type;
    }
}

FAKE_EXPORT int fake_omt_last_byte(int index) {
    std::lock_guard<std::mutex> guard(lock);
    return index >= 0 && static_cast<size_t>(index) < lastData.size() ? lastData[static_cast<size_t>(index)] : -1;
}
