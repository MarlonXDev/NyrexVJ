#pragma once

#include "media/gpu_surface.hpp"
#include "core/hdr_metadata.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace nvj {

enum class VideoLayout { Rgba, Planar, SemiPlanar, Compressed, PackedUyvy, GpuSurface };

enum class CompressedFormat { None, Dxt1, Dxt5, YcoCgDxt5 };

enum class VideoDecodeMode { Auto, PreferHardware, ForceSoftware };

enum class DecodePath { None, Software, Hardware, HapGpu, HapCpu, HardwareGpuFrame };

enum class CopyRoute { None, CpuDownload, CpuDecode, GpuInterop };

struct VideoPlane {
    const uint8_t* data = nullptr;
    int width = 0;
    int height = 0;
    int stride = 0;
    int channels = 1;
    int bytes = 1;

    size_t size() const { return static_cast<size_t>(stride) * static_cast<size_t>(height); }
};

struct VideoFrame {
    int width = 0;
    int height = 0;
    int outWidth = 0;
    int outHeight = 0;
    double time = 0.0;
    unsigned long long id = 0;
    VideoLayout layout = VideoLayout::Rgba;
    CompressedFormat compressed = CompressedFormat::None;
    std::array<VideoPlane, 4> planes{};
    int planeCount = 0;
    int bitDepth = 8;
    bool msbAligned = false;
    bool fullRange = false;
    int matrix = 1;
    int transfer = 0;
    int primaries = 0;
    HdrStreamInfo hdr;
    bool hasAlpha = false;
    std::shared_ptr<void> owner;
    std::shared_ptr<GpuSurface> surface;
};

struct VideoOptions {
    int maxDimension = 1920;
    VideoDecodeMode mode = VideoDecodeMode::Auto;
    std::string gpu = "auto";
    bool gpuConversion = true;
    bool hapDirect = true;
    bool compressedTextures = true;
    bool zeroCopy = false;
    std::string hardwareFailure;
};

struct VideoStatus {
    DecodePath path = DecodePath::None;
    std::string codec;
    std::string decoder;
    std::string backend;
    std::string card;
    std::string pixelFormat;
    std::string variant;
    std::string transfer;
    int primariesCode = 0;
    int transferCode = 2;
    int matrixCode = 2;
    bool colorSeen = false;
    bool dolbyVision = false;
    bool hdr10Plus = false;
    HdrStreamInfo hdr;
    std::string fallbackReason;
    std::string fallbackDetail;
    std::string pathCode;
    std::string pathReason;
    bool hardwareWanted = false;
    bool softwareOnly = false;
    bool convertedCopy = false;
    int threads = 1;
    double decodeMs = 0.0;
    double firstPictureMs = 0.0;
    double downloadMs = 0.0;
    unsigned long long hardwareDownloads = 0;
    unsigned long long gpuFrames = 0;
    std::string gpuFrameNote;
    unsigned long long downloadBytes = 0;
    unsigned long long cpuConversions = 0;
    CopyRoute copyRoute = CopyRoute::None;
    unsigned long long presented = 0;
    unsigned long long stagingCopies = 0;
    unsigned long long textureUploads = 0;
    unsigned long long conversionPasses = 0;
    unsigned long long cardCopies = 0;
    unsigned long long uploadBytes = 0;
    double stagingMs = 0.0;
    double copiesPerPicture = 0.0;
    bool vramMeasured = false;
    long long vramOpenDeltaBytes = 0;
    std::string vramSource;
    unsigned long long decoded = 0;
    unsigned long long dropped = 0;
    unsigned long long underruns = 0;
    unsigned long long seeks = 0;
    unsigned long long readErrors = 0;
    std::string notice;
    bool reverse = false;
    int reverseFrames = 0;
    double rangeIn = 0.0;
    double rangeOut = 0.0;
};

const char* decodePathName(DecodePath path);
const char* copyRouteName(CopyRoute route);
const char* videoTransferName(int code);
const char* videoDecodeModeName(VideoDecodeMode mode);
VideoDecodeMode videoDecodeModeFromName(const std::string& name);

}
