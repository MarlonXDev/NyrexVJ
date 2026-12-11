#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>

namespace nvj {
namespace ndi {

struct SendCreate {
    const char* name;
    const char* groups;
    bool clockVideo;
    bool clockAudio;
};

struct VideoFrame {
    int xres;
    int yres;
    uint32_t fourCC;
    int rateN;
    int rateD;
    float aspect;
    int formatType;
    int64_t timecode;
    const uint8_t* data;
    int stride;
    const char* metadata;
    int64_t timestamp;
};

struct Source {
    const char* name;
    const char* url;
};

struct FindCreate {
    bool showLocalSources;
    const char* groups;
    const char* extraIps;
};

struct RecvCreate {
    Source source;
    int colorFormat;
    int bandwidth;
    bool allowVideoFields;
    const char* receiverName;
};

static_assert(sizeof(void*) != 8 || sizeof(VideoFrame) == 72, "NDI video frame layout");
static_assert(sizeof(void*) != 8 || sizeof(SendCreate) == 24, "NDI send create layout");
static_assert(sizeof(void*) != 8 || sizeof(Source) == 16, "NDI source layout");
static_assert(sizeof(void*) != 8 || sizeof(FindCreate) == 24, "NDI find create layout");
static_assert(sizeof(void*) != 8 || sizeof(RecvCreate) == 40, "NDI receiver create layout");

static_assert(std::is_standard_layout_v<SendCreate> && std::is_standard_layout_v<VideoFrame> && std::is_standard_layout_v<Source> && std::is_standard_layout_v<FindCreate> && std::is_standard_layout_v<RecvCreate>, "NDI structs must be plain C layouts");
static_assert(sizeof(bool) == 1 && sizeof(int) == 4 && sizeof(float) == 4 && sizeof(int64_t) == 8, "NDI field widths");

static_assert(sizeof(void*) != 8 || (offsetof(SendCreate, name) == 0 && offsetof(SendCreate, groups) == 8 && offsetof(SendCreate, clockVideo) == 16 && offsetof(SendCreate, clockAudio) == 17), "NDI send create offsets");
static_assert(sizeof(void*) != 8 || (offsetof(VideoFrame, xres) == 0 && offsetof(VideoFrame, yres) == 4 && offsetof(VideoFrame, fourCC) == 8 && offsetof(VideoFrame, rateN) == 12 && offsetof(VideoFrame, rateD) == 16 && offsetof(VideoFrame, aspect) == 20 && offsetof(VideoFrame, formatType) == 24), "NDI video frame offsets, first part");
static_assert(sizeof(void*) != 8 || (offsetof(VideoFrame, timecode) == 32 && offsetof(VideoFrame, data) == 40 && offsetof(VideoFrame, stride) == 48 && offsetof(VideoFrame, metadata) == 56 && offsetof(VideoFrame, timestamp) == 64), "NDI video frame offsets, second part");
static_assert(sizeof(void*) != 8 || (offsetof(Source, name) == 0 && offsetof(Source, url) == 8), "NDI source offsets");
static_assert(sizeof(void*) != 8 || (offsetof(FindCreate, showLocalSources) == 0 && offsetof(FindCreate, groups) == 8 && offsetof(FindCreate, extraIps) == 16), "NDI find create offsets");
static_assert(sizeof(void*) != 8 || (offsetof(RecvCreate, source) == 0 && offsetof(RecvCreate, colorFormat) == 16 && offsetof(RecvCreate, bandwidth) == 20 && offsetof(RecvCreate, allowVideoFields) == 24 && offsetof(RecvCreate, receiverName) == 32), "NDI receiver create offsets");

constexpr uint32_t fourCC(char a, char b, char c, char d) {
    return static_cast<uint32_t>(static_cast<unsigned char>(a)) | (static_cast<uint32_t>(static_cast<unsigned char>(b)) << 8) | (static_cast<uint32_t>(static_cast<unsigned char>(c)) << 16) | (static_cast<uint32_t>(static_cast<unsigned char>(d)) << 24);
}

constexpr uint32_t kFourCCRgbx = fourCC('R', 'G', 'B', 'X');
constexpr uint32_t kFourCCRgba = fourCC('R', 'G', 'B', 'A');
constexpr uint32_t kFourCCBgrx = fourCC('B', 'G', 'R', 'X');
constexpr uint32_t kFourCCBgra = fourCC('B', 'G', 'R', 'A');
constexpr uint32_t kFourCCUyvy = fourCC('U', 'Y', 'V', 'Y');
constexpr uint32_t kFourCCUyva = fourCC('U', 'Y', 'V', 'A');
constexpr uint32_t kFourCCP216 = fourCC('P', '2', '1', '6');
constexpr uint32_t kFourCCPa16 = fourCC('P', 'A', '1', '6');
constexpr int kColorBest = 101;

constexpr int kFormatProgressive = 1;
constexpr int64_t kTimecodeSynthesize = INT64_MAX;
constexpr int64_t kTimestampUndefined = INT64_MIN;

constexpr int kColorUyvyRgba = 3;
constexpr int kBandwidthHighest = 100;

constexpr int kFrameNone = 0;
constexpr int kFrameVideo = 1;
constexpr int kFrameError = 4;

static_assert(kFormatProgressive == 1, "NDIlib_frame_format_type_progressive");
static_assert(kColorUyvyRgba == 3, "NDIlib_recv_color_format_UYVY_RGBA");
static_assert(kBandwidthHighest == 100, "NDIlib_recv_bandwidth_highest");
static_assert(kFrameNone == 0 && kFrameVideo == 1 && kFrameError == 4, "NDIlib_frame_type_none, video and error");
static_assert(kFourCCUyvy == 0x59565955u && kFourCCUyva == 0x41565955u, "NDIlib_FourCC_video_type_UYVY and UYVA");
static_assert(kFourCCRgbx == 0x58424752u && kFourCCRgba == 0x41424752u, "NDIlib_FourCC_video_type_RGBX and RGBA");
static_assert(kFourCCBgrx == 0x58524742u && kFourCCBgra == 0x41524742u, "NDIlib_FourCC_video_type_BGRX and BGRA");

using InitializeFn = bool (*)();
using DestroyFn = void (*)();
using SendCreateFn = void* (*)(const SendCreate*);
using SendDestroyFn = void (*)(void*);
using SendVideoFn = void (*)(void*, const VideoFrame*);
using VersionFn = const char* (*)();
using ConnectionsFn = int (*)(void*, uint32_t);
using FindCreateFn = void* (*)(const FindCreate*);
using FindDestroyFn = void (*)(void*);
using FindWaitFn = bool (*)(void*, uint32_t);
using FindSourcesFn = const Source* (*)(void*, uint32_t*);
using RecvCreateFn = void* (*)(const RecvCreate*);
using RecvDestroyFn = void (*)(void*);
using RecvCaptureFn = int (*)(void*, VideoFrame*, void*, void*, uint32_t);
using RecvFreeVideoFn = void (*)(void*, VideoFrame*);
using RecvConnectionsFn = int (*)(void*);
using PtzSupportedFn = bool (*)(void*);
using PtzTwoFn = bool (*)(void*, float, float);
using PtzOneFn = bool (*)(void*, float);
using PtzPresetFn = bool (*)(void*, int);
using PtzRecallFn = bool (*)(void*, int, float);

struct Api {
    VersionFn version = nullptr;
    InitializeFn initialize = nullptr;
    DestroyFn destroy = nullptr;
    SendCreateFn sendCreate = nullptr;
    SendDestroyFn sendDestroy = nullptr;
    SendVideoFn sendVideo = nullptr;
    ConnectionsFn sendConnections = nullptr;
    FindCreateFn findCreate = nullptr;
    FindDestroyFn findDestroy = nullptr;
    FindWaitFn findWait = nullptr;
    FindSourcesFn findSources = nullptr;
    RecvCreateFn recvCreate = nullptr;
    RecvDestroyFn recvDestroy = nullptr;
    RecvCaptureFn recvCapture = nullptr;
    RecvFreeVideoFn recvFreeVideo = nullptr;
    RecvConnectionsFn recvConnections = nullptr;
    PtzSupportedFn ptzSupported = nullptr;
    PtzTwoFn ptzPanTilt = nullptr;
    PtzTwoFn ptzPanTiltSpeed = nullptr;
    PtzOneFn ptzZoom = nullptr;
    PtzOneFn ptzZoomSpeed = nullptr;
    PtzPresetFn ptzStore = nullptr;
    PtzRecallFn ptzRecall = nullptr;
    PtzSupportedFn ptzAutoFocus = nullptr;

    bool canSend() const { return sendCreate && sendDestroy && sendVideo; }
    bool canReceive() const { return findCreate && findDestroy && findWait && findSources && recvCreate && recvDestroy && recvCapture && recvFreeVideo; }
};

struct RuntimeInfo {
    std::string library;
    std::string version;
    bool captureV3 = false;
};

std::string sanitizeVersion(const char* text);
bool available();
void recheck();
std::string loadedLibrary();
RuntimeInfo runtimeInfo();
std::string loadError();
void setLibraryOverride(const std::string& path);
bool load(Api& out);
bool loadForSending(Api& out, std::string& error);
bool loadForReceiving(Api& out, std::string& error);

}
}
