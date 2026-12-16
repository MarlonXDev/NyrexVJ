#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace nvj {
namespace omt {

constexpr int kFrameNone = 0;
constexpr int kFrameMetadata = 1;
constexpr int kFrameVideo = 2;
constexpr int kFrameAudio = 4;

constexpr int kCodecUyvy = 0x59565955;
constexpr int kCodecBgra = 0x41524742;
constexpr int kCodecUyva = 0x41565955;

constexpr int kQualityDefault = 0;
constexpr int kQualityLow = 1;
constexpr int kQualityMedium = 50;
constexpr int kQualityHigh = 100;

constexpr int kFlagNone = 0;
constexpr int kFlagAlpha = 2;
constexpr int kColorSpaceBt709 = 709;
constexpr int kPreferUyvyOrBgra = 1;
constexpr int kReceiveNone = 0;
constexpr int kMaxString = 1024;

struct MediaFrame {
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

struct SenderInfo {
    char productName[kMaxString];
    char manufacturer[kMaxString];
    char version[kMaxString];
    char reserved1[kMaxString];
    char reserved2[kMaxString];
    char reserved3[kMaxString];
};

using DiscoveryFn = char** (*)(int*);
using ReceiveCreateFn = long long* (*)(const char*, int, int, int);
using ReceiveDestroyFn = void (*)(long long*);
using ReceiveFn = MediaFrame* (*)(long long*, int, int);
using SendCreateFn = long long* (*)(const char*, int);
using SendInfoFn = void (*)(long long*, SenderInfo*);
using SendAddressFn = int (*)(long long*, char*, int);
using SendDestroyFn = void (*)(long long*);
using SendFn = int (*)(long long*, MediaFrame*);
using SendConnectionsFn = int (*)(long long*);
using ShutdownFn = void (*)();

struct Api {
    DiscoveryFn discovery = nullptr;
    ReceiveCreateFn receiveCreate = nullptr;
    ReceiveDestroyFn receiveDestroy = nullptr;
    ReceiveFn receive = nullptr;
    SendCreateFn sendCreate = nullptr;
    SendInfoFn sendInfo = nullptr;
    SendAddressFn sendAddress = nullptr;
    SendDestroyFn sendDestroy = nullptr;
    SendFn send = nullptr;
    SendConnectionsFn sendConnections = nullptr;
    ShutdownFn shutdown = nullptr;

    bool canSend() const { return sendCreate && sendDestroy && send; }
    bool canReceive() const { return receiveCreate && receiveDestroy && receive; }
};

std::vector<std::string> libraryCandidates();
bool available();
void recheck();
std::string loadedLibrary();
std::string loadError();
void setLibraryOverride(const std::string& path);
bool load(Api& out, std::string& error);
std::vector<std::string> discover();

bool isOmtSource(const std::string& source);
std::string omtAddress(const std::string& source);
std::string omtSourceFromAddress(const std::string& address);

}
}
