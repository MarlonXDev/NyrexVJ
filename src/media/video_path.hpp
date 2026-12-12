#pragma once

#include "media/copy_ledger.hpp"
#include "media/gpu_adapters.hpp"
#include "media/video_hardware.hpp"
#include "media/video_types.hpp"

#include <string>
#include <utility>
#include <vector>

namespace nvj {

enum class PathKind { None, Software, HardwareReadback, GpuFrame, HapCompressed };

enum class PathPlatform { Windows, Linux, Other, Mac };

enum class AdapterMatch { Same, Different, Unknown };

enum class HardwareFormat { Unknown, Nv12, P010, Other };

#ifdef _WIN32
constexpr bool kGpuFrameBuilt = true;
#else
constexpr bool kGpuFrameBuilt = false;
#endif

struct RendererIdentity {
    std::string vendor;
    std::string renderer;
};

struct HapSituation {
    bool optionOn = true;
    bool compressedTextures = true;
    bool variantKnown = true;
    bool framesDirect = true;
};

struct VideoPathQuery {
    PathPlatform platform = PathPlatform::Linux;
    std::string codec;
    int width = 0;
    int height = 0;
    std::string pixelFormat;
    bool streamHasAlpha = false;
    VideoDecodeMode mode = VideoDecodeMode::Auto;
    std::string gpu = kGpuAuto;
    std::vector<GpuAdapter> adapters;
    HapSituation hap;
    RendererIdentity renderer;
    bool gpuFrameBuilt = false;
};

struct VideoPathChoice {
    PathKind kind = PathKind::Software;
    bool tryHardware = false;
    std::string code;
    std::string reason;
    std::string gpuFrameCode;
    std::string gpuFrameNote;
    HardwareFormat format = HardwareFormat::Unknown;
    AdapterMatch adapter = AdapterMatch::Unknown;
    std::string firstBackend;
    std::string firstCard;
};

struct PathStage {
    std::string key;
    unsigned long long count = 0;
    unsigned long long bytes = 0;
    double ms = 0.0;
    bool timed = false;
    std::string insideOf;
};

struct VideoPathReport {
    PathKind kind = PathKind::None;
    std::string kindText;
    std::string code;
    std::string reason;
    std::string fallbackReason;
    std::vector<std::string> fallbackLines;
    std::string codec;
    std::string pixelFormat;
    std::string decoder;
    std::string backend;
    std::string card;
    std::string copyRoute;
    double copiesPerPicture = 0.0;
    unsigned long long copiesCounted = 0;
    unsigned long long presented = 0;
    std::vector<PathStage> stages;
    double latencyMs = 0.0;
    bool latencyKnown = false;
    double firstPictureMs = 0.0;
    double uploadP95Ms = 0.0;
    double uploadP99Ms = 0.0;
    AdapterMatch adapter = AdapterMatch::Unknown;
    std::string adapterText;
    bool zeroCopy = false;
    std::string zeroCopyText;
};

PathPlatform currentPathPlatform();
const char* pathPlatformName(PathPlatform platform);
const char* pathKindName(PathKind kind);
const char* pathKindText(PathKind kind);
const char* adapterMatchName(AdapterMatch match);
const char* hardwareFormatName(HardwareFormat format);

std::vector<std::string> hardwareBackendOrderFor(PathPlatform platform);
bool worthHardware(const std::string& codec, int width, int height);
HardwareFormat expectedHardwareFormat(const std::string& pixelFormat);
AdapterMatch matchAdapters(const GpuAdapter* decoder, const RendererIdentity& renderer, const std::vector<GpuAdapter>& adapters, std::string* explanation = nullptr);
bool gpuFrameRouteExists(PathPlatform platform, const std::string& backend, unsigned vendorId);

VideoPathChoice chooseVideoPath(const VideoPathQuery& query);

PathKind pathKindOf(DecodePath path);
VideoPathReport makeVideoPathReport(const VideoStatus& status, const UploadStats& upload, const RendererIdentity& renderer, const std::vector<GpuAdapter>& adapters);
std::string videoPathText(const std::string& clip, const VideoPathReport& report);
std::string videoPathJson(const VideoPathReport& report);
std::string videoPathReportText(const std::string& version, const std::string& platform, const RendererIdentity& renderer, const std::vector<std::pair<std::string, VideoPathReport>>& clips);

}
